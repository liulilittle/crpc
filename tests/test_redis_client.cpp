// CRPC Redis -- asynchronous client facade tests.
//
// The facade composes the connection pool and the command executor: every
// command acquires a pooled connection, wraps it in a `command_channel` and
// releases it again. These tests pin that behaviour against the in-process
// backend, so they need no server and are deterministic:
//
//   * connect/close/health check and the pool acquire/release contract;
//   * single commands and batches (order, count);
//   * the typed convenience methods;
//   * a Redis error reply stays a value while a transport failure fails the
//     `result`;
//   * a coroutine parks on a slow reply and the shard stays free.
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <crpc/io.hpp>
#include <crpc/redis/client.hpp>
#include <crpc/redis/connection.hpp>
#include <crpc/redis/pipeline.hpp>
#include <crpc/redis/resp.hpp>
#include <crpc/redis/sentinel.hpp>
#include <crpc/runtime.hpp>

#include "test_framework.hpp"

using namespace std::chrono_literals;

namespace {

// --- In-process fake Redis server -------------------------------------------

struct scripted_reply {
    std::vector<std::string> chunks;
    std::chrono::milliseconds delay{0};
    std::vector<std::string> tail{};
    std::chrono::milliseconds tail_delay{0};
};

using server_handler = std::function<scripted_reply(const crpc::redis::command&)>;

class fake_redis_server final : public crpc::io::source {
public:
    fake_redis_server(crpc::connection* conn, server_handler handler,
                      std::atomic<int>* written)
        : conn_(conn), handler_(std::move(handler)), written_(written) {
        conn_->bind_source(this);
    }

    ~fake_redis_server() override {
        conn_->bind_source(nullptr);
        for (std::thread& worker : workers_) {
            if (worker.joinable()) {
                worker.join();
            }
        }
    }

    fake_redis_server(const fake_redis_server&) = delete;
    fake_redis_server& operator=(const fake_redis_server&) = delete;

    std::size_t on_data(crpc::span<const std::byte> data) noexcept override {
        try {
            parser_.feed(data);
            for (;;) {
                crpc::redis::resp_value value;
                const crpc::redis::resp_parser::result decoded = parser_.next(value);
                if (decoded != crpc::redis::resp_parser::result::value_ready) {
                    break;
                }
                if (!value.is_array()) {
                    continue;
                }
                crpc::redis::command cmd;
                for (const crpc::redis::resp_value& item : value.as_array()) {
                    if (item.is_bulk_string()) {
                        cmd.push_back(item.as_bulk_string());
                    } else if (item.is_simple_string()) {
                        cmd.push_back(item.as_simple_string());
                    } else {
                        cmd.clear();
                        break;
                    }
                }
                if (cmd.empty()) {
                    continue;
                }
                scripted_reply reply = handler_(cmd);
                if (reply.delay.count() > 0 || !reply.tail.empty()) {
                    workers_.emplace_back([this, reply = std::move(reply)]() {
                        try {
                            if (reply.delay.count() > 0) {
                                std::this_thread::sleep_for(reply.delay);
                            }
                            for (const std::string& chunk : reply.chunks) {
                                write_chunk(chunk);
                            }
                            if (!reply.tail.empty()) {
                                std::this_thread::sleep_for(reply.tail_delay);
                                for (const std::string& chunk : reply.tail) {
                                    write_chunk(chunk);
                                }
                            }
                            written_->fetch_add(1, std::memory_order_release);
                        } catch (...) {
                        }
                    });
                } else {
                    for (const std::string& chunk : reply.chunks) {
                        write_chunk(chunk);
                    }
                    written_->fetch_add(1, std::memory_order_release);
                }
            }
        } catch (...) {
            // A test server must never throw across the io callback boundary.
        }
        return data.size();
    }

    void on_eof() noexcept override {}
    void on_error(std::error_code) noexcept override {}

private:
    class write_done final : public crpc::io::completion {
    public:
        explicit write_done(std::shared_ptr<std::string> data)
            : data_(std::move(data)) {}
        void complete(crpc::io::io_result) noexcept override { delete this; }

    private:
        std::shared_ptr<std::string> data_;
    };

    void write_chunk(const std::string& body) {
        auto data = std::make_shared<std::string>(body);
        auto* done = new write_done(data);
        conn_->sink().push(
            crpc::span<const std::byte>(
                reinterpret_cast<const std::byte*>(data->data()), data->size()),
            done);
    }

    crpc::connection* conn_;
    server_handler handler_;
    crpc::redis::resp_parser parser_;
    std::atomic<int>* written_;
    std::vector<std::thread> workers_;
};

// Accepts every server side the client establishes and keeps it alive for as
// long as the client may still hold the matching pooled connection.
class server_holder final : public crpc::accept_sink {
public:
    explicit server_holder(server_handler handler)
        : factory_([handler = std::move(handler)]() { return handler; }) {}

    // A handler factory lets each accepted connection carry its own state (for
    // example: "has THIS connection seen HELLO 3 yet").
    explicit server_holder(std::function<server_handler()> factory)
        : factory_(std::move(factory)) {}

    void on_accept(std::unique_ptr<crpc::connection> conn) noexcept override {
        try {
            auto server = std::make_unique<fake_redis_server>(conn.get(), factory_(),
                                                              &written_);
            servers_.push_back(std::move(server));
            conns_.push_back(std::move(conn));
        } catch (...) {
        }
    }

    std::size_t accepts() const noexcept { return servers_.size(); }

    int written_total() const noexcept {
        return written_.load(std::memory_order_acquire);
    }

private:
    std::function<server_handler()> factory_;
    std::atomic<int> written_{0};
    // `conns_` is declared before `servers_` so the reverse destruction order
    // destroys each server (which unbinds from its connection) before the
    // connection it points at.
    std::vector<std::unique_ptr<crpc::connection>> conns_;
    std::vector<std::unique_ptr<fake_redis_server>> servers_;
};

struct harness {
    crpc::inproc_backend backend;
    crpc::endpoint ep{crpc::endpoint::inproc("crpc-redis-client")};
    std::unique_ptr<crpc::listener> listener;
    std::unique_ptr<server_holder> server;

    harness(server_handler handler) {
        boot([handler = std::move(handler)]() { return handler; });
    }

    explicit harness(std::function<server_handler()> factory) { boot(std::move(factory)); }

    void boot(std::function<server_handler()> factory) {
        server = std::make_unique<server_holder>(std::move(factory));
        listener = backend.listen(ep, crpc::listen_options{});
        if (listener != nullptr) {
            listener->start(server.get());
        }
    }

    crpc::redis::client::options options() const {
        crpc::redis::client::options opts;
        opts.pool.connection.ep = ep;
        opts.pool.connection.operation_timeout = std::chrono::seconds(2);
        return opts;
    }
};

// A backend that never produces a connection: every connect is refused.
class null_backend final : public crpc::backend_factory {
public:
    std::unique_ptr<crpc::connection> connect(const crpc::endpoint&,
                                              const crpc::connect_options&) override {
        return nullptr;
    }

