// CRPC -- regression for runtime::post_batch (C1, P1).
//
// Contract include/crpc/runtime.hpp:129-135:
//   * returns the number of entries *actually enqueued* (0..n);
//   * a full inbox stops early and returns the count so far;
//   * fn[i] may be nullptr; such entries are skipped and not counted.
//
// The stock implementation src/runtime/runtime.cpp used the scan index both as
// the return value and as the loop bound (limit = min(n, room)). That produced
// two defects from one root cause:
//   A) overcount: skipped nullptr slots were still counted in the return value;
//   B) silent drop: with room limited and leading nullptr slots, the real
//      tasks after them were never scanned and therefore dropped.
//
// Skipped slots are never pushed, so they consume no room: the number of
// entries actually enqueued is min(room, count-of-nonnull). An unstarted
// runtime keeps the inbox deterministic, so inbox_size() is the ground truth.
//
// These cases use the project harness (CRPC_TEST_MAIN), which installs the
// SEH/CRT guards, and are discovered by tests/CMakeLists.txt's glob.

#include "test_framework.hpp"

#include <atomic>
#include <chrono>
#include <cstddef>

#include <crpc/runtime.hpp>

namespace {

using crpc::runtime;
using task_fn = runtime::task_fn;

void noop(void*) noexcept {}

// Asserts, on an unstarted runtime (room stays == capacity):
//   returned == inbox_size() delta == expected_enqueued
// expected_enqueued is min(room, non-null count) for the batch.
void check_batch(std::size_t capacity, task_fn fns[], void* ctxs[], std::size_t n,
                 std::size_t expected_enqueued) {
    crpc::runtime_options ro;
    ro.start_handler_pool = false;
    ro.inbox_capacity = capacity;
    runtime shard(ro);

    const std::size_t before = shard.inbox_size();
    const std::size_t returned = shard.post_batch(fns, ctxs, n);
    const std::size_t after = shard.inbox_size();
    const std::size_t delta = after - before;

    CRPC_CHECK_EQ(expected_enqueued, delta);
    CRPC_CHECK_EQ(delta, returned);
}

struct bump_ctx {
    std::atomic<int>* counter;
};

void bump(void* p) noexcept {
    bump_ctx* ctx = static_cast<bump_ctx*>(p);
    ctx->counter->fetch_add(1, std::memory_order_relaxed);
}

} // namespace

// Branch 1: mixed real/nullptr slots, room sufficient.
// fns = {T, null, T, null, T}; non-null = 3, room = 8 -> enqueue 3.
CRPC_TEST(runtime_post_batch_mixed_null) {
    task_fn fns[5] = {&noop, nullptr, &noop, nullptr, &noop};
    void* ctxs[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
    check_batch(8, fns, ctxs, 5, 3);
}

// Branch 2: all nullptr -> nothing enqueued, returned 0.
CRPC_TEST(runtime_post_batch_all_null) {
    task_fn fns[3] = {nullptr, nullptr, nullptr};
    void* ctxs[3] = {nullptr, nullptr, nullptr};
    check_batch(8, fns, ctxs, 3, 0);
}

// Branch 3: room limited, all real -> partial enqueue up to room.
// fns = 5 real, room = 2 -> enqueue 2.
CRPC_TEST(runtime_post_batch_room_limited_partial) {
    task_fn fns[5] = {&noop, &noop, &noop, &noop, &noop};
    void* ctxs[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
    check_batch(2, fns, ctxs, 5, 2);
}

// Branch 4 (the decisive equivalence class): leading nullptr slots + limited
// room. fns = {null, null, T, T, T}; non-null = 3, room = 2 -> enqueue 2.
// Stock: scan [0,2) sees only nullptr -> returned 2, actual 0 (overcount + drop).
// v1 "add written counter, keep loop [0,limit)": returned 0, actual 0 (still drops).
// Strong fix: scans all n until room is full -> returned 2, actual 2.
CRPC_TEST(runtime_post_batch_leading_null_room_limited) {
    task_fn fns[5] = {nullptr, nullptr, &noop, &noop, &noop};
    void* ctxs[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
    check_batch(2, fns, ctxs, 5, 2);
}

// Proves the enqueued real tasks actually execute (not merely counted): a
// started shard must run exactly min(room, non-null) = 2 of the 3 real tasks.
CRPC_TEST(runtime_post_batch_leading_null_tasks_executed) {
    crpc::runtime_options ro;
    ro.start_handler_pool = false;
    ro.inbox_capacity = 2;
    runtime shard(ro);

    std::atomic<int> executed{0};
    bump_ctx ctx{&executed};
    task_fn fns[5] = {nullptr, nullptr, &bump, &bump, &bump};
    void* ctxs[5] = {nullptr, nullptr, &ctx, &ctx, &ctx};

    const std::size_t returned = shard.post_batch(fns, ctxs, 5);
    shard.start_thread();

    const bool done = crpc_test::wait_for(
        [&executed] { return executed.load(std::memory_order_relaxed) >= 2; }, 2000);

    CRPC_CHECK_EQ(2u, returned);
    CRPC_CHECK(done);
    CRPC_CHECK_EQ(2, executed.load(std::memory_order_relaxed));

    shard.stop();
    shard.join();
}

CRPC_TEST_MAIN()
