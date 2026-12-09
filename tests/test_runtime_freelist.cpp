// CRPC -- D-NEW-01 regression: concurrent recycling of the shared timer-node
// pool across independent runtimes.
//
// recycled_node_allocator owns a process-wide static free_list. Every
// runtime, however, has its own timer_mutex. When two runtimes arm/cancel
// timers concurrently, one may push a node into the pool while another pops
// it out, with no happens-before edge between their distinct mutexes. The
// lock-free Treiber stack reads/writes the node's first word non-atomically,
// so that churn is a data race (and, via read-then-CAS, an ABA window).
//
// This test drives exactly that churn: several runtimes, each churning its
// own timers on its own thread. Under TSan the unfixed code reports a race
// in free_list::push/pop; a mutex-protected pool is race-free.

#include "test_framework.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>

#include <crpc/runtime.hpp>

namespace {

void noop_timer(void*) noexcept {}

} // namespace

CRPC_TEST(runtime_freelist_concurrent_recycling) {
    constexpr int kShards = 4;
    constexpr int kKeysPerShard = 16;
    constexpr int kRounds = 800;

    std::vector<std::unique_ptr<crpc::runtime>> shards;
    shards.reserve(kShards);
    for (int i = 0; i < kShards; ++i) {
        crpc::runtime_options ro;
        ro.start_handler_pool = false;
        shards.push_back(std::make_unique<crpc::runtime>(ro));
        shards.back()->start_thread();
    }

    // Stable, unique keys. Reusing a small set per shard makes arm_timer erase
    // the previous node (deallocate/push) and re-insert a fresh one
    // (allocate/pop), churning the shared pool on every iteration.
    std::vector<std::vector<void*>> keys(
        kShards, std::vector<void*>(kKeysPerShard, nullptr));
    for (int t = 0; t < kShards; ++t) {
        for (int k = 0; k < kKeysPerShard; ++k) {
            static std::atomic<int> unique{0};
            keys[static_cast<std::size_t>(t)][static_cast<std::size_t>(k)] =
                reinterpret_cast<void*>(
                    static_cast<std::uintptr_t>(1) +
                    static_cast<std::uintptr_t>(unique.fetch_add(
                        1, std::memory_order_relaxed)));
        }
    }

    std::atomic<int> failed{0};
    std::vector<std::thread> threads;
    threads.reserve(kShards);
    for (int t = 0; t < kShards; ++t) {
        threads.emplace_back([&, t] {
            crpc::runtime& shard = *shards[static_cast<std::size_t>(t)];
            const std::uint64_t future_deadline =
                shard.now_ns() + 3'600'000'000'000ull;
            for (int r = 0; r < kRounds; ++r) {
                void* key = keys[static_cast<std::size_t>(t)]
                                [static_cast<std::size_t>(r % kKeysPerShard)];
                if (!shard.arm_timer(key, future_deadline, &noop_timer, nullptr)) {
                    failed.fetch_add(1, std::memory_order_relaxed);
                }
                if (!shard.cancel_timer(key)) {
                    failed.fetch_add(1, std::memory_order_relaxed);
                }
            }
        });
    }
    for (std::thread& th : threads) {
        th.join();
    }
    for (auto& shard : shards) {
        shard->stop();
        shard->join();
    }

    CRPC_CHECK_EQ(0, failed.load());
}

CRPC_TEST_MAIN()