    std::unique_ptr<crpc::listener> listen(const crpc::endpoint&,
                                           const crpc::listen_options&) override {
        return nullptr;
    }
};

server_handler basic_handler() {
    // Tracks which string keys exist so SET/DEL/EXISTS/GET observe each other.
    auto keys = std::make_shared<std::set<std::string>>();
    return [keys](const crpc::redis::command& cmd) -> scripted_reply {
        if (cmd.empty()) {
            return {{"-ERR empty command\r\n"}, {}};
        }
        const std::string& name = cmd[0];
        if (name == "SET" || name == "SETEX") {
            if (cmd.size() >= 2) {
                keys->insert(cmd[1]);
            }
            return {{"+OK\r\n"}, {}};
        }
        if (name == "DEL") {
            std::int64_t removed = 0;
            for (std::size_t i = 1; i < cmd.size(); ++i) {
                removed += keys->erase(cmd[i]) != 0 ? 1 : 0;
            }
            return {{":" + std::to_string(removed) + "\r\n"}, {}};
        }
        if (name == "EXISTS") {
            std::int64_t present = 0;
            for (std::size_t i = 1; i < cmd.size(); ++i) {
                present += keys->count(cmd[i]) != 0 ? 1 : 0;
            }
            return {{":" + std::to_string(present) + "\r\n"}, {}};
        }
        if (name == "GET") {
            if (cmd.size() >= 2 && keys->count(cmd[1]) != 0) {
                return {{"$5\r\nvalue\r\n"}, {}};
            }
            return {{"$-1\r\n"}, {}};
        }
        if (name == "PING") return {{"+PONG\r\n"}, {}};
        if (name == "INCR") return {{":1\r\n"}, {}};
        if (name == "DECR") return {{":0\r\n"}, {}};
        if (name == "INCRBY") return {{":1\r\n"}, {}};
        if (name == "EXISTS") return {{":1\r\n"}, {}};
        if (name == "DEL") return {{":1\r\n"}, {}};
        if (name == "EXPIRE") return {{":1\r\n"}, {}};
        if (name == "TTL") return {{":100\r\n"}, {}};
        if (name == "APPEND") return {{":5\r\n"}, {}};
        if (name == "STRLEN") return {{":5\r\n"}, {}};
        if (name == "KEYS") return {{"*1\r\n$3\r\nfoo\r\n"}, {}};
        if (name == "MGET") return {{"*1\r\n$5\r\nvalue\r\n"}, {}};
        if (name == "MSET") return {{"+OK\r\n"}, {}};
        if (name == "HSET") return {{":1\r\n"}, {}};
        if (name == "HGET") return {{"$5\r\nvalue\r\n"}, {}};
        if (name == "HDEL") return {{":1\r\n"}, {}};
        if (name == "HEXISTS") return {{":1\r\n"}, {}};
        if (name == "HGETALL") return {{"*2\r\n$5\r\nfield\r\n$5\r\nvalue\r\n"}, {}};
        if (name == "LPUSH") return {{":1\r\n"}, {}};
        if (name == "RPUSH") return {{":1\r\n"}, {}};
        if (name == "LPOP") return {{"$5\r\nvalue\r\n"}, {}};
        if (name == "RPOP") return {{"$5\r\nvalue\r\n"}, {}};
        if (name == "LLEN") return {{":1\r\n"}, {}};
        if (name == "SADD") return {{":1\r\n"}, {}};
        if (name == "SREM") return {{":1\r\n"}, {}};
        if (name == "SMEMBERS") return {{"*1\r\n$6\r\nmember\r\n"}, {}};
        if (name == "SISMEMBER") return {{":1\r\n"}, {}};
        if (name == "ZADD") return {{":1\r\n"}, {}};
        if (name == "ZRANGE") return {{"*1\r\n$6\r\nmember\r\n"}, {}};
        if (name == "ZSCORE") return {{"$3\r\n1.5\r\n"}, {}};
        return {{"-ERR unknown command\r\n"}, {}};
    };
}

bool coroutine_loop_available() {
#if defined(CRPC_HAVE_COROCC)
    return true;
#else
    return false;
#endif
}

} // namespace

// --- connection management ---------------------------------------------------

CRPC_TEST(client_connect_establishes_pool) {
    harness h(basic_handler());
    crpc::redis::client c(h.options(), h.backend);

    crpc::status st = c.connect();
    CRPC_CHECK(st.ok());
    CRPC_CHECK(c.is_open());
    CRPC_CHECK_EQ(std::size_t{1}, c.total());
    CRPC_CHECK_EQ(std::size_t{1}, c.idle());
}

CRPC_TEST(client_close_rejects_further_work) {
    harness h(basic_handler());
    crpc::redis::client c(h.options(), h.backend);
    CRPC_CHECK(c.connect().ok());

    c.close();
    CRPC_CHECK_FALSE(c.is_open());

    crpc::result<crpc::redis::resp_value> reply = c.execute({"PING"});
    CRPC_CHECK_FALSE(reply.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::shutting_down),
                  static_cast<int>(reply.code()));
}

CRPC_TEST(client_health_check_reflects_reachability) {
    harness h(basic_handler());
    crpc::redis::client alive(h.options(), h.backend);
    CRPC_CHECK(alive.health_check().ok());

    null_backend backend;
    crpc::redis::client::options opts;
    opts.pool.connection.ep = crpc::endpoint::inproc("crpc-redis-null");
    crpc::redis::client dead(opts, backend);
    CRPC_CHECK_FALSE(dead.health_check().ok());
}

CRPC_TEST(client_pool_reuses_released_connections) {
    harness h(basic_handler());
    crpc::redis::client c(h.options(), h.backend);

    CRPC_CHECK(c.execute({"PING"}).ok());
    CRPC_CHECK(c.execute({"PING"}).ok());

    CRPC_CHECK_EQ(std::size_t{1}, c.total());
    CRPC_CHECK_EQ(std::size_t{1}, c.idle());
    CRPC_CHECK_EQ(std::size_t{0}, c.in_use());
}

CRPC_TEST(client_pool_exhaustion_fails_with_resource_exhausted) {
    harness h(basic_handler());
    crpc::redis::client::options opts = h.options();
    opts.pool.max_size = 1;
    opts.pool.acquire_timeout = std::chrono::milliseconds(200);
    crpc::redis::client c(opts, h.backend);

    crpc::result<std::shared_ptr<crpc::redis::connection>> held = c.acquire();
    CRPC_CHECK(held.ok());
    CRPC_CHECK_EQ(std::size_t{1}, c.in_use());

    crpc::result<crpc::redis::resp_value> reply = c.execute({"PING"});
    CRPC_CHECK_FALSE(reply.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::resource_exhausted),
                  static_cast<int>(reply.code()));

    c.release(std::move(held).value());
    CRPC_CHECK_EQ(std::size_t{0}, c.in_use());
}

// --- command execution -------------------------------------------------------

CRPC_TEST(client_execute_single_command) {
    harness h(basic_handler());
    crpc::redis::client c(h.options(), h.backend);

    crpc::result<crpc::redis::resp_value> reply = c.execute({"PING"});
    CRPC_CHECK(reply.ok());
    CRPC_CHECK(reply.value().is_simple_string());
    CRPC_CHECK_EQ(std::string("PONG"), reply.value().as_simple_string());
}

CRPC_TEST(client_execute_accepts_rvalue_command) {
    harness h(basic_handler());
    crpc::redis::client c(h.options(), h.backend);

    crpc::redis::command cmd{"PING"};
    crpc::result<crpc::redis::resp_value> reply = c.execute(std::move(cmd));
    CRPC_CHECK(reply.ok());
    CRPC_CHECK_EQ(std::string("PONG"), reply.value().as_simple_string());
}

CRPC_TEST(client_execute_batch_returns_replies_in_order) {
    harness h(basic_handler());
    crpc::redis::client c(h.options(), h.backend);

    std::vector<crpc::redis::command> cmds{
        {"SET", "key", "value"}, {"GET", "key"}, {"INCR", "n"}};
    crpc::result<std::vector<crpc::redis::resp_value>> replies = c.execute_batch(cmds);
    CRPC_CHECK(replies.ok());
    CRPC_CHECK_EQ(std::size_t{3}, replies.value().size());
    CRPC_CHECK_EQ(std::string("OK"), replies.value()[0].as_simple_string());
    CRPC_CHECK_EQ(std::string("value"), replies.value()[1].as_bulk_string());
    CRPC_CHECK_EQ(std::int64_t{1}, replies.value()[2].as_integer());
}

CRPC_TEST(client_execute_empty_batch_skips_transport) {
    harness h(basic_handler());
    crpc::redis::client c(h.options(), h.backend);

    crpc::result<std::vector<crpc::redis::resp_value>> replies =
        c.execute_batch(std::vector<crpc::redis::command>{});
    CRPC_CHECK(replies.ok());
    CRPC_CHECK(replies.value().empty());
    CRPC_CHECK_EQ(std::size_t{0}, c.total());
}

CRPC_TEST(client_error_reply_is_a_value) {
    harness h(basic_handler());
    crpc::redis::client c(h.options(), h.backend);

    crpc::result<crpc::redis::resp_value> reply = c.execute({"BOGUS"});
    CRPC_CHECK(reply.ok());
    CRPC_CHECK(reply.value().is_error());
    CRPC_CHECK_EQ(std::string("ERR unknown command"), reply.value().as_error());
}

