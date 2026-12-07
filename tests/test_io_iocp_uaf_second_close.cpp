// CRPC -- IOCP D40: a SECOND close() must still wait for the borrowed send
// completion.
//
// The D40 heap-use-after-free was not the "close from inside the completion
// callback" shape (that one is covered by test_io_iocp_uaf); it was the second
// close:
//
//   1. A 64 KiB push leaves a WSASend in flight; `post_send` set
//      `send_delivery_done = false` and that flag is only recomputed after the
//      user completion callback returns (src/io/iocp_backend.cpp:967).
//   2. The pump runs the user completion. The callback closes the connection
//      from the pump thread. That first close skips the delivery wait (self ==
//      pump_tid) and only moves `phase` to `closing`.
//   3. The control thread then calls close() a second time while the pump is
//      still inside the callback.
//
// With the defect, `initiate_close` returned immediately at the
// `phase != open` gate, before the `send_delivery_done` wait, so the second
// close() returned in ~0 ms while the borrowed completion was still in use --
// the caller could free it and the pump then touched freed memory (the
// registry_service heap-use-after-free, ASan at iocp_backend.cpp:952).
//
// The assertion is on elapsed time: the second close() must block roughly the
// remaining callback time (>= 300 ms) and the completion must have been
// delivered exactly once before it returns. Reverting the wait placement makes
// this red again (measured 0 ms).
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <cstdio>

#include <crpc/io.hpp>

#if defined(_WIN32)

#include <crpc/io/iocp_backend.hpp>

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <new>
#include <thread>
#include <vector>

#include "test_framework.hpp"

namespace {

using namespace crpc;
using namespace std::chrono;

struct second_close_drain_source final : io::source {
    std::size_t on_data(span<const std::byte> d) noexcept override {
        return d.size();
    }
    void on_eof() noexcept override {}
    void on_error(std::error_code) noexcept override {}
};

struct second_close_peer final : accept_sink {
    std::mutex m;
    std::unique_ptr<second_close_drain_source> src;
    std::unique_ptr<connection> conn;
    std::atomic<bool> accepted{false};
    void on_accept(std::unique_ptr<connection> c) noexcept override {
        std::unique_ptr<second_close_drain_source> s(
            new (std::nothrow) second_close_drain_source());
        if (!s) {
            return;
        }
        c->bind_source(s.get());
        std::lock_guard<std::mutex> lk(m);
        conn = std::move(c);
        src = std::move(s);
        accepted.store(true, std::memory_order_release);
    }
};

// Runs inside the pump's send completion. First closes the connection on the
// pump thread (the "first close": phase -> closing, delivery wait skipped
// because self == pump_tid), and only THEN pins the pump inside the callback so
// `send_delivery_done` stays false while the control thread runs the second
// close.
struct second_close_pin final : io::completion {
    connection* conn = nullptr;
    std::atomic<bool> first_closed{false};
    std::atomic<int> calls{0};
    void complete(io::io_result) noexcept override {
        if (conn != nullptr) {
            conn->close();
        }
        first_closed.store(true, std::memory_order_release);
        std::this_thread::sleep_for(milliseconds(900));
        calls.fetch_add(1, std::memory_order_acq_rel);
    }
};

CRPC_TEST(iocp_second_close_waits_for_send_delivery) {
    iocp_options opt;
    opt.recv_buffer_bytes = 4096;
    opt.send_queue_bytes = 1024 * 1024;
    iocp_backend server(opt);
    iocp_backend client(opt);
    CRPC_REQUIRE(server.running());
    CRPC_REQUIRE(client.running());

    second_close_peer holder;
    auto l = server.listen(endpoint::tcp("127.0.0.1", 0), listen_options{});
    CRPC_REQUIRE(l != nullptr);
    const endpoint ep = l->local();
    l->start(&holder);

    connect_options co;
    co.send_buffer_bytes = 4096;
    co.recv_buffer_bytes = 4096;
    auto conn = client.connect(ep, co);
    CRPC_REQUIRE(conn != nullptr);

    CRPC_REQUIRE(crpc_test::wait_for(
        [&] { return holder.accepted.load(std::memory_order_acquire); }, 5000));

    second_close_pin* comp = new (std::nothrow) second_close_pin();
    CRPC_REQUIRE(comp != nullptr);
    comp->conn = conn.get();

    std::vector<std::byte> payload(64 * 1024, static_cast<std::byte>('q'));
    conn->sink().push(span<const std::byte>(payload.data(), payload.size()), comp);

    // Wait until the pump has run the FIRST close (phase == closing) but is
    // still inside the callback (send_delivery_done == false).
    const bool first_done = crpc_test::wait_for(
        [&] { return comp->first_closed.load(std::memory_order_acquire); }, 5000);
    CRPC_CHECK(first_done);
    if (!first_done) {
        while (comp->calls.load(std::memory_order_acquire) == 0) {
            std::this_thread::sleep_for(milliseconds(5));
        }
        delete comp;
        conn.reset();
        l->stop();
        return;
    }
    std::this_thread::sleep_for(milliseconds(50));

    // The connection already reports closed; a correct implementation still has
    // to ask the transport for a waiting close.
    const bool open_now = conn->is_open();
    CRPC_CHECK_FALSE(open_now);

    const auto t0 = steady_clock::now();
    conn->close(); // second close, control thread
    const auto elapsed_ms =
        duration_cast<milliseconds>(steady_clock::now() - t0).count();

    std::printf(
        "  second close: open_after_first_close=%d second_close_ms=%lld "
        "completion_calls=%d\n",
        int(open_now), static_cast<long long>(elapsed_ms),
        comp->calls.load(std::memory_order_acquire));
    std::fflush(stdout);

    // The borrowed completion must have been delivered before close() returned.
    CRPC_CHECK_EQ(1, comp->calls.load(std::memory_order_acquire));
    // ... and the wait must have actually happened.
    CRPC_CHECK(elapsed_ms >= 300);

    delete comp;
    conn.reset();
    l->stop();
}

} // namespace

CRPC_TEST_MAIN()

#else

int main() {
    std::printf(
        "SKIP crpc_test_io_iocp_uaf_second_close: IOCP does not exist on this "
        "platform\n");
    return 0;
}

#endif // _WIN32
