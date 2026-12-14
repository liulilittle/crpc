// CRPC -- shard runtime implementation.
#include <crpc/runtime.hpp>

#include <algorithm>
#include <atomic>
#include <deque>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#if defined(CRPC_HAVE_COROCC)
#include <corocc/coro.h>
#include <corocc/coro_rt.h>
#include <corocc/coro_rt_driver.h>
#endif

namespace crpc {
namespace {

struct task_slot {
    runtime::task_fn fn = nullptr;
    void* ctx = nullptr;
    runtime::drop_fn drop = nullptr;
};

struct inbox_entry {
    enum class kind : std::uint8_t { task, spawn };
    kind k = kind::task;
    runtime::task_fn task = nullptr;
    runtime::spawn_fn spawn = nullptr;
    void* ctx = nullptr;
    // Releases `ctx` when the shard stops before running the entry.
    runtime::drop_fn drop = nullptr;
};

// A5-06: the timer wheel keeps two node-based containers (an ordered map by
// deadline and a hash index by key). Every arm+cancel used to allocate and free
// two nodes. This pool recycles erased nodes so the steady-state hot path
// performs no heap allocation, while keeping the two containers' semantics
// and the single timer_mutex unchanged.
template <class Node>
class recycled_node_allocator {
public:
    using value_type = Node;

    recycled_node_allocator() noexcept = default;
    template <class U>
    recycled_node_allocator(const recycled_node_allocator<U>&) noexcept {}

    Node* allocate(std::size_t n) {
        if (n == 1) {
            void* p = pool_.pop();
            if (p != nullptr) {
                return static_cast<Node*>(p);
            }
        }
        return static_cast<Node*>(::operator new(n * sizeof(Node)));
    }

    void deallocate(Node* p, std::size_t n) noexcept {
        if (n == 1) {
            pool_.push(p);
        } else {
            ::operator delete(p);
        }
    }

    template <class U>
    bool operator==(const recycled_node_allocator<U>&) const noexcept { return true; }
    template <class U>
    bool operator!=(const recycled_node_allocator<U>&) const noexcept { return false; }

private:
    struct free_list {
        mutable std::mutex m;
        void* head = nullptr;

        void push(void* p) noexcept {
            std::lock_guard<std::mutex> lk(m);
            *reinterpret_cast<void**>(p) = head;
            head = p;
        }
        void* pop() noexcept {
            std::lock_guard<std::mutex> lk(m);
            void* h = head;
            if (h != nullptr) {
                head = *reinterpret_cast<void**>(h);
            }
            return h;
        }
    };
    static free_list pool_;
};

template <class Node>
typename recycled_node_allocator<Node>::free_list recycled_node_allocator<Node>::pool_;

struct timer_entry {
    void* key = nullptr;
    runtime::timer_fn fn = nullptr;
    void* arg = nullptr;
    // Keeps the callback context alive while the entry is in the wheel and
    // while run_timers() invokes the callback after popping it.
    std::shared_ptr<void> keep;
};

using timer_map = std::map<std::pair<std::uint64_t, std::uint64_t>, timer_entry,
                           std::less<>,
                           recycled_node_allocator<std::pair<const std::pair<std::uint64_t, std::uint64_t>, timer_entry>>>;
using timer_index_map = std::unordered_map<void*, std::pair<std::uint64_t, std::uint64_t>,
                                           std::hash<void*>, std::equal_to<void*>,
                                           recycled_node_allocator<std::pair<void* const, std::pair<std::uint64_t, std::uint64_t>>>>;

} // namespace

struct runtime::impl {
    runtime* self = nullptr;
    runtime_options opt;

    std::thread::id owner{};
    std::atomic<bool> stop_requested{false};
    std::atomic<bool> running{false};
    std::atomic<bool> wake_flag{false};

    // Cross-shard inbox.
    mutable std::mutex inbox_mutex;
    std::deque<inbox_entry> inbox;

    // Handler ready queue.
    mutable std::mutex ready_mutex;
    std::deque<task_slot> ready;

    // Timer wheel.
    mutable std::mutex timer_mutex;
    timer_map timers;
    timer_index_map timer_index;
    std::uint64_t timer_seq = 0;

