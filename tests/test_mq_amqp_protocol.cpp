// CRPC -- AMQP 0-9-1 framing and field-table codec.
//
// These cases exercise the parts a real broker also exercises but with values a
// broker will not produce on demand: a body that must be split at frame_max, a
// frame-end octet that is wrong, a field table with every type this codec
// implements. The integration test covers the method field numbers against a
// live RabbitMQ; this file covers the byte layout in isolation.
#include "test_framework.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <crpc/error.hpp>
#include <crpc/mq/amqp/connection.hpp>
#include <crpc/mq/amqp/protocol.hpp>
#include <crpc/mq/amqp/types.hpp>
#include <crpc/span.hpp>

namespace {

using crpc::mq::amqp::field_table;
using crpc::mq::amqp::field_value;
using crpc::mq::amqp::frame;
using crpc::mq::amqp::frame_type;
using crpc::mq::amqp::message_properties;
using crpc::mq::amqp::reader;
using crpc::mq::amqp::writer;

[[nodiscard]] crpc::span<const std::byte> bytes_of(const std::vector<std::byte>& data) {
    return crpc::span<const std::byte>(data.data(), data.size());
}

[[nodiscard]] crpc::span<const std::byte> bytes_of(std::string_view text) {
    return crpc::span<const std::byte>(reinterpret_cast<const std::byte*>(text.data()),
                                       text.size());
}

// Builds a deeply nested field value without recursion (the wire bytes are
// assembled iteratively so the test itself never exhausts the stack). `array`
// mode wraps each level as 'A' + u32(length) + inner (5 bytes per level);
// `table` mode wraps it as a one-entry table with a non-empty key (7 bytes per
// level). These exercise the two recursive branches of reader::read_value.
// Builds a field table holding `levels` nested table values (levels+1 table
// nodes) without recursion. The innermost table is empty. Every key is unique
// so `set` never takes the copying `operator=` path. The caller MUST release
// the result with `teardown_nested_table` (iterative, constant stack).
[[nodiscard]] std::unique_ptr<field_table> build_nested_table(std::size_t levels) {
    std::unique_ptr<field_table> root(new field_table());
    field_table* cursor = root.get();
    for (std::size_t i = 0; i < levels; ++i) {
        std::unique_ptr<field_table> child(new field_table());
        field_value value = field_value::make_table(std::move(*child));
        cursor->entries().emplace_back("k", std::move(value));
        cursor = cursor->entries().back().second.table.get();
    }
    return root;
}

void teardown_nested_table(std::unique_ptr<field_table> root) noexcept {
    while (root) {
        std::unique_ptr<field_table> child;
        if (!root->entries().empty()) {
            child = std::move(root->entries().back().second.table);
        }
        root->entries().clear();
        root = std::move(child);
    }
}

// Same as above for the array branch: an array value holding `levels` nested
// array values. Released with teardown_nested_array.
[[nodiscard]] field_value build_nested_array(std::size_t levels) {
    // Produces exactly `levels` nested array values (the root is the first),
    // mirroring make_nested_wire(levels, true) so the 128/129 boundary matches
    // the decoder test verbatim.
    field_value root = field_value::make_array({});
    field_value* cursor = &root;
    for (std::size_t i = 1; i < levels; ++i) {
        field_value child = field_value::make_array({});
        cursor->array.emplace_back(std::move(child));
        cursor = &cursor->array.back();
    }
    return root;
}

void teardown_nested_array(field_value root) noexcept {
    while (!root.array.empty()) {
        field_value child = std::move(root.array.back());
        root.array.clear();
        root = std::move(child);
    }
}

[[nodiscard]] std::vector<std::byte> make_nested_wire(std::size_t levels, bool array) {
    auto put_u32 = [](std::vector<std::byte>& out, std::uint32_t value) {
        out.push_back(static_cast<std::byte>((value >> 24) & 0xFFu));
        out.push_back(static_cast<std::byte>((value >> 16) & 0xFFu));
        out.push_back(static_cast<std::byte>((value >> 8) & 0xFFu));
        out.push_back(static_cast<std::byte>(value & 0xFFu));
    };
    std::vector<std::byte> cur;
    if (!array) {
        // A table body starts with a nested table's length; seed the innermost
        // one as an empty table (u32(0)). Array mode seeds with a null value.
        put_u32(cur, 0);
    } else {
        cur.push_back(std::byte{'V'});
    }
    for (std::size_t i = 0; i < levels; ++i) {
        std::vector<std::byte> next;
        if (array) {
            next.push_back(std::byte{'A'});
            put_u32(next, static_cast<std::uint32_t>(cur.size()));
        } else {
            const std::uint32_t body = static_cast<std::uint32_t>(1 + 1 + 1 + cur.size());
            put_u32(next, body);
            next.push_back(std::byte{1});
            next.push_back(std::byte{'k'});
            next.push_back(std::byte{'F'});
        }
        next.insert(next.end(), cur.begin(), cur.end());
        cur = std::move(next);
    }
    return cur;
}

} // namespace

CRPC_TEST(amqp_protocol_header_is_the_0_9_1_magic) {
    // The header is not a frame: it is the eight bytes a client writes before
    // any frame, and RabbitMQ rejects an AMQP 0-9 client with the frame "AMQP"
    // layout. Spelling it out here is what keeps a typo from looking like a
    // server problem.
    const std::vector<std::byte> expected = {
        std::byte{0x41}, std::byte{0x4D}, std::byte{0x51}, std::byte{0x50},
        std::byte{0x00}, std::byte{0x00}, std::byte{0x09}, std::byte{0x01}};
    CRPC_CHECK_EQ(expected.size(), crpc::mq::amqp::protocol_header.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        CRPC_CHECK_EQ(static_cast<int>(expected[i]),
                      static_cast<int>(crpc::mq::amqp::protocol_header[i]));
    }
}

CRPC_TEST(amqp_frame_roundtrip_keeps_type_channel_and_payload) {
    const std::vector<std::byte> payload = {std::byte{0x00}, std::byte{0x0A},
                                            std::byte{0x00}, std::byte{0x0A}};
    const std::vector<std::byte> encoded =
        crpc::mq::amqp::encode_frame(frame_type::method, 7, bytes_of(payload));
    // type(1) + channel(2) + size(4) + payload + end(1)
    CRPC_CHECK_EQ(std::size_t{12}, encoded.size());
    CRPC_CHECK_EQ(static_cast<int>(frame_type::method),
                  static_cast<int>(encoded[0]));
    CRPC_CHECK_EQ(0, static_cast<int>(encoded[1]));
    CRPC_CHECK_EQ(7, static_cast<int>(encoded[2]));
    CRPC_CHECK_EQ(0, static_cast<int>(encoded[3]));
    CRPC_CHECK_EQ(0, static_cast<int>(encoded[4]));
    CRPC_CHECK_EQ(0, static_cast<int>(encoded[5]));
    CRPC_CHECK_EQ(4, static_cast<int>(encoded[6]));
    CRPC_CHECK_EQ(static_cast<int>(crpc::mq::amqp::frame_end_octet),
                  static_cast<int>(encoded[encoded.size() - 1]));

    frame decoded;
    std::size_t consumed = 0;
    const crpc::status parsed =
        crpc::mq::amqp::decode_frame(bytes_of(encoded), decoded, consumed);
    CRPC_CHECK(parsed.ok());
    CRPC_CHECK_EQ(encoded.size(), consumed);
    CRPC_CHECK_EQ(static_cast<int>(frame_type::method),
                  static_cast<int>(decoded.type));
    CRPC_CHECK_EQ(7, static_cast<int>(decoded.channel));
    CRPC_CHECK_EQ(payload.size(), decoded.payload.size());
}

