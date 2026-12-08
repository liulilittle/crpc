// CRPC -- E3 security/performance regression tests.
//
// Each case here pins a contract that used to be violated:
//   * base64_decode refuses malformed input (base64.hpp "malformed input is refused");
//   * the response codec preserves rpc_code::permission_denied across the wire;
//   * the response codec bounds metadata counts and metadata_list keeps a set fast;
//   * the SCRAM client bounds the server-supplied PBKDF2 iteration count.
#include "test_framework.hpp"

#include <chrono>
#include <cstddef>
#include <string>
#include <string_view>

#include <crpc/crypto/base64.hpp>
#include <crpc/db/mongo/auth.hpp>
#include <crpc/error.hpp>
#include <crpc/rpc/dispatcher.hpp>
#include <crpc/span.hpp>
#include <crpc/wire.hpp>

namespace {

[[nodiscard]] crpc::buffer make_metadata_wire(std::size_t count) {
    crpc::rpc_error error(crpc::rpc_code::unavailable, "many entries");
    for (std::size_t i = 0; i < count; ++i) {
        error.metadata.set("k" + std::to_string(i), "v");
    }
    crpc::buffer out;
    (void)crpc::rpc::encode_response(crpc::rpc_code::unavailable, error, {}, out);
    return out;
}

// A hand-built error envelope with `count` real entries. The encoder clamps
// its own output to 4096, so a hostile peer is simulated by appending entries
// to the wire after the encoder has written its (clamped) meta_count -- but the
// decoder trusts the declared count, so a small declared count is not what we
// want. Instead build a raw envelope that declares `count` and supplies that
// many tiny key/value pairs, proving the decoder would accept them unbounded
// (and spend O(N^2) in metadata_list::set) without the reader cap.
[[nodiscard]] crpc::buffer make_raw_meta_count_wire(std::uint16_t count) {
    crpc::buffer out;
    (void)out.push_back(std::byte{1}); // error status
    (void)out.push_back(std::byte{3}); // varint rpc_code = unavailable
    (void)out.push_back(std::byte{0}); // retryable
    (void)out.push_back(std::byte{0}); // retry_after varint
    const std::byte zero[2] = {std::byte{0}, std::byte{0}};
    (void)out.append(zero, 2); // message_length = 0
    const std::byte lo{static_cast<unsigned char>(count & 0xFFu)};
    const std::byte hi{static_cast<unsigned char>(count >> 8)};
    (void)out.push_back(lo);
    (void)out.push_back(hi);
    // One key/value pair per entry: key_length=0, value_length=0.
    const std::byte entry[4] = {std::byte{0}, std::byte{0}, std::byte{0}, std::byte{0}};
    for (std::uint16_t i = 0; i < count; ++i) {
        (void)out.append(entry, 4);
    }
    return out;
}

} // namespace

// --- A4-01: strict base64 -----------------------------------------------------

CRPC_TEST(base64_decode_refuses_noncanonical_padding_and_tail_bits) {
    using crpc::crypto::base64_decode;

    // Neither the padding characters nor a partial group is a valid encoding.
    CRPC_CHECK_FALSE(static_cast<bool>(base64_decode("=")));
    CRPC_CHECK_FALSE(static_cast<bool>(base64_decode("==")));
    CRPC_CHECK_FALSE(static_cast<bool>(base64_decode("AA=")));
    CRPC_CHECK_FALSE(static_cast<bool>(base64_decode("AAA")));
    CRPC_CHECK_FALSE(static_cast<bool>(base64_decode("A===")));
    CRPC_CHECK_FALSE(static_cast<bool>(base64_decode("AAAA=")));

    // AB== has a non-zero low nibble; it must not decode to the same byte as AA==.
    CRPC_CHECK_FALSE(static_cast<bool>(base64_decode("AB==")));

    // Canonical encodings still round-trip (the encoder emits exactly these).
    CRPC_CHECK_EQ(std::string("\x00", 1), base64_decode("AA==").value());
    CRPC_CHECK_EQ(std::string("f"), base64_decode("Zg==").value());
    CRPC_CHECK_EQ(std::string("fo"), base64_decode("Zm8=").value());
    CRPC_CHECK_EQ(std::string("foo"), base64_decode("Zm9v").value());
}