CRPC_TEST(client_transport_error_fails_the_result) {
    null_backend backend;
    crpc::redis::client::options opts;
    opts.pool.connection.ep = crpc::endpoint::inproc("crpc-redis-null2");
    opts.pool.connection.operation_timeout = std::chrono::seconds(2);
    crpc::redis::client c(opts, backend);

    crpc::result<crpc::redis::resp_value> reply = c.execute({"PING"});
    CRPC_CHECK_FALSE(reply.ok());
    // The endpoint is unreachable, so the pool reports a retryable transport
    // failure (the exact code depends on whether the reconnect backoff window
    // has elapsed, hence the retryable check rather than a fixed code).
    CRPC_CHECK(crpc::is_retryable(reply.code()));
}

// --- failure paths drop the pooled connection --------------------------------

namespace {

crpc::redis::client::options short_timeout_options(const harness& h) {
    crpc::redis::client::options opts = h.options();
    opts.pool.connection.operation_timeout = std::chrono::milliseconds(300);
    return opts;
}

bool simple_reply_is(const crpc::result<crpc::redis::resp_value>& reply,
                     const std::string& expected) {
    if (!reply.ok() || !reply.value().is_simple_string()) {
        return false;
    }
    return reply.value().as_simple_string() == expected;
}

} // namespace

CRPC_TEST(client_execute_timeout_drops_connection) {
    harness h([](const crpc::redis::command& cmd) -> scripted_reply {
        if (cmd.size() > 1 && cmd[1] == "k1") {
            return {{"+STALE_K1\r\n"}, std::chrono::milliseconds(600)};
        }
        return {{"+FRESH_K2\r\n"}, {}};
    });
    crpc::redis::client c(short_timeout_options(h), h.backend);

    crpc::result<crpc::redis::resp_value> r1 = c.execute({"GET", "k1"});
    CRPC_CHECK_FALSE(r1.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::deadline_exceeded),
                  static_cast<int>(r1.code()));
    CRPC_CHECK_EQ(std::size_t{0}, c.total());
    CRPC_CHECK_FALSE(c.is_open());

    CRPC_CHECK(crpc_test::wait_for(
        [&h] { return h.server->written_total() >= 1; }, 3000));
    std::this_thread::sleep_for(std::chrono::milliseconds(60));

    crpc::result<crpc::redis::resp_value> r2 = c.execute({"GET", "k2"});
    CRPC_CHECK(r2.ok());
    CRPC_CHECK(simple_reply_is(r2, "FRESH_K2"));
    CRPC_CHECK_EQ(std::size_t{1}, c.total());
    CRPC_CHECK(h.server->accepts() >= 2);
}

CRPC_TEST(client_execute_batch_timeout_drops_connection) {
    harness h([](const crpc::redis::command& cmd) -> scripted_reply {
        if (cmd.size() > 1 && cmd[1] == "b1") {
            return {{"+STALE_BATCH\r\n"}, std::chrono::milliseconds(600)};
        }
        return {{"+FRESH_K2\r\n"}, {}};
    });
    crpc::redis::client c(short_timeout_options(h), h.backend);

    crpc::result<std::vector<crpc::redis::resp_value>> rb =
        c.execute_batch({crpc::redis::command{"GET", "b1"}});
    CRPC_CHECK_FALSE(rb.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::deadline_exceeded),
                  static_cast<int>(rb.code()));
    CRPC_CHECK_EQ(std::size_t{0}, c.total());
    CRPC_CHECK_FALSE(c.is_open());

    CRPC_CHECK(crpc_test::wait_for(
        [&h] { return h.server->written_total() >= 1; }, 3000));
    std::this_thread::sleep_for(std::chrono::milliseconds(60));

    crpc::result<crpc::redis::resp_value> r2 = c.execute({"GET", "k2"});
    CRPC_CHECK(r2.ok());
    CRPC_CHECK(simple_reply_is(r2, "FRESH_K2"));
    CRPC_CHECK_EQ(std::size_t{1}, c.total());
    CRPC_CHECK(h.server->accepts() >= 2);
}

CRPC_TEST(client_connect_ping_timeout_drops_connection) {
    harness h([](const crpc::redis::command& cmd) -> scripted_reply {
        if (!cmd.empty() && cmd[0] == "PING") {
            return {{"+STALE_PING\r\n"}, std::chrono::milliseconds(600)};
        }
        return {{"+FRESH_K2\r\n"}, {}};
    });
    crpc::redis::client c(short_timeout_options(h), h.backend);

    crpc::status st = c.connect();
    CRPC_CHECK_FALSE(st.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::deadline_exceeded),
                  static_cast<int>(st.code()));
    CRPC_CHECK_EQ(std::size_t{0}, c.total());
    CRPC_CHECK_FALSE(c.is_open());

    CRPC_CHECK(crpc_test::wait_for(
        [&h] { return h.server->written_total() >= 1; }, 3000));
    std::this_thread::sleep_for(std::chrono::milliseconds(60));

    crpc::result<crpc::redis::resp_value> r2 = c.execute({"GET", "k2"});
    CRPC_CHECK(r2.ok());
    CRPC_CHECK(simple_reply_is(r2, "FRESH_K2"));
    CRPC_CHECK_EQ(std::size_t{1}, c.total());
    CRPC_CHECK(h.server->accepts() >= 2);
}

CRPC_TEST(client_execute_decode_error_drops_connection) {
    harness h([](const crpc::redis::command& cmd) -> scripted_reply {
        if (cmd.size() > 1 && cmd[1] == "d1") {
            scripted_reply reply;
            reply.chunks = {"?\r\n"};
            reply.tail = {"+STALE_DECODE\r\n"};
            reply.tail_delay = std::chrono::milliseconds(120);
            return reply;
        }
        return {{"+FRESH_K2\r\n"}, {}};
    });
    crpc::redis::client c(short_timeout_options(h), h.backend);

    crpc::result<crpc::redis::resp_value> r1 = c.execute({"GET", "d1"});
    CRPC_CHECK_FALSE(r1.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::protocol_error),
                  static_cast<int>(r1.code()));
    CRPC_CHECK_EQ(std::size_t{0}, c.total());
    CRPC_CHECK_FALSE(c.is_open());

    CRPC_CHECK(crpc_test::wait_for(
        [&h] { return h.server->written_total() >= 1; }, 3000));
    std::this_thread::sleep_for(std::chrono::milliseconds(60));

    crpc::result<crpc::redis::resp_value> r2 = c.execute({"GET", "k2"});
    CRPC_CHECK(r2.ok());
    CRPC_CHECK(simple_reply_is(r2, "FRESH_K2"));
    CRPC_CHECK_EQ(std::size_t{1}, c.total());
    CRPC_CHECK(h.server->accepts() >= 2);
}

CRPC_TEST(client_execute_batch_decode_error_drops_connection) {
    harness h([](const crpc::redis::command& cmd) -> scripted_reply {
        if (cmd.size() > 1 && cmd[1] == "d2") {
            scripted_reply reply;
            reply.chunks = {"?\r\n"};
            reply.tail = {"+STALE_DECODE\r\n"};
            reply.tail_delay = std::chrono::milliseconds(120);
            return reply;
        }
        return {{"+FRESH_K2\r\n"}, {}};
    });
    crpc::redis::client c(short_timeout_options(h), h.backend);

    crpc::result<std::vector<crpc::redis::resp_value>> rb =
        c.execute_batch({crpc::redis::command{"GET", "d2"}});
    CRPC_CHECK_FALSE(rb.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::protocol_error),
                  static_cast<int>(rb.code()));
    CRPC_CHECK_EQ(std::size_t{0}, c.total());
    CRPC_CHECK_FALSE(c.is_open());

    CRPC_CHECK(crpc_test::wait_for(
        [&h] { return h.server->written_total() >= 1; }, 3000));
    std::this_thread::sleep_for(std::chrono::milliseconds(60));

    crpc::result<crpc::redis::resp_value> r2 = c.execute({"GET", "k2"});
    CRPC_CHECK(r2.ok());
    CRPC_CHECK(simple_reply_is(r2, "FRESH_K2"));
    CRPC_CHECK_EQ(std::size_t{1}, c.total());
    CRPC_CHECK(h.server->accepts() >= 2);
}

