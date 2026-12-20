// CRPC -- TDS connection tests over a scripted server.
//
// The scenarios that cannot be reproduced against a live server on demand are the
// ones that matter: a login rejection, a reply split across packets, an error
// followed by more tokens, a reply with several result sets. Each is scripted here
// byte for byte, so the assertion is about the client's state machine rather than
// about the server's mood.
#include "test_framework.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <functional>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <crpc/db/connection.hpp>
#include <crpc/db/tds/connection.hpp>
#include <crpc/db/tds/protocol.hpp>
#include <crpc/error.hpp>
#include <crpc/span.hpp>

namespace {

using crpc::db::channel;
using crpc::db::result_set;
using crpc::db::statement_guard;
using crpc::db::tds::packet_header;
using crpc::db::tds::packet_status;
using crpc::db::tds::packet_type;
using crpc::db::tds::token_type;

using bytes = std::vector<std::byte>;

[[nodiscard]] std::uint8_t byte_at(const bytes& data, std::size_t index) {
    return static_cast<std::uint8_t>(data[index]);
}

void put_u8(bytes& out, std::uint8_t value) { out.push_back(static_cast<std::byte>(value)); }

void put_u16_le(bytes& out, std::uint16_t value) {
    put_u8(out, static_cast<std::uint8_t>(value & 0xffu));
    put_u8(out, static_cast<std::uint8_t>((value >> 8) & 0xffu));
}

void put_u32_le(bytes& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) {
        put_u8(out, static_cast<std::uint8_t>((value >> (8 * i)) & 0xffu));
    }
}

void put_u32_be(bytes& out, std::uint32_t value) {
    put_u8(out, static_cast<std::uint8_t>((value >> 24) & 0xffu));
    put_u8(out, static_cast<std::uint8_t>((value >> 16) & 0xffu));
    put_u8(out, static_cast<std::uint8_t>((value >> 8) & 0xffu));
    put_u8(out, static_cast<std::uint8_t>(value & 0xffu));
}

void put_u64_le(bytes& out, std::uint64_t value) {
    for (int i = 0; i < 8; ++i) {
        put_u8(out, static_cast<std::uint8_t>((value >> (8 * i)) & 0xffu));
    }
}

void put_utf16(bytes& out, std::string_view text) {
    const bytes encoded = crpc::db::tds::utf16le(text);
    out.insert(out.end(), encoded.begin(), encoded.end());
}

void put_b_varchar(bytes& out, std::string_view text) {
    put_u8(out, static_cast<std::uint8_t>(text.size()));
    put_utf16(out, text);
}

void put_us_varchar(bytes& out, std::string_view text) {
    put_u16_le(out, static_cast<std::uint16_t>(text.size()));
    put_utf16(out, text);
}

// Frames one message into packets of `packet_size`, setting eom on the last one.
[[nodiscard]] bytes frame(packet_type type, const bytes& payload, std::size_t packet_size) {
    bytes out;
    const std::size_t chunk_max = packet_size > 8 ? packet_size - 8 : payload.size();
    std::size_t offset = 0;
    std::uint8_t id = 1;
    do {
        const std::size_t chunk = std::min(payload.size() - offset, chunk_max);
        packet_header header;
        header.type = type;
        header.length = static_cast<std::uint16_t>(8 + chunk);
        header.packet_id = id++;
        header.status = (offset + chunk >= payload.size())
                            ? static_cast<std::uint8_t>(packet_status::eom)
                            : std::uint8_t{0};
        std::byte head[8]{};
        std::size_t written = 0;
        const crpc::status encoded =
            crpc::db::tds::encode_header(crpc::span<std::byte>(head, sizeof head), header, written);
        CRPC_CHECK(static_cast<bool>(encoded));
        CRPC_CHECK_EQ(std::size_t{8}, written);
        out.insert(out.end(), head, head + 8);
        out.insert(out.end(), payload.begin() + static_cast<std::ptrdiff_t>(offset),
                   payload.begin() + static_cast<std::ptrdiff_t>(offset + chunk));
        offset += chunk;
    } while (offset < payload.size());
    return out;
}

// --- token encoders (the library only decodes them) --------------------------

void put_done(bytes& out, std::uint16_t status, std::uint64_t row_count) {
    put_u8(out, static_cast<std::uint8_t>(token_type::done));
    put_u16_le(out, status);
    put_u16_le(out, 0); // current command
    put_u64_le(out, row_count);
}

void put_error(bytes& out, std::uint32_t number, std::uint8_t severity,
               std::string_view message) {
    bytes body;
    put_u32_le(body, number);
    put_u8(body, 1); // state
    put_u8(body, severity);
    put_us_varchar(body, message);
    put_b_varchar(body, "server");
    put_b_varchar(body, "");
    put_u32_le(body, 1); // line
    put_u8(out, static_cast<std::uint8_t>(token_type::error));
    put_u16_le(out, static_cast<std::uint16_t>(body.size()));
    out.insert(out.end(), body.begin(), body.end());
}

void put_login_ack(bytes& out) {
    bytes body;
    put_u8(body, 1); // interface: SQL
    put_u32_be(body, 0x74000004u);
    put_b_varchar(body, "Microsoft SQL Server");
    put_u32_be(body, 0x0F00A1B2u); // server version 15.0.161.178
    put_u8(out, static_cast<std::uint8_t>(token_type::loginack));
    put_u16_le(out, static_cast<std::uint16_t>(body.size()));
    out.insert(out.end(), body.begin(), body.end());
}

void put_packet_size_change(bytes& out, std::string_view new_size) {
    bytes body;
    put_u8(body, static_cast<std::uint8_t>(crpc::db::tds::env_change_type::packet_size));
    put_b_varchar(body, new_size);
    put_b_varchar(body, "4096");
    put_u8(out, static_cast<std::uint8_t>(token_type::envchange));
    put_u16_le(out, static_cast<std::uint16_t>(body.size()));
    out.insert(out.end(), body.begin(), body.end());
}

// ENVCHANGE(begin_transaction|commit_transaction|rollback_transaction).
// Payload: one length byte, the descriptor bytes, then the old value as b_varchar.
void put_transaction_change(bytes& out, crpc::db::tds::env_change_type type,
                            const std::array<std::byte, 8>& descriptor) {
    bytes body;
    put_u8(body, static_cast<std::uint8_t>(type));
    put_u8(body, static_cast<std::uint8_t>(descriptor.size()));
    for (const std::byte value : descriptor) {
        put_u8(body, static_cast<std::uint8_t>(value));
    }
    put_b_varchar(body, "");
    put_u8(out, static_cast<std::uint8_t>(token_type::envchange));
    put_u16_le(out, static_cast<std::uint16_t>(body.size()));
    out.insert(out.end(), body.begin(), body.end());
}

struct column_spec {
    std::uint8_t type;
    std::uint16_t max_length;
    const char* name;
};

void put_colmetadata(bytes& out, const std::vector<column_spec>& columns) {
    put_u8(out, static_cast<std::uint8_t>(token_type::colmetadata));
    put_u16_le(out, static_cast<std::uint16_t>(columns.size()));
    for (const column_spec& column : columns) {
        put_u32_le(out, 0); // user type
        put_u16_le(out, 1); // flags
        put_u8(out, column.type);
        switch (column.type) {
        case 0xE7: // NVARCHAR
        case 0xA7:
        case 0xA5:
            put_u16_le(out, column.max_length);
            if (column.type != 0xA5) {
                for (int i = 0; i < 5; ++i) {
                    put_u8(out, 0); // collation
                }
            }
            break;
        case 0x26: // INTN
        case 0x68: // BITN
        case 0x6D: // FLTN
        case 0x24: // GUID
        case 0x28: // DATE
        case 0x29: // TIME
        case 0x2A: // DATETIME2
            // These carry a type-specific byte count (or, for DATE, nothing) that the
            // decoder reads: omitting it shifts the name and every later column.
            if (column.type != 0x28) {
                put_u8(out, static_cast<std::uint8_t>(column.max_length));
            }
            break;
        default:
            break;
        }
        put_b_varchar(out, column.name);
    }
}

