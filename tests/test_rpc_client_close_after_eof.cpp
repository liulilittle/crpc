// CRPC -- rpc::client must still ask the transport for a *waiting* close after
// the peer already closed it (D40, client-side instance).
//
// `rpc::client::close_transport()` used to return early when
// `!conn_->is_open()` (src/rpc/client.cpp:321). On IOCP the client-side phase
// is moved out of `open` by the *pump* thread when it delivers EOF
// (src/io/iocp_backend.cpp:890-896 -> initiate_close), and that pump-thread
// first close cannot wait for its own delivery. The client's later
// close()/~client therefore never asked for a waiting close, so the value
// member `completion_` (include/crpc/rpc/client.hpp:1099, declared after
// `conn_` at 1058, hence destroyed first) was freed while the backend still
// held it as a borrowed `io::completion*`.
//
// This case uses a fake connection that mirrors the backend contract:
//   * close() on the "pump" thread flips `open` and returns without waiting
//     (a self-wait would deadlock), exactly like the IOCP pump-thread close;
//   * close() on any other thread delivers the borrowed completion and only
//     then reports closed -- the fixed IOCP behaviour.
//
// The asserted entry-layer property: destroying a client whose peer already
// closed must still ask the transport for a waiting close
// (closes >= 2, waiting_closes >= 1). Reverting change C makes it red
// (closes == 1, waiting_closes == 0).
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <cstdio>

#include <crpc/io.hpp>

#if defined(_WIN32)

#include <crpc/rpc/call.hpp>
#include <crpc/rpc/client.hpp>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <memory>
#include <mutex>
#include <new>
#include <thread>
#include <vector>

#include "test_framework.hpp"

namespace {

using namespace crpc;
using namespace std::chrono;

struct fake_state {
    std::mutex m;
    io::source* bound = nullptr;
    io::completion* pending = nullptr;
    std::atomic<bool> open{true};
    std::thread::id pump{};
    std::atomic<int> closes{0};
    std::atomic<int> waiting_closes{0};
};

struct fake_source final : io::source {
    std::size_t on_data(span<const std::byte>) noexcept override { return 0; }
    void on_eof() noexcept override {}
    void on_error(std::error_code) noexcept override {}
};

struct proxy_sink final : io::sink {
    std::shared_ptr<fake_state> s;
    explicit proxy_sink(std::shared_ptr<fake_state> st) : s(std::move(st)) {}
    void push(span<const std::byte>, io::completion* c) noexcept override {
        std::lock_guard<std::mutex> lk(s->m);
        s->pending = c;
    }
};

struct proxy_conn final : connection {
    std::shared_ptr<fake_state> s;
    fake_source src;
    proxy_sink snk;
    explicit proxy_conn(std::shared_ptr<fake_state> st)
        : s(std::move(st)), snk(s) {}
    io::source& source() noexcept override { return src; }
    io::sink& sink() noexcept override { return snk; }
    void bind_source(io::source* source) noexcept override {
        std::lock_guard<std::mutex> lk(s->m);
        s->bound = source;
    }
    void resume_read() noexcept override {}
    void close() noexcept override {
        s->closes.fetch_add(1, std::memory_order_acq_rel);
        if (std::this_thread::get_id() == s->pump) {
            // Mirrors the pump-thread first close: no wait (self-delivery).
            s->open.store(false, std::memory_order_release);
            return;
        }
        s->waiting_closes.fetch_add(1, std::memory_order_acq_rel);
        // Mirrors the fixed IOCP cancel path: the outstanding send completion
        // is delivered before close() returns.
        io::completion* c = nullptr;
        {
            std::lock_guard<std::mutex> lk(s->m);
            c = s->pending;
            s->pending = nullptr;
        }
        if (c != nullptr) {
            c->complete(io::io_result{
                std::make_error_code(std::errc::operation_canceled), 0});
        }
        s->open.store(false, std::memory_order_release);
    }
    [[nodiscard]] bool is_open() const noexcept override {
        return s->open.load(std::memory_order_acquire);
    }
    [[nodiscard]] endpoint remote() const override {
        return endpoint::inproc("fake");
    }
};

CRPC_TEST(client_close_after_peer_eof_waiting_close) {
    auto state = std::make_shared<fake_state>();

    proxy_conn* raw = new (std::nothrow) proxy_conn(state);
    CRPC_REQUIRE(raw != nullptr);
    rpc::client_options opts;
    opts.max_pending_write_bytes = 8u * 1024u * 1024u;
    auto cli = std::make_unique<rpc::client>(std::unique_ptr<connection>(raw),
                                             opts);

    {
        // One large call: the sink stores the borrowed `&completion_` and never
        // completes it, so a write stays in flight.
        std::vector<std::byte> body(1024 * 1024, static_cast<std::byte>('x'));
        auto started = cli->start_call<std::string>(
            1, 1, span<const std::byte>(body.data(), body.size()));
        CRPC_REQUIRE(started.ok());
        bool write_in_flight = false;
        {
            std::lock_guard<std::mutex> lk(state->m);
            write_in_flight = state->pending != nullptr;
        }
        CRPC_REQUIRE(write_in_flight);
    }

    std::atomic<bool> peer_closed{false};
    std::thread pump([&] {
        state->pump = std::this_thread::get_id();
        io::source* s = nullptr;
        {
            std::lock_guard<std::mutex> lk(state->m);
            s = state->bound;
        }
        if (s != nullptr) {
            s->on_eof(); // client observes the peer EOF
        }
        raw->close(); // the backend's own first close, from the pump thread
        peer_closed.store(true, std::memory_order_release);
    });
    while (!peer_closed.load(std::memory_order_acquire)) {
        std::this_thread::sleep_for(milliseconds(1));
    }
    pump.join();

    // The peer is gone and the transport already reports itself closed; the
    // client must STILL ask for a waiting close on destruction.
    cli.reset();

    const int closes = state->closes.load();
    const int waiting = state->waiting_closes.load();
    std::printf("  client close after peer eof: closes=%d waiting_closes=%d\n",
                closes, waiting);
    std::fflush(stdout);
    CRPC_CHECK(closes >= 2);
    CRPC_CHECK(waiting >= 1);
}

} // namespace

CRPC_TEST_MAIN()

#else

int main() {
    std::printf(
        "SKIP crpc_test_rpc_client_close_after_eof: IOCP does not exist on "
        "this platform\n");
    return 0;
}

#endif // _WIN32