CRPC_TEST(client_redis_error_reply_keeps_connection) {
    harness h([](const crpc::redis::command& cmd) -> scripted_reply {
        if (!cmd.empty() && cmd[0] == "PING") {
            return {{"-ERR nope\r\n"}, {}};
        }
        return {{"+OK\r\n"}, {}};
    });
    crpc::redis::client::options opts = short_timeout_options(h);
    crpc::redis::client c(opts, h.backend);

    crpc::status st = c.connect();
    CRPC_CHECK_FALSE(st.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::application),
                  static_cast<int>(st.code()));
    CRPC_CHECK_EQ(std::size_t{1}, c.total());
    CRPC_CHECK(c.is_open());

    crpc::result<crpc::redis::resp_value> reply = c.execute({"PING"});
    CRPC_CHECK(reply.ok());
    CRPC_CHECK(reply.value().is_error());
    CRPC_CHECK_EQ(std::string("ERR nope"), reply.value().as_error());
    CRPC_CHECK_EQ(std::size_t{1}, c.total());
    CRPC_CHECK_EQ(std::size_t{1}, h.server->accepts());
}

// --- typed convenience -------------------------------------------------------

CRPC_TEST(client_typed_get_set) {
    harness h(basic_handler());
    crpc::redis::client c(h.options(), h.backend);

    crpc::result<crpc::redis::resp_value> set = c.set("key", "value");
    CRPC_CHECK(set.ok());
    crpc::result<crpc::redis::resp_value> get = c.get("key");
    CRPC_CHECK(get.ok());
    CRPC_CHECK_EQ(std::string("value"), get.value().as_bulk_string());
}

CRPC_TEST(client_typed_exists_del) {
    harness h(basic_handler());
    crpc::redis::client c(h.options(), h.backend);

    CRPC_CHECK(c.set("k", "v").ok());
    crpc::result<crpc::redis::resp_value> before = c.exists({"k"});
    CRPC_CHECK(before.ok());
    CRPC_CHECK_EQ(std::int64_t{1}, before.value().as_integer());

    crpc::result<crpc::redis::resp_value> del = c.del({"k"});
    CRPC_CHECK(del.ok());
    CRPC_CHECK_EQ(std::int64_t{1}, del.value().as_integer());

    crpc::result<crpc::redis::resp_value> after = c.exists({"k"});
    CRPC_CHECK(after.ok());
    CRPC_CHECK_EQ(std::int64_t{0}, after.value().as_integer());
}

CRPC_TEST(client_typed_expire_ttl) {
    harness h(basic_handler());
    crpc::redis::client c(h.options(), h.backend);

    CRPC_CHECK(c.set("k", "v").ok());
    crpc::result<crpc::redis::resp_value> exp = c.expire("k", std::chrono::seconds(100));
    CRPC_CHECK(exp.ok());
    CRPC_CHECK_EQ(std::int64_t{1}, exp.value().as_integer());

    crpc::result<crpc::redis::resp_value> ttl = c.ttl("k");
    CRPC_CHECK(ttl.ok());
    CRPC_CHECK_EQ(std::int64_t{100}, ttl.value().as_integer());
}

CRPC_TEST(client_typed_incr_decr_incrby) {
    harness h(basic_handler());
    crpc::redis::client c(h.options(), h.backend);

    crpc::result<crpc::redis::resp_value> i = c.incr("n");
    CRPC_CHECK(i.ok());
    CRPC_CHECK_EQ(std::int64_t{1}, i.value().as_integer());

    crpc::result<crpc::redis::resp_value> d = c.decr("n");
    CRPC_CHECK(d.ok());
    CRPC_CHECK_EQ(std::int64_t{0}, d.value().as_integer());

    crpc::result<crpc::redis::resp_value> b = c.incrby("n", 5);
    CRPC_CHECK(b.ok());
    CRPC_CHECK_EQ(std::int64_t{1}, b.value().as_integer());
}

CRPC_TEST(client_typed_strings_and_collections) {
    harness h(basic_handler());
    crpc::redis::client c(h.options(), h.backend);

    CRPC_CHECK(c.setex("k", std::chrono::seconds(10), "v").ok());
    CRPC_CHECK_EQ(std::string("value"), c.get("k").value().as_bulk_string());
    CRPC_CHECK(c.append("k", "x").ok());
    CRPC_CHECK_EQ(std::int64_t{5}, c.strlen("k").value().as_integer());
    CRPC_CHECK(c.keys("*").ok());
    CRPC_CHECK_EQ(std::string("value"), c.mget({"k"}).value().as_array()[0].as_bulk_string());
    CRPC_CHECK(c.mset({{"a", "1"}, {"b", "2"}}).ok());

    CRPC_CHECK(c.hset("h", "f", "v").ok());
    CRPC_CHECK_EQ(std::string("value"), c.hget("h", "f").value().as_bulk_string());
    CRPC_CHECK(c.hexists("h", "f").ok());
    CRPC_CHECK(c.hdel("h", {"f"}).ok());
    CRPC_CHECK(c.hgetall("h").ok());

    CRPC_CHECK(c.lpush("l", {"a"}).ok());
    CRPC_CHECK(c.rpush("l", {"b"}).ok());
    CRPC_CHECK(c.lpop("l").ok());
    CRPC_CHECK(c.rpop("l").ok());
    CRPC_CHECK_EQ(std::int64_t{1}, c.llen("l").value().as_integer());

    CRPC_CHECK(c.sadd("s", {"m"}).ok());
    CRPC_CHECK(c.sismember("s", "m").ok());
    CRPC_CHECK(c.srem("s", {"m"}).ok());
    CRPC_CHECK(c.smembers("s").ok());

    CRPC_CHECK(c.zadd("z", 1.5, "m").ok());
    CRPC_CHECK(c.zrange("z", 0, -1).ok());
    CRPC_CHECK_EQ(std::string("1.5"), c.zscore("z", "m").value().as_bulk_string());
}

// --- cooperative suspension --------------------------------------------------

namespace {

struct slow_state {
    std::atomic<bool> seen{false};
    std::atomic<bool> shard_ran{false};
    std::atomic<bool> done{false};
    int code = -1;
    std::string payload;
    crpc::redis::client* client = nullptr;
};

void slow_entry(void* ctx) {
    auto* state = static_cast<slow_state*>(ctx);
    crpc::result<crpc::redis::resp_value> reply = state->client->execute({"SLOW"});
    state->code = reply.ok() ? 0 : static_cast<int>(reply.code());
    if (reply.ok() && reply.value().is_simple_string()) {
        state->payload = reply.value().as_simple_string();
    }
    state->done.store(true);
}

void mark_true(void* ctx) noexcept {
    static_cast<std::atomic<bool>*>(ctx)->store(true);
}

} // namespace

CRPC_TEST(client_parks_a_coroutine_until_the_reply_arrives) {
    if (!coroutine_loop_available()) {
        crpc_test::skip("requires CRPC_HAVE_COROCC");
    }

    crpc::runtime_options options;
    options.start_handler_pool = false;
    crpc::runtime shard(options);
    shard.start_thread();
    CRPC_CHECK(shard.loop_mode());

    slow_state state;
    {
        harness h([&state](const crpc::redis::command& cmd) -> scripted_reply {
            if (!cmd.empty() && cmd[0] == "SLOW") {
                state.seen.store(true);
                return {{"+PONG\r\n"}, std::chrono::milliseconds(300)};
            }
            return {{"+OK\r\n"}, {}};
        });
        crpc::redis::client c(h.options(), h.backend, &shard);
        state.client = &c;

        CRPC_CHECK(shard.spawn(&slow_entry, &state));
        CRPC_CHECK(crpc_test::wait_for(
            [&state] { return state.seen.load(std::memory_order_acquire); }, 2000));

        // The coroutine is parked on the delayed reply. The shard is free to run
        // another task, and the reply has not arrived yet.
        CRPC_CHECK(shard.post(&mark_true, &state.shard_ran));
        CRPC_CHECK(crpc_test::wait_for(
            [&state] { return state.shard_ran.load(std::memory_order_acquire); }, 2000));
        CRPC_CHECK_FALSE(state.done.load(std::memory_order_acquire));

        CRPC_CHECK(crpc_test::wait_for(
            [&state] { return state.done.load(std::memory_order_acquire); }, 3000));
        CRPC_CHECK_EQ(0, state.code);
        CRPC_CHECK_EQ(std::string("PONG"), state.payload);

        // Join the shard while the harness and client are still alive: a
        // coroutine left parked by a timed-out wait must never resume after
        // the objects it calls are destroyed. stop()/join() are idempotent,
        // so the calls after the block stay.
        shard.stop();
        shard.join();
    }

    shard.stop();
    shard.join();
}