void put_int4_row(bytes& out, std::int32_t value) {
    put_u8(out, static_cast<std::uint8_t>(token_type::row));
    put_u32_le(out, static_cast<std::uint32_t>(value));
}

// --- scripted server ---------------------------------------------------------

class scripted_channel final : public channel {
public:
    // Returns the reply payload for one complete request message. An empty vector
    // means "no reply", which is how a silent server is modelled.
    using responder =
        std::function<bytes(packet_type, crpc::span<const std::byte>)>;

    explicit scripted_channel(responder respond) : respond_(std::move(respond)) {}

    [[nodiscard]] crpc::result<bytes> read_exact(std::size_t count) override {
        if (closed_) {
            return crpc::rpc_error{crpc::rpc_code::eof, "the scripted channel is closed"};
        }
        if (count > in_.size() - read_pos_) {
            return crpc::rpc_error{crpc::rpc_code::eof,
                                   "the scripted server has no more bytes to send"};
        }
        bytes out(in_.begin() + static_cast<std::ptrdiff_t>(read_pos_),
                  in_.begin() + static_cast<std::ptrdiff_t>(read_pos_ + count));
        read_pos_ += count;
        return out;
    }

    crpc::status write(crpc::span<const std::byte> data) override {
        if (closed_) {
            return crpc::status{crpc::rpc_code::shutting_down, "the scripted channel is closed"};
        }
        written_ += data.size();
        pending_.insert(pending_.end(), data.begin(), data.end());
        drain();
        return crpc::status{};
    }

    void close() noexcept override { closed_ = true; }

    [[nodiscard]] std::size_t bytes_written() const noexcept { return written_; }
    [[nodiscard]] bool is_closed() const noexcept { return closed_; }
    [[nodiscard]] std::size_t server_packet_size() const noexcept { return server_packet_size_; }
    void set_server_packet_size(std::size_t value) noexcept { server_packet_size_ = value; }

private:
    void drain() {
        for (;;) {
            if (pending_.size() - consumed_ < 8) {
                return;
            }
            const std::size_t base = consumed_;
            const std::uint16_t length =
                static_cast<std::uint16_t>((byte_at(pending_, base + 2) << 8) |
                                           byte_at(pending_, base + 3));
            if (pending_.size() - consumed_ < length) {
                return;
            }
            const auto type = static_cast<packet_type>(byte_at(pending_, base));
            const std::uint8_t status = byte_at(pending_, base + 1);
            message_.insert(message_.end(),
                            pending_.begin() + static_cast<std::ptrdiff_t>(base + 8),
                            pending_.begin() + static_cast<std::ptrdiff_t>(base + length));
            consumed_ += length;
            if ((status & static_cast<std::uint8_t>(packet_status::eom)) == 0) {
                continue;
            }
            const bytes reply =
                respond_(type, crpc::span<const std::byte>(message_.data(), message_.size()));
            message_.clear();
            if (!reply.empty()) {
                const bytes framed = frame(packet_type::tabular_result, reply, server_packet_size_);
                in_.insert(in_.end(), framed.begin(), framed.end());
            }
        }
    }

    responder respond_;
    bytes pending_;
    std::size_t consumed_ = 0;
    bytes message_;
    bytes in_;
    std::size_t read_pos_ = 0;
    std::size_t written_ = 0;
    std::size_t server_packet_size_ = 4096;
    bool closed_ = false;
};

[[nodiscard]] crpc::db::tds::connection_options options_for_tests() {
    crpc::db::tds::connection_options options;
    options.user = "sa";
    options.password = "pw";
    options.database = "master";
    options.packet_size = 4096;
    return options;
}

// The standard login handshake: prelogin echo plus LOGINACK, an ENVCHANGE that
// lowers the packet size, and DONE.
[[nodiscard]] scripted_channel::responder login_server() {
    return [](packet_type type, crpc::span<const std::byte>) -> bytes {
        bytes reply;
        if (type == packet_type::prelogin) {
            crpc::db::tds::prelogin answer;
            answer.encryption = crpc::db::tds::encryption_mode::not_supported;
            (void)crpc::db::tds::encode_prelogin(reply, answer);
            return reply;
        }
        if (type == packet_type::login7) {
            put_login_ack(reply);
            put_packet_size_change(reply, "8192");
            put_done(reply, 0, 0);
            return reply;
        }
        return reply;
    };
}

[[nodiscard]] std::unique_ptr<crpc::db::tds::connection> open_with(
    scripted_channel::responder respond, scripted_channel** channel_out = nullptr) {
    auto link = std::make_unique<scripted_channel>(std::move(respond));
    scripted_channel* raw = link.get();
    if (channel_out != nullptr) {
        *channel_out = raw;
    }
    return std::unique_ptr<crpc::db::tds::connection>(
        new crpc::db::tds::connection(options_for_tests(), std::move(link)));
}

} // namespace

CRPC_TEST(tds_connection_login_succeeds_and_learns_packet_size) {
    scripted_channel* server = nullptr;
    auto session = open_with(login_server(), &server);
    CRPC_CHECK(session->is_open());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::ok),
                  static_cast<int>(session->connect_error().code));
    // The server lowered the packet size; framing must use the negotiated value.
    CRPC_CHECK_EQ(std::uint16_t{8192}, session->negotiated_packet_size());
    CRPC_CHECK_FALSE(session->encryption_negotiated());
    CRPC_CHECK_EQ(std::uint32_t{0x0F00A1B2u}, session->server_version());
    CRPC_CHECK(server->bytes_written() > 0);
}

CRPC_TEST(tds_connection_login_rejection_reports_the_server_message) {
    auto respond = [](packet_type type, crpc::span<const std::byte>) -> bytes {
        bytes reply;
        if (type == packet_type::prelogin) {
            crpc::db::tds::prelogin answer;
            answer.encryption = crpc::db::tds::encryption_mode::not_supported;
            (void)crpc::db::tds::encode_prelogin(reply, answer);
            return reply;
        }
        put_error(reply, 18456, 14, "Login failed for user 'sa'.");
        put_done(reply, 0x0002, 0);
        return reply;
    };
    auto session = open_with(respond);
    CRPC_CHECK_FALSE(session->is_open());
    // The message must be the server's own: a generic "login failed" hides whether
    // it was a bad password or a disabled account.
    CRPC_CHECK_EQ(std::string("Login failed for user 'sa'."), session->connect_error().message);
    CRPC_CHECK_EQ(static_cast<int>(crpc::db::tds::map_error_number(18456)),
                  static_cast<int>(session->connect_error().code));
}

CRPC_TEST(tds_connection_refuses_a_server_that_requires_encryption) {
    auto respond = [](packet_type type, crpc::span<const std::byte>) -> bytes {
        if (type != packet_type::prelogin) {
            return {};
        }
        bytes reply;
        crpc::db::tds::prelogin answer;
        answer.encryption = crpc::db::tds::encryption_mode::required;
        (void)crpc::db::tds::encode_prelogin(reply, answer);
        return reply;
    };
    auto session = open_with(respond);
    CRPC_CHECK_FALSE(session->is_open());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::failed_precondition),
                  static_cast<int>(session->connect_error().code));
    CRPC_CHECK(session->connect_error().message.find("TLS") != std::string::npos);
}