// --- A4-02: permission_denied wire round-trip --------------------------------

CRPC_TEST(decode_response_preserves_permission_denied_wire_code) {
    crpc::rpc_error error(crpc::rpc_code::permission_denied, "denied");
    crpc::buffer wire;
    CRPC_CHECK(crpc::rpc::encode_response(crpc::rpc_code::permission_denied, error, {}, wire)
                   .ok());

    crpc::rpc_code code = crpc::rpc_code::ok;
    crpc::rpc_error decoded;
    crpc::span<const std::byte> body;
    CRPC_CHECK(crpc::rpc::decode_response(wire.readable(), code, decoded, body).ok());
    CRPC_CHECK(code == crpc::rpc_code::permission_denied);
}

// --- A5-04: metadata bound + set cost ----------------------------------------

CRPC_TEST(metadata_list_set_updates_existing_key_and_keeps_order) {
    crpc::metadata_list list;
    list.set("a", "1");
    list.set("b", "2");
    list.set("a", "3");
    CRPC_CHECK_EQ(std::size_t{2}, list.size());
    CRPC_CHECK(list.find("a") != nullptr);
    CRPC_CHECK(list.find("b") != nullptr);
    CRPC_CHECK_EQ(std::string("3"), *list.find("a"));
    CRPC_CHECK_EQ(std::string("2"), *list.find("b"));
    CRPC_CHECK_EQ(std::string("a"), list.begin()->first);
    CRPC_CHECK_EQ(std::string("b"), (++list.begin())->first);
}

CRPC_TEST(decode_response_rejects_excessive_metadata_count) {
    // A hostile response can claim 5000 entries in a tiny frame; without a
    // bound the reader spends O(N^2) time in metadata_list::set. The bounded
    // reader refuses instead.
    const crpc::buffer wire = make_raw_meta_count_wire(5000);
    crpc::rpc_code code = crpc::rpc_code::ok;
    crpc::rpc_error decoded;
    crpc::span<const std::byte> body;
    const crpc::status st = crpc::rpc::decode_response(wire.readable(), code, decoded, body);
    CRPC_CHECK_FALSE(st.ok());

    // A normal-size error still decodes fully.
    const crpc::buffer small = make_metadata_wire(3);
    CRPC_CHECK(crpc::rpc::decode_response(small.readable(), code, decoded, body).ok());
    CRPC_CHECK_EQ(std::size_t{3}, decoded.metadata.size());
}

// --- A4-05: SCRAM iteration count bound --------------------------------------

CRPC_TEST(scram_client_refuses_excessive_iteration_count) {
    crpc::db::mongo::scram_client client("user", "pw",
                                         crpc::db::mongo::auth_mechanism::scram_sha_256,
                                         "clientnonce");
    // i=1000001 is just above the client cap. An unbounded client would burn
    // roughly a second of PBKDF2 and accept the challenge instead.
    const auto result = client.on_server_first("r=clientnoncesrv,s=c2FsdA==,i=1000001");
    CRPC_CHECK_FALSE(static_cast<bool>(result));
    // code() is safe on both success and failure; error() would terminate on a
    // success, which is exactly what an unbounded client produces here.
    CRPC_CHECK(result.code() == crpc::rpc_code::failed_precondition);
}

CRPC_TEST(scram_client_accepts_minimum_iteration_count) {
    crpc::db::mongo::scram_client client("user", "pw",
                                         crpc::db::mongo::auth_mechanism::scram_sha_256,
                                         "clientnonce");
    const auto result = client.on_server_first("r=clientnoncesrv,s=c2FsdA==,i=4096");
    CRPC_CHECK(static_cast<bool>(result));
}

CRPC_TEST_MAIN()
