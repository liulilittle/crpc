// CRPC -- listener close-contract tests.
//
// A3-D1: listener::close() must release the listening socket immediately
// (include/crpc/net/listener.hpp: "Cancels a blocked accept/run and releases
// the listening socket. Idempotent and safe from any thread."). Before the fix
// the socket was only closed in the destructor, so the port stayed bound after
// close() and a rebind failed with WSAEADDRINUSE (10048).
#include "test_framework.hpp"

#include <chrono>
#include <cstdint>
#include <thread>

#include <crpc/error.hpp>
#include <crpc/net/address.hpp>
#include <crpc/net/listener.hpp>

namespace {

using crpc::net::address;
using crpc::net::listener;

} // namespace

CRPC_TEST(listener_close_releases_the_socket_for_immediate_rebind) {
    auto first = listener::bind(address::tcp("127.0.0.1", 0));
    CRPC_CHECK(first.ok());
    if (!first.ok()) {
        return;
    }
    const crpc::u16 port = first.value()->local().port();
    CRPC_CHECK(port != 0);

    first.value()->close();
    CRPC_CHECK_FALSE(first.value()->is_open());

    // The contract requires close() to free the socket now, not at destruction.
    // A second bind on the same literal must succeed while the first listener
    // object is still alive.
    auto second = listener::bind(address::tcp("127.0.0.1", port));
    CRPC_CHECK(second.ok());
    if (second.ok()) {
        CRPC_CHECK_EQ(second.value()->local().port(), port);
    }
}

CRPC_TEST(listener_close_is_idempotent_and_accept_reports_shutting_down) {
    auto bound = listener::bind(address::tcp("127.0.0.1", 0));
    CRPC_CHECK(bound.ok());
    if (!bound.ok()) {
        return;
    }
    const crpc::u16 port = bound.value()->local().port();

    // A blocked accept() in another thread must be woken by close() and must
    // report shutting_down (not a transport/internal error).
    std::atomic<bool> finished{false};
    crpc::rpc_code code = crpc::rpc_code::internal;
    std::thread waiter([&]() {
        auto accepted = bound.value()->accept(std::chrono::nanoseconds::zero());
        code = accepted ? crpc::rpc_code::ok : accepted.code();
        finished.store(true);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    bound.value()->close();
    bound.value()->close(); // repeated close must be a no-op, not a double close

    waiter.join();
    CRPC_CHECK(finished.load());
    CRPC_CHECK_EQ(code, crpc::rpc_code::shutting_down);

    auto again = listener::bind(address::tcp("127.0.0.1", port));
    CRPC_CHECK(again.ok());
}

CRPC_TEST_MAIN()