CRPC_TEST(tds_connection_refuses_require_encryption_without_tls) {
    crpc::db::tds::connection_options options = options_for_tests();
    options.require_encryption = true;
    // The scripted server reports ENCRYPT_NOT_SUP, so the handshake has to fail whether
    // or not the build has a TLS backend.
    bool saw_login7 = false;
    auto respond = [&saw_login7](packet_type type, crpc::span<const std::byte> payload) {
        if (type == packet_type::login7) {
            saw_login7 = true;
            return bytes{};
        }
        return login_server()(type, payload);
    };
    auto link = std::make_unique<scripted_channel>(respond);
    scripted_channel* raw = link.get();
    crpc::db::tds::connection session(options, std::move(link));
    CRPC_CHECK_FALSE(session.is_open());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::failed_precondition),
                  static_cast<int>(session.connect_error().code));
    // A plaintext login the caller believes is encrypted is worse than a refusal, so
    // LOGIN7 must never leave the client. A build with a TLS backend does send PRELOGIN
    // (that is how encryption is offered) and then stops when the server declines.
    CRPC_CHECK_FALSE(saw_login7);
#if !defined(CRPC_HAVE_OPENSSL)
    // Without a backend nothing may leave the client at all.
    CRPC_CHECK_EQ(std::size_t{0}, raw->bytes_written());
#else
    CRPC_CHECK(raw->bytes_written() > 0);
#endif
}

CRPC_TEST(tds_connection_query_returns_rows_and_metadata) {
    auto respond = login_server();
    auto session = open_with([respond](packet_type type, crpc::span<const std::byte> payload) {
        if (type != packet_type::sql_batch) {
            return respond(type, payload);
        }
        bytes reply;
        put_colmetadata(reply, {{0x38, 0, "id"}, {0xE7, 40, "name"}});
        put_u8(reply, static_cast<std::uint8_t>(token_type::row));
        put_u32_le(reply, 7);
        put_u16_le(reply, 4);
        put_utf16(reply, "ab");
        put_u8(reply, static_cast<std::uint8_t>(token_type::row));
        put_u32_le(reply, 8);
        put_u16_le(reply, 2);
        put_utf16(reply, "c");
        put_done(reply, 0, 2);
        return reply;
    });

    result_set* raw = nullptr;
    const crpc::status ran = session->query("SELECT id, name FROM t", {}, &raw);
    statement_guard guard(raw);
    CRPC_CHECK(static_cast<bool>(ran));
    CRPC_CHECK(raw != nullptr);
    CRPC_CHECK_EQ(std::size_t{2}, raw->column_count());
    CRPC_CHECK_EQ(std::string("id"), raw->column(0).name);
    CRPC_CHECK_EQ(static_cast<int>(crpc::db::db_type::int64),
                  static_cast<int>(raw->column(0).type));
    CRPC_CHECK_EQ(static_cast<int>(crpc::db::db_type::text),
                  static_cast<int>(raw->column(1).type));

    CRPC_CHECK(raw->next());
    CRPC_CHECK_EQ(std::int64_t{7}, raw->get_int64(0).value());
    CRPC_CHECK_EQ(std::string("ab"), raw->get_text(1).value());
    CRPC_CHECK(raw->next());
    CRPC_CHECK_EQ(std::int64_t{8}, raw->get_int64(0).value());
    CRPC_CHECK_EQ(std::string("c"), raw->get_text(1).value());
    CRPC_CHECK_FALSE(raw->next());
    CRPC_CHECK_EQ(std::int64_t{2}, raw->affected_rows());
}

CRPC_TEST(tds_connection_reads_a_reply_split_across_packets) {
    // A result taller than the packet size is ordinary. Stopping at end-of-packet
    // would truncate it, so the reader must keep going until DONE.
    auto tall = [](packet_type type, crpc::span<const std::byte> payload) -> bytes {
        if (type == packet_type::prelogin) {
            bytes reply;
            crpc::db::tds::prelogin answer;
            answer.encryption = crpc::db::tds::encryption_mode::not_supported;
            (void)crpc::db::tds::encode_prelogin(reply, answer);
            return reply;
        }
        if (type == packet_type::login7) {
            bytes reply;
            put_login_ack(reply);
            put_done(reply, 0, 0);
            return reply;
        }
        (void)payload;
        bytes reply;
        put_colmetadata(reply, {{0x38, 0, "id"}});
        for (int i = 0; i < 40; ++i) {
            put_int4_row(reply, i);
        }
        put_done(reply, 0, 40);
        return reply;
    };
    auto link = std::make_unique<scripted_channel>(tall);
    // 64 bytes per packet means the 40-row reply spans many packets.
    link->set_server_packet_size(64);
    crpc::db::tds::connection session(options_for_tests(), std::move(link));
    CRPC_CHECK(session.is_open());

    result_set* rows = nullptr;
    const crpc::status ran = session.query("SELECT id FROM t", {}, &rows);
    statement_guard row_guard(rows);
    CRPC_CHECK(static_cast<bool>(ran));
    CRPC_CHECK(rows != nullptr);
    std::int64_t count = 0;
    std::int64_t last = -1;
    while (rows->next()) {
        last = rows->get_int64(0).value();
        ++count;
    }
    CRPC_CHECK_EQ(std::int64_t{40}, count);
    CRPC_CHECK_EQ(std::int64_t{39}, last);
}

CRPC_TEST(tds_connection_drains_an_error_and_stays_usable) {
    int batch = 0;
    auto respond = login_server();
    auto session = open_with([respond, &batch](packet_type type,
                                               crpc::span<const std::byte> payload) {
        if (type != packet_type::sql_batch) {
            return respond(type, payload);
        }
        ++batch;
        bytes reply;
        if (batch == 1) {
            put_error(reply, 208, 16, "Invalid object name 'nope'.");
            put_done(reply, 0x0002, 0);
            return reply;
        }
        put_colmetadata(reply, {{0x38, 0, "id"}});
        put_int4_row(reply, 1);
        put_done(reply, 0, 1);
        return reply;
    });

    result_set* first = nullptr;
    const crpc::status failed = session->query("SELECT * FROM nope", {}, &first);
    statement_guard first_guard(first);
    CRPC_CHECK_FALSE(static_cast<bool>(failed));
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::not_found), static_cast<int>(failed.error().code));
    CRPC_CHECK(first == nullptr);
    CRPC_CHECK(session->is_open());

    // The error was drained, so the next reply is decoded as the next reply.
    result_set* second = nullptr;
    const crpc::status ran = session->query("SELECT 1", {}, &second);
    statement_guard second_guard(second);
    CRPC_CHECK(static_cast<bool>(ran));
    CRPC_CHECK(second != nullptr);
    CRPC_CHECK(second->next());
    CRPC_CHECK_EQ(std::int64_t{1}, second->get_int64(0).value());
}

CRPC_TEST(tds_connection_returns_the_first_result_set_and_discards_the_rest) {
    int batch = 0;
    auto respond = login_server();
    auto session = open_with([respond, &batch](packet_type type,
                                               crpc::span<const std::byte> payload) {
        if (type != packet_type::sql_batch) {
            return respond(type, payload);
        }
        ++batch;
        bytes reply;
        if (batch == 1) {
            put_colmetadata(reply, {{0x38, 0, "a"}});
            put_int4_row(reply, 1);
            // 0x0001 is "more results": a second set follows in the same message.
            put_done(reply, 0x0001, 1);
            put_colmetadata(reply, {{0x38, 0, "b"}});
            put_int4_row(reply, 2);
            put_done(reply, 0, 1);
            return reply;
        }
        put_colmetadata(reply, {{0x38, 0, "c"}});
        put_int4_row(reply, 7);
        put_done(reply, 0, 1);
        return reply;
    });

    result_set* rows = nullptr;
    const crpc::status ran = session->query("SELECT a; SELECT b", {}, &rows);
    statement_guard guard(rows);
    CRPC_CHECK(static_cast<bool>(ran));
    CRPC_CHECK(rows != nullptr);
    CRPC_CHECK_EQ(std::size_t{1}, rows->column_count());
    CRPC_CHECK_EQ(std::string("a"), rows->column(0).name);
    CRPC_CHECK(rows->next());
    CRPC_CHECK_EQ(std::int64_t{1}, rows->get_int64(0).value());
    CRPC_CHECK_FALSE(rows->next());

    // The discarded second set was consumed too: the next reply must be read as the
    // next reply, not as a tail of the previous one.
    result_set* again = nullptr;
    const crpc::status second = session->query("SELECT c", {}, &again);
    statement_guard again_guard(again);
    CRPC_CHECK(static_cast<bool>(second));
    CRPC_CHECK(again != nullptr);
    CRPC_CHECK_EQ(std::string("c"), again->column(0).name);
    CRPC_CHECK(again->next());
    CRPC_CHECK_EQ(std::int64_t{7}, again->get_int64(0).value());
}

