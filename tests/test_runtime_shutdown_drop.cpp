// CRPC -- regression for runtime drop on shutdown (P2, double root cause).
//
// Contract include/crpc/runtime.hpp:115-127,139-145:
//   * `drop_fn(ctx)` is called for a queued entry whose context will never be
//     run because the shard stopped first -- both for `post` and for `spawn`;
//   * for a never-started runtime, `post`/`spawn` still accept entries, so the
//     destructor must run the drop hooks instead of leaking their contexts.
//
// Two stock defects, both required to fix:
//   (1) `~impl()` (src/runtime/runtime.cpp:200-215) never calls
//       `discard_pending()` -- a never-started runtime leaks every queued ctx;
//   (2) `spawn()` (:640-649) has no drop overload, so `inbox_entry.drop` is
//       always nullptr -- even a started runtime that stops before draining
//       cannot release a spawn ctx.
//
// These cases use the project harness (CRPC_TEST_MAIN), which installs the
// SEH/CRT guards, and are discovered by tests/CMakeLists.txt's glob. They use
// the new three-argument spawn(drop) overload added by the fix. The behavioural
// RED evidence against the stock product is captured by the standalone probe in
// .opencode/tmp/exec-runtime-drop/probe_red.cpp (stock two-arg API + ownership
// counting), which reports both leaks before the fix.

#include "test_framework.hpp"

#include <atomic>
#include <cstddef>
#include <utility>

#include <crpc/runtime.hpp>

namespace {

using crpc::runtime;
using task_fn = runtime::task_fn;
using spawn_fn = runtime::spawn_fn;
using drop_fn = runtime::drop_fn;

struct counters {
    std::atomic<int> post_drop{0};
    std::atomic<int> spawn_drop{0};
    std::atomic<int> tasks_run{0};
    std::atomic<int> spawns_run{0};
    std::atomic<int> spawn_ctx_freed{0};
    std::atomic<bool> entered{false};
    std::atomic<bool> release{false};
};

// Heap ctx owned by a spawn entry. Freed either when the entry runs or by its
// drop hook; both paths count the free, so the counter is the ownership ground
// truth (no double-free: exactly one of the two paths runs per entry).
struct heap_ctx {
    counters* c;
    void release() {
        c->spawn_ctx_freed.fetch_add(1, std::memory_order_relaxed);
        delete this;
    }
};

void count_post_drop(void* p) noexcept {
    static_cast<counters*>(p)->post_drop.fetch_add(1, std::memory_order_relaxed);
}

void spawn_ran_frees(void* p) {
    static_cast<heap_ctx*>(p)->release();
}

void spawn_drop_frees(void* p) noexcept {
    heap_ctx* h = static_cast<heap_ctx*>(p);
    h->c->spawn_drop.fetch_add(1, std::memory_order_relaxed);
    h->release();
}

void noop_task(void*) noexcept {}

void bump_task(void* p) noexcept {
    static_cast<counters*>(p)->tasks_run.fetch_add(1, std::memory_order_relaxed);
}

void blocker(void* p) noexcept {
    counters* c = static_cast<counters*>(p);
    c->entered.store(true, std::memory_order_release);
    while (!c->release.load(std::memory_order_acquire)) {
        std::this_thread::yield();
    }
}

crpc::runtime_options unstarted_options() {
    crpc::runtime_options ro;
    ro.start_handler_pool = false;
    ro.inbox_capacity = 64;
    return ro;
}

} // namespace

// Branch 1 (root cause 1): a never-started runtime must call drop for both the
// post and the spawn entry when it is destroyed.
CRPC_TEST(runtime_shutdown_never_started_drops_post_and_spawn) {
    counters c;
    {
        runtime shard(unstarted_options());
        CRPC_REQUIRE(shard.post(&noop_task, &c, &count_post_drop));
        CRPC_REQUIRE(shard.spawn(&spawn_ran_frees, new heap_ctx{&c},
                                 &spawn_drop_frees));
    }
    CRPC_CHECK_EQ(1, c.post_drop.load(std::memory_order_relaxed));
    CRPC_CHECK_EQ(1, c.spawn_drop.load(std::memory_order_relaxed));
    CRPC_CHECK_EQ(1, c.spawn_ctx_freed.load(std::memory_order_relaxed));
    CRPC_CHECK_EQ(0, c.spawns_run.load(std::memory_order_relaxed));
}

// Branch 2 (root cause 2, started path): a started runtime that stops before
// the spawn is drained must still release the spawn ctx via drop. The blocker
// occupies the shard thread so the spawn lands in the inbox after the drain
// snapshot and is discarded.
CRPC_TEST(runtime_shutdown_started_spawn_drop_before_drain) {
    counters c;
    {
        runtime shard(unstarted_options());
        CRPC_REQUIRE(shard.post(&blocker, &c, nullptr));
        shard.start_thread();
        CRPC_REQUIRE(crpc_test::wait_for(
            [&c] { return c.entered.load(std::memory_order_acquire); }, 2000));
        CRPC_REQUIRE(shard.spawn(&spawn_ran_frees, new heap_ctx{&c},
                                 &spawn_drop_frees));
        shard.stop();
        c.release.store(true, std::memory_order_release);
        shard.join();
    }
    CRPC_CHECK_EQ(1, c.spawn_drop.load(std::memory_order_relaxed));
    CRPC_CHECK_EQ(1, c.spawn_ctx_freed.load(std::memory_order_relaxed));
    CRPC_CHECK_EQ(0, c.spawns_run.load(std::memory_order_relaxed));
}

// Branch 3 (no-change control): a task that actually runs must NOT be dropped;
// a plain post without drop still just runs.
CRPC_TEST(runtime_shutdown_running_task_not_dropped) {
    counters c;
    runtime shard(unstarted_options());
    CRPC_REQUIRE(shard.post(&bump_task, &c, &count_post_drop));
    CRPC_REQUIRE(shard.post(&noop_task, &c));
    shard.start_thread();
    CRPC_REQUIRE(crpc_test::wait_for(
        [&c] { return c.tasks_run.load(std::memory_order_relaxed) >= 1; }, 2000));
    shard.stop();
    shard.join();
    CRPC_CHECK_EQ(0, c.post_drop.load(std::memory_order_relaxed));
    CRPC_CHECK_EQ(1, c.tasks_run.load(std::memory_order_relaxed));
}

CRPC_TEST_MAIN()
