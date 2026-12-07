// CRPC -- IOCP inline send-completion + close() self-wait (D40 companion).
//
// `post_send` sets `send_delivery_done = false` and, on a SYNCHRONOUS WSASend
// failure, calls `handle_send_complete` INLINE on the pushing thread
// (src/io/iocp_backend.cpp:690,703). That handler runs the user completion
// before recomputing `send_delivery_done` (:952 vs :967). If the completion
// calls `connection::close()`, `initiate_close` sees `send_delivery_pending ==
// true`. Before the fix it waited unbounded on a flag only this very stack
// frame could set -> the push thread deadlocks (hang).
//
// Change A adds a thread-local "inside a send-completion user callback" depth
// (`g_send_completion_depth`); the wait is skipped when that depth is non-zero,
// because then only this stack can set the flag. Reverting change A makes this
// case hang again (red).
//
// Setup that keeps `phase == open` while forcing the sync failure:
//   * the peer resets the connection (SO_LINGER 0) -> the client's WSARecv
//     completes with WSAECONNRESET;
//   * the client's pump enters `on_error`, which blocks so `initiate_close`
//     has not run and `phase` stays open;
//   * the control thread then pushes: `phase == open`, `send_inflight ==
//     false`, `sendq` non-empty -> WSASend fails synchronously -> inline
//     `handle_send_complete` -> completion -> close().
//
// A watchdog _exit(2)s so the harness does not block forever if the defect is
// reintroduced: a hung pusher thread cannot be joined.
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
#include <cstdlib>
#include <memory>
#include <new>
#include <thread>
#include <vector>

#include "test_framework.hpp"

namespace {

using namespace crpc;
using namespace std::chrono;

std::atomic<bool> g_error_entered{false};
std::atomic<bool> g_release_error{false};
std::atomic<bool> g_push_returned{false};
std::atomic<bool> g_completion_inline{false};
std::atomic<bool> g_completion_calls{false};

struct inline_blocking_source final : io::source {
    std::size_t on_data(span<const std::byte> d) noexcept override {
        return d.size();
    }
    void on_eof() noexcept override {
        g_error_entered.store(true, std::memory_order_release);
    }
    void on_error(std::error_code) noexcept override {
        g_error_entered.store(true, std::memory_order_release);
        // Hold the pump here so initiate_close() has NOT run: phase stays open.
        const auto until = steady_clock::now() + seconds(25);
        while (!g_release_error.load(std::memory_order_acquire) &&
               steady_clock::now() < until) {
            std::this_thread::sleep_for(milliseconds(2));
        }
    }
};

struct inline_close_in_callback final : io::completion {
    connection* conn = nullptr;
    std::thread::id pusher{};
    std::atomic<bool> close_returned{false};
    void complete(io::io_result) noexcept override {
        g_completion_calls.store(true, std::memory_order_release);
        g_completion_inline.store(std::this_thread::get_id() == pusher,
                                  std::memory_order_release);
        if (conn != nullptr) {
            conn->close(); // must not self-wait (change A)
        }
        close_returned.store(true, std::memory_order_release);
    }
};

CRPC_TEST(iocp_inline_completion_close_does_not_self_wait) {
    WSADATA wsa{};
    if (::WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        CRPC_CHECK(false);
        return;
    }
    SOCKET ls = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    CRPC_REQUIRE(ls != INVALID_SOCKET);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = ::htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    if (::bind(ls, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        CRPC_CHECK(false);
        ::closesocket(ls);
        return;
    }
    int alen = static_cast<int>(sizeof(addr));
    if (::getsockname(ls, reinterpret_cast<sockaddr*>(&addr), &alen) != 0) {
        CRPC_CHECK(false);
        ::closesocket(ls);
        return;
    }
    const unsigned short port = ::ntohs(addr.sin_port);
    if (::listen(ls, 1) != 0) {
        CRPC_CHECK(false);
        ::closesocket(ls);
        return;
    }

    std::atomic<bool> accepted{false};
    std::thread acceptor([&] {
        SOCKET s = ::accept(ls, nullptr, nullptr);
        if (s == INVALID_SOCKET) {
            return;
        }
        accepted.store(true, std::memory_order_release);
        std::this_thread::sleep_for(milliseconds(60));
        linger lg{};
        lg.l_onoff = 1;
        lg.l_linger = 0;
        (void)::setsockopt(s, SOL_SOCKET, SO_LINGER,
                           reinterpret_cast<const char*>(&lg), sizeof(lg));
        ::closesocket(s); // RST
    });

    iocp_options opt;
    opt.recv_buffer_bytes = 4096;
    opt.send_queue_bytes = 8 * 1024 * 1024;
    iocp_backend backend(opt);
    CRPC_REQUIRE(backend.running());

    auto conn = backend.connect(endpoint::tcp("127.0.0.1", port),
                                connect_options{});
    CRPC_REQUIRE(conn != nullptr);
    inline_blocking_source src;
    conn->bind_source(&src);

    const bool error_seen = crpc_test::wait_for(
        [&] { return g_error_entered.load(std::memory_order_acquire); }, 6000);
    if (!error_seen) {
        g_release_error.store(true);
        acceptor.join();
        ::closesocket(ls);
        // Setup could not force the reset; that is an environment failure, not
        // a product result.
        crpc_test::skip("peer RST not observed");
    }
    // Let the pump settle inside on_error.
    std::this_thread::sleep_for(milliseconds(60));
    CRPC_CHECK(conn->is_open()); // phase still open (pump is in on_error)

    auto* comp = new (std::nothrow) inline_close_in_callback();
    CRPC_REQUIRE(comp != nullptr);
    comp->conn = conn.get();
    std::vector<std::byte> big(1024 * 1024, static_cast<std::byte>('q'));
    std::thread pusher([&] {
        comp->pusher = std::this_thread::get_id();
        conn->sink().push(span<const std::byte>(big.data(), big.size()), comp);
        g_push_returned.store(true, std::memory_order_release);
    });

    const bool returned = crpc_test::wait_for(
        [&] { return g_push_returned.load(std::memory_order_acquire); }, 6000);
    const bool hung = !returned;
    std::printf(
        "  inline: push_returned=%d inline=%d completion_called=%d "
        "close_returned=%d hung=%d\n",
        int(returned),
        int(g_completion_inline.load(std::memory_order_acquire)),
        int(g_completion_calls.load(std::memory_order_acquire)),
        int(comp->close_returned.load(std::memory_order_acquire)), int(hung));
    std::fflush(stdout);

    // Release the pump so a non-deadlocked run can unwind.
    g_release_error.store(true, std::memory_order_release);
    std::this_thread::sleep_for(milliseconds(400));

    if (hung) {
        std::printf(
            "  inline: FAIL -- inline completion close() self-waits "
            "(send_delivery_done can only be set by this stack)\n");
        std::fflush(stdout);
        _exit(2); // pusher thread cannot be joined
    }
    pusher.join();
    CRPC_CHECK(g_completion_calls.load(std::memory_order_acquire));
    CRPC_CHECK(g_completion_inline.load(std::memory_order_acquire));
    CRPC_CHECK(comp->close_returned.load(std::memory_order_acquire));

    delete comp;
    conn.reset();
    acceptor.join();
    ::closesocket(ls);
}

} // namespace

CRPC_TEST_MAIN()

#else

int main() {
    std::printf(
        "SKIP crpc_test_io_iocp_uaf_inline_selfwait: IOCP does not exist on "
        "this platform\n");
    return 0;
}

#endif // _WIN32