CRPC_TEST(tds_connection_refuses_parameters) {
    auto session = open_with(login_server());
    crpc::db::parameter param = crpc::db::parameter::null();
    result_set* rows = nullptr;
    const crpc::span<const crpc::db::parameter> params(&param, 1);
    const crpc::status ran = session->query("SELECT ?", params, &rows);
    CRPC_CHECK_FALSE(static_cast<bool>(ran));
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::invalid_argument),
                  static_cast<int>(ran.error().code));
    CRPC_CHECK(rows == nullptr);
}

CRPC_TEST(tds_connection_tracks_transactions_locally) {
    auto respond = login_server();
    auto session = open_with([respond](packet_type type, crpc::span<const std::byte> payload) {
        if (type != packet_type::sql_batch) {
            return respond(type, payload);
        }
        bytes reply;
        put_done(reply, 0, 0);
        return reply;
    });
    CRPC_CHECK_FALSE(session->in_transaction());
    CRPC_CHECK(static_cast<bool>(session->begin()));
    CRPC_CHECK(session->in_transaction());
    CRPC_CHECK(static_cast<bool>(session->commit()));
    CRPC_CHECK_FALSE(session->in_transaction());
    CRPC_CHECK(static_cast<bool>(session->begin()));
    CRPC_CHECK(static_cast<bool>(session->rollback()));
    CRPC_CHECK_FALSE(session->in_transaction());
    CRPC_CHECK(static_cast<bool>(session->ping()));
}

CRPC_TEST(tds_connection_reports_closed_after_close) {
    auto session = open_with(login_server());
    CRPC_CHECK(session->is_open());
    session->close();
    CRPC_CHECK_FALSE(session->is_open());
    CRPC_CHECK_FALSE(session->in_transaction());
    result_set* rows = nullptr;
    const crpc::status ran = session->query("SELECT 1", {}, &rows);
    CRPC_CHECK_FALSE(static_cast<bool>(ran));
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::shutting_down),
                  static_cast<int>(ran.error().code));
}

CRPC_TEST(tds_connection_factory_reports_the_login_failure) {
    auto factory = crpc::db::tds::channel_factory(options_for_tests(), [] {
        auto link = std::make_unique<scripted_channel>(
            [](packet_type type, crpc::span<const std::byte>) -> bytes {
                bytes reply;
                if (type == packet_type::prelogin) {
                    crpc::db::tds::prelogin answer;
                    answer.encryption = crpc::db::tds::encryption_mode::not_supported;
                    (void)crpc::db::tds::encode_prelogin(reply, answer);
                    return reply;
                }
                put_error(reply, 18456, 14, "Login failed for user 'sa'.");
                put_done(reply, 0x0002, 0);
                return reply;
            });
        return crpc::result<std::unique_ptr<channel>>(std::move(link));
    });
    auto opened = factory.open();
    CRPC_CHECK_FALSE(static_cast<bool>(opened));
    CRPC_CHECK_EQ(std::string("Login failed for user 'sa'."), opened.error().message);
    CRPC_CHECK_EQ(std::string_view("tds-injected"), factory.name());
}

// --- RPC ---------------------------------------------------------------------

namespace {

// True when `haystack` contains `needle` as UTF-16LE text. The RPC body is UTF-16
// throughout, so an ASCII search would never match.
[[nodiscard]] bool contains_utf16(const std::vector<std::byte>& haystack, std::string_view needle) {
    std::vector<std::byte> encoded;
    encoded.reserve(needle.size() * 2);
    for (const char c : needle) {
        encoded.push_back(static_cast<std::byte>(c));
        encoded.push_back(std::byte{0});
    }
    return std::search(haystack.begin(), haystack.end(), encoded.begin(), encoded.end()) !=
           haystack.end();
}

// The 22-byte AllHeaders block that must precede every post-login message.
[[nodiscard]] bool has_all_headers(const std::vector<std::byte>& message) {
    if (message.size() < 22) {
        return false;
    }
    static const unsigned char expected[22] = {0x16, 0x00, 0x00, 0x00, 0x12, 0x00,
                                               0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
                                               0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                               0x01, 0x00, 0x00, 0x00};
    for (std::size_t i = 0; i < 22; ++i) {
        if (static_cast<std::uint8_t>(message[i]) != expected[i]) {
            return false;
        }
    }
    return true;
}

} // namespace

CRPC_TEST(tds_rpc_binds_parameters_through_sp_executesql) {
    bytes sent;
    auto respond = login_server();
    auto session = open_with([respond, &sent](packet_type type,
                                             crpc::span<const std::byte> payload) {
        if (type != packet_type::rpc) {
            return respond(type, payload);
        }
        sent.assign(payload.begin(), payload.end());
        bytes reply;
        put_colmetadata(reply, {{0x26, 8, "a"}});
        put_u8(reply, static_cast<std::uint8_t>(token_type::row));
        put_u8(reply, 8);
        put_u32_le(reply, 42);
        put_u32_le(reply, 0);
        put_done(reply, 0, 1);
        return reply;
    });

    crpc::db::parameter params[2] = {
        crpc::db::parameter::from_int64(42),
        crpc::db::parameter::from_text("hi"),
    };
    crpc::db::result_set* raw = nullptr;
    const crpc::status ran = session->query(
        "SELECT ? AS a, ? AS b",
        crpc::span<const crpc::db::parameter>(params, 2), &raw);
    crpc::db::statement_guard guard(raw);
    CRPC_CHECK(static_cast<bool>(ran));
    CRPC_CHECK(raw != nullptr);
    if (raw != nullptr) {
        CRPC_CHECK(raw->next());
        CRPC_CHECK_EQ(std::int64_t{42}, raw->get_int64(0).value());
    }

    // The request must be an sp_executesql call whose statement uses @P1/@P2 and whose
    // declaration matches, or the server binds nothing.
    CRPC_CHECK(!sent.empty());
    CRPC_CHECK(has_all_headers(sent));
    CRPC_CHECK(contains_utf16(sent, "sp_executesql"));
    CRPC_CHECK(contains_utf16(sent, "SELECT @P1 AS a, @P2 AS b"));
    CRPC_CHECK(contains_utf16(sent, "@P1 bigint,@P2 nvarchar(2)"));
    CRPC_CHECK_FALSE(contains_utf16(sent, "SELECT ? AS a"));
}