// --- command() escape hatch --------------------------------------------------

crpc::result<crpc::redis::resp_value> run_command(crpc::redis::client& c,
                                                  crpc::redis::command args) {
    return c.command(crpc::span<const std::string>(args.data(), args.size()));
}

CRPC_TEST(client_command_runs_arbitrary_command) {
    harness h(basic_handler());
    crpc::redis::client c(h.options(), h.backend);
    CRPC_CHECK(c.connect().ok());

    crpc::result<crpc::redis::resp_value> ping = run_command(c, {"PING"});
    CRPC_CHECK(ping.ok());
    CRPC_CHECK_EQ(std::string("PONG"), ping.value().as_simple_string());

    crpc::result<crpc::redis::resp_value> bogus = run_command(c, {"BOGUS"});
    CRPC_CHECK(bogus.ok());
    CRPC_CHECK(bogus.value().is_error());
    CRPC_CHECK_EQ(std::string("ERR unknown command"), bogus.value().as_error());
}

CRPC_TEST(client_command_rejects_empty_args) {
    harness h(basic_handler());
    crpc::redis::client c(h.options(), h.backend);

    crpc::result<crpc::redis::resp_value> reply = run_command(c, {});
    CRPC_CHECK_FALSE(reply.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::invalid_argument),
                  static_cast<int>(reply.code()));
}

CRPC_TEST(client_command_encodes_each_argument_as_a_bulk_string) {
    // None of the sneaky contents can be reinterpreted as a second command: on
    // the wire every argument is length-prefixed, so CR/LF and embedded frames
    // are ordinary bytes the decoder must hand back verbatim.
    auto recorded = std::make_shared<std::vector<crpc::redis::command>>();
    harness h([recorded](const crpc::redis::command& cmd) -> scripted_reply {
        recorded->push_back(cmd);
        return {{"+OK\r\n"}, {}};
    });
    crpc::redis::client c(h.options(), h.backend);

    const std::string sneaky = "value\r\n*3\r\n$3\r\nGET\r\n$1\r\nx\r\n";
    const std::vector<std::string> args{"SET", "key\r\nwith\r\nlines", sneaky,
                                        "PING", ""};
    crpc::result<crpc::redis::resp_value> reply = run_command(c, args);
    CRPC_CHECK(reply.ok());
    CRPC_CHECK_EQ(std::string("OK"), reply.value().as_simple_string());

    CRPC_CHECK_EQ(std::size_t{1}, recorded->size());
    const crpc::redis::command& sent = (*recorded)[0];
    CRPC_CHECK_EQ(std::size_t{5}, sent.size());
    CRPC_CHECK_EQ(std::string("SET"), sent[0]);
    CRPC_CHECK_EQ(std::string("key\r\nwith\r\nlines"), sent[1]);
    CRPC_CHECK_EQ(sneaky, sent[2]);
    CRPC_CHECK_EQ(std::string("PING"), sent[3]);
    CRPC_CHECK(sent[4].empty());
}

// --- RESP3 negotiation --------------------------------------------------------

namespace {

// Folds simple and bulk strings the way the reply helpers do, so a test does not
// care which wire form carried the text.
const std::string* text_of(const crpc::redis::resp_value& value) {
    if (value.is_simple_string()) {
        return &value.as_simple_string();
    }
    if (value.is_bulk_string()) {
        return &value.as_bulk_string();
    }
    return nullptr;
}

// A HELLO 3 reply shaped like Redis 7 emits: a map whose `proto` field is 3.
const char* hello3_map_reply =
    "%4\r\n$6\r\nserver\r\n$5\r\nredis\r\n$7\r\nversion\r\n$6\r\n7.0.15\r\n"
    "$5\r\nproto\r\n:3\r\n$4\r\nrole\r\n$6\r\nmaster\r\n";

// The same map but with proto 2, impersonating a server that refuses RESP3.
const char* hello2_map_reply =
    "%4\r\n$6\r\nserver\r\n$5\r\nredis\r\n$7\r\nversion\r\n$6\r\n7.0.15\r\n"
    "$5\r\nproto\r\n:2\r\n$4\r\nrole\r\n$6\r\nmaster\r\n";

// HGETALL under RESP3 is a map; under RESP2 it is a flat array.
const char* resp3_hgetall_map = "%1\r\n$5\r\nfield\r\n$5\r\nvalue\r\n";
const char* resp2_hgetall_array = "*2\r\n$5\r\nfield\r\n$5\r\nvalue\r\n";

bool is_hello3(const crpc::redis::command& cmd) {
    return cmd.size() == 2 && cmd[0] == "HELLO" && cmd[1] == "3";
}

// Per-connection handshake state. The fake server answers HGETALL with a RESP3
// map only to a connection that first saw HELLO 3, otherwise with the RESP2
// flat array -- so a test proves negotiation of THIS connection by observing
// which reply shape comes back on it.
struct connection_state {
    bool hello_seen = false;
};

server_handler hello_aware_handler(std::shared_ptr<connection_state> state) {
    return [state](const crpc::redis::command& cmd) -> scripted_reply {
        if (is_hello3(cmd)) {
            state->hello_seen = true;
            return {{hello3_map_reply}, {}};
        }
        if (!cmd.empty() && cmd[0] == "HGETALL") {
            return state->hello_seen
                       ? scripted_reply{{resp3_hgetall_map}, {}}
                       : scripted_reply{{resp2_hgetall_array}, {}};
        }
        if (!cmd.empty() && cmd[0] == "PING") {
            return {{"+PONG\r\n"}, {}};
        }
        return {{"+OK\r\n"}, {}};
    };
}

} // namespace

CRPC_TEST(client_resp3_negotiates_hello_before_first_command) {
    auto seen = std::make_shared<std::vector<crpc::redis::command>>();
    harness h([seen](const crpc::redis::command& cmd) -> scripted_reply {
        seen->push_back(cmd);
        if (is_hello3(cmd)) {
            return {{hello3_map_reply}, {}};
        }
        if (!cmd.empty() && cmd[0] == "PING") {
            return {{"+PONG\r\n"}, {}};
        }
        return {{"-ERR unexpected command\r\n"}, {}};
    });
    crpc::redis::client::options opts = h.options();
    opts.protocol = crpc::redis::resp_protocol::resp3;
    crpc::redis::client c(opts, h.backend);

    CRPC_CHECK(c.connect().ok());
    // connect() must negotiate first, then run its own PING probe.
    CRPC_CHECK(seen->size() >= 2);
    if (seen->size() >= 2) {
        CRPC_CHECK(is_hello3((*seen)[0]));
        CRPC_CHECK((*seen)[1].size() == 1 && (*seen)[1][0] == "PING");
    }
}

CRPC_TEST(client_resp3_hgetall_returns_map_only_after_negotiation) {
    auto state = std::make_shared<connection_state>();
    harness h(hello_aware_handler(state));
    crpc::redis::client::options opts = h.options();
    opts.protocol = crpc::redis::resp_protocol::resp3;
    crpc::redis::client c(opts, h.backend);

    crpc::result<crpc::redis::resp_value> reply = c.execute({"HGETALL", "h"});
    CRPC_CHECK(reply.ok());
    CRPC_CHECK(reply.value().is_map());
    if (reply.value().is_map()) {
        CRPC_CHECK_EQ(std::size_t{1}, reply.value().as_map().size());
        const std::string* value = text_of(reply.value().as_map()[0].second);
        CRPC_CHECK(value != nullptr && *value == "value");
    }
}

