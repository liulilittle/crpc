// CRPC -- C-1 regression: caching_sha2_password public-key-request flag residue.
//
// The defect: authenticate() sets requesting_public_key=true after sending the
// 0x02 public-key request, but the fast-auth (0x01 0x03) and auth-switch (0xFE)
// early-continue paths leave it set. A following 0x01||PEM packet is then taken
// as the key reply and used to RSA-OAEP encrypt (password||NUL)^nonce.
//
// These cases drive the REAL crpc::db::mysql::connection through the
// scripted-channel seam and assert the post-fix contract: the stale-flag forms
// are rejected with "unexpected mysql auth packet" and emit no ciphertext,
// while the conforming forms still encrypt/decrypt byte-for-byte. Every cipher
// is decrypted with the independent RSA-OAEP reference decoder in
// rsa_test_support.hpp, so a "no cipher emitted" assertion cannot pass merely
// because the product stopped writing -- a conforming case proves the decoder
// is wired to the real product path.
#include "rsa_test_support.hpp"
#include "test_framework.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <crpc/db/connection.hpp>
#include <crpc/db/mysql/channel.hpp>
#include <crpc/db/mysql/connection.hpp>
#include <crpc/db/mysql/protocol.hpp>
#include <crpc/error.hpp>
#include <crpc/span.hpp>

namespace {

using crpc::db::mysql::capability;
using crpc::db::mysql::channel;
using crpc::db::mysql::connection;
using crpc::db::mysql::connection_options;
using crpc::db::mysql::mask;

[[nodiscard]] std::vector<std::byte> bytes_of(std::string_view text) {
    std::vector<std::byte> out(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        out[i] = static_cast<std::byte>(static_cast<unsigned char>(text[i]));
    }
    return out;
}

void append_u16(std::vector<std::byte>& out, std::uint16_t value) {
    out.push_back(static_cast<std::byte>(value & 0xffu));
    out.push_back(static_cast<std::byte>((value >> 8) & 0xffu));
}

void append_u32(std::vector<std::byte>& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<std::byte>((value >> (8 * i)) & 0xffu));
    }
}

void append_text(std::vector<std::byte>& out, std::string_view text) {
    const std::vector<std::byte> encoded = bytes_of(text);
    out.insert(out.end(), encoded.begin(), encoded.end());
}

[[nodiscard]] std::vector<std::byte> packet(const std::vector<std::byte>& payload,
                                            std::uint8_t sequence) {
    std::vector<std::byte> out;
    out.push_back(static_cast<std::byte>(payload.size() & 0xffu));
    out.push_back(static_cast<std::byte>((payload.size() >> 8) & 0xffu));
    out.push_back(static_cast<std::byte>((payload.size() >> 16) & 0xffu));
    out.push_back(static_cast<std::byte>(sequence));
    out.insert(out.end(), payload.begin(), payload.end());
    return out;
}

[[nodiscard]] std::vector<std::byte> ok_payload(std::uint64_t affected, std::uint16_t status) {
    std::vector<std::byte> payload;
    payload.push_back(std::byte{0});
    crpc::db::mysql::append_lenenc_int(payload, affected);
    crpc::db::mysql::append_lenenc_int(payload, 0);
    append_u16(payload, status);
    append_u16(payload, 0);
    return payload;
}

constexpr std::uint32_t server_capabilities =
    mask(capability::protocol_41) | mask(capability::secure_connection) |
    mask(capability::plugin_auth) | mask(capability::transactions) |
    mask(capability::multi_results);