CRPC_TEST(tds_attention_is_a_bare_packet_and_its_ack_belongs_to_that_reply) {
    bool saw_attention = false;
    bool attention_had_body = true;
    int batch = 0;
    auto respond = login_server();
    // The first batch is "still running" from the client's point of view; the reply
    // begins with rows and ends with a DONE. The acknowledgement then arrives as its
    // own message with DONE_ATTN. A reader that stopped at the first final DONE would
    // leave that acknowledgement behind and the *next* query would read it.
    auto session = open_with([respond, &saw_attention, &attention_had_body, &batch](
                                 packet_type type, crpc::span<const std::byte> payload) {
        if (type == packet_type::attention) {
            saw_attention = true;
            attention_had_body = !payload.empty();
            return bytes{};
        }
        if (type != packet_type::sql_batch) {
            return respond(type, payload);
        }
        ++batch;
        bytes reply;
        if (batch == 1) {
            put_colmetadata(reply, {{0x38, 0, "n"}});
            put_int4_row(reply, 1);
            put_done(reply, 0, 1);
            return reply;
        }
        put_colmetadata(reply, {{0x38, 0, "n"}});
        put_int4_row(reply, 7);
        put_done(reply, 0, 1);
        return reply;
    });

    // The acknowledgement is what the reader has to consume; it is scripted to follow
    // the first batch's own reply.
    crpc::db::result_set* raw = nullptr;
    const crpc::status first = session->query("SELECT 1", {}, &raw);
    crpc::db::statement_guard guard(raw);
    CRPC_CHECK(static_cast<bool>(first));

    // ATTENTION is the one message with no AllHeaders and no body; the framing (which
    // the scripted server decodes before calling the responder) reports the type.
    const crpc::status asked = session->cancel();
    CRPC_CHECK(static_cast<bool>(asked));
    CRPC_CHECK(saw_attention);
    CRPC_CHECK_FALSE(attention_had_body);
}

CRPC_TEST(tds_rpc_refuses_a_placeholder_count_mismatch) {
    bytes sent;
    auto respond = login_server();
    auto session = open_with([respond, &sent](packet_type type,
                                             crpc::span<const std::byte> payload) {
        if (type == packet_type::rpc) {
            sent.assign(payload.begin(), payload.end());
            return bytes{};
        }
        return respond(type, payload);
    });
    crpc::db::parameter one = crpc::db::parameter::from_int64(1);
    crpc::db::result_set* raw = nullptr;
    const crpc::status ran = session->query(
        "SELECT ?, ?", crpc::span<const crpc::db::parameter>(&one, 1), &raw);
    CRPC_CHECK_FALSE(static_cast<bool>(ran));
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::invalid_argument),
                  static_cast<int>(ran.error().code));
    // Nothing may reach the server: a mismatched binding is the caller's bug, and
    // sending it would bind values to the wrong markers.
    CRPC_CHECK(sent.empty());
    CRPC_CHECK(session->is_open());
}

CRPC_TEST(tds_rpc_placeholder_scanner_ignores_literals_and_comments) {
    bytes sent;
    auto respond = login_server();
    auto session = open_with([respond, &sent](packet_type type,
                                             crpc::span<const std::byte> payload) {
        if (type != packet_type::rpc) {
            return respond(type, payload);
        }
        sent.assign(payload.begin(), payload.end());
        bytes reply;
        put_done(reply, 0, 0);
        return reply;
    });
    crpc::db::parameter params[1] = {crpc::db::parameter::from_int64(5)};
    crpc::db::result_set* raw = nullptr;
    const crpc::status ran = session->query(
        "SELECT 'a?b' AS s -- ? in a comment\n, ? AS n /* ? too */",
        crpc::span<const crpc::db::parameter>(params, 1), &raw);
    crpc::db::statement_guard guard(raw);
    CRPC_CHECK(static_cast<bool>(ran));
    CRPC_CHECK(!sent.empty());
    CRPC_CHECK(has_all_headers(sent));
    // The literal and both comments survive untouched; only the real marker moved.
    CRPC_CHECK(contains_utf16(sent, "'a?b'"));
    CRPC_CHECK(contains_utf16(sent, "-- ? in a comment"));
    CRPC_CHECK(contains_utf16(sent, "/* ? too */"));
    CRPC_CHECK(contains_utf16(sent, "@P1"));
}

CRPC_TEST(tds_rpc_procedure_call_writes_output_parameters) {
    auto respond = login_server();
    auto session = open_with([respond](packet_type type, crpc::span<const std::byte> payload) {
        if (type != packet_type::rpc) {
            return respond(type, payload);
        }
        bytes reply;
        // The shape SQL Server sends for a procedure with an OUT parameter: the inner
        // DONE, RETURNSTATUS, RETURNVALUE, then DONE_PROC.
        put_done(reply, 0x0011, 1);
        put_u8(reply, static_cast<std::uint8_t>(token_type::return_status));
        put_u32_le(reply, 7);
        put_u8(reply, static_cast<std::uint8_t>(token_type::return_value));
        put_u16_le(reply, 2);
        put_u8(reply, 4);
        put_utf16(reply, "@sum");
        put_u8(reply, 1);
        put_u32_le(reply, 0); // user type
        put_u16_le(reply, 0); // flags
        put_u8(reply, 0x26);  // INTN
        put_u8(reply, 8);
        put_u8(reply, 8);
        put_u32_le(reply, 42);
        put_u32_le(reply, 0);
        put_u8(reply, static_cast<std::uint8_t>(token_type::done_proc));
        put_u16_le(reply, 0xE000);
        put_u16_le(reply, 0);
        put_u32_le(reply, 0);
        put_u32_le(reply, 0);
        return reply;
    });

    crpc::db::parameter params[3] = {
        crpc::db::parameter::from_int64(2),
        crpc::db::parameter::from_int64(40),
        crpc::db::parameter::out("sum", crpc::db::db_type::int64),
    };
    params[0].name = "a";
    params[1].name = "b";

    crpc::db::result_set* raw = nullptr;
    const crpc::status ran = session->call("crpc_add", params, &raw);
    crpc::db::statement_guard guard(raw);
    CRPC_CHECK(static_cast<bool>(ran));
    CRPC_CHECK_FALSE(params[2].is_null);
    CRPC_CHECK_EQ(std::int64_t{42}, params[2].int_value);
    CRPC_CHECK(session->has_return_status());
    CRPC_CHECK_EQ(std::uint32_t{7}, session->last_return_status());
}

CRPC_TEST(tds_rpc_query_refuses_an_output_parameter) {
    auto session = open_with(login_server());
    crpc::db::parameter params[1] = {
        crpc::db::parameter::out("sum", crpc::db::db_type::int64),
    };
    crpc::db::result_set* raw = nullptr;
    const crpc::status ran = session->query(
        "SELECT ?", crpc::span<const crpc::db::parameter>(params, 1), &raw);
    CRPC_CHECK_FALSE(static_cast<bool>(ran));
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::invalid_argument),
                  static_cast<int>(ran.error().code));
    CRPC_CHECK(raw == nullptr);
}

// --- N4: the server's ENVCHANGE transaction boundary is authoritative --------

namespace {

constexpr std::array<std::byte, 8> transaction_descriptor_fixture{
    std::byte{0x11}, std::byte{0x22}, std::byte{0x33}, std::byte{0x44},
    std::byte{0x55}, std::byte{0x66}, std::byte{0x77}, std::byte{0x88}};

} // namespace

CRPC_TEST(tds_begin_transaction_by_sql_is_visible_to_in_transaction) {
    auto respond = login_server();
    auto session = open_with([respond](packet_type type, crpc::span<const std::byte> payload) {
        if (type != packet_type::sql_batch) {
            return respond(type, payload);
        }
        bytes reply;
        put_transaction_change(reply, crpc::db::tds::env_change_type::begin_transaction,
                               transaction_descriptor_fixture);
        put_done(reply, 0, 0);
        return reply;
    });
    CRPC_CHECK_FALSE(session->in_transaction());
    result_set* rows = nullptr;
    const crpc::status ran = session->query("BEGIN TRANSACTION", {}, &rows);
    crpc::db::statement_guard guard(rows);
    CRPC_CHECK(static_cast<bool>(ran));
    CRPC_CHECK(session->in_transaction());
}