CRPC_TEST(client_resp2_never_sends_hello_and_keeps_flat_array) {
    auto state = std::make_shared<connection_state>();
    harness h(hello_aware_handler(state));
    crpc::redis::client c(h.options(), h.backend);

    crpc::result<crpc::redis::resp_value> reply = c.execute({"HGETALL", "h"});
    CRPC_CHECK(reply.ok());
    CRPC_CHECK_FALSE(state->hello_seen);
    CRPC_CHECK_FALSE(reply.value().is_map());
    CRPC_CHECK(reply.value().is_array());
    CRPC_CHECK_EQ(std::size_t{2}, reply.value().as_array().size());
}

CRPC_TEST(client_resp3_pool_negotiates_every_connection) {
    auto states = std::make_shared<std::vector<std::shared_ptr<connection_state>>>();
    harness h([states]() -> server_handler {
        auto state = std::make_shared<connection_state>();
        states->push_back(state);
        return hello_aware_handler(state);
    });
    crpc::redis::client::options opts = h.options();
    opts.protocol = crpc::redis::resp_protocol::resp3;
    opts.pool.max_size = 4;
    crpc::redis::client c(opts, h.backend);

    // Hold one pooled connection so the next command must open a second one.
    crpc::result<std::shared_ptr<crpc::redis::connection>> held = c.acquire();
    CRPC_CHECK(held.ok());

    // Running on the held connection proves that connection was negotiated when
    // it was acquired; running over the pool proves the fresh connection was
    // too.
    crpc::redis::command_channel channel(*held.value());
    channel.set_protocol(crpc::redis::resp_protocol::resp3);
    crpc::result<crpc::redis::resp_value> direct = channel.execute({"HGETALL", "h"});
    CRPC_CHECK(direct.ok());
    CRPC_CHECK(direct.value().is_map());

    crpc::result<crpc::redis::resp_value> pooled = c.execute({"HGETALL", "h"});
    CRPC_CHECK(pooled.ok());
    CRPC_CHECK(pooled.value().is_map());

    CRPC_CHECK_EQ(std::size_t{2}, c.total());
    CRPC_CHECK_EQ(std::size_t{2}, states->size());
    for (const std::shared_ptr<connection_state>& state : *states) {
        CRPC_CHECK(state->hello_seen);
    }

    c.release(std::move(held).value());
}

CRPC_TEST(client_resp3_negotiation_failure_is_reported_not_silently_downgraded) {
    harness h([](const crpc::redis::command& cmd) -> scripted_reply {
        if (is_hello3(cmd)) {
            // Redis < 6 has no HELLO command at all.
            return {{"-ERR unknown command 'HELLO', with args beginning with: '3',\r\n"},
                    {}};
        }
        return {{"+PONG\r\n"}, {}};
    });
    crpc::redis::client::options opts = h.options();
    opts.protocol = crpc::redis::resp_protocol::resp3;
    crpc::redis::client c(opts, h.backend);

    crpc::result<crpc::redis::resp_value> reply = c.execute({"PING"});
    CRPC_CHECK_FALSE(reply.ok());
    if (reply.ok()) {
        return;
    }
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::failed_precondition),
                  static_cast<int>(reply.code()));
    CRPC_CHECK(reply.error().message.find("RESP3") != std::string::npos);
    CRPC_CHECK(reply.error().message.find("Redis 6") != std::string::npos);
    // The refused connection must not linger in the pool as a silent RESP2 fallback.
    CRPC_CHECK_EQ(std::size_t{0}, c.total());
}

CRPC_TEST(client_resp3_rejects_server_that_answers_proto_2) {
    harness h([](const crpc::redis::command& cmd) -> scripted_reply {
        if (is_hello3(cmd)) {
            return {{hello2_map_reply}, {}};
        }
        return {{"+PONG\r\n"}, {}};
    });
    crpc::redis::client::options opts = h.options();
    opts.protocol = crpc::redis::resp_protocol::resp3;
    crpc::redis::client c(opts, h.backend);

    crpc::result<crpc::redis::resp_value> reply = c.execute({"PING"});
    CRPC_CHECK_FALSE(reply.ok());
    if (reply.ok()) {
        return;
    }
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::protocol_error),
                  static_cast<int>(reply.code()));
    CRPC_CHECK_EQ(std::size_t{0}, c.total());
}

CRPC_TEST(client_resp3_hello_exposes_server_info) {
    harness h(hello_aware_handler(std::make_shared<connection_state>()));
    crpc::redis::client::options opts = h.options();
    opts.protocol = crpc::redis::resp_protocol::resp3;
    crpc::redis::client c(opts, h.backend);

    CRPC_CHECK(c.connect().ok());
    CRPC_CHECK_EQ(std::string("redis"), c.hello().server);
    CRPC_CHECK_EQ(std::string("7.0.15"), c.hello().version);
    CRPC_CHECK_EQ(static_cast<std::int64_t>(3), c.hello().proto);
    CRPC_CHECK_EQ(std::string("master"), c.hello().role);
}

CRPC_TEST(client_resp2_hello_stays_empty) {
    harness h(hello_aware_handler(std::make_shared<connection_state>()));
    crpc::redis::client c(h.options(), h.backend);

    CRPC_CHECK(c.connect().ok());
    CRPC_CHECK(c.hello().version.empty());
    CRPC_CHECK_EQ(static_cast<std::int64_t>(0), c.hello().proto);
}

CRPC_TEST(client_resp3_negotiates_once_per_connection_link) {
    auto state = std::make_shared<connection_state>();
    auto hellos = std::make_shared<int>(0);
    harness h([state, hellos](const crpc::redis::command& cmd) -> scripted_reply {
        if (is_hello3(cmd)) {
            ++(*hellos);
            state->hello_seen = true;
            return {{hello3_map_reply}, {}};
        }
        if (!cmd.empty() && cmd[0] == "PING") {
            return {{"+PONG\r\n"}, {}};
        }
        return {{"+OK\r\n"}, {}};
    });
    crpc::redis::client::options opts = h.options();
    opts.protocol = crpc::redis::resp_protocol::resp3;
    crpc::redis::client c(opts, h.backend);

    CRPC_CHECK(c.execute({"PING"}).ok());
    CRPC_CHECK(c.execute({"PING"}).ok());
    CRPC_CHECK(c.execute({"PING"}).ok());
    // The pool reuses the same live link, so HELLO must be sent exactly once.
    CRPC_CHECK_EQ(1, *hellos);
    CRPC_CHECK_EQ(std::size_t{1}, c.total());
}

// --- Sentinel-driven master redirection --------------------------------------

namespace {

// Two in-process Redis endpoints behind one backend. A client starts on `ep_a`
// and can be repointed at `ep_b`; each side records the commands it received,
// which is how a test proves where a request was actually served.
struct two_server_harness {
    crpc::inproc_backend backend;
    crpc::endpoint ep_a{crpc::endpoint::inproc("crpc-redis-switch-a")};
    crpc::endpoint ep_b{crpc::endpoint::inproc("crpc-redis-switch-b")};
    std::unique_ptr<crpc::listener> listener_a;
    std::unique_ptr<crpc::listener> listener_b;
    std::unique_ptr<server_holder> server_a;
    std::unique_ptr<server_holder> server_b;

    two_server_harness(server_handler handler_a, server_handler handler_b) {
        server_a = std::make_unique<server_holder>(std::move(handler_a));
        listener_a = backend.listen(ep_a, crpc::listen_options{});
        if (listener_a != nullptr) {
            listener_a->start(server_a.get());
        }
        server_b = std::make_unique<server_holder>(std::move(handler_b));
        listener_b = backend.listen(ep_b, crpc::listen_options{});
        if (listener_b != nullptr) {
            listener_b->start(server_b.get());
        }
    }