[[nodiscard]] std::vector<std::byte> greeting_payload(std::string_view plugin) {
    std::vector<std::byte> payload;
    payload.push_back(std::byte{10});
    append_text(payload, "8.0.36");
    payload.push_back(std::byte{0});
    append_u32(payload, 42);
    for (int i = 0; i < 8; ++i) {
        payload.push_back(static_cast<std::byte>(i + 1));
    }
    payload.push_back(std::byte{0});
    append_u16(payload, static_cast<std::uint16_t>(server_capabilities & 0xffffu));
    payload.push_back(std::byte{45});
    append_u16(payload, 2);
    append_u16(payload, static_cast<std::uint16_t>((server_capabilities >> 16) & 0xffffu));
    payload.push_back(std::byte{21});
    for (int i = 0; i < 10; ++i) {
        payload.push_back(std::byte{0});
    }
    for (int i = 0; i < 12; ++i) {
        payload.push_back(static_cast<std::byte>(i + 9));
    }
    payload.push_back(std::byte{0});
    append_text(payload, plugin);
    payload.push_back(std::byte{0});
    return payload;
}

class scripted_channel final : public channel {
public:
    std::deque<std::vector<std::byte>> incoming;
    std::vector<std::vector<std::byte>> writes;
    bool closed = false;
    bool secure = false;

    crpc::result<std::vector<std::byte>> read_exact(std::size_t count) override {
        std::vector<std::byte> out;
        out.reserve(count);
        while (out.size() < count) {
            if (incoming.empty()) {
                return crpc::rpc_error{crpc::rpc_code::eof, "scripted channel ran out"};
            }
            std::vector<std::byte>& front = incoming.front();
            const std::size_t take = std::min(count - out.size(), front.size());
            out.insert(out.end(), front.begin(),
                       front.begin() + static_cast<std::ptrdiff_t>(take));
            front.erase(front.begin(), front.begin() + static_cast<std::ptrdiff_t>(take));
            if (front.empty()) {
                incoming.pop_front();
            }
        }
        return out;
    }

    crpc::status write(crpc::span<const std::byte> data) override {
        writes.emplace_back(data.begin(), data.end());
        return crpc::status{};
    }

    void close() noexcept override { closed = true; }

    [[nodiscard]] bool is_secure() const noexcept override { return secure; }

    void push(std::vector<std::byte> data) { incoming.push_back(std::move(data)); }
};

[[nodiscard]] std::vector<std::byte> auth_more_data(std::byte marker) {
    return {std::byte{0x01}, marker};
}

[[nodiscard]] std::vector<std::byte> public_key_reply(std::string_view pem) {
    std::vector<std::byte> payload;
    payload.push_back(std::byte{0x01});
    const std::vector<std::byte> encoded = bytes_of(pem);
    payload.insert(payload.end(), encoded.begin(), encoded.end());
    return payload;
}

[[nodiscard]] std::vector<std::byte> auth_switch(std::string_view plugin, std::uint8_t first,
                                                 std::uint8_t last) {
    std::vector<std::byte> payload;
    payload.push_back(std::byte{0xfe});
    append_text(payload, plugin);
    payload.push_back(std::byte{0});
    for (std::uint16_t value = first; value <= last; ++value) {
        payload.push_back(static_cast<std::byte>(value));
    }
    payload.push_back(std::byte{0});
    payload.push_back(std::byte{0});
    return payload;
}

[[nodiscard]] std::vector<std::byte> frame_payload(const std::vector<std::byte>& frame) {
    return std::vector<std::byte>(frame.begin() + 4, frame.end());
}

[[nodiscard]] std::vector<std::byte> nonce(std::uint8_t first, std::uint8_t last) {
    std::vector<std::byte> out;
    for (std::uint16_t value = first; value <= last; ++value) {
        out.push_back(static_cast<std::byte>(value));
    }
    return out;
}

// (password || NUL) XOR cyclic scramble -- the full-auth RSA message.
[[nodiscard]] std::vector<std::byte> expected_rsa_message(std::string_view password,
                                                          const std::vector<std::byte>& scramble) {
    std::vector<std::byte> message(password.size() + 1, std::byte{0});
    for (std::size_t i = 0; i < password.size(); ++i) {
        message[i] = static_cast<std::byte>(static_cast<unsigned char>(password[i]));
    }
    for (std::size_t i = 0; i < message.size(); ++i) {
        message[i] = message[i] ^ scramble[i % scramble.size()];
    }
    return message;
}