    // Doorbell.
    std::mutex wait_mutex;
    std::condition_variable wait_cv;

    // Tick hook.
    std::atomic<tick_fn> tick{nullptr};
    std::atomic<void*> tick_ctx{nullptr};

    // Native coroutine runtime.
    std::mutex native_mutex;
    bool native_alive = false;
    bool pump_mode = false;

    std::thread worker;

#if defined(CRPC_HAVE_COROCC)
    coro_rt_t* rt = nullptr;
    coro_rt_driver_t* driver = nullptr;
    coro_rt_sem_t ready_sem{};
    coro_rt_sem_t wake_sem{};
#endif

    impl(runtime* owner, runtime_options options) : self(owner), opt(std::move(options)) {
#if defined(CRPC_HAVE_COROCC)
        // Each live runtime gets a unique registration name; the object
        // address is unique among live runtimes and needs no shared counter.
        const std::string name = "crpc-shard-" +
                                 std::to_string(reinterpret_cast<std::uintptr_t>(this));

        coro_rt_driver_ops ops{};
        ops.struct_size = static_cast<std::uint32_t>(sizeof(ops));
        ops.flags = CORO_DRIVER_FLAG_LOOP;
        ops.now = &impl::driver_now;
        ops.wake = &impl::driver_wake;
        ops.timer_arm = nullptr;
        ops.timer_cancel = nullptr;

        if (coro_rt_driver_register(name.c_str(), &ops, this, &driver) != CORO_OK) {
            driver = nullptr;
            return;
        }
        rt = coro_rt_create(1);
        if (rt == nullptr) {
            coro_rt_driver_unregister(driver);
            driver = nullptr;
            return;
        }
        if (coro_rt_attach_driver(rt, driver) == CORO_OK) {
            pump_mode = true;
        }
        native_alive = true;
        coro_rt_sem_init(&ready_sem, 0);
        coro_rt_sem_init(&wake_sem, 0);
#endif
    }

    ~impl() {
        // The owning runtime joins and destroys first; this is only a guard for
        // a runtime that was never run.
        // Release queued contexts whose tasks/spawns will never execute. Called
        // before taking native_mutex: discard_pending() only touches
        // inbox_mutex/ready_mutex, so keeping the locks disjoint avoids any
        // lock-order dependency. For a runtime that ran, run_loop() already
        // discarded once; this second pass swaps empty queues (idempotent).
        discard_pending();
#if defined(CRPC_HAVE_COROCC)
        std::lock_guard<std::mutex> lk(native_mutex);
        if (rt != nullptr) {
            native_alive = false;
            (void)coro_rt_destroy(rt);
            rt = nullptr;
        }
        if (driver != nullptr) {
            (void)coro_rt_driver_unregister(driver);
            driver = nullptr;
        }
#endif
    }