CRPC_TEST(amqp_heartbeat_frame_has_an_empty_payload) {
    const std::vector<std::byte> encoded =
        crpc::mq::amqp::encode_frame(frame_type::heartbeat, 0, crpc::span<const std::byte>());
    CRPC_CHECK_EQ(std::size_t{8}, encoded.size());
    frame decoded;
    std::size_t consumed = 0;
    CRPC_CHECK(crpc::mq::amqp::decode_frame(bytes_of(encoded), decoded, consumed).ok());
    CRPC_CHECK_EQ(static_cast<int>(frame_type::heartbeat), static_cast<int>(decoded.type));
    CRPC_CHECK_EQ(0, static_cast<int>(decoded.channel));
    CRPC_CHECK_EQ(std::size_t{0}, decoded.payload.size());
}

CRPC_TEST(amqp_frame_with_a_wrong_end_octet_is_rejected) {
    std::vector<std::byte> encoded =
        crpc::mq::amqp::encode_frame(frame_type::method, 1, bytes_of(std::string_view("x")));
    encoded.back() = std::byte{0x00};
    frame decoded;
    std::size_t consumed = 0;
    const crpc::status parsed =
        crpc::mq::amqp::decode_frame(bytes_of(encoded), decoded, consumed);
    CRPC_CHECK_FALSE(parsed.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::protocol_error),
                  static_cast<int>(parsed.code()));
}

CRPC_TEST(amqp_truncated_frame_is_rejected) {
    std::vector<std::byte> encoded =
        crpc::mq::amqp::encode_frame(frame_type::body, 2, bytes_of(std::string_view("abcd")));
    encoded.resize(encoded.size() - 1);
    frame decoded;
    std::size_t consumed = 0;
    const crpc::status parsed =
        crpc::mq::amqp::decode_frame(bytes_of(encoded), decoded, consumed);
    CRPC_CHECK_FALSE(parsed.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::protocol_error),
                  static_cast<int>(parsed.code()));
}

CRPC_TEST(amqp_frame_with_an_unknown_type_is_rejected) {
    std::vector<std::byte> encoded =
        crpc::mq::amqp::encode_frame(frame_type::method, 1, crpc::span<const std::byte>());
    encoded[0] = std::byte{0x07};
    frame decoded;
    std::size_t consumed = 0;
    const crpc::status parsed =
        crpc::mq::amqp::decode_frame(bytes_of(encoded), decoded, consumed);
    CRPC_CHECK_FALSE(parsed.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::protocol_error),
                  static_cast<int>(parsed.code()));
}

CRPC_TEST(amqp_field_table_roundtrips_every_supported_type) {
    field_table inner;
    inner.set("answer", field_value::make_int32(-7));
    inner.set("nested_flag", field_value::make_bool(false));

    field_table table;
    table.set("text", field_value::make_string("hello world"));
    table.set("short", field_value::make_short_string("tiny"));
    table.set("flag", field_value::make_bool(true));
    table.set("signed", field_value::make_int32(-123456));
    table.set("unsigned", field_value::make_uint32(4000000000u));
    table.set("wide", field_value::make_int64(-9000000000LL));
    table.set("real", field_value::make_double(2.5));
    table.set("stamp", field_value::make_timestamp(1700000000));
    table.set("inner", field_value::make_table(inner));
    table.set("list", field_value::make_array({field_value::make_int32(1),
                                               field_value::make_string("two"),
                                               field_value::make_bool(false)}));

    writer out;
    out.table(table);
    CRPC_CHECK(out.ok());
    CRPC_CHECK(!out.data().empty());

    reader in(bytes_of(out.data()));
    field_table back;
    CRPC_CHECK(in.read_table(back));
    CRPC_CHECK(in.ok());
    CRPC_CHECK(in.remaining() == 0);
    CRPC_CHECK_EQ(table.size(), back.size());
    CRPC_CHECK(table == back);

    // A specific value is checked separately so a failure names the field that
    // did not survive instead of only "tables differ".
    const field_value* count = back.find("signed");
    CRPC_CHECK(count != nullptr);
    if (count != nullptr) {
        CRPC_CHECK_EQ(static_cast<int>(crpc::mq::amqp::field_type::int32),
                      static_cast<int>(count->type));
        CRPC_CHECK_EQ(std::int64_t{-123456}, count->signed_integer);
    }
    const field_value* nested = back.find("inner");
    CRPC_CHECK(nested != nullptr);
    if (nested != nullptr && nested->table != nullptr) {
        const field_value* answer = nested->table->find("answer");
        CRPC_CHECK(answer != nullptr);
        if (answer != nullptr) {
            CRPC_CHECK_EQ(std::int64_t{-7}, answer->signed_integer);
        }
    } else {
        CRPC_CHECK(false);
    }
    const field_value* list = back.find("list");
    CRPC_CHECK(list != nullptr);
    if (list != nullptr) {
        CRPC_CHECK_EQ(std::size_t{3}, list->array.size());
    }
}

CRPC_TEST(amqp_field_table_with_a_bad_length_is_rejected) {
    // One entry is a u32 table length followed by its content. Claiming four
    // bytes more than the buffer holds must be a decode error, not a read past
    // the end.
    const std::vector<std::byte> table = {
        std::byte{0x00}, std::byte{0x00}, std::byte{0x00}, std::byte{0x09},
        std::byte{0x01}, std::byte{0x61}, std::byte{0x49},
        std::byte{0x00}, std::byte{0x00}, std::byte{0x00}, std::byte{0x01}};
    reader in(bytes_of(table));
    field_table decoded;
    CRPC_CHECK_FALSE(in.read_table(decoded));
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::protocol_error),
                  static_cast<int>(in.error()));
}

CRPC_TEST(amqp_unknown_field_type_is_rejected) {
    const std::vector<std::byte> table = {
        std::byte{0x00}, std::byte{0x00}, std::byte{0x00}, std::byte{0x07},
        std::byte{0x01}, std::byte{0x61}, std::byte{0x5A},
        std::byte{0x00}, std::byte{0x00}, std::byte{0x00}, std::byte{0x01}};
    reader in(bytes_of(table));
    field_table decoded;
    CRPC_CHECK_FALSE(in.read_table(decoded));
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::protocol_error),
                  static_cast<int>(in.error()));
}

CRPC_TEST(amqp_short_string_longer_than_255_is_an_encode_error) {
    const std::string too_long(300, 'x');
    writer out;
    out.short_string(too_long);
    CRPC_CHECK_FALSE(out.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::encode_error),
                  static_cast<int>(out.error()));
}