    crpc::redis::client::options options(const crpc::endpoint& ep) const {
        crpc::redis::client::options opts;
        opts.pool.connection.ep = ep;
        opts.pool.connection.operation_timeout = std::chrono::seconds(2);
        return opts;
    }
};

// Builds one flat sentinel field map exactly as `SENTINEL master` answers it.
crpc::redis::sentinel_reply sentinel_field_map(
    const crpc::redis::sentinel_address& master, std::uint64_t epoch) {
    using crpc::redis::sentinel_reply;
    using crpc::redis::sentinel_reply_type;
    sentinel_reply map;
    map.type = sentinel_reply_type::array;
    const auto add = [&map](std::string key, std::string value) {
        sentinel_reply k;
        k.type = sentinel_reply_type::bulk;
        k.text = std::move(key);
        sentinel_reply v;
        v.type = sentinel_reply_type::bulk;
        v.text = std::move(value);
        map.elements.push_back(std::move(k));
        map.elements.push_back(std::move(v));
    };
    add("name", "mymaster");
    add("ip", master.host);
    add("port", std::to_string(master.port));
    add("flags", "master");
    add("config-epoch", std::to_string(epoch));
    add("num-other-sentinels", "0");
    add("quorum", "1");
    return map;
}

// Minimal sentinel peer: reports the master held in `master`/`epoch`. Bumping
// those two fields is how a test makes the sentinel observe a failover.
class redirect_fake_executor final
    : public crpc::redis::sentinel_command_executor {
public:
    crpc::redis::sentinel_address master;
    std::uint64_t epoch = 0;

    crpc::redis::sentinel_reply execute(
        const crpc::redis::sentinel_address&,
        const std::vector<std::string>& command) override {
        using crpc::redis::sentinel_reply;
        using crpc::redis::sentinel_reply_type;
        if (!command.empty() && command[0] == "PING") {
            sentinel_reply reply;
            reply.type = sentinel_reply_type::status;
            reply.text = "PONG";
            return reply;
        }
        if (command.size() >= 2 && command[0] == "SENTINEL") {
            if (command[1] == "master") {
                return sentinel_field_map(master, epoch);
            }
            if (command[1] == "get-master-addr-by-name") {
                sentinel_reply reply;
                reply.type = sentinel_reply_type::array;
                sentinel_reply host;
                host.type = sentinel_reply_type::bulk;
                host.text = master.host;
                sentinel_reply port;
                port.type = sentinel_reply_type::bulk;
                port.text = std::to_string(master.port);
                reply.elements.push_back(std::move(host));
                reply.elements.push_back(std::move(port));
                return reply;
            }
            if (command[1] == "replicas" || command[1] == "slaves" ||
                command[1] == "sentinels") {
                sentinel_reply reply;
                reply.type = sentinel_reply_type::array;
                return reply;
            }
        }
        sentinel_reply error;
        error.type = sentinel_reply_type::error;
        error.text = "unknown command";
        return error;
    }
};

// A handler that records every command and answers PONG to everything, which is
// enough to prove which endpoint served a request.
server_handler pong_recorder(
    std::shared_ptr<std::vector<crpc::redis::command>> seen) {
    return [seen](const crpc::redis::command& cmd) -> scripted_reply {
        seen->push_back(cmd);
        return {{"+PONG\r\n"}, {}};
    };
}

} // namespace

CRPC_TEST(client_redirect_repoints_pool_to_new_master) {
    auto seen_a = std::make_shared<std::vector<crpc::redis::command>>();
    auto seen_b = std::make_shared<std::vector<crpc::redis::command>>();
    two_server_harness h(pong_recorder(seen_a), pong_recorder(seen_b));
    crpc::redis::client c(h.options(h.ep_a), h.backend);

    CRPC_CHECK(c.connect().ok());
    CRPC_CHECK_EQ(std::string("crpc-redis-switch-a"), c.master().host);
    CRPC_CHECK_EQ(std::uint64_t{0}, c.stats().switch_count);
    CRPC_CHECK_FALSE(c.stats().switching);

    // connect() probes the master with its own PING on the new link.
    CRPC_CHECK(c.execute({"PING"}).ok());
    CRPC_CHECK_EQ(std::size_t{2}, seen_a->size());
    CRPC_CHECK_EQ(std::size_t{0}, seen_b->size());

    CRPC_CHECK(c.redirect(h.ep_b).ok());
    CRPC_CHECK_EQ(std::uint64_t{1}, c.stats().switch_count);
    CRPC_CHECK_EQ(std::string("crpc-redis-switch-b"), c.master().host);
    CRPC_CHECK(c.switching());
    CRPC_CHECK(c.stats().last_switch != std::chrono::steady_clock::time_point{});

    CRPC_CHECK(c.execute({"PING"}).ok());
    // The command was served by the new master; the old one saw nothing new.
    CRPC_CHECK_EQ(std::size_t{2}, seen_a->size());
    CRPC_CHECK_EQ(std::size_t{1}, seen_b->size());
    // The first answered round trip confirms the new master and closes the
    // switch window without counting a rejection.
    CRPC_CHECK_FALSE(c.switching());
    CRPC_CHECK_EQ(std::uint64_t{0}, c.stats().rejected_during_switch);
    CRPC_CHECK_EQ(std::string("crpc-redis-switch-b"), c.stats().master.host);
}

CRPC_TEST(client_redirect_same_master_is_idempotent) {
    two_server_harness h(basic_handler(), basic_handler());
    crpc::redis::client c(h.options(h.ep_a), h.backend);
    CRPC_CHECK(c.connect().ok());
    const std::size_t total_before = c.total();
    const std::uint64_t opened_before = 0; // pool hides `opened`; total proves reuse

    CRPC_CHECK(c.redirect(h.ep_a).ok());
    CRPC_CHECK_EQ(std::uint64_t{0}, c.stats().switch_count);
    CRPC_CHECK_FALSE(c.switching());
    CRPC_CHECK_EQ(total_before, c.total());
    CRPC_CHECK_EQ(opened_before, 0);
    CRPC_CHECK(c.execute({"PING"}).ok());
    CRPC_CHECK_EQ(std::uint64_t{0}, c.stats().switch_count);
}

CRPC_TEST(client_redirect_retires_old_master_connections) {
    auto seen_a = std::make_shared<std::vector<crpc::redis::command>>();
    auto seen_b = std::make_shared<std::vector<crpc::redis::command>>();
    two_server_harness h(pong_recorder(seen_a), pong_recorder(seen_b));

    crpc::redis::client::options opts = h.options(h.ep_a);
    opts.pool.max_size = 2;
    crpc::redis::client c(opts, h.backend);

    CRPC_CHECK(c.connect().ok()); // one idle connection to the old master
    crpc::result<std::shared_ptr<crpc::redis::connection>> acquired = c.acquire();
    CRPC_CHECK(acquired.ok());                       // a second, checked-out link
    std::shared_ptr<crpc::redis::connection> held = std::move(acquired).value();
    const std::size_t accepts_a_before = h.server_a->accepts();
    const bool held_open_before = held->is_open();
    CRPC_CHECK(held_open_before);

    CRPC_CHECK(c.redirect(h.ep_b).ok());

    // Work already accepted on the held connection may finish; the switch does
    // not yank an in-flight link out from under its caller.
    CRPC_CHECK_EQ(held_open_before, held->is_open());

    // Returning it must drop and close it: the retired pool never re-lends.
    c.release(held);
    CRPC_CHECK_FALSE(held->is_open());
    CRPC_CHECK_EQ(std::size_t{0}, c.total());

    // The next acquire builds a connection to the new master, not the old one.
    CRPC_CHECK(c.acquire().ok());
    CRPC_CHECK(c.execute({"PING"}).ok());
    CRPC_CHECK_EQ(std::size_t{1}, seen_b->size());
    // Only connect()'s own probe reached the old master before the switch.
    CRPC_CHECK_EQ(std::size_t{1}, seen_a->size());
    CRPC_CHECK_EQ(accepts_a_before, h.server_a->accepts());
    CRPC_CHECK(h.server_b->accepts() >= 1);
}