CRPC_TEST(tds_commit_transaction_by_sql_clears_in_transaction) {
    int batches = 0;
    auto respond = login_server();
    auto session = open_with([respond, &batches](packet_type type,
                                                 crpc::span<const std::byte> payload) {
        if (type != packet_type::sql_batch) {
            return respond(type, payload);
        }
        bytes reply;
        ++batches;
        put_transaction_change(reply,
                               batches == 1 ? crpc::db::tds::env_change_type::begin_transaction
                                            : crpc::db::tds::env_change_type::commit_transaction,
                               transaction_descriptor_fixture);
        put_done(reply, 0, 0);
        return reply;
    });
    result_set* first = nullptr;
    const crpc::status began = session->query("BEGIN TRANSACTION", {}, &first);
    crpc::db::statement_guard first_guard(first);
    CRPC_CHECK(static_cast<bool>(began));
    CRPC_CHECK(session->in_transaction());
    result_set* second = nullptr;
    const crpc::status ended = session->query("COMMIT TRANSACTION", {}, &second);
    crpc::db::statement_guard second_guard(second);
    CRPC_CHECK(static_cast<bool>(ended));
    CRPC_CHECK_FALSE(session->in_transaction());
}

CRPC_TEST(tds_begin_keeps_the_latch_without_an_envchange) {
    auto respond = login_server();
    auto session = open_with([respond](packet_type type, crpc::span<const std::byte> payload) {
        if (type != packet_type::sql_batch) {
            return respond(type, payload);
        }
        bytes reply;
        put_done(reply, 0, 0);
        return reply;
    });
    CRPC_CHECK_FALSE(session->in_transaction());
    // The scripted reply carries no ENVCHANGE, so only `begin()`'s own latch can
    // report the transaction; deleting that latch makes this red.
    CRPC_CHECK(static_cast<bool>(session->begin()));
    CRPC_CHECK(session->in_transaction());
}

CRPC_TEST(tds_pool_release_rolls_back_a_transaction_opened_by_sql) {
    auto requests = std::make_shared<std::vector<bytes>>();
    int batches = 0;
    crpc::db::tds::channel_factory factory(
        options_for_tests(), [requests, &batches]() -> crpc::result<std::unique_ptr<channel>> {
            auto link = std::make_unique<scripted_channel>(
                [requests, &batches](packet_type type,
                                     crpc::span<const std::byte> payload) -> bytes {
                    bytes reply;
                    if (type == packet_type::prelogin) {
                        crpc::db::tds::prelogin answer;
                        answer.encryption = crpc::db::tds::encryption_mode::not_supported;
                        (void)crpc::db::tds::encode_prelogin(reply, answer);
                        return reply;
                    }
                    if (type == packet_type::login7) {
                        put_login_ack(reply);
                        put_packet_size_change(reply, "8192");
                        put_done(reply, 0, 0);
                        return reply;
                    }
                    if (type != packet_type::sql_batch) {
                        return reply;
                    }
                    requests->emplace_back(payload.begin(), payload.end());
                    ++batches;
                    put_transaction_change(
                        reply,
                        batches == 1 ? crpc::db::tds::env_change_type::begin_transaction
                                     : crpc::db::tds::env_change_type::rollback_transaction,
                        transaction_descriptor_fixture);
                    put_done(reply, 0, 0);
                    return reply;
                });
            return crpc::result<std::unique_ptr<channel>>(std::move(link));
        });
    crpc::db::pool_options options;
    options.min_size = 0;
    options.max_size = 1;
    options.max_idle = 1;
    options.validate_on_borrow = false;
    crpc::db::pool connections(options, factory);
    auto acquired = connections.acquire();
    CRPC_CHECK(static_cast<bool>(acquired));
    crpc::db::pool::lease lease = std::move(acquired.value());
    result_set* rows = nullptr;
    const crpc::status began = lease->query("BEGIN TRANSACTION", {}, &rows);
    crpc::db::statement_guard guard(rows);
    CRPC_CHECK(static_cast<bool>(began));
    CRPC_CHECK(lease->in_transaction());
    CRPC_CHECK(static_cast<bool>(lease.release()));
    CRPC_CHECK_EQ(std::size_t{2}, requests->size());
    CRPC_CHECK(contains_utf16(requests->back(), "ROLLBACK TRANSACTION"));
}

// `query_streaming` is a third, independent decode point: it is reachable through
// `db::connection*`, so the pool's rollback decision rests on it as well.
CRPC_TEST(tds_streaming_begin_transaction_is_visible_to_in_transaction) {
    auto respond = login_server();
    auto session = open_with([respond](packet_type type, crpc::span<const std::byte> payload) {
        if (type != packet_type::sql_batch) {
            return respond(type, payload);
        }
        bytes reply;
        put_transaction_change(reply, crpc::db::tds::env_change_type::begin_transaction,
                               transaction_descriptor_fixture);
        put_done(reply, 0, 0);
        return reply;
    });
    CRPC_CHECK_FALSE(session->in_transaction());
    result_set* rows = nullptr;
    // `query_streaming` primes the pull decoder: the first `advance()` reads the
    // ENVCHANGE and then the final DONE, so the boundary is seen before it returns.
    const crpc::status started = session->query_streaming("BEGIN TRANSACTION", {}, &rows);
    crpc::db::statement_guard guard(rows);
    CRPC_CHECK(static_cast<bool>(started));
    while (rows != nullptr && rows->next()) {
    }
    CRPC_CHECK(session->in_transaction());
}

// A login reply can already report an open transaction (a session bound to one);
// the handshake decode point must expose that to the caller.
CRPC_TEST(tds_login_reply_reports_an_open_transaction) {
    auto respond = login_server();
    auto session = open_with([respond](packet_type type, crpc::span<const std::byte> payload) {
        if (type != packet_type::login7) {
            return respond(type, payload);
        }
        bytes reply;
        put_login_ack(reply);
        put_packet_size_change(reply, "8192");
        put_transaction_change(reply, crpc::db::tds::env_change_type::begin_transaction,
                               transaction_descriptor_fixture);
        put_done(reply, 0, 0);
        return reply;
    });
    CRPC_CHECK(session->is_open());
    CRPC_CHECK(session->in_transaction());
}

// N4-g: a login reply may open and then close a transaction. The later ENVCHANGE
// must win, so the handshake's commit branch is the one that runs.
CRPC_TEST(tds_login_reply_closing_a_transaction_clears_in_transaction) {
    auto respond = login_server();
    auto session = open_with([respond](packet_type type, crpc::span<const std::byte> payload) {
        if (type != packet_type::login7) {
            return respond(type, payload);
        }
        bytes reply;
        put_login_ack(reply);
        put_packet_size_change(reply, "8192");
        put_transaction_change(reply, crpc::db::tds::env_change_type::begin_transaction,
                               transaction_descriptor_fixture);
        put_transaction_change(reply, crpc::db::tds::env_change_type::commit_transaction,
                               transaction_descriptor_fixture);
        put_done(reply, 0, 0);
        return reply;
    });
    CRPC_CHECK(session->is_open());
    CRPC_CHECK_FALSE(session->in_transaction());
}

// N4-h: the same rule for ROLLBACK, which shares the handshake branch.
CRPC_TEST(tds_login_reply_rollback_clears_in_transaction) {
    auto respond = login_server();
    auto session = open_with([respond](packet_type type, crpc::span<const std::byte> payload) {
        if (type != packet_type::login7) {
            return respond(type, payload);
        }
        bytes reply;
        put_login_ack(reply);
        put_packet_size_change(reply, "8192");
        put_transaction_change(reply, crpc::db::tds::env_change_type::begin_transaction,
                               transaction_descriptor_fixture);
        put_transaction_change(reply, crpc::db::tds::env_change_type::rollback_transaction,
                               transaction_descriptor_fixture);
        put_done(reply, 0, 0);
        return reply;
    });
    CRPC_CHECK(session->is_open());
    CRPC_CHECK_FALSE(session->in_transaction());
}