constexpr std::size_t full_auth_key_bytes = 128; // 1024-bit modulus

struct outcome {
    bool open = false;
    bool full_auth = false;
    std::size_t writes = 0;
    bool closed = false;
    std::string err;
    bool cipher_present = false;
    bool cipher_decrypts_to_password = false;
    std::vector<std::byte> decrypted;
};

// Drives the real product authenticate() path. `expected_nonce` is the scramble
// the cipher, if any, must have been XORed with (greeting or auth-switch nonce).
[[nodiscard]] outcome run(std::vector<std::vector<std::byte>> script, std::string_view password,
                          const std::vector<std::byte>& expected_nonce) {
    auto scripted = std::unique_ptr<scripted_channel>(new scripted_channel);
    scripted_channel* raw = scripted.get();
    for (auto& frame : script) {
        raw->push(std::move(frame));
    }

    connection_options options;
    options.user = "root";
    options.password = std::string(password);
    auto session = std::unique_ptr<connection>(new connection(options, std::move(scripted)));

    outcome result;
    result.open = session->is_open();
    result.full_auth = session->used_full_authentication();
    result.writes = raw->writes.size();
    result.closed = raw->closed;
    result.err = session->connect_error().message;
    if (result.writes >= 3) {
        const std::vector<std::byte> last = frame_payload(raw->writes[result.writes - 1]);
        if (last.size() == full_auth_key_bytes) {
            result.cipher_present = true;
            const std::vector<std::byte> em = rsa_test::reference_decrypt(last);
            std::vector<std::byte> message;
            if (rsa_test::reference_oaep_decode(em, message)) {
                result.decrypted = message;
                result.cipher_decrypts_to_password =
                    (message == expected_rsa_message(password, expected_nonce));
            }
        }
    }
    return result;
}

constexpr const char* password = "s3cret";
const std::vector<std::byte> greeting_nonce = nonce(1, 20);      // 1..20
const std::vector<std::byte> switch_nonce = nonce(0x41, 0x54);   // 0x41..0x54

[[nodiscard]] std::vector<std::vector<std::byte>> base_script() {
    return {packet(greeting_payload("caching_sha2_password"), 0)};
}

[[nodiscard]] bool rejects_stale_key(const outcome& result) {
    return !result.open && !result.full_auth && !result.cipher_present &&
           result.err.find("unexpected mysql auth packet") != std::string::npos;
}

} // namespace

// --- conforming controls: the reference decryptor is wired to the real path ---

CRPC_TEST(mysql_auth_flag_conforming_full_auth_still_encrypts) {
    auto script = base_script();
    script.push_back(packet(auth_more_data(std::byte{0x04}), 2));
    script.push_back(packet(public_key_reply(rsa_test::vector_pem), 4));
    script.push_back(packet(ok_payload(0, 2), 6));

    const outcome result = run(script, password, greeting_nonce);
    CRPC_CHECK(result.open);
    CRPC_CHECK(result.full_auth);
    CRPC_CHECK_EQ(std::size_t{3}, result.writes);
    CRPC_CHECK(result.cipher_present);
    CRPC_CHECK(result.cipher_decrypts_to_password);
    CRPC_CHECK(expected_rsa_message(password, greeting_nonce) == result.decrypted);
    CRPC_CHECK(result.err.empty());
}

CRPC_TEST(mysql_auth_flag_conforming_fast_auth_unchanged) {
    auto script = base_script();
    script.push_back(packet(auth_more_data(std::byte{0x03}), 2));
    script.push_back(packet(ok_payload(0, 2), 3));

    const outcome result = run(script, password, greeting_nonce);
    CRPC_CHECK(result.open);
    CRPC_CHECK_FALSE(result.full_auth);
    CRPC_CHECK_EQ(std::size_t{1}, result.writes);
    CRPC_CHECK_FALSE(result.cipher_present);
}

