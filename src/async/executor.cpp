// CRPC -- bounded worker executor implementation.
#include <crpc/async/executor.hpp>

#include <utility>

namespace crpc {
namespace async {
namespace {

// Set on a worker thread to the executor it serves. A future consults it to refuse
// a wait that could starve the very pool that would run its task.
thread_local executor* current_executor = nullptr;

} // namespace

executor::executor(executor_options options) : options_(options) {
    if (options_.threads == 0) {
        options_.threads = 1;
    }
    if (options_.queue_capacity == 0) {
        options_.queue_capacity = 1;
    }
    workers_.reserve(options_.threads);
    for (std::size_t i = 0; i < options_.threads; ++i) {
        try {
            workers_.emplace_back([this] { run_worker(); });
        } catch (...) {
            // A thread failed to start mid-construction. The already-started
            // workers would otherwise outlive a half-constructed executor (or
            // the destructor would never run), leaving joinable threads that
            // terminate the process. Signal them under the same mutex the
            // workers read, wake them, join what started, then rethrow so the
            // caller sees the construction failure.
            {
                std::lock_guard<std::mutex> lock(mutex_);
                closed_ = true;
            }
            cv_.notify_all();
            for (std::thread& worker : workers_) {
                if (worker.joinable()) {
                    worker.join();
                }
            }
            throw;
        }
    }
}

executor::~executor() { shutdown(); }

executor* executor::current() noexcept { return current_executor; }

void executor::run_worker() {
    current_executor = this;
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [&] { return closed_ || !queue_.empty(); });
            if (queue_.empty()) {
                // Closed and drained: the shutdown contract is that every queued
                // task runs before the join, so this is the only exit.
                return;
            }
            task = std::move(queue_.front());
            queue_.pop_front();
        }
        // The task runs without the queue locked: a task that submits more work must
        // not deadlock against its own executor's queue.
        task();
    }
}

void executor::shutdown() noexcept {
    // 1. Signal shutdown unconditionally and idempotently.
    {
        std::lock_guard<std::mutex> lock(mutex_);
        closed_ = true;
    }
    cv_.notify_all();
    // 2. A worker must never join itself (join() on self throws system_error
    //    which, in this noexcept function, would call std::terminate). This
    //    check runs before call_once, so a worker can never become the join
    //    executor or waiter. It only signals and returns; the join is finished
    //    by an external caller (or the destructor). No detach: workers still
    //    touch this->mutex_ and must be joined before destruction.
    if (current_executor == this) {
        return;
    }
    // 3. Join exactly once; other external callers block until it completes.
    //    The join runs outside mutex_ because a finishing worker needs it.
    //    workers_ is deliberately kept (joinable() is idempotent); the old
    //    `if (closed_) return;` early exit is removed so that an external
    //    shutdown/destructor still performs the join after a worker self-shutdown.
    std::call_once(join_once_, [this] {
        for (std::thread& worker : workers_) {
            if (worker.joinable()) {
                worker.join();
            }
        }
    });
}

std::size_t executor::pending() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size();
}

bool executor::is_closed() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return closed_;
}

} // namespace async
} // namespace crpc