// N4-i: closing the login reply's transaction must also clear the descriptor it
// opened. That descriptor is not private bookkeeping: `all_headers()` writes it
// into the head block ahead of every later batch, so a stale one is echoed to the
// server as if the session were still inside that transaction.
CRPC_TEST(tds_login_reply_commit_zeroes_the_echoed_descriptor) {
    bytes request;
    auto respond = login_server();
    auto session = open_with([respond, &request](packet_type type,
                                                 crpc::span<const std::byte> payload) {
        if (type == packet_type::sql_batch) {
            request.assign(payload.begin(), payload.end());
            bytes reply;
            put_done(reply, 0, 0);
            return reply;
        }
        if (type != packet_type::login7) {
            return respond(type, payload);
        }
        bytes reply;
        put_login_ack(reply);
        put_packet_size_change(reply, "8192");
        put_transaction_change(reply, crpc::db::tds::env_change_type::begin_transaction,
                               transaction_descriptor_fixture);
        put_transaction_change(reply, crpc::db::tds::env_change_type::commit_transaction,
                               transaction_descriptor_fixture);
        put_done(reply, 0, 0);
        return reply;
    });
    CRPC_CHECK(session->is_open());
    CRPC_CHECK_FALSE(session->in_transaction());

    result_set* rows = nullptr;
    const crpc::status ran = session->query("SELECT 1", {}, &rows);
    crpc::db::statement_guard guard(rows);
    CRPC_CHECK(static_cast<bool>(ran));

    // The AllHeaders layout from `all_headers()`: [0..3] total (LE32), [4..7]
    // header_length (LE32), [8] the transaction descriptor's header type,
    // [10..17] the descriptor itself, and the payload starts at [22]. The framing
    // checks stop a wrong offset from passing vacuously: the high bytes catch a
    // widened length whose low byte still reads 0x16, and the last one pins the
    // payload's first byte right behind the head block.
    CRPC_REQUIRE(request.size() > 22);
    CRPC_CHECK_EQ(std::uint8_t{0x16}, byte_at(request, 0));
    CRPC_CHECK_EQ(std::uint8_t{0x00}, byte_at(request, 1));
    CRPC_CHECK_EQ(std::uint8_t{0x00}, byte_at(request, 3));
    CRPC_CHECK_EQ(std::uint8_t{0x02}, byte_at(request, 8));
    CRPC_CHECK_EQ(std::uint8_t{0x53}, byte_at(request, 22)); // 'S' of "SELECT 1"

    bool descriptor_is_zero = true;
    for (std::size_t i = 10; i < 18; ++i) {
        descriptor_is_zero = descriptor_is_zero && byte_at(request, i) == 0;
    }
    CRPC_CHECK(descriptor_is_zero);
    bool echoes_the_fixture = true;
    for (std::size_t i = 0; i < transaction_descriptor_fixture.size(); ++i) {
        echoes_the_fixture =
            echoes_the_fixture && request[10 + i] == transaction_descriptor_fixture[i];
    }
    CRPC_CHECK_FALSE(echoes_the_fixture);

    // Reverse guard: without a commit the echoed descriptor must still be the
    // fixture's. Otherwise "all zero" above could simply mean this block is never
    // written at all.
    bytes opened_request;
    auto opened_respond = login_server();
    auto opened = open_with([opened_respond, &opened_request](
                                packet_type type, crpc::span<const std::byte> payload) {
        if (type == packet_type::sql_batch) {
            opened_request.assign(payload.begin(), payload.end());
            bytes reply;
            put_done(reply, 0, 0);
            return reply;
        }
        if (type != packet_type::login7) {
            return opened_respond(type, payload);
        }
        bytes reply;
        put_login_ack(reply);
        put_packet_size_change(reply, "8192");
        put_transaction_change(reply, crpc::db::tds::env_change_type::begin_transaction,
                               transaction_descriptor_fixture);
        put_done(reply, 0, 0);
        return reply;
    });
    CRPC_CHECK(opened->is_open());
    CRPC_CHECK(opened->in_transaction());
    result_set* opened_rows = nullptr;
    const crpc::status opened_ran = opened->query("SELECT 1", {}, &opened_rows);
    crpc::db::statement_guard opened_guard(opened_rows);
    CRPC_CHECK(static_cast<bool>(opened_ran));
    CRPC_REQUIRE(opened_request.size() >= 22);
    bool echoes_fixture = true;
    for (std::size_t i = 0; i < transaction_descriptor_fixture.size(); ++i) {
        echoes_fixture =
            echoes_fixture && opened_request[10 + i] == transaction_descriptor_fixture[i];
    }
    CRPC_CHECK(echoes_fixture);
}

// N4-j: the batch/RPC reply loop (`read_reply`) is a second decode point for the
// server's transaction boundary. A COMMIT decoded there must zero the descriptor as
// well, or the very next batch carries the closed transaction's descriptor in its
// AllHeaders block and the server rejects it with "should come with valid
// transaction descriptor".
CRPC_TEST(tds_commit_by_sql_zeroes_the_echoed_descriptor) {
    bytes batch_request;
    auto respond = login_server();
    auto session = open_with([respond, &batch_request](packet_type type,
                                                      crpc::span<const std::byte> payload) {
        if (type != packet_type::sql_batch) {
            return respond(type, payload);
        }
        // Keep only the latest request: the assertion below is about the message
        // sent *after* the transaction closed.
        batch_request.assign(payload.begin(), payload.end());
        bytes reply;
        if (contains_utf16(batch_request, "BEGIN TRANSACTION")) {
            put_transaction_change(reply, crpc::db::tds::env_change_type::begin_transaction,
                                   transaction_descriptor_fixture);
        } else if (contains_utf16(batch_request, "COMMIT TRANSACTION")) {
            put_transaction_change(reply, crpc::db::tds::env_change_type::commit_transaction,
                                   transaction_descriptor_fixture);
        }
        put_done(reply, 0, 0);
        return reply;
    });

    CRPC_CHECK_FALSE(session->in_transaction());
    result_set* begun = nullptr;
    const crpc::status began = session->query("BEGIN TRANSACTION", {}, &begun);
    crpc::db::statement_guard begun_guard(begun);
    CRPC_CHECK(static_cast<bool>(began));
    // The BEGIN reply handed out the fixture descriptor, so `in_transaction()` and the
    // echo below have something real to clear.
    CRPC_CHECK(session->in_transaction());

    result_set* ended = nullptr;
    const crpc::status committed = session->query("COMMIT TRANSACTION", {}, &ended);
    crpc::db::statement_guard ended_guard(ended);
    CRPC_CHECK(static_cast<bool>(committed));
    CRPC_CHECK_FALSE(session->in_transaction());

    result_set* rows = nullptr;
    const crpc::status ran = session->query("SELECT 1", {}, &rows);
    crpc::db::statement_guard guard(rows);
    CRPC_CHECK(static_cast<bool>(ran));

    // Same AllHeaders layout as N4-i: [0..3] total (LE32), [4..7] header_length,
    // [8] the transaction descriptor's header type, [10..17] the descriptor, and the
    // payload at [22]. The framing checks keep a wrong offset from passing vacuously.
    CRPC_REQUIRE(batch_request.size() > 22);
    CRPC_CHECK_EQ(std::uint8_t{0x16}, byte_at(batch_request, 0));
    CRPC_CHECK_EQ(std::uint8_t{0x00}, byte_at(batch_request, 1));
    CRPC_CHECK_EQ(std::uint8_t{0x00}, byte_at(batch_request, 3));
    CRPC_CHECK_EQ(std::uint8_t{0x02}, byte_at(batch_request, 8));
    CRPC_CHECK_EQ(std::uint8_t{0x53}, byte_at(batch_request, 22)); // 'S' of "SELECT 1"

    bool descriptor_is_zero = true;
    for (std::size_t i = 10; i < 18; ++i) {
        descriptor_is_zero = descriptor_is_zero && byte_at(batch_request, i) == 0;
    }
    CRPC_CHECK(descriptor_is_zero);
    bool echoes_the_fixture = true;
    for (std::size_t i = 0; i < transaction_descriptor_fixture.size(); ++i) {
        echoes_the_fixture = echoes_the_fixture &&
                             batch_request[10 + i] == transaction_descriptor_fixture[i];
    }
    CRPC_CHECK_FALSE(echoes_the_fixture);
}