CRPC_TEST(amqp_basic_properties_roundtrip) {
    message_properties properties;
    properties.content_type = "application/json";
    properties.content_encoding = "utf-8";
    properties.delivery_mode = std::uint8_t{2};
    properties.priority = std::uint8_t{3};
    properties.correlation_id = "corr-1";
    properties.reply_to = "reply.queue";
    properties.expiration = "60000";
    properties.message_id = "msg-1";
    properties.timestamp = std::uint64_t{1700000123};
    properties.type = "test.event";
    properties.user_id = "guest";
    properties.app_id = "crpc-test";
    properties.cluster_id = "cluster-1";
    properties.headers.set("trace", field_value::make_string("abc"));
    properties.headers.set("retry", field_value::make_int32(2));

    writer out;
    out.properties(properties);
    CRPC_CHECK(out.ok());

    reader in(bytes_of(out.data()));
    message_properties back;
    CRPC_CHECK(in.read_properties(back));
    CRPC_CHECK(in.ok());
    CRPC_CHECK(in.remaining() == 0);
    CRPC_CHECK(properties == back);
}

CRPC_TEST(amqp_properties_with_reserved_flag_bits_are_rejected) {
    // Bit 0 and bit 1 are reserved. A peer that sets them is malformed, and
    // silently accepting the frame would shift every following property.
    const std::vector<std::byte> encoded = {std::byte{0x00}, std::byte{0x03}};
    reader in(bytes_of(encoded));
    message_properties back;
    CRPC_CHECK_FALSE(in.read_properties(back));
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::protocol_error),
                  static_cast<int>(in.error()));
}

CRPC_TEST(amqp_content_is_split_at_frame_max_minus_eight) {
    std::vector<std::byte> body(1500);
    for (std::size_t i = 0; i < body.size(); ++i) {
        body[i] = std::byte(static_cast<unsigned int>(i * 31u) & 0xFFu);
    }
    message_properties properties;
    properties.content_type = "application/octet-stream";
    properties.delivery_mode = std::uint8_t{1};

    std::vector<std::byte> encoded;
    const crpc::status appended = crpc::mq::amqp::append_content_frames(
        encoded, 5, crpc::mq::amqp::class_id::basic, properties, bytes_of(body), 512);
    CRPC_CHECK(appended.ok());

    std::size_t offset = 0;
    std::size_t header_frames = 0;
    std::size_t body_frames = 0;
    std::vector<std::byte> reassembled;
    std::uint64_t announced = 0;
    while (offset < encoded.size()) {
        frame decoded;
        std::size_t consumed = 0;
        const crpc::status parsed = crpc::mq::amqp::decode_frame(
            crpc::span<const std::byte>(encoded.data() + offset, encoded.size() - offset),
            decoded, consumed);
        CRPC_CHECK(parsed.ok());
        if (!parsed.ok()) {
            break;
        }
        CRPC_CHECK_EQ(5, static_cast<int>(decoded.channel));
        if (decoded.type == frame_type::header) {
            ++header_frames;
            reader in(bytes_of(decoded.payload));
            const unsigned int header_class = in.u16();
            const unsigned int weight = in.u16();
            announced = in.u64();
            message_properties decoded_properties;
            CRPC_CHECK(in.read_properties(decoded_properties));
            CRPC_CHECK_EQ(static_cast<unsigned int>(crpc::mq::amqp::class_id::basic),
                          header_class);
            CRPC_CHECK_EQ(0u, weight);
            CRPC_CHECK(decoded_properties == properties);
        } else if (decoded.type == frame_type::body) {
            ++body_frames;
            // frame_max counts the whole frame; eight bytes are header and end.
            CRPC_CHECK(decoded.payload.size() <= std::size_t{512 - 8});
            reassembled.insert(reassembled.end(), decoded.payload.begin(),
                               decoded.payload.end());
        } else {
            CRPC_CHECK(false);
        }
        offset += consumed;
    }
    CRPC_CHECK_EQ(std::size_t{1}, header_frames);
    CRPC_CHECK_EQ(std::size_t{3}, body_frames);
    CRPC_CHECK_EQ(static_cast<std::uint64_t>(body.size()), announced);
    CRPC_CHECK_EQ(body.size(), reassembled.size());
    CRPC_CHECK(body == reassembled);
}

CRPC_TEST(amqp_empty_body_produces_only_a_header_frame) {
    message_properties properties;
    std::vector<std::byte> encoded;
    const crpc::status appended = crpc::mq::amqp::append_content_frames(
        encoded, 1, crpc::mq::amqp::class_id::basic, properties,
        crpc::span<const std::byte>(), 4096);
    CRPC_CHECK(appended.ok());
    frame decoded;
    std::size_t consumed = 0;
    CRPC_CHECK(crpc::mq::amqp::decode_frame(bytes_of(encoded), decoded, consumed).ok());
    CRPC_CHECK(consumed == encoded.size());
    CRPC_CHECK_EQ(static_cast<int>(frame_type::header), static_cast<int>(decoded.type));
}

CRPC_TEST(amqp_frame_max_smaller_than_the_frame_overhead_is_rejected) {
    std::vector<std::byte> encoded;
    const crpc::status appended = crpc::mq::amqp::append_content_frames(
        encoded, 1, crpc::mq::amqp::class_id::basic, message_properties(),
        bytes_of(std::string_view("x")), 8);
    CRPC_CHECK_FALSE(appended.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::encode_error),
                  static_cast<int>(appended.code()));
}

CRPC_TEST(amqp_node_visit_order_rotates_from_last_success) {
    namespace order = crpc::mq::amqp;
    // The node that succeeded last is probed first; the rest follow in index
    // order. This is what keeps a healthy broker the primary and a recovering
    // one the first fallback without reordering the configured list.
    const std::vector<std::size_t> from_one = order::node_visit_order(3, 1);
    CRPC_CHECK_EQ(std::size_t{3}, from_one.size());
    CRPC_CHECK_EQ(std::size_t{1}, from_one[0]);
    CRPC_CHECK_EQ(std::size_t{0}, from_one[1]);
    CRPC_CHECK_EQ(std::size_t{2}, from_one[2]);

    const std::vector<std::size_t> from_zero = order::node_visit_order(3, 0);
    CRPC_CHECK_EQ(std::size_t{0}, from_zero[0]);
    CRPC_CHECK_EQ(std::size_t{1}, from_zero[1]);
    CRPC_CHECK_EQ(std::size_t{2}, from_zero[2]);

    // Two nodes: the dead primary first, the healthy standby second. This is
    // the exact shape a failover reconnect visits.
    const std::vector<std::size_t> pair = order::node_visit_order(2, 0);
    CRPC_CHECK_EQ(std::size_t{2}, pair.size());
    CRPC_CHECK_EQ(std::size_t{0}, pair[0]);
    CRPC_CHECK_EQ(std::size_t{1}, pair[1]);

    // A single node visits only itself, and the rotation never repeats an
    // index.
    const std::vector<std::size_t> lone = order::node_visit_order(1, 0);
    CRPC_CHECK_EQ(std::size_t{1}, lone.size());
    CRPC_CHECK_EQ(std::size_t{0}, lone[0]);

    const std::vector<std::size_t> empty = order::node_visit_order(0, 0);
    CRPC_CHECK(empty.empty());
}