    [[nodiscard]] std::uint64_t now_ns() const noexcept {
        return static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now().time_since_epoch())
                .count());
    }

    static std::uint64_t driver_now(void* ctx) noexcept {
        return static_cast<impl*>(ctx)->now_ns();
    }

    static void driver_wake(void* ctx) noexcept {
        static_cast<impl*>(ctx)->self->wake();
    }

    void wake() noexcept {
        // The store must be serialized with the waiter's predicate evaluation.
        // The loop clears the flag from inside the wait predicate while holding
        // wait_mutex (the mutex `wait_for` uses). Storing the flag without that
        // lock leaves a lost-wakeup window: the waiter can evaluate the
        // predicate (false), the producer then stores the flag and calls
        // notify_all() before the waiter has registered, and the waiter then
        // blocks until the timeout -- sleeping the full idle_wait after work
        // became available. Taking wait_mutex here means the store is either
        // observed by the predicate or happens after the waiter is enqueued on
        // the condition variable, so the notification is never lost.
        {
            std::lock_guard<std::mutex> lk(wait_mutex);
            wake_flag.store(true, std::memory_order_release);
        }
        wait_cv.notify_all();
    }

    bool push_inbox(inbox_entry entry) noexcept {
        {
            std::lock_guard<std::mutex> lk(inbox_mutex);
            // Re-check under the lock: discard_pending() swaps the queue under
            // this same mutex at shutdown. Checking only before the lock would
            // let a push land after the discard and leak its context.
            if (stop_requested.load(std::memory_order_acquire) ||
                inbox.size() >= opt.inbox_capacity) {
                return false;
            }
            inbox.push_back(entry);
        }
        wake();
        return true;
    }

    bool push_ready(task_slot slot) noexcept {
        {
            std::lock_guard<std::mutex> lk(ready_mutex);
            // Same window as push_inbox: the discard runs under this mutex.
            if (stop_requested.load(std::memory_order_acquire) ||
                ready.size() >= opt.ready_capacity) {
                return false;
            }
            ready.push_back(slot);
        }
#if defined(CRPC_HAVE_COROCC)
        {
            std::lock_guard<std::mutex> lk(native_mutex);
            if (native_alive && rt != nullptr) {
                (void)coro_rt_sem_post(rt, &ready_sem);
            }
        }
#endif
        wake();
        return true;
    }

    [[nodiscard]] bool pop_ready(task_slot& out) noexcept {
        std::lock_guard<std::mutex> lk(ready_mutex);
        // The shutdown discard takes the same lock. Refusing here closes the
        // window where a handler pops a slot after its context was released.
        if (ready.empty() || stop_requested.load(std::memory_order_acquire)) {
            return false;
        }
        out = ready.front();
        ready.pop_front();
        return true;
    }

    void drain_inbox() noexcept {
        std::deque<inbox_entry> local;
        {
            std::lock_guard<std::mutex> lk(inbox_mutex);
            if (inbox.empty()) {
                return;
            }
            local.swap(inbox);
        }
        for (inbox_entry& entry : local) {
            if (entry.k == inbox_entry::kind::task) {
                entry.task(entry.ctx);
                continue;
            }
#if defined(CRPC_HAVE_COROCC)
            if (pump_mode && rt != nullptr) {
                coro_attr_t attr = coro_attr_default();
                attr.stack_size = opt.handler_stack_bytes;
                attr.name = "crpc-task";
                if (coro_rt_spawn(rt, &attr, entry.spawn, entry.ctx) == CORO_OK) {
                    continue;
                }
            }
#endif
            // Fallback: run the entry as a plain call on the shard thread.
            entry.spawn(entry.ctx);
        }
    }

    void run_timers() noexcept {
        const std::uint64_t now = now_ns();
        for (;;) {
            timer_entry entry;
            {
                std::lock_guard<std::mutex> lk(timer_mutex);
                if (timers.empty()) {
                    return;
                }
                auto it = timers.begin();
                if (it->first.first > now) {
                    return;
                }
                entry = it->second;
                timer_index.erase(entry.key);
                timers.erase(it);
            }
            entry.fn(entry.arg);
        }
    }

    [[nodiscard]] std::uint64_t next_deadline() noexcept {
        std::uint64_t next = runtime::no_deadline;
        {
            std::lock_guard<std::mutex> lk(timer_mutex);
            if (!timers.empty()) {
                next = timers.begin()->first.first;
            }
        }
        const tick_fn fn = tick.load(std::memory_order_acquire);
        if (fn != nullptr) {
            const std::uint64_t hint = fn(tick_ctx.load(std::memory_order_acquire));
            if (hint < next) {
                next = hint;
            }
        }
        return next;
    }

    void handler_main() {
        for (;;) {
            if (stop_requested.load(std::memory_order_acquire)) {
                return;
            }
            task_slot slot;
            if (!pop_ready(slot)) {
#if defined(CRPC_HAVE_COROCC)
                if (rt != nullptr) {
                    (void)coro_rt_sem_wait(rt, &ready_sem);
                }
#else
                std::this_thread::yield();
#endif
                continue;
            }
            if (slot.fn != nullptr) {
                slot.fn(slot.ctx);
            }
        }
    }

    static void handler_entry(void* ctx) {
        static_cast<impl*>(ctx)->handler_main();
    }

    // Releases every queued context that will never run. Called once, after
    // the loop has exited, so no other thread can consume these entries: the
    // inbox rejects new pushes once `stop_requested` is set.
    void discard_pending() noexcept {
        std::deque<inbox_entry> dropped;
        {
            std::lock_guard<std::mutex> lk(inbox_mutex);
            dropped.swap(inbox);
        }
        for (inbox_entry& entry : dropped) {
            if (entry.drop != nullptr) {
                entry.drop(entry.ctx);
            }
        }
        std::deque<task_slot> dropped_ready;
        {
            std::lock_guard<std::mutex> lk(ready_mutex);
            dropped_ready.swap(ready);
        }
        for (task_slot& slot : dropped_ready) {
            if (slot.drop != nullptr) {
                slot.drop(slot.ctx);
            }
        }
    }

    void quiesce() noexcept {
        // Release the handler coroutines: each one observes `stop_requested`
        // after its next wake and returns.
#if defined(CRPC_HAVE_COROCC)
        {
            std::lock_guard<std::mutex> lk(native_mutex);
            if (rt != nullptr) {
                for (std::size_t i = 0; i < opt.handler_workers; ++i) {
                    (void)coro_rt_sem_post(rt, &ready_sem);
                }
            }
        }
        const std::uint64_t deadline = now_ns() + 2'000'000'000ull;
        while (rt != nullptr && coro_rt_pending(rt) > 0 && now_ns() < deadline) {
            drain_inbox();
            run_timers();
            if (pump_mode) {
                (void)coro_rt_pump(rt, 64);
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
#endif
    }

    void destroy_native() noexcept {
#if defined(CRPC_HAVE_COROCC)
        std::lock_guard<std::mutex> lk(native_mutex);
        native_alive = false;
        if (rt != nullptr) {
            (void)coro_rt_destroy(rt);
            rt = nullptr;
        }
        if (driver != nullptr) {
            (void)coro_rt_driver_unregister(driver);
            driver = nullptr;
        }
#endif
    }

    void run_loop() {
        owner = std::this_thread::get_id();
        running.store(true, std::memory_order_release);

#if defined(CRPC_HAVE_COROCC)
        if (rt != nullptr && opt.start_handler_pool) {
            coro_attr_t attr = coro_attr_default();
            attr.stack_size = opt.handler_stack_bytes;
            attr.name = "crpc-handler";
            for (std::size_t i = 0; i < opt.handler_workers; ++i) {
                if (coro_rt_spawn(rt, &attr, &impl::handler_entry, this) != CORO_OK) {
                    break;
                }
            }
        }
#endif

        while (!stop_requested.load(std::memory_order_acquire)) {
            drain_inbox();
            run_timers();
#if defined(CRPC_HAVE_COROCC)
            if (rt != nullptr && pump_mode) {
                (void)coro_rt_pump(rt, opt.pump_budget);
            }
#endif
            // Compute the wait deadline after pumping: a coroutine may have
            // armed a timer during this turn.
            const std::uint64_t next = next_deadline();
            const std::uint64_t now = now_ns();
            std::chrono::nanoseconds wait = opt.idle_wait;
            if (next <= now) {
                wait = std::chrono::nanoseconds{0};
            } else if (next != runtime::no_deadline) {
                wait = std::chrono::nanoseconds(static_cast<std::int64_t>(next - now));
                if (wait > opt.idle_wait) {
                    wait = opt.idle_wait;
                }
            }
            std::unique_lock<std::mutex> lk(wait_mutex);
            wait_cv.wait_for(lk, wait, [this] {
                return stop_requested.load(std::memory_order_acquire) ||
                       wake_flag.exchange(false, std::memory_order_acq_rel);
            });
        }

        quiesce();
        // Anything queued after the last drain would otherwise be lost: the
        // entries (and whatever their `ctx` owns) would leak. Run the drop
        // hooks, never the tasks themselves -- their owners may already be
        // torn down.
        discard_pending();
        running.store(false, std::memory_order_release);
        destroy_native();
    }
};

// --- runtime -----------------------------------------------------------------

runtime::runtime(runtime_options options)
    : impl_(std::make_unique<impl>(this, std::move(options))) {}

runtime::~runtime() {
    stop();
    join();
    // run() destroys the native runtime; a runtime that was never run is
    // cleaned up by impl's destructor, which also unregisters the driver.
}

void runtime::start_thread() {
    if (impl_->worker.joinable()) {
        return;
    }
    impl_->worker = std::thread([this] { run(); });
}

void runtime::run() {
    impl_->run_loop();
}

void runtime::stop() noexcept {
    if (impl_->stop_requested.exchange(true, std::memory_order_acq_rel)) {
        return;
    }
    impl_->wake();
}

void runtime::join() {
    if (impl_->worker.joinable() &&
        impl_->worker.get_id() != std::this_thread::get_id()) {
        impl_->worker.join();
    }
}

bool runtime::stopped() const noexcept {
    return impl_->stop_requested.load(std::memory_order_acquire);
}

bool runtime::is_owner_thread() const noexcept {
    return impl_->owner == std::this_thread::get_id();
}

bool runtime::running() const noexcept {
    return impl_->running.load(std::memory_order_acquire);
}

std::uint64_t runtime::now_ns() const noexcept {
    return impl_->now_ns();
}

bool runtime::post(task_fn fn, void* ctx) noexcept {
    return post(fn, ctx, nullptr);
}

bool runtime::post(task_fn fn, void* ctx, drop_fn drop) noexcept {
    if (fn == nullptr) {
        return false;
    }
    inbox_entry entry;
    entry.k = inbox_entry::kind::task;
    entry.task = fn;
    entry.ctx = ctx;
    entry.drop = drop;
    return impl_->push_inbox(entry);
}

std::size_t runtime::post_batch(task_fn fns[], void* ctxs[],
                                std::size_t n) noexcept {
    if (fns == nullptr || ctxs == nullptr || n == 0) {
        return 0;
    }
    std::size_t written = 0;
    {
        std::lock_guard<std::mutex> lk(impl_->inbox_mutex);
        if (impl_->stop_requested.load(std::memory_order_acquire)) {
            return 0;
        }
        const std::size_t room =
            impl_->opt.inbox_capacity > impl_->inbox.size()
                ? impl_->opt.inbox_capacity - impl_->inbox.size()
                : 0;
        for (std::size_t i = 0; i < n && written < room; ++i) {
            if (fns[i] == nullptr) {
                continue;
            }
            inbox_entry entry;
            entry.k = inbox_entry::kind::task;
            entry.task = fns[i];
            entry.ctx = ctxs[i];
            entry.drop = nullptr;
            impl_->inbox.push_back(entry);
            ++written;
        }
    }
    if (written != 0) {
        impl_->wake();
    }
    return written;
}

bool runtime::submit(task_fn fn, void* ctx) noexcept {
    return submit(fn, ctx, nullptr);
}

bool runtime::submit(task_fn fn, void* ctx, drop_fn drop) noexcept {
#if defined(CRPC_HAVE_COROCC)
    if (fn == nullptr) {
        return false;
    }
    task_slot slot;
    slot.fn = fn;
    slot.ctx = ctx;
    slot.drop = drop;
    return impl_->push_ready(slot);
#else
    // Thread-per-shard fallback: no handler coroutines exist, so run the task
    // on the shard thread through the inbox.
    return post(fn, ctx, drop);
#endif
}

bool runtime::spawn(spawn_fn fn, void* ctx) noexcept {
    return spawn(fn, ctx, nullptr);
}

bool runtime::spawn(spawn_fn fn, void* ctx, drop_fn drop) noexcept {
    if (fn == nullptr) {
        return false;
    }
    inbox_entry entry;
    entry.k = inbox_entry::kind::spawn;
    entry.spawn = fn;
    entry.ctx = ctx;
    entry.drop = drop;
    return impl_->push_inbox(entry);
}

bool runtime::arm_timer(void* key, std::uint64_t deadline_ns, timer_fn fn,
                        void* arg) noexcept {
    return arm_timer(key, deadline_ns, fn, arg, std::shared_ptr<void>{});
}

bool runtime::arm_timer(void* key, std::uint64_t deadline_ns, timer_fn fn,
                        void* arg, std::shared_ptr<void> keep) noexcept {
    if (key == nullptr || fn == nullptr) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lk(impl_->timer_mutex);
        auto existing = impl_->timer_index.find(key);
        if (existing != impl_->timer_index.end()) {
            impl_->timers.erase(existing->second);
            impl_->timer_index.erase(existing);
        }
        const std::uint64_t seq = ++impl_->timer_seq;
        const auto map_key = std::make_pair(deadline_ns, seq);
        timer_entry entry;
        entry.key = key;
        entry.fn = fn;
        entry.arg = arg;
        entry.keep = std::move(keep);
        impl_->timers.emplace(map_key, std::move(entry));
        impl_->timer_index.emplace(key, map_key);
    }
    impl_->wake();
    return true;
}