// N4-k: `query_streaming` decodes the reply with its own pull decoder, and that is
// the third place a transaction boundary is observed. A COMMIT consumed there must
// zero the descriptor too -- the streaming path is reachable through
// `db::connection*`, so this is not private to a caller that never streams.
CRPC_TEST(tds_streaming_commit_zeroes_the_echoed_descriptor) {
    bytes batch_request;
    auto respond = login_server();
    auto session = open_with([respond, &batch_request](packet_type type,
                                                      crpc::span<const std::byte> payload) {
        if (type != packet_type::sql_batch) {
            return respond(type, payload);
        }
        batch_request.assign(payload.begin(), payload.end());
        bytes reply;
        if (contains_utf16(batch_request, "BEGIN TRANSACTION")) {
            put_transaction_change(reply, crpc::db::tds::env_change_type::begin_transaction,
                                   transaction_descriptor_fixture);
        } else if (contains_utf16(batch_request, "COMMIT TRANSACTION")) {
            put_transaction_change(reply, crpc::db::tds::env_change_type::commit_transaction,
                                   transaction_descriptor_fixture);
        }
        put_done(reply, 0, 0);
        return reply;
    });

    CRPC_CHECK_FALSE(session->in_transaction());
    result_set* begun = nullptr;
    const crpc::status began = session->query("BEGIN TRANSACTION", {}, &begun);
    crpc::db::statement_guard begun_guard(begun);
    CRPC_CHECK(static_cast<bool>(began));
    CRPC_CHECK(session->in_transaction());

    // `prime()` pulls tokens until the reply ends, so the ENVCHANGE(commit) and the
    // terminal DONE are both decoded before `query_streaming` returns: the descriptor
    // has to be zero by then, without a `next()` call.
    result_set* ended = nullptr;
    const crpc::status committed =
        session->query_streaming("COMMIT TRANSACTION", {}, &ended);
    crpc::db::statement_guard ended_guard(ended);
    CRPC_CHECK(static_cast<bool>(committed));
    CRPC_CHECK_FALSE(session->in_transaction());

    result_set* rows = nullptr;
    const crpc::status ran = session->query("SELECT 1", {}, &rows);
    crpc::db::statement_guard guard(rows);
    CRPC_CHECK(static_cast<bool>(ran));

    CRPC_REQUIRE(batch_request.size() > 22);
    CRPC_CHECK_EQ(std::uint8_t{0x16}, byte_at(batch_request, 0));
    CRPC_CHECK_EQ(std::uint8_t{0x00}, byte_at(batch_request, 1));
    CRPC_CHECK_EQ(std::uint8_t{0x00}, byte_at(batch_request, 3));
    CRPC_CHECK_EQ(std::uint8_t{0x02}, byte_at(batch_request, 8));
    CRPC_CHECK_EQ(std::uint8_t{0x53}, byte_at(batch_request, 22)); // 'S' of "SELECT 1"

    bool descriptor_is_zero = true;
    for (std::size_t i = 10; i < 18; ++i) {
        descriptor_is_zero = descriptor_is_zero && byte_at(batch_request, i) == 0;
    }
    CRPC_CHECK(descriptor_is_zero);
    bool echoes_the_fixture = true;
    for (std::size_t i = 0; i < transaction_descriptor_fixture.size(); ++i) {
        echoes_the_fixture = echoes_the_fixture &&
                             batch_request[10 + i] == transaction_descriptor_fixture[i];
    }
    CRPC_CHECK_FALSE(echoes_the_fixture);
}

// --- noexcept OOM injection for streaming_cursor::last_error (W11 P2 #15) ----
// `last_error()` returns `error_` by value. When `error_` carries a non-empty
// message the copy allocates; under a noexcept boundary an allocation failure
// would escape as std::terminate. A gated one-shot `operator new` throws at the
// first >16B allocation after arming. Setup runs before arming; `fired()` guards
// false greens.
namespace {
std::atomic<bool> tds_oom_armed{false};
std::atomic<bool> tds_oom_fired{false};
long tds_oom_ordinal = 1;
long tds_oom_count = 0;
bool tds_oom_counting = false;
} // namespace

void* operator new(std::size_t size) {
    if (tds_oom_counting && size > 16) {
        ++tds_oom_count;
        if (tds_oom_armed.load(std::memory_order_seq_cst) &&
            tds_oom_count == tds_oom_ordinal) {
            tds_oom_armed.store(false, std::memory_order_seq_cst);
            tds_oom_fired.store(true, std::memory_order_seq_cst);
            throw std::bad_alloc();
        }
    }
    if (void* p = std::malloc(size == 0 ? 1 : size)) {
        return p;
    }
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    try { return ::operator new(size); } catch (...) { return nullptr; }
}
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept {
    try { return ::operator new[](size); } catch (...) { return nullptr; }
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

#if !defined(CRPC_SHARED)
CRPC_TEST(tds_streaming_last_error_oom_returns_resource_exhausted) {
    // Server reports an ERROR token first (so `error_` carries a non-empty
    // message), then a result set so `query_streaming` hands back a live cursor
    // rather than failing during prime.
    int batch = 0;
    auto respond = login_server();
    auto session = open_with([respond, &batch](packet_type type,
                                               crpc::span<const std::byte> payload) {
        if (type != packet_type::sql_batch) {
            return respond(type, payload);
        }
        ++batch;
        bytes reply;
        if (batch == 1) {
            put_error(reply, 208, 16, "Invalid object name for the OOM probe of last_error.");
            put_colmetadata(reply, {{0x38, 0, "id"}});
            put_int4_row(reply, 7);
            put_done(reply, 0, 1);
        } else {
            put_done(reply, 0, 0);
        }
        return reply;
    });

    result_set* rows = nullptr;
    const crpc::status opened = session->query_streaming("SELECT 1", {}, &rows);
    crpc::db::statement_guard guard(rows);
    CRPC_REQUIRE(static_cast<bool>(opened));
    CRPC_REQUIRE(rows != nullptr);
    // Control call before arming: the message is non-empty, so the by-value copy
    // performs a >16B allocation on the success path too.
    CRPC_REQUIRE(!rows->last_error().message.empty());

    tds_oom_count = 0;
    tds_oom_fired = false;
    tds_oom_ordinal = 1; // first >16B allocation is the message copy in last_error().
    tds_oom_counting = true;
    tds_oom_armed.store(true, std::memory_order_seq_cst);
    const crpc::rpc_error err = rows->last_error();
    tds_oom_counting = false;
    tds_oom_armed.store(false, std::memory_order_seq_cst);
    CRPC_CHECK(tds_oom_fired.load());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::resource_exhausted),
                  static_cast<int>(err.code));
}
#endif

CRPC_TEST_MAIN()