CRPC_TEST(amqp_node_backoff_grows_exponentially_up_to_the_cap) {
    namespace order = crpc::mq::amqp;
    using crpc::mq::amqp::node_backoff_delay;
    using std::chrono::milliseconds;
    using std::chrono::duration_cast;

    const milliseconds base(100);
    const milliseconds cap(2000);
    // Zero jitter isolates the exponential part. The framework compares with
    // operator<<, which chrono durations do not provide, so compare counts.
    const auto d0 = node_backoff_delay(0, base, cap, 0).count();
    const auto d1 = node_backoff_delay(1, base, cap, 0).count();
    const auto d2 = node_backoff_delay(2, base, cap, 0).count();
    const auto d3 = node_backoff_delay(3, base, cap, 0).count();
    const auto d4 = node_backoff_delay(4, base, cap, 0).count();
    CRPC_CHECK_EQ(static_cast<std::int64_t>(100), d0);
    CRPC_CHECK_EQ(static_cast<std::int64_t>(200), d1);
    CRPC_CHECK_EQ(static_cast<std::int64_t>(400), d2);
    CRPC_CHECK_EQ(static_cast<std::int64_t>(800), d3);
    CRPC_CHECK_EQ(static_cast<std::int64_t>(1600), d4);
    // Attempt 5 would be 3200ms; the cap pins the delay at 2000ms.
    const auto d5 = node_backoff_delay(5, base, cap, 0).count();
    CRPC_CHECK_EQ(static_cast<std::int64_t>(2000), d5);
    const auto d100 = node_backoff_delay(100, base, cap, 0).count();
    CRPC_CHECK_EQ(static_cast<std::int64_t>(2000), d100);
}

CRPC_TEST(amqp_node_backoff_jitter_stays_within_the_base) {
    namespace order = crpc::mq::amqp;
    using crpc::mq::amqp::node_backoff_delay;
    using std::chrono::milliseconds;

    const milliseconds base(100);
    const milliseconds cap(1000);
    // Jitter is deterministic from the basis, so the schedule is testable and
    // a fleet does not stampede: every agent draws a slightly different delay.
    const auto j42 = node_backoff_delay(2, base, cap, 42).count();
    const auto j99 = node_backoff_delay(2, base, cap, 99).count();
    // A jitter basis of exactly base wraps to zero.
    const auto j100 = node_backoff_delay(2, base, cap, 100).count();
    CRPC_CHECK_EQ(static_cast<std::int64_t>(442), j42);
    CRPC_CHECK_EQ(static_cast<std::int64_t>(499), j99);
    CRPC_CHECK_EQ(static_cast<std::int64_t>(400), j100);
    // The jittered delay never exceeds the capped backoff plus base - 1.
    for (std::uint64_t basis = 0; basis < 400; basis += 17) {
        const auto delay = node_backoff_delay(10, base, cap, basis).count();
        CRPC_CHECK(delay <= static_cast<std::int64_t>(2000 + 99));
    }
}

CRPC_TEST(amqp_deeply_nested_table_is_rejected_without_recursing) {
    // A field table is a recursive type; the old decoder recursed once per
    // nested table until the C++ stack overflowed (0xC00000FD). The default
    // public entry must now refuse a deep table with a clean protocol_error.
    for (std::size_t levels : {std::size_t{2000}, std::size_t{5000}, std::size_t{50000}}) {
        const std::vector<std::byte> wire = make_nested_wire(levels, false);
        reader in(bytes_of(wire));
        field_table out;
        CRPC_CHECK_FALSE(in.read_table(out));
        CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::protocol_error),
                      static_cast<int>(in.error()));
    }
}

CRPC_TEST(amqp_deeply_nested_array_is_rejected_without_recursing) {
    // The array branch of read_value reaches the same recursion ring; it must
    // refuse just as the table branch does.
    for (std::size_t levels : {std::size_t{2000}, std::size_t{5000}, std::size_t{50000}}) {
        const std::vector<std::byte> wire = make_nested_wire(levels, true);
        reader in(bytes_of(wire));
        field_value out;
        CRPC_CHECK_FALSE(in.read_value(out));
        CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::protocol_error),
                      static_cast<int>(in.error()));
    }
}

CRPC_TEST(amqp_shallow_nesting_still_decodes_under_the_default_limit) {
    // "Do not change what should not change": a legal, moderately nested value
    // must still round-trip. 128 levels is exactly the documented default and
    // must succeed; 129 must be refused.
    const std::vector<std::byte> at_limit = make_nested_wire(128, true);
    reader in(bytes_of(at_limit));
    field_value out;
    CRPC_CHECK(in.read_value(out));
    CRPC_CHECK(in.ok());
    CRPC_CHECK_EQ(std::size_t{0}, in.remaining());

    const std::vector<std::byte> past_limit = make_nested_wire(129, true);
    reader past(bytes_of(past_limit));
    field_value rejected;
    CRPC_CHECK_FALSE(past.read_value(rejected));
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::protocol_error),
                  static_cast<int>(past.error()));
}

CRPC_TEST(amqp_configurable_max_depth_is_honored) {
    // The limit is a caller-supplied parameter, not a hard-coded constant. A
    // lower limit rejects sooner; values above the safe ceiling are clamped so
    // a caller cannot defeat the guard with an absurdly large limit.
    const std::vector<std::byte> wire = make_nested_wire(40, false);

    reader strict(bytes_of(wire));
    field_table strict_out;
    CRPC_CHECK_FALSE(strict.read_table(strict_out, 8));
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::protocol_error),
                  static_cast<int>(strict.error()));

    reader loose(bytes_of(wire));
    field_table loose_out;
    CRPC_CHECK(loose.read_table(loose_out, 64));
    CRPC_CHECK(loose.ok());

    // The same clamping applies to read_value and read_properties.
    const std::vector<std::byte> deep = make_nested_wire(5000, true);
    reader clamped(bytes_of(deep));
    field_value clamped_out;
    CRPC_CHECK_FALSE(clamped.read_value(clamped_out, 1000000));
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::protocol_error),
                  static_cast<int>(clamped.error()));
}

CRPC_TEST(amqp_writer_rejects_deeply_nested_tables) {
    // The writer's field-table encoder must refuse nesting deeper than the
    // decoder's amqp_default_max_depth instead of recursing until the stack
    // overflows. Freshly built tables are owned by unique_ptr and torn down
    // iteratively so the test never recurses in construction or destruction.
    for (std::size_t levels : {std::size_t{2000}, std::size_t{5000}, std::size_t{50000}}) {
        std::unique_ptr<field_table> table = build_nested_table(levels);
        writer out;
        out.table(*table);
        CRPC_CHECK_FALSE(out.ok());
        CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::encode_error),
                      static_cast<int>(out.error()));
        teardown_nested_table(std::move(table));
    }
}