bool runtime::cancel_timer(void* key) noexcept {
    if (key == nullptr) {
        return false;
    }
    std::lock_guard<std::mutex> lk(impl_->timer_mutex);
    auto it = impl_->timer_index.find(key);
    if (it == impl_->timer_index.end()) {
        return false;
    }
    impl_->timers.erase(it->second);
    impl_->timer_index.erase(it);
    return true;
}

std::uint64_t runtime::next_deadline_ns() const noexcept {
    std::lock_guard<std::mutex> lk(impl_->timer_mutex);
    if (impl_->timers.empty()) {
        return no_deadline;
    }
    return impl_->timers.begin()->first.first;
}

void runtime::set_tick(tick_fn fn, void* ctx) noexcept {
    impl_->tick_ctx.store(ctx, std::memory_order_release);
    impl_->tick.store(fn, std::memory_order_release);
    impl_->wake();
}

void runtime::wake() noexcept {
    impl_->wake();
}

status runtime::park() noexcept {
#if defined(CRPC_HAVE_COROCC)
    coro_rt_t* rt = impl_->rt;
    if (rt == nullptr) {
        return status{rpc_code::failed_precondition};
    }
    const coro_status result = coro_rt_sem_wait(rt, &impl_->wake_sem);
    switch (result) {
    case CORO_OK:
        return status{};
    case CORO_ECANCELED:
        return status{rpc_code::canceled};
    case CORO_ESTALE:
        // Not running inside a coroutine of this runtime.
        return status{rpc_code::failed_precondition};
    default:
        return status{rpc_code::internal};
    }
#else
    return status{rpc_code::failed_precondition};
#endif
}