// --- C-1 red forms: a stale public-key flag must not consume a later PEM -----

CRPC_TEST(mysql_auth_flag_zero_three_residue_rejects_public_key) {
    auto script = base_script();
    script.push_back(packet(auth_more_data(std::byte{0x04}), 2));
    script.push_back(packet(auth_more_data(std::byte{0x03}), 4));
    script.push_back(packet(public_key_reply(rsa_test::vector_pem), 5));
    script.push_back(packet(ok_payload(0, 2), 7));

    const outcome result = run(script, password, greeting_nonce);
    CRPC_CHECK(rejects_stale_key(result));
    CRPC_CHECK_FALSE(result.cipher_present);
    CRPC_CHECK_FALSE(result.cipher_decrypts_to_password);
}

CRPC_TEST(mysql_auth_flag_auth_switch_residue_rejects_public_key) {
    auto script = base_script();
    script.push_back(packet(auth_more_data(std::byte{0x04}), 2));
    script.push_back(packet(auth_switch("caching_sha2_password", 0x41, 0x54), 4));
    // If the stale flag were consumed here, the cipher would decrypt to
    // (password||NUL) XOR the NEW auth-switch nonce -- proven by the
    // expected_nonce passed to run(). The post-fix contract is rejection.
    script.push_back(packet(public_key_reply(rsa_test::vector_pem), 6));
    script.push_back(packet(ok_payload(0, 2), 8));

    const outcome result = run(script, password, switch_nonce);
    CRPC_CHECK(rejects_stale_key(result));
    CRPC_CHECK_FALSE(result.cipher_present);
    CRPC_CHECK_FALSE(result.cipher_decrypts_to_password);
}

// --- causal isolation: no 0x04 means no flag, so the PEM is rejected too -----

CRPC_TEST(mysql_auth_flag_no_prior_key_request_rejects_pem) {
    auto script = base_script();
    script.push_back(packet(auth_more_data(std::byte{0x03}), 2));
    script.push_back(packet(public_key_reply(rsa_test::vector_pem), 3));
    script.push_back(packet(ok_payload(0, 2), 5));

    const outcome result = run(script, password, greeting_nonce);
    CRPC_CHECK_FALSE(result.open);
    CRPC_CHECK_EQ(std::size_t{1}, result.writes);
    CRPC_CHECK_FALSE(result.cipher_present);
    CRPC_CHECK(result.err.find("unexpected mysql auth packet") != std::string::npos);
}

CRPC_TEST(mysql_auth_flag_switch_without_key_request_rejects_pem) {
    auto script = base_script();
    script.push_back(packet(auth_switch("caching_sha2_password", 0x41, 0x54), 2));
    script.push_back(packet(public_key_reply(rsa_test::vector_pem), 4));
    script.push_back(packet(ok_payload(0, 2), 6));

    const outcome result = run(script, password, switch_nonce);
    CRPC_CHECK_FALSE(result.open);
    CRPC_CHECK_EQ(std::size_t{2}, result.writes);
    CRPC_CHECK_FALSE(result.cipher_present);
}

// --- bare 0x01 (not a key reply) is rejected cleanly, never mis-parsed --------

CRPC_TEST(mysql_auth_flag_bare_auth_more_data_rejected) {
    auto script = base_script();
    script.push_back(packet(auth_more_data(std::byte{0x05}), 2));

    const outcome result = run(script, password, greeting_nonce);
    CRPC_CHECK_FALSE(result.open);
    CRPC_CHECK_FALSE(result.cipher_present);
    CRPC_CHECK(result.closed);
    CRPC_CHECK(result.err.find("unexpected mysql auth packet") != std::string::npos);
}

CRPC_TEST_MAIN()