CRPC_TEST(amqp_writer_rejects_deeply_nested_arrays) {
    for (std::size_t levels : {std::size_t{2000}, std::size_t{5000}, std::size_t{50000}}) {
        field_value value = build_nested_array(levels);
        writer array_writer;
        field_table holder;
        holder.entries().emplace_back("a", std::move(value));
        array_writer.table(holder);
        CRPC_CHECK_FALSE(array_writer.ok());
        CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::encode_error),
                      static_cast<int>(array_writer.error()));
        teardown_nested_array(std::move(holder.entries().back().second));
    }
}

CRPC_TEST(amqp_writer_nesting_limit_matches_decoder) {
    // 128 nested values succeed, 129 are refused — the mirror of the decoder's
    // 128/129 boundary (tests:508-525), pinned with a fixed reference value.
    {
        std::unique_ptr<field_table> table = build_nested_table(128);
        writer out;
        out.table(*table);
        CRPC_CHECK(out.ok());
        teardown_nested_table(std::move(table));
    }
    {
        std::unique_ptr<field_table> table = build_nested_table(129);
        writer out;
        out.table(*table);
        CRPC_CHECK_FALSE(out.ok());
        CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::encode_error),
                      static_cast<int>(out.error()));
        teardown_nested_table(std::move(table));
    }
    {
        field_value array = build_nested_array(128);
        field_table holder;
        holder.entries().emplace_back("a", std::move(array));
        writer out;
        out.table(holder);
        CRPC_CHECK(out.ok());
        teardown_nested_array(std::move(holder.entries().back().second));
    }
    {
        field_value array = build_nested_array(129);
        field_table holder;
        holder.entries().emplace_back("a", std::move(array));
        writer out;
        out.table(holder);
        CRPC_CHECK_FALSE(out.ok());
        CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::encode_error),
                      static_cast<int>(out.error()));
        teardown_nested_array(std::move(holder.entries().back().second));
    }
}

CRPC_TEST(amqp_writer_empty_nested_containers_are_guarded) {
    // Even empty nested tables/arrays count toward depth and are refused at
    // the limit, symmetric with the decoder which counts empty containers.
    std::unique_ptr<field_table> table = build_nested_table(129);
    writer out;
    out.table(*table);
    CRPC_CHECK_FALSE(out.ok());
    teardown_nested_table(std::move(table));

    field_value array = build_nested_array(129);
    field_table holder;
    holder.entries().emplace_back("a", std::move(array));
    writer out2;
    out2.table(holder);
    CRPC_CHECK_FALSE(out2.ok());
    teardown_nested_array(std::move(holder.entries().back().second));
}

CRPC_TEST(amqp_writer_shallow_nesting_still_encodes) {
    std::unique_ptr<field_table> table = build_nested_table(8);
    writer out;
    out.table(*table);
    CRPC_CHECK(out.ok());
    teardown_nested_table(std::move(table));
}

// --- F2: wait_* honours the caller timeout ----------------------------------

namespace {

using bytes = std::vector<std::byte>;

std::vector<std::byte> be32_v(std::uint32_t v) {
    return {static_cast<std::byte>((v >> 24) & 0xFFu),
            static_cast<std::byte>((v >> 16) & 0xFFu),
            static_cast<std::byte>((v >> 8) & 0xFFu),
            static_cast<std::byte>(v & 0xFFu)};
}
std::vector<std::byte> be16_v(std::uint16_t v) {
    return {static_cast<std::byte>((v >> 8) & 0xFFu),
            static_cast<std::byte>(v & 0xFFu)};
}
std::vector<std::byte> be64_v(std::uint64_t v) {
    std::vector<std::byte> out;
    for (int shift = 56; shift >= 0; shift -= 8) {
        out.push_back(static_cast<std::byte>((v >> shift) & 0xFFu));
    }
    return out;
}
void add_short_str(std::vector<std::byte>& o, const char* s) {
    const std::string str(s);
    o.push_back(static_cast<std::byte>(str.size()));
    for (char c : str) {
        o.push_back(static_cast<std::byte>(static_cast<unsigned char>(c)));
    }
}
void add_long_str(std::vector<std::byte>& o, const char* s) {
    const std::string str(s);
    const auto b = be32_v(static_cast<std::uint32_t>(str.size()));
    o.insert(o.end(), b.begin(), b.end());
    for (char c : str) {
        o.push_back(static_cast<std::byte>(static_cast<unsigned char>(c)));
    }
}
void push_method_frame(std::deque<bytes>& q, std::uint16_t channel,
                       std::uint16_t cls, std::uint16_t method,
                       const bytes& args) {
    bytes payload;
    const auto cb = be16_v(cls);
    const auto mb = be16_v(method);
    payload.insert(payload.end(), cb.begin(), cb.end());
    payload.insert(payload.end(), mb.begin(), mb.end());
    payload.insert(payload.end(), args.begin(), args.end());
    bytes hdr;
    hdr.push_back(std::byte{1});
    const auto ch = be16_v(channel);
    hdr.insert(hdr.end(), ch.begin(), ch.end());
    const auto sz = be32_v(static_cast<std::uint32_t>(payload.size()));
    hdr.insert(hdr.end(), sz.begin(), sz.end());
    q.push_back(hdr);
    q.push_back(payload);
    q.push_back(bytes{std::byte{0xCE}});
}
// Appends a complete frame of an arbitrary type to `q` as one byte chunk.
void push_raw_frame(std::deque<bytes>& q, std::uint8_t type,
                    std::uint16_t channel, const bytes& payload) {
    bytes hdr;
    hdr.push_back(static_cast<std::byte>(type));
    const auto ch = be16_v(channel);
    hdr.insert(hdr.end(), ch.begin(), ch.end());
    const auto sz = be32_v(static_cast<std::uint32_t>(payload.size()));
    hdr.insert(hdr.end(), sz.begin(), sz.end());
    q.push_back(hdr);
    q.push_back(payload);
    q.push_back(bytes{std::byte{0xCE}});
}
void push_content_header(std::deque<bytes>& q, std::uint16_t channel,
                         std::size_t body_size) {
    bytes hargs;
    const auto cls = be16_v(60);
    hargs.insert(hargs.end(), cls.begin(), cls.end());
    const auto w = be16_v(0);
    hargs.insert(hargs.end(), w.begin(), w.end());
    const auto bs = be64_v(body_size);
    hargs.insert(hargs.end(), bs.begin(), bs.end());
    const auto flags = be16_v(0);
    hargs.insert(hargs.end(), flags.begin(), flags.end());
    push_raw_frame(q, 2, channel, hargs);
}
void push_body(std::deque<bytes>& q, std::uint16_t channel, std::size_t n) {
    push_raw_frame(q, 3, channel, bytes(n, std::byte{0x5A}));
}
void push_basic_deliver(std::deque<bytes>& q, std::uint16_t channel) {
    bytes args;
    add_short_str(args, "ct");
    const auto tag = be64_v(1);
    args.insert(args.end(), tag.begin(), tag.end());
    args.push_back(std::byte{0});
    add_short_str(args, "");
    add_short_str(args, "rk");
    push_method_frame(q, channel, 60, 60, args);
}

// A db::channel that serves a valid handshake + Channel.Open, then goes dark.
// The new timeout overload records the timeout it was given and waits exactly
// that long (capped) before returning deadline_exceeded; the old overload
// always blocks for `dark_ms` (the simulated transport operation_timeout). If
// the AMQP layer fails to thread the caller timeout, the test observes the
// much longer dark_ms and fails its elapsed bound -> the mock is falsifiable.
struct timeout_script_channel final : crpc::db::channel {
    std::deque<bytes> script;
    std::chrono::milliseconds dark_ms{2000};
    std::vector<std::chrono::nanoseconds> seen_timeouts;
    int old_overload_calls = 0;

