// CRPC -- C-02 regression: wake-pair creation failure must not starve accept.
//
// A listener creates a loopback UDP wake pair for close() cancellation. If that
// pair cannot be created (resource exhaustion), accept() falls back to watching
// the *same* listen socket twice. Before the fix it treated the duplicated-fd
// "wake_ready" as a real wake and `continue`d past ::accept, so a queued
// connection caused a busy loop that never returned. This case forces that
// failure path through a TEST-ONLY seam and asserts accept still accepts.
#include "test_framework.hpp"

#include <atomic>
#include <chrono>
#include <thread>

#include <crpc/error.hpp>
#include <crpc/net/address.hpp>
#include <crpc/net/connector.hpp>
#include <crpc/net/listener.hpp>

namespace crpc {
namespace net {
namespace detail {
// TEST-ONLY seam: forces make_wake_pair() to fail. Defined in listener.cpp
// only under CRPC_TESTING; production builds never see this symbol. CRPC_API
// keeps the declaration consistent with the definition so the seam is exported
// from a hidden-visibility shared library.
CRPC_API void set_wake_pair_forced_failure(bool value) noexcept;
} // namespace detail
} // namespace net
} // namespace crpc

namespace {
using crpc::net::address;
using crpc::net::listener;
} // namespace

CRPC_TEST(listener_accept_survives_wake_pair_creation_failure) {
    crpc::net::detail::set_wake_pair_forced_failure(true);
    struct restore {
        ~restore() { crpc::net::detail::set_wake_pair_forced_failure(false); }
    } restore_guard;

    auto bound = listener::bind(address::tcp("127.0.0.1", 0));
    CRPC_REQUIRE(bound.ok());
    const crpc::u16 port = bound.value()->local().port();
    CRPC_REQUIRE(port != 0);

    // A completed loopback connect leaves a connection in the accept queue,
    // making the listen socket readable. Keep the client alive so it stays there.
    auto client = crpc::net::connect(address::tcp("127.0.0.1", port));
    CRPC_REQUIRE(client.ok());

    std::atomic<bool> returned{false};
    crpc::rpc_code code = crpc::rpc_code::internal;
    std::thread waiter([&]() {
        auto accepted = bound.value()->accept(std::chrono::milliseconds(800));
        code = accepted ? crpc::rpc_code::ok : accepted.code();
        returned.store(true, std::memory_order_release);
    });

    // The buggy build spins here and never returns; close() releases the waiter
    // (the accept loop checks `closed` at the top of every iteration).
    const bool in_time = crpc_test::wait_for(
        [&]() { return returned.load(std::memory_order_acquire); }, 1500);
    bound.value()->close();
    waiter.join();

    CRPC_CHECK(in_time);
    CRPC_CHECK_EQ(code, crpc::rpc_code::ok);
}
CRPC_TEST_MAIN()