status runtime::sleep_until(std::uint64_t deadline_ns) noexcept {
#if defined(CRPC_HAVE_COROCC)
    coro_rt_t* rt = impl_->rt;
    if (rt == nullptr) {
        return status{rpc_code::failed_precondition};
    }
    const coro_status result = coro_rt_sleep(rt, deadline_ns);
    switch (result) {
    case CORO_OK:
        return status{};
    case CORO_ECANCELED:
        return status{rpc_code::canceled};
    case CORO_ESTALE:
        return status{rpc_code::failed_precondition};
    default:
        return status{rpc_code::internal};
    }
#else
    (void)deadline_ns;
    return status{rpc_code::failed_precondition};
#endif
}

void runtime::notify() noexcept {
#if defined(CRPC_HAVE_COROCC)
    {
        std::lock_guard<std::mutex> lk(impl_->native_mutex);
        if (impl_->native_alive && impl_->rt != nullptr) {
            (void)coro_rt_sem_post(impl_->rt, &impl_->wake_sem);
        }
    }
#endif
    wake();
}

std::size_t runtime::pending_coroutines() const noexcept {
#if defined(CRPC_HAVE_COROCC)
    coro_rt_t* rt = impl_->rt;
    return rt != nullptr ? coro_rt_pending(rt) : 0;
#else
    return 0;
#endif
}

std::size_t runtime::inbox_size() const noexcept {
    std::lock_guard<std::mutex> lk(impl_->inbox_mutex);
    return impl_->inbox.size();
}

std::size_t runtime::ready_size() const noexcept {
    std::lock_guard<std::mutex> lk(impl_->ready_mutex);
    return impl_->ready.size();
}

struct coro_rt* runtime::native() const noexcept {
#if defined(CRPC_HAVE_COROCC)
    return reinterpret_cast<struct coro_rt*>(impl_->rt);
#else
    return nullptr;
#endif
}

bool runtime::loop_mode() const noexcept {
#if defined(CRPC_HAVE_COROCC)
    return impl_->pump_mode && impl_->rt != nullptr;
#else
    return false;
#endif
}

} // namespace crpc