    [[nodiscard]] crpc::result<bytes> read_exact(std::size_t count) override {
        ++old_overload_calls;
        if (!script.empty()) {
            bytes b = script.front();
            script.pop_front();
            if (b.size() < count) {
                return crpc::rpc_error{crpc::rpc_code::protocol_error, "short script"};
            }
            b.resize(count);
            return b;
        }
        std::this_thread::sleep_for(dark_ms);
        return crpc::rpc_error{crpc::rpc_code::deadline_exceeded, "transport dark"};
    }

    [[nodiscard]] crpc::result<bytes> read_exact(
        std::size_t count, std::chrono::nanoseconds timeout) override {
        seen_timeouts.push_back(timeout);
        if (!script.empty()) {
            bytes b = script.front();
            script.pop_front();
            if (b.size() < count) {
                return crpc::rpc_error{crpc::rpc_code::protocol_error, "short script"};
            }
            b.resize(count);
            return b;
        }
        if (timeout <= std::chrono::nanoseconds::zero()) {
            return crpc::rpc_error{crpc::rpc_code::deadline_exceeded, "immediate"};
        }
        // Wait up to the caller's bound (capped to dark_ms for safety), then
        // report deadline_exceeded. A real transport would deliver data; here
        // we simply go dark for exactly the requested budget.
        const auto wait = timeout < dark_ms
            ? std::chrono::duration_cast<std::chrono::milliseconds>(timeout)
            : dark_ms;
        std::this_thread::sleep_for(wait);
        return crpc::rpc_error{crpc::rpc_code::deadline_exceeded, "transport dark"};
    }

    [[nodiscard]] crpc::status write(crpc::span<const std::byte>) override {
        return crpc::status{};
    }
    void close() noexcept override {}
};

std::unique_ptr<crpc::mq::amqp::connection> make_timeout_connection(
    std::unique_ptr<timeout_script_channel> ch, bool with_confirm_ok = false) {
    // Connection.Start(10,10): version 0.9, empty table, "PLAIN", "en_US".
    bytes sargs;
    sargs.push_back(std::byte{0});
    sargs.push_back(std::byte{9});
    const auto et = be32_v(0);
    sargs.insert(sargs.end(), et.begin(), et.end());
    add_long_str(sargs, "PLAIN");
    add_long_str(sargs, "en_US");
    push_method_frame(ch->script, 0, 10, 10, sargs);
    // Connection.Tune(10,30).
    bytes targs;
    const auto cm = be16_v(2047);
    targs.insert(targs.end(), cm.begin(), cm.end());
    const auto fm = be32_v(131072);
    targs.insert(targs.end(), fm.begin(), fm.end());
    const auto hb = be16_v(0);
    targs.insert(targs.end(), hb.begin(), hb.end());
    push_method_frame(ch->script, 0, 10, 30, targs);
    push_method_frame(ch->script, 0, 10, 41, {});      // OpenOk
    push_method_frame(ch->script, 1, 20, 11, {});      // Channel.OpenOk
    if (with_confirm_ok) {
        push_method_frame(ch->script, 1, 85, 11, {});  // Confirm.SelectOk
    }

    crpc::mq::amqp::connection_options opts;
    opts.operation_timeout = std::chrono::seconds(3);
    auto conn = std::unique_ptr<crpc::mq::amqp::connection>(
        new crpc::mq::amqp::connection(opts, std::move(ch)));
    return conn;
}

} // namespace

CRPC_TEST(amqp_next_delivery_honors_caller_timeout) {
    auto raw = std::make_unique<timeout_script_channel>();
    timeout_script_channel* ch = raw.get();
    auto conn = make_timeout_connection(std::move(raw));
    CRPC_REQUIRE(conn->is_open());
    auto channel = conn->open_channel();
    CRPC_REQUIRE(channel.ok());

    const auto t0 = std::chrono::steady_clock::now();
    auto d = channel.value()->next_delivery(std::chrono::milliseconds(20));
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - t0);
    CRPC_CHECK(d.ok());
    CRPC_CHECK_FALSE(d.value().present);
    CRPC_CHECK(elapsed < std::chrono::milliseconds(200));
    // The mock must have seen the new timeout overload, not the dark overload.
    CRPC_CHECK(ch->seen_timeouts.size() > 0);
    CRPC_CHECK_EQ(0, ch->old_overload_calls);
}

CRPC_TEST(amqp_wait_return_and_cancel_honor_caller_timeout) {
    {
        auto raw = std::make_unique<timeout_script_channel>();
        auto conn = make_timeout_connection(std::move(raw));
        auto channel = conn->open_channel();
        CRPC_REQUIRE(channel.ok());
        const auto t0 = std::chrono::steady_clock::now();
        auto r = channel.value()->next_return(std::chrono::milliseconds(20));
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - t0);
        CRPC_CHECK(r.ok());
        CRPC_CHECK_FALSE(r.value().present);
        CRPC_CHECK(elapsed < std::chrono::milliseconds(200));
    }
    {
        auto raw = std::make_unique<timeout_script_channel>();
        auto conn = make_timeout_connection(std::move(raw));
        auto channel = conn->open_channel();
        CRPC_REQUIRE(channel.ok());
        const auto t0 = std::chrono::steady_clock::now();
        auto c = channel.value()->next_cancel(std::chrono::milliseconds(20));
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - t0);
        CRPC_CHECK(c.ok());
        CRPC_CHECK_FALSE(c.value().present);
        CRPC_CHECK(elapsed < std::chrono::milliseconds(200));
    }
}

CRPC_TEST(amqp_publish_confirm_honors_caller_timeout) {
    auto raw = std::make_unique<timeout_script_channel>();
    auto conn = make_timeout_connection(std::move(raw), true);
    auto channel = conn->open_channel();
    CRPC_REQUIRE(channel.ok());
    auto selected = channel.value()->confirm_select();
    CRPC_REQUIRE(selected.ok());
    const auto t0 = std::chrono::steady_clock::now();
    auto result = channel.value()->basic_publish_confirm(
        "", "k", message_properties{},
        crpc::span<const std::byte>(), false, false,
        std::chrono::milliseconds(20));
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - t0);
    CRPC_CHECK_FALSE(result.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::deadline_exceeded),
                  static_cast<int>(result.code()));
    CRPC_CHECK(elapsed < std::chrono::milliseconds(200));
}