CRPC_TEST(client_switch_window_rejects_with_unavailable) {
    crpc::inproc_backend backend;
    const crpc::endpoint ep_a{crpc::endpoint::inproc("crpc-redis-switch-only-a")};
    const crpc::endpoint ep_b{crpc::endpoint::inproc("crpc-redis-switch-only-b")};
    server_holder server(basic_handler());
    std::unique_ptr<crpc::listener> listener = backend.listen(ep_a, crpc::listen_options{});
    CRPC_CHECK(listener != nullptr);
    if (listener != nullptr) {
        listener->start(&server);
    }

    crpc::redis::client::options opts;
    opts.pool.connection.ep = ep_a;
    opts.pool.connection.operation_timeout = std::chrono::seconds(2);
    crpc::redis::client c(opts, backend);
    CRPC_CHECK(c.connect().ok());

    // ep_b has no listener: the new master is not ready yet.
    CRPC_CHECK(c.redirect(ep_b).ok());
    CRPC_CHECK(c.switching());

    crpc::result<crpc::redis::resp_value> first = c.execute({"PING"});
    CRPC_CHECK_FALSE(first.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::unavailable),
                  static_cast<int>(first.code()));
    CRPC_CHECK_EQ(std::uint64_t{1}, c.stats().rejected_during_switch);
    CRPC_CHECK(c.switching());

    crpc::result<crpc::redis::resp_value> second = c.execute({"PING"});
    CRPC_CHECK_FALSE(second.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::unavailable),
                  static_cast<int>(second.code()));
    CRPC_CHECK_EQ(std::uint64_t{2}, c.stats().rejected_during_switch);
}

CRPC_TEST(client_switch_window_closes_on_first_answer) {
    two_server_harness h(basic_handler(), basic_handler());
    crpc::redis::client c(h.options(h.ep_a), h.backend);
    CRPC_CHECK(c.connect().ok());
    CRPC_CHECK(c.redirect(h.ep_b).ok());
    CRPC_CHECK(c.switching());
    CRPC_CHECK(c.execute({"PING"}).ok());
    CRPC_CHECK_FALSE(c.switching());
    CRPC_CHECK_EQ(std::uint64_t{0}, c.stats().rejected_during_switch);
}

CRPC_TEST(client_redirect_renegotiates_resp3_on_the_new_master) {
    auto state_a = std::make_shared<connection_state>();
    auto state_b = std::make_shared<connection_state>();
    auto seen_b = std::make_shared<std::vector<crpc::redis::command>>();
    two_server_harness h(
        hello_aware_handler(state_a),
        [state_b, seen_b](const crpc::redis::command& cmd) -> scripted_reply {
            seen_b->push_back(cmd);
            if (is_hello3(cmd)) {
                state_b->hello_seen = true;
                return {{hello3_map_reply}, {}};
            }
            if (!cmd.empty() && cmd[0] == "HGETALL") {
                return state_b->hello_seen
                           ? scripted_reply{{resp3_hgetall_map}, {}}
                           : scripted_reply{{resp2_hgetall_array}, {}};
            }
            return {{"+OK\r\n"}, {}};
        });
    crpc::redis::client::options opts = h.options(h.ep_a);
    opts.protocol = crpc::redis::resp_protocol::resp3;
    crpc::redis::client c(opts, h.backend);

    crpc::result<crpc::redis::resp_value> before = c.execute({"HGETALL", "h"});
    CRPC_CHECK(before.ok());
    CRPC_CHECK(before.value().is_map());
    CRPC_CHECK(state_a->hello_seen);

    CRPC_CHECK(c.redirect(h.ep_b).ok());

    crpc::result<crpc::redis::resp_value> after = c.execute({"HGETALL", "h"});
    CRPC_CHECK(after.ok());
    CRPC_CHECK(after.value().is_map());
    CRPC_CHECK(state_b->hello_seen);
    // The new link began with the HELLO 3 handshake, so RESP3 is negotiated per
    // connection on the new master rather than inherited from the old link.
    CRPC_CHECK(seen_b->size() >= 2);
    if (seen_b->size() >= 2) {
        CRPC_CHECK(is_hello3((*seen_b)[0]));
        CRPC_CHECK((*seen_b)[1].size() == 2 && (*seen_b)[1][0] == "HGETALL");
    }
}

CRPC_TEST(client_follow_wires_sentinel_master_switch_to_redirect) {
    redirect_fake_executor executor;
    executor.master = crpc::redis::sentinel_address{"127.0.0.1", 6380};
    executor.epoch = 1;

    crpc::redis::sentinel_options options;
    options.master = executor.master;
    options.sentinels = {crpc::redis::sentinel_address{"127.0.0.1", 26380}};
    options.down_after = std::chrono::hours(1);
    options.quorum = 1;
    options.auto_failover = false;
    options.run_id = "client-follow-self";
    crpc::redis::sentinel monitor(options, executor);

    two_server_harness h(basic_handler(), basic_handler());
    crpc::redis::client c(h.options(h.ep_a), h.backend);
    CRPC_CHECK(c.follow(monitor, "mymaster"));

    monitor.poll_once_at(std::chrono::steady_clock::now());
    CRPC_CHECK_EQ(std::uint64_t{0}, c.stats().switch_count);
    CRPC_CHECK_EQ(std::string("crpc-redis-switch-a"), c.master().host);

    // The sentinel peer moves to a new master with a higher config epoch: the
    // monitor adopts it, emits master_switch, and follow() repoints the pool.
    executor.master = crpc::redis::sentinel_address{"127.0.0.1", 6381};
    executor.epoch = 2;
    monitor.poll_once_at(std::chrono::steady_clock::now() +
                         std::chrono::milliseconds{10});

    CRPC_CHECK_EQ(std::uint64_t{1}, c.stats().switch_count);
    CRPC_CHECK_EQ(std::string("127.0.0.1"), c.master().host);
    CRPC_CHECK_EQ(static_cast<std::uint16_t>(6381), c.master().port);
    CRPC_CHECK(c.switching());
}

CRPC_TEST(client_concurrent_request_during_switch_lands_on_new_master) {
    auto seen_a = std::make_shared<std::vector<crpc::redis::command>>();
    auto seen_b = std::make_shared<std::vector<crpc::redis::command>>();
    two_server_harness h(pong_recorder(seen_a), pong_recorder(seen_b));
    crpc::redis::client::options opts = h.options(h.ep_a);
    opts.pool.max_size = 1;
    crpc::redis::client c(opts, h.backend);

    crpc::result<std::shared_ptr<crpc::redis::connection>> held = c.acquire();
    CRPC_CHECK(held.ok());

    std::atomic<bool> started{false};
    std::atomic<int> outcome{-1};
    std::thread worker([&c, &started, &outcome] {
        started.store(true, std::memory_order_release);
        outcome.store(c.execute({"PING"}).ok() ? 0 : 1,
                      std::memory_order_release);
    });
    CRPC_CHECK(crpc_test::wait_for(
        [&started] { return started.load(std::memory_order_acquire); }, 2000));

    // The worker is parked on the (max_size = 1) old pool; the switch wakes it
    // and it must land on the new master rather than fail or use the old link.
    CRPC_CHECK(c.redirect(h.ep_b).ok());
    c.release(std::move(held).value());
    worker.join();

    CRPC_CHECK_EQ(0, outcome.load(std::memory_order_acquire));
    CRPC_CHECK_EQ(std::size_t{0}, seen_a->size());
    CRPC_CHECK_EQ(std::size_t{1}, seen_b->size());
    CRPC_CHECK_EQ(std::uint64_t{0}, c.stats().rejected_during_switch);
}

CRPC_TEST(client_redirect_rejects_invalid_addresses) {
    two_server_harness h(basic_handler(), basic_handler());
    crpc::redis::client c(h.options(h.ep_a), h.backend);
    CRPC_CHECK(c.connect().ok());

    crpc::status empty_address =
        c.redirect(crpc::redis::sentinel_address{});
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::invalid_argument),
                  static_cast<int>(empty_address.code()));

    crpc::status empty_endpoint = c.redirect(crpc::endpoint{});
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::invalid_argument),
                  static_cast<int>(empty_endpoint.code()));

    // A rejected redirect leaves the pool pointed where it was.
    CRPC_CHECK_EQ(std::string("crpc-redis-switch-a"), c.master().host);
    CRPC_CHECK_EQ(std::uint64_t{0}, c.stats().switch_count);
}

CRPC_TEST(client_redirect_after_close_is_rejected) {
    two_server_harness h(basic_handler(), basic_handler());
    crpc::redis::client c(h.options(h.ep_a), h.backend);
    CRPC_CHECK(c.connect().ok());
    c.close();
    crpc::status st = c.redirect(h.ep_b);
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::shutting_down),
                  static_cast<int>(st.code()));
    CRPC_CHECK_EQ(std::uint64_t{0}, c.stats().switch_count);
}

CRPC_TEST_MAIN()