CRPC_TEST(amqp_zero_and_negative_timeout_are_immediate) {
    auto raw = std::make_unique<timeout_script_channel>();
    timeout_script_channel* ch = raw.get();
    auto conn = make_timeout_connection(std::move(raw));
    auto channel = conn->open_channel();
    CRPC_REQUIRE(channel.ok());
    const auto t0 = std::chrono::steady_clock::now();
    auto d = channel.value()->next_delivery(std::chrono::milliseconds(0));
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - t0);
    CRPC_CHECK(d.ok());
    CRPC_CHECK_FALSE(d.value().present);
    CRPC_CHECK(elapsed < std::chrono::milliseconds(50));
    // With no queued event, a zero/negative timeout returns immediately
    // without blocking on the transport.
    (void)ch;
}

// A channel whose dark reads can be fed explicit byte chunks, so a test can
// deliver a partial frame, let a wait expire, then deliver the rest and verify
// the connection resumes without losing bytes or desynchronising.
struct feeding_channel final : crpc::db::channel {
    std::deque<bytes> script;
    std::deque<bytes> feed;
    std::chrono::milliseconds dark_ms{30};
    std::vector<std::chrono::nanoseconds> seen_timeouts;

    [[nodiscard]] crpc::result<bytes> read_exact(std::size_t count) override {
        return read_exact(count, dark_ms);
    }
    [[nodiscard]] crpc::result<bytes> read_exact(
        std::size_t count, std::chrono::nanoseconds timeout) override {
        seen_timeouts.push_back(timeout);
        if (!script.empty()) {
            bytes b = script.front();
            script.pop_front();
            if (b.size() < count) {
                return crpc::rpc_error{crpc::rpc_code::protocol_error, "short script"};
            }
            b.resize(count);
            return b;
        }
        if (!feed.empty()) {
            // Drain across as many queued chunks as needed to satisfy count,
            // like a stream transport would.
            bytes out;
            while (!feed.empty() && out.size() < count) {
                bytes& front = feed.front();
                const std::size_t take =
                    std::min(count - out.size(), front.size());
                out.insert(out.end(), front.begin(),
                           front.begin() + static_cast<std::ptrdiff_t>(take));
                front.erase(front.begin(),
                            front.begin() + static_cast<std::ptrdiff_t>(take));
                if (front.empty()) {
                    feed.pop_front();
                }
            }
            if (out.size() < count) {
                // Fewer bytes than requested are available: put them back on
                // timeout (zero net consumption) so a retry can resume.
                feed.push_front(out);
                if (timeout > std::chrono::nanoseconds::zero()) {
                    std::this_thread::sleep_for(
                        std::chrono::duration_cast<std::chrono::milliseconds>(timeout));
                }
                return crpc::rpc_error{crpc::rpc_code::deadline_exceeded, "partial"};
            }
            return out;
        }
        if (timeout <= std::chrono::nanoseconds::zero()) {
            return crpc::rpc_error{crpc::rpc_code::deadline_exceeded, "immediate"};
        }
        std::this_thread::sleep_for(
            std::chrono::duration_cast<std::chrono::milliseconds>(timeout));
        return crpc::rpc_error{crpc::rpc_code::deadline_exceeded, "dark"};
    }
    [[nodiscard]] crpc::status write(crpc::span<const std::byte>) override {
        return crpc::status{};
    }
    void close() noexcept override {}
};

void seed_handshake(std::deque<bytes>& script, bool with_confirm_ok = false) {
    bytes sargs;
    sargs.push_back(std::byte{0});
    sargs.push_back(std::byte{9});
    const auto et = be32_v(0);
    sargs.insert(sargs.end(), et.begin(), et.end());
    add_long_str(sargs, "PLAIN");
    add_long_str(sargs, "en_US");
    push_method_frame(script, 0, 10, 10, sargs);
    bytes targs;
    const auto cm = be16_v(2047);
    targs.insert(targs.end(), cm.begin(), cm.end());
    const auto fm = be32_v(131072);
    targs.insert(targs.end(), fm.begin(), fm.end());
    const auto hb = be16_v(0);
    targs.insert(targs.end(), hb.begin(), hb.end());
    push_method_frame(script, 0, 10, 30, targs);
    push_method_frame(script, 0, 10, 41, {});
    push_method_frame(script, 1, 20, 11, {});
    if (with_confirm_ok) {
        push_method_frame(script, 1, 85, 11, {});
    }
}

CRPC_TEST(amqp_half_frame_resumes_across_public_calls) {
    auto raw = std::make_unique<feeding_channel>();
    feeding_channel* ch = raw.get();
    seed_handshake(ch->script);
    // Deliver a complete Basic.Deliver method frame but split across two wire
    // chunks; also queue its content header/body so a completed delivery is
    // available once the method frame is reassembled.
    bytes args;
    add_short_str(args, "ct");
    const auto tag = be64_v(1);
    args.insert(args.end(), tag.begin(), tag.end());
    args.push_back(std::byte{0});
    add_short_str(args, "");
    add_short_str(args, "rk");
    std::deque<bytes> full;
    push_method_frame(full, 1, 60, 60, args);
    // full == [header7, payload, end1]; feed only a 4-byte prefix so the first
    // wait times out mid-header. Keep the rest for after the first wait.
    bytes first = full[0];
    first.resize(4);
    ch->feed.push_back(first);
    bytes rest_header(full[0].begin() + 4, full[0].end());

    crpc::mq::amqp::connection_options opts;
    opts.operation_timeout = std::chrono::milliseconds(5);
    crpc::mq::amqp::connection conn(opts, std::move(raw));
    CRPC_REQUIRE(conn.is_open());
    auto channel = conn.open_channel();
    CRPC_REQUIRE(channel.ok());

    // First wait times out mid-frame (only 4 of 7 header bytes available).
    auto d1 = channel.value()->next_delivery(std::chrono::milliseconds(15));
    CRPC_CHECK(d1.ok());
    CRPC_CHECK_FALSE(d1.value().present);
    // Release the rest of the half-read frame plus its content. The next wait
    // must resume the frame, not mistake the remaining header for a new one.
    ch->feed.push_back(rest_header);
    ch->feed.push_back(full[1]);
    ch->feed.push_back(full[2]);
    push_content_header(ch->feed, 1, 3);
    push_body(ch->feed, 1, 3);
    auto d2 = channel.value()->next_delivery(std::chrono::milliseconds(200));
    CRPC_CHECK(d2.ok());
    CRPC_CHECK(d2.value().present);
    CRPC_CHECK_EQ(std::size_t{3}, d2.value().body.size());
}

CRPC_TEST(amqp_pending_content_header_timeout_then_complete) {
    auto raw = std::make_unique<feeding_channel>();
    feeding_channel* ch = raw.get();
    seed_handshake(ch->script);
    push_basic_deliver(ch->feed, 1);
    // Method frame arrives, but no content header yet.
    crpc::mq::amqp::connection_options opts;
    opts.operation_timeout = std::chrono::milliseconds(5);
    crpc::mq::amqp::connection conn(opts, std::move(raw));
    CRPC_REQUIRE(conn.is_open());
    auto channel = conn.open_channel();
    CRPC_REQUIRE(channel.ok());

    auto d1 = channel.value()->next_delivery(std::chrono::milliseconds(15));
    CRPC_CHECK(d1.ok());
    CRPC_CHECK_FALSE(d1.value().present);
    // Now the content header/body arrive; the connection must still be usable.
    push_content_header(ch->feed, 1, 4);
    push_body(ch->feed, 1, 4);
    auto d2 = channel.value()->next_delivery(std::chrono::milliseconds(200));
    CRPC_CHECK(d2.ok());
    CRPC_CHECK(d2.value().present);
    CRPC_CHECK_EQ(std::size_t{4}, d2.value().body.size());
    CRPC_CHECK(conn.is_open());
}

CRPC_TEST(amqp_pending_content_partial_body_then_complete) {
    auto raw = std::make_unique<feeding_channel>();
    feeding_channel* ch = raw.get();
    seed_handshake(ch->script);
    push_basic_deliver(ch->feed, 1);
    push_content_header(ch->feed, 1, 6);
    // Only a 2-byte body arrives (short partial chunk -> timeout).
    push_body(ch->feed, 1, 2);
    crpc::mq::amqp::connection_options opts;
    opts.operation_timeout = std::chrono::milliseconds(5);
    crpc::mq::amqp::connection conn(opts, std::move(raw));
    CRPC_REQUIRE(conn.is_open());
    auto channel = conn.open_channel();
    CRPC_REQUIRE(channel.ok());

    auto d1 = channel.value()->next_delivery(std::chrono::milliseconds(20));
    CRPC_CHECK(d1.ok());
    CRPC_CHECK_FALSE(d1.value().present);
    // Remaining 4 body bytes arrive; must complete and deliver, no desync.
    push_body(ch->feed, 1, 4);
    auto d2 = channel.value()->next_delivery(std::chrono::milliseconds(200));
    CRPC_CHECK(d2.ok());
    CRPC_CHECK(d2.value().present);
    CRPC_CHECK_EQ(std::size_t{6}, d2.value().body.size());
    CRPC_CHECK(conn.is_open());
}

CRPC_TEST(amqp_payload_frame_timeout_resumes_across_calls) {
    auto raw = std::make_unique<feeding_channel>();
    feeding_channel* ch = raw.get();
    seed_handshake(ch->script);
    // Deliver a method frame whose PAYLOAD arrives but whose body content is
    // withheld: the 7-byte frame header is fully consumed first, then the
    // payload/end phase times out. The persistent header state must be kept.
    bytes args;
    add_short_str(args, "ct");
    const auto tag = be64_v(7);
    args.insert(args.end(), tag.begin(), tag.end());
    args.push_back(std::byte{0});
    add_short_str(args, "");
    add_short_str(args, "rk");
    std::deque<bytes> full;
    push_method_frame(full, 1, 60, 60, args);
    // Feed only the 7-byte header now; payload+end withheld until after d1.
    ch->feed.push_back(full[0]);
    bytes payload_and_end = full[1];
    payload_and_end.insert(payload_and_end.end(), full[2].begin(), full[2].end());

    crpc::mq::amqp::connection_options opts;
    opts.operation_timeout = std::chrono::milliseconds(5);
    crpc::mq::amqp::connection conn(opts, std::move(raw));
    CRPC_REQUIRE(conn.is_open());
    auto channel = conn.open_channel();
    CRPC_REQUIRE(channel.ok());

    auto d1 = channel.value()->next_delivery(std::chrono::milliseconds(15));
    CRPC_CHECK(d1.ok());
    CRPC_CHECK_FALSE(d1.value().present);
    ch->feed.push_back(payload_and_end);
    push_content_header(ch->feed, 1, 2);
    push_body(ch->feed, 1, 2);
    auto d2 = channel.value()->next_delivery(std::chrono::milliseconds(200));
    CRPC_CHECK(d2.ok());
    CRPC_CHECK(d2.value().present);
    CRPC_CHECK_EQ(std::size_t{2}, d2.value().body.size());
}

// Seeds a complete, immediately available Basic.Deliver so an extreme-timeout
// wait returns promptly once the deadline has been computed without UB. The
// saturation path maps huge timeouts to a far-future (or immediate) deadline;
// a ready delivery keeps the mock from going dark and spinning.
void seed_ready_delivery(std::deque<bytes>& script) {
    push_basic_deliver(script, 1);
    push_content_header(script, 1, 2);
    push_body(script, 1, 2);
}

CRPC_TEST(amqp_extreme_timeout_does_not_overflow) {
    // milliseconds::max() must be saturated before the ms->ns multiply. A bare
    // duration_cast multiplies INT64_MAX by 1e6 and is UB; with saturation the
    // deadline computation is clean and the queued delivery completes at once.
    auto raw = std::make_unique<timeout_script_channel>();
    auto* ch = raw.get();
    auto conn = make_timeout_connection(std::move(raw));
    seed_ready_delivery(ch->script);
    auto channel = conn->open_channel();
    CRPC_REQUIRE(channel.ok());
    const auto d = channel.value()->next_delivery(std::chrono::milliseconds::max());
    CRPC_CHECK(d.ok());
    CRPC_CHECK(d.value().present);
    CRPC_CHECK(conn->is_open());
}

CRPC_TEST(amqp_negative_extreme_timeout_does_not_overflow) {
    // milliseconds::min() must saturate too: a bare duration_cast multiplies
    // INT64_MIN by 1e6 and overflows on the negative side. Saturation to a
    // non-positive nanosecond yields "now" from deadline_after_ns (immediate
    // expiry), so the wait returns promptly with the connection still open.
    auto raw = std::make_unique<timeout_script_channel>();
    auto conn = make_timeout_connection(std::move(raw));
    auto channel = conn->open_channel();
    CRPC_REQUIRE(channel.ok());
    const auto d = channel.value()->next_delivery(std::chrono::milliseconds::min());
    CRPC_CHECK(d.ok());
    CRPC_CHECK(conn->is_open());
}

CRPC_TEST(amqp_ms_to_ns_saturation_boundary_does_not_overflow) {
    // Just above duration_cast<milliseconds>(nanoseconds::max()) the ms->ns
    // conversion must saturate instead of overflowing; just below it stays
    // exact. Both sides must complete without UB.
    const auto ns_max_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::nanoseconds::max());
    for (const auto timeout : {ns_max_ms - std::chrono::milliseconds(1),
                               ns_max_ms, ns_max_ms + std::chrono::milliseconds(1)}) {
        auto raw = std::make_unique<timeout_script_channel>();
        auto* ch = raw.get();
        auto conn = make_timeout_connection(std::move(raw));
        seed_ready_delivery(ch->script);
        auto channel = conn->open_channel();
        CRPC_REQUIRE(channel.ok());
        const auto d = channel.value()->next_delivery(timeout);
        CRPC_CHECK(d.ok());
        CRPC_CHECK(d.value().present);
        CRPC_CHECK(conn->is_open());
    }
}

CRPC_TEST_MAIN()
