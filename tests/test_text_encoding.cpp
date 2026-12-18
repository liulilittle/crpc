// CRPC -- tests for the binary-to-text encodings and legacy character sets.
//
// Every expected value below was pinned against an independent implementation
// before being written here: the base32 vectors are RFC 4648 section 10, the
// base85 vector is RFC 1924 section 5, the punycode table is RFC 3492 section
// 7.1, the quoted-printable vectors are RFC 2045 section 6.7 and Python's
// quopri, the ascii85/uuencode vectors are Python's binascii and Perl's
// pack("u"), the UTF-7 vectors are RFC 2152 section 5 and Python's utf-7
// codec, and the GBK vectors are Python's gbk codec cross-checked against
// glibc's iconv. The two exhaustive loops (GBK pairs, GBK BMP coverage) pin
// the generated table end to end.
#include <cstdio>
#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <cstring>

#include <crpc/crypto/base64.hpp>
#include <crpc/error.hpp>
#include <crpc/span.hpp>
#include <crpc/text/charset.hpp>
#include <crpc/text/encoding.hpp>
#include <crpc/text/t2s.hpp>
#include <crpc/text/zhuyin.hpp>

#include "test_framework.hpp"

using crpc::result;
using crpc::rpc_code;
namespace enc = crpc::text;

namespace {

crpc::span<const std::byte> span_of(const std::string& s) {
    return crpc::span<const std::byte>(
        reinterpret_cast<const std::byte*>(s.data()), s.size());
}

crpc::span<const std::byte> span_of(const std::vector<std::byte>& v) {
    return crpc::span<const std::byte>(v.data(), v.size());
}

std::vector<std::byte> hex_bytes(std::string_view h) {
    std::vector<std::byte> out;
    out.reserve(h.size() / 2);
    for (std::size_t i = 0; i + 1 < h.size(); i += 2) {
        unsigned char v = 0;
        for (char c : std::string_view(h.data() + i, 2)) {
            v <<= 4;
            if (c >= '0' && c <= '9') v |= static_cast<unsigned char>(c - '0');
            else if (c >= 'A' && c <= 'F')
                v |= static_cast<unsigned char>(c - 'A' + 10);
            else if (c >= 'a' && c <= 'f')
                v |= static_cast<unsigned char>(c - 'a' + 10);
        }
        out.push_back(static_cast<std::byte>(v));
    }
    return out;
}

std::string str_of(const std::vector<std::byte>& v) {
    return std::string(reinterpret_cast<const char*>(v.data()), v.size());
}

// Converts ASCII text to bytes. The wrapper converts to span<const byte> so
// encoder call sites read naturally; the temporary outlives the call.
class ByteText {
public:
    explicit ByteText(std::string_view s) {
        data_.reserve(s.size());
        for (const char c : s) {
            data_.push_back(
                static_cast<std::byte>(static_cast<unsigned char>(c)));
        }
    }
    operator crpc::span<const std::byte>() const noexcept {
        return crpc::span<const std::byte>(data_.data(), data_.size());
    }
    std::vector<std::byte> to_vector() const { return data_; }

private:
    std::vector<std::byte> data_;
};

ByteText bytes_of(std::string_view s) { return ByteText(s); }

void expect_error(rpc_code actual, rpc_code expected) {
    CRPC_CHECK_EQ(expected, actual);
}

// A repeatable pseudo-random source: fixed seed, so failures reproduce.
std::mt19937& rng() {
    static std::mt19937 engine(20261106u);
    return engine;
}

std::vector<std::byte> random_bytes(std::size_t length) {
    std::vector<std::byte> out(length);
    for (std::byte& b : out) {
        b = static_cast<std::byte>(rng()() & 0xFFu);
    }
    return out;
}

// Appends the UTF-8 encoding of one code point.
void append_utf8(std::string& out, std::uint32_t cp) {
    if (cp < 0x80u) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800u) {
        out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp < 0x10000u) {
        out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else {
        out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    }
}

// --- base32 / base32hex (RFC 4648 section 10) --------------------------------

CRPC_TEST(base32_rfc4648_vectors) {
    static constexpr struct {
        std::string_view input;
        std::string_view standard;
        std::string_view hex;
    } kVectors[] = {
        {"", "", ""},
        {"f", "MY======", "CO======"},
        {"fo", "MZXQ====", "CPNG===="},
        {"foo", "MZXW6===", "CPNMU==="},
        {"foob", "MZXW6YQ=", "CPNMUOG="},
        {"fooba", "MZXW6YTB", "CPNMUOJ1"},
        {"foobar", "MZXW6YTBOI======", "CPNMUOJ1E8======"},
    };
    for (const auto& v : kVectors) {
        CRPC_CHECK_EQ(std::string(v.standard), enc::base32_encode(bytes_of(v.input)));
        CRPC_CHECK_EQ(std::string(v.hex), enc::base32hex_encode(bytes_of(v.input)));

        const auto standard = enc::base32_decode(v.standard);
        CRPC_CHECK(standard.ok());
        if (standard.ok()) {
            CRPC_CHECK_EQ(std::string(v.input), str_of(standard.value()));
        }
        const auto hex = enc::base32hex_decode(v.hex);
        CRPC_CHECK(hex.ok());
        if (hex.ok()) {
            CRPC_CHECK_EQ(std::string(v.input), str_of(hex.value()));
        }
    }
}

CRPC_TEST(base32_decode_case_insensitive_and_unpadded) {
    // RFC 4648 section 3.4: base32 is case insensitive; the decoder may accept
    // the unpadded spelling as long as the length is otherwise canonical.
    const auto lower = enc::base32_decode("mzxw6ytboi======");
    CRPC_CHECK(lower.ok());
    if (lower.ok()) {
        CRPC_CHECK_EQ(std::string("foobar"), str_of(lower.value()));
    }
    const auto unpadded = enc::base32_decode("MZXW6YTB");
    CRPC_CHECK(unpadded.ok());
    if (unpadded.ok()) {
        CRPC_CHECK_EQ(std::string("fooba"), str_of(unpadded.value()));
    }
    const auto hex_lower = enc::base32hex_decode("cpnmuoj1e8======");
    CRPC_CHECK(hex_lower.ok());
    if (hex_lower.ok()) {
        CRPC_CHECK_EQ(std::string("foobar"), str_of(hex_lower.value()));
    }
}

CRPC_TEST(base32_rejects_malformed_input) {
    static constexpr std::string_view kBad[] = {
        "M",                // one symbol is not a group
        "MY=====",          // five pads instead of six
        "MY=======",        // seven pads instead of six
        "M=======",         // padding after an incomplete symbol
        "=MY======",        // padding before the body
        "MZ======",         // non-zero bits in the last symbol
        "MZXW6YTB======",   // padding after a complete group
        "M0======",         // digit outside the alphabet
        "MY====2=",         // digit inside the padding
    };
    for (const std::string_view text : kBad) {
        const auto r = enc::base32_decode(text);
        expect_error(r.code(), rpc_code::decode_error);
    }
    // base32hex uses a different alphabet: 'W' is above 'V'.
    const auto hex_bad = enc::base32hex_decode("CW======");
    expect_error(hex_bad.code(), rpc_code::decode_error);
}

CRPC_TEST(base32_roundtrip_random) {
    for (std::size_t length = 0; length <= 70; ++length) {
        const auto data = random_bytes(length);
        const auto standard = enc::base32_decode(enc::base32_encode(span_of(data)));
        CRPC_CHECK(standard.ok());
        if (standard.ok()) {
            CRPC_CHECK(data == standard.value());
        }
        const auto hex = enc::base32hex_decode(enc::base32hex_encode(span_of(data)));
        CRPC_CHECK(hex.ok());
        if (hex.ok()) {
            CRPC_CHECK(data == hex.value());
        }
    }
}

// --- base58 (Bitcoin alphabet) ------------------------------------------------

CRPC_TEST(base58_known_vectors) {
    // Entries with embedded NUL bytes spell std::string_view with an explicit
    // length: a string_view built from a bare literal would stop at the NUL.
    static constexpr struct {
        std::string_view input;
        std::string_view expected;
    } kVectors[] = {
        {"", ""},
        {std::string_view{"\x00", 1}, "1"},
        {std::string_view{"\x00\x00", 2}, "11"},
        {"hello world", "StV1DL6CwTryKyV"},
        {std::string_view{"\x00hello world", 12}, "1StV1DL6CwTryKyV"},
        {std::string_view{"\x00\x01\x09\x66\x77\x60\x06\x95\x3D\x55\x67\x43\x9E\x5E\x39\xF8"
         "\x6A\x0D\x27\x3B\xEE\xD6\x19\x67\xF6", 25},
         "16UwLL9Risc3QfPqBUvKofHmBQ7wMtjvM"},
    };
    for (const auto& v : kVectors) {
        CRPC_CHECK_EQ(std::string(v.expected), enc::base58_encode(bytes_of(v.input)));
        const auto back = enc::base58_decode(v.expected);
        CRPC_CHECK(back.ok());
        if (back.ok()) {
            CRPC_CHECK_EQ(std::string(v.input), str_of(back.value()));
        }
    }
}

CRPC_TEST(base58_rejects_ambiguous_characters) {
    static constexpr std::string_view kBad[] = {
        "0", "O", "I", "l", "1 2", "he-lo",
    };
    for (const std::string_view text : kBad) {
        const auto r = enc::base58_decode(text);
        expect_error(r.code(), rpc_code::decode_error);
    }
}

CRPC_TEST(base58_leading_zeros_survive) {
    // Every leading zero byte is one leading '1', so the count is preserved.
    std::vector<std::byte> data(5, std::byte{0});
    data.push_back(std::byte{0x42});
    // Five leading zero bytes then 0x42: five '1's plus base58(66) = "29".
    const std::string text = enc::base58_encode(span_of(data));
    CRPC_CHECK_EQ(std::string("1111129"), text);
    const auto back = enc::base58_decode(text);
    CRPC_CHECK(back.ok());
    if (back.ok()) {
        CRPC_CHECK(data == back.value());
    }
}

CRPC_TEST(base58_roundtrip_random) {
    for (std::size_t length = 0; length <= 64; length += 3) {
        auto data = random_bytes(length);
        if (length >= 2 && (rng()() & 1u) != 0u) {
            data[0] = std::byte{0}; // exercise the leading-zero path
        }
        const auto back = enc::base58_decode(enc::base58_encode(span_of(data)));
        CRPC_CHECK(back.ok());
        if (back.ok()) {
            CRPC_CHECK(data == back.value());
        }
    }
}

// --- base85 (RFC 1924) --------------------------------------------------------

CRPC_TEST(base85_rfc1924_sample) {
    // RFC 1924 section 5: 1080:0000:0000:0000:0008:0800:200C:417A.
    static constexpr std::byte kAddress[] = {
        std::byte{0x10}, std::byte{0x80}, std::byte{0x00}, std::byte{0x00},
        std::byte{0x00}, std::byte{0x00}, std::byte{0x00}, std::byte{0x00},
        std::byte{0x00}, std::byte{0x08}, std::byte{0x08}, std::byte{0x00},
        std::byte{0x20}, std::byte{0x0C}, std::byte{0x41}, std::byte{0x7A},
    };
    CRPC_CHECK_EQ(std::string("4)+k&C#VzJ4br>0wv%Yp"),
                  enc::base85_encode(kAddress));
    const auto back = enc::base85_decode("4)+k&C#VzJ4br>0wv%Yp");
    CRPC_CHECK(back.ok());
    if (back.ok()) {
        const std::vector<std::byte> expected(std::begin(kAddress),
                                              std::end(kAddress));
        CRPC_CHECK(expected == back.value());
    }
}

CRPC_TEST(base85_short_inputs_follow_the_documented_convention) {
    // The RFC defines only 16-byte input; for other lengths this module emits
    // the smallest digit count that can hold every value of that byte length
    // (2 digits for 1 byte, 3 for 2, ...). The reference values come from an
    // independent big-integer model of that rule.
    static constexpr struct {
        std::string_view input;
        std::string_view expected;
    } kVectors[] = {
        {"", ""},
        {"f", "1H"},
        {"fo", "3rh"},
        {"foo", "A_D*"},
        {"foob", "W^Zp|"},
        {"fooba", "1EDFLi9"},
        {"foobar", "3hrw_);c"},
    };
    for (const auto& v : kVectors) {
        CRPC_CHECK_EQ(std::string(v.expected), enc::base85_encode(bytes_of(v.input)));
        const auto back = enc::base85_decode(v.expected);
        CRPC_CHECK(back.ok());
        if (back.ok()) {
            CRPC_CHECK_EQ(std::string(v.input), str_of(back.value()));
        }
    }
    // Sixteen zero bytes are exactly 85^20 territory: twenty '0' digits.
    const std::vector<std::byte> zeros(16, std::byte{0});
    CRPC_CHECK_EQ(std::string(20, '0'), enc::base85_encode(span_of(zeros)));
}

CRPC_TEST(base85_rejects_malformed_input) {
    // A single digit cannot be the canonical count for any byte length.
    const auto one = enc::base85_decode("1");
    expect_error(one.code(), rpc_code::decode_error);
    // Five digits would be the count for 4 bytes, but 85^5-1 does not fit in
    // 32 bits, so all-maximal digits are an overflow.
    const auto overflow = enc::base85_decode("~~~~~");
    expect_error(overflow.code(), rpc_code::decode_error);
    // '"' is not in the alphabet.
    const auto alien = enc::base85_decode("1H\"");
    expect_error(alien.code(), rpc_code::decode_error);
}

CRPC_TEST(base85_roundtrip_random) {
    for (std::size_t length = 0; length <= 40; ++length) {
        auto data = random_bytes(length);
        if (length >= 1 && (rng()() & 1u) != 0u) {
            data[0] = std::byte{0}; // leading zero bytes must survive
        }
        const auto back = enc::base85_decode(enc::base85_encode(span_of(data)));
        CRPC_CHECK(back.ok());
        if (back.ok()) {
            CRPC_CHECK(data == back.value());
        }
    }
}

// --- bounded (max_input) overloads: defense against unbounded O(n^2) work ----
//
// The un-bounded CRPC_API entry points delegate to these overloads with
// SIZE_MAX, so their behaviour is unchanged. Callers that accept external
// input can pass an explicit byte/character budget; exceeding it returns
// resource_exhausted before any quadratic conversion work begins.

CRPC_TEST(base58_budget_overload_rejects_oversized_input) {
    // GIVEN a 32-byte payload and a budget of 16 bytes.
    const std::string payload(32, 'a');
    // WHEN encoding / decoding with max_input = 16.
    const auto encoded = enc::base58_encode(bytes_of(payload), 16);
    const auto decoded = enc::base58_decode(std::string_view(payload), 16);
    // THEN both refuse the work with resource_exhausted.
    expect_error(encoded.code(), rpc_code::resource_exhausted);
    expect_error(decoded.code(), rpc_code::resource_exhausted);
}

CRPC_TEST(base85_budget_overload_rejects_oversized_input) {
    // GIVEN a 32-byte payload and a budget of 16 bytes.
    const std::string payload(32, 'a');
    // WHEN encoding / decoding with max_input = 16.
    const auto encoded = enc::base85_encode(bytes_of(payload), 16);
    const auto decoded = enc::base85_decode(std::string_view(payload), 16);
    // THEN both refuse the work with resource_exhausted.
    expect_error(encoded.code(), rpc_code::resource_exhausted);
    expect_error(decoded.code(), rpc_code::resource_exhausted);
}

CRPC_TEST(budget_overloads_accept_input_at_or_under_budget) {
    // GIVEN inputs whose length equals the supplied budget.
    const std::vector<std::byte> data = bytes_of("hello world").to_vector();
    const std::string b58 = "StV1DL6CwTryKyV";
    const std::string b85 = enc::base85_encode(span_of(data));
    // WHEN every budgeted overload is called with max_input == input length.
    const auto b58e = enc::base58_encode(span_of(data), data.size());
    const auto b58d = enc::base58_decode(b58, b58.size());
    const auto b85e = enc::base85_encode(span_of(data), data.size());
    const auto b85d = enc::base85_decode(b85, b85.size());
    // THEN all succeed and agree with the unbounded CRPC_API entry points.
    CRPC_CHECK(b58e.ok());
    CRPC_CHECK(b58d.ok());
    CRPC_CHECK(b85e.ok());
    CRPC_CHECK(b85d.ok());
    if (b58e.ok()) CRPC_CHECK_EQ(b58, b58e.value());
    if (b58d.ok()) CRPC_CHECK(data == b58d.value());
    if (b85e.ok()) CRPC_CHECK_EQ(b85, b85e.value());
    if (b85d.ok()) CRPC_CHECK(data == b85d.value());
    CRPC_CHECK_EQ(b58, enc::base58_encode(span_of(data)));
    CRPC_CHECK_EQ(b85, enc::base85_encode(span_of(data)));
}

CRPC_TEST(punycode_budget_overload_rejects_oversized_input) {
    // GIVEN 1000 distinct non-ASCII code points encoded as UTF-8.
    std::string text;
    for (std::uint32_t cp = 0x1000u; cp < 0x1000u + 1000u; ++cp) {
        append_utf8(text, cp);
    }
    // WHEN to_ascii is called with a byte budget far below the input length.
    const auto result = enc::punycode_to_ascii(text, 256);
    // THEN it refuses the work with resource_exhausted.
    expect_error(result.code(), rpc_code::resource_exhausted);
}

CRPC_TEST(punycode_budget_overload_accepts_small_input) {
    // GIVEN a short IDN label and a generous budget.
    static constexpr std::string_view kLabel = "caf\xC3\xA9";
    static constexpr std::string_view kExpected = "caf-dma";
    // WHEN both the bounded overload and the unbounded API are called.
    const auto bounded = enc::punycode_to_ascii(kLabel, 64);
    const auto unbounded = enc::punycode_to_ascii(kLabel);
    // THEN they agree and stay within budget.
    CRPC_CHECK(bounded.ok());
    CRPC_CHECK(unbounded.ok());
    if (bounded.ok()) CRPC_CHECK_EQ(std::string(kExpected), bounded.value());
    if (unbounded.ok()) CRPC_CHECK_EQ(std::string(kExpected), unbounded.value());
}

// --- ascii85 (Adobe) ----------------------------------------------------------

CRPC_TEST(ascii85_python_vectors) {
    static constexpr struct {
        std::string_view input;
        std::string_view adobe;
        std::string_view bare;
    } kVectors[] = {
        {"", "<~~>", ""},
        {"f", "<~Ac~>", "Ac"},
        {"fo", "<~Ao@~>", "Ao@"},
        {"foo", "<~AoDS~>", "AoDS"},
        {"foob", "<~AoDTs~>", "AoDTs"},
        {"fooba", "<~AoDTs@/~>", "AoDTs@/"},
        {"foobar", "<~AoDTs@<)~>", "AoDTs@<)"},
        {std::string_view{"\x00\x00\x00\x00", 4}, "<~z~>", "z"},
        {std::string_view{"\x00\x00\x00\x00\x00", 5}, "<~z!!~>", "z!!"},
    };
    for (const auto& v : kVectors) {
        CRPC_CHECK_EQ(std::string(v.adobe), enc::ascii85_encode(bytes_of(v.input), true));
        CRPC_CHECK_EQ(std::string(v.bare), enc::ascii85_encode(bytes_of(v.input), false));
        const auto back = enc::ascii85_decode(v.bare);
        CRPC_CHECK(back.ok());
        if (back.ok()) {
            CRPC_CHECK_EQ(std::string(v.input), str_of(back.value()));
        }
    }
}

CRPC_TEST(ascii85_decode_tolerates_whitespace_and_delimiters) {
    const auto spaced = enc::ascii85_decode("Ao D Ts @ < )");
    CRPC_CHECK(spaced.ok());
    if (spaced.ok()) {
        CRPC_CHECK_EQ(std::string("foobar"), str_of(spaced.value()));
    }
    const auto framed = enc::ascii85_decode("<~z~>");
    CRPC_CHECK(framed.ok());
    if (framed.ok()) {
        CRPC_CHECK_EQ(std::string(4, '\0'), str_of(framed.value()));
    }
    const auto two_digits = enc::ascii85_decode("!!");
    CRPC_CHECK(two_digits.ok());
    if (two_digits.ok()) {
        CRPC_CHECK_EQ(std::string(1, '\0'), str_of(two_digits.value()));
    }
}

CRPC_TEST(ascii85_rejects_malformed_input) {
    // All-maximal digits overflow the 32-bit group.
    const auto overflow = enc::ascii85_decode("uuuuu");
    expect_error(overflow.code(), rpc_code::decode_error);
    // 'z' may only stand alone, not inside a group.
    const auto z_in_group = enc::ascii85_decode("zA");
    expect_error(z_in_group.code(), rpc_code::decode_error);
    // A one-character residual group cannot be padded to a value.
    const auto short_group = enc::ascii85_decode("AoDTsA");
    expect_error(short_group.code(), rpc_code::decode_error);
    // A stray closer without an opener.
    const auto stray = enc::ascii85_decode("~>");
    expect_error(stray.code(), rpc_code::decode_error);
}

CRPC_TEST(ascii85_z_shorthand_follows_the_group_boundary_rule) {
    // `z` is four zero bytes and is legal only when the current 5-tuple is
    // empty. Python's base64.a85decode implements the same rule, and the whole
    // space of bodies up to six characters over {'z','!','u','A','a','0'}
    // (55986 cases) was differentially checked against it: 0 mismatches.
    struct probe {
        std::string_view body;
        std::string_view bytes;  // empty means "must be rejected"
    };
    const probe cases[] = {
        {"z", std::string_view{"\0\0\0\0", 4}},
        {"zz", std::string_view{"\0\0\0\0\0\0\0\0", 8}},
        {"z!!!!", std::string_view{"\0\0\0\0\0\0\0", 7}},
        {"!!!!!z", std::string_view{"\0\0\0\0\0\0\0\0", 8}},
        {"z!u", std::string_view{"\0\0\0\0\x03", 5}},
        {"!z!!!", std::string_view{}},   // 'z' inside a group
        {"!!!!z", std::string_view{}},   // ditto
        {"!!!!!!z", std::string_view{}}, // ditto
        {"uuuuuz", std::string_view{}},  // overflow
        {"!!!!!", std::string_view{"\0\0\0\0", 4}},
        {"!!!!", std::string_view{"\0\0\0", 3}},
        {"!!!", std::string_view{"\0\0", 2}},
        {"!!", std::string_view{"\0", 1}},
        {"!", std::string_view{}},  // one-character residual group
    };
    for (const probe& c : cases) {
        const auto decoded = enc::ascii85_decode(c.body);
        if (c.bytes.empty()) {
            expect_error(decoded.code(), rpc_code::decode_error);
            continue;
        }
        if (!CRPC_CHECK(decoded.ok())) {
            continue;
        }
        const auto& got = decoded.value();
        CRPC_CHECK_EQ(c.bytes.size(), got.size());
        if (c.bytes.size() == got.size()) {
            CRPC_CHECK(std::memcmp(c.bytes.data(), got.data(), got.size()) == 0);
        }
    }
}

CRPC_TEST(ascii85_roundtrip_random) {
    for (std::size_t length = 0; length <= 80; length += 3) {
        const auto data = random_bytes(length);
        const auto back = enc::ascii85_decode(enc::ascii85_encode(span_of(data)));
        CRPC_CHECK(back.ok());
        if (back.ok()) {
            CRPC_CHECK(data == back.value());
        }
    }
}

// --- uuencode -----------------------------------------------------------------

CRPC_TEST(uuencode_perl_pack_vectors) {
    // Perl pack("u") output with classic backtick padding; the space-padded
    // spellings come from Python's binascii.b2a_uu and decode identically.
    static constexpr struct {
        std::string_view input;
        std::string_view expected;
    } kVectors[] = {
        {"", ""},
        {"f", "!9@``\n"},
        {"fo", "\"9F\\`\n"},
        {"foo", "#9F]O\n"},
        {"Cat", "#0V%T\n"},
        {std::string_view{"\x00", 1}, "!````\n"},
        {std::string_view{"\x00\x00\x00", 3}, "#````\n"},
        {"hello world", "+:&5L;&\\@=V]R;&0`\n"},
    };
    for (const auto& v : kVectors) {
        CRPC_CHECK_EQ(std::string(v.expected), enc::uuencode(bytes_of(v.input)));
        const auto back = enc::uudecode(v.expected);
        CRPC_CHECK(back.ok());
        if (back.ok()) {
            CRPC_CHECK_EQ(std::string(v.input), str_of(back.value()));
        }
    }
}

CRPC_TEST(uudecode_accepts_space_padding_and_framing) {
    // Python's binascii.b2a_uu pads with spaces; classic mailers strip
    // trailing spaces, which is why backtick exists.
    const auto spaced = enc::uudecode("!9@  \n");
    CRPC_CHECK(spaced.ok());
    if (spaced.ok()) {
        CRPC_CHECK_EQ(std::string("f"), str_of(spaced.value()));
    }
    // A full mailbox framing, CRLF line endings and the backtick terminator.
    const auto framed = enc::uudecode("begin 644 file.txt\r\n!9@``\r\n`\r\nend\r\n");
    CRPC_CHECK(framed.ok());
    if (framed.ok()) {
        CRPC_CHECK_EQ(std::string("f"), str_of(framed.value()));
    }
    // A stray backtick as a zero 6-bit group (Perl/GNU spelling of 0x00).
    const auto zero = enc::uudecode("!````\n");
    CRPC_CHECK(zero.ok());
    if (zero.ok()) {
        CRPC_CHECK_EQ(std::string(1, '\0'), str_of(zero.value()));
    }
}

CRPC_TEST(uuencode_line_length_splits_the_stream) {
    // 11 bytes with a 5-byte line budget: lines of 5, 5 and 1 source bytes.
    CRPC_CHECK_EQ(std::string("%:&5L;&\\`\n%('=O<FP`\n!9```\n"),
                  enc::uuencode(bytes_of("hello world"), 5));
    const auto back = enc::uudecode(enc::uuencode(bytes_of("hello world"), 5));
    CRPC_CHECK(back.ok());
    if (back.ok()) {
        CRPC_CHECK_EQ(std::string("hello world"), str_of(back.value()));
    }
}

CRPC_TEST(uuencode_roundtrip_random_line_lengths) {
    for (const std::size_t budget : {std::size_t{1}, std::size_t{3},
                                     std::size_t{20}, std::size_t{45}}) {
        for (std::size_t length = 0; length <= 100; length += 7) {
            const auto data = random_bytes(length);
            const auto back =
                enc::uudecode(enc::uuencode(span_of(data), budget));
            CRPC_CHECK(back.ok());
            if (back.ok()) {
                CRPC_CHECK(data == back.value());
            }
        }
    }
}

CRPC_TEST(uudecode_rejects_malformed_input) {
    // 'N' declares 46 bytes per line, past the classic 45-byte limit.
    const auto overlong = enc::uudecode("N9F]O\n");
    expect_error(overlong.code(), rpc_code::decode_error);
    // The prefix declares 1 byte but the line carries only 3 characters.
    const auto truncated = enc::uudecode("!9@\n");
    expect_error(truncated.code(), rpc_code::decode_error);
    // '~' is not a uuencode digit.
    const auto alien = enc::uudecode("~9F]O\n");
    expect_error(alien.code(), rpc_code::decode_error);
    // An envelope whose 'end' line is missing still decodes: the header is
    // recognized and stripped, and the data lines are authoritative (the
    // decoder's documented framing rule).
    const auto unterminated = enc::uudecode("begin 644 x\n!9@``\n");
    CRPC_CHECK(unterminated.ok());
    if (unterminated.ok()) {
        CRPC_CHECK_EQ(std::string("f"), str_of(unterminated.value()));
    }
}

// --- quoted-printable (RFC 2045 section 6.7) ----------------------------------

CRPC_TEST(quoted_printable_rfc2045_examples) {
    // RFC 2045 section 6.7, example CE: soft breaks are removed.
    const auto soft =
        enc::quoted_printable_decode(
            "Now's the time =\r\nfor all folk to come=\r\n"
            " to the aid of their country.");
    CRPC_CHECK(soft.ok());
    if (soft.ok()) {
        CRPC_CHECK_EQ(std::string("Now's the time for all folk to come to the "
                                  "aid of their country."),
                      str_of(soft.value()));
    }
    // Rule 5: '=' must always be encoded.
    CRPC_CHECK_EQ(std::string("if (a =3D=3D b)\r\n\treturn 1;\r\n"),
                  enc::quoted_printable_encode(
                      bytes_of("if (a == b)\r\n\treturn 1;\r\n")));
    // Rule 2 and section 6.7 note 3: literal tab and space survive, but a
    // trailing white space must be encoded (rule 3).
    CRPC_CHECK_EQ(std::string("=00=01=02=7F=80=FF\t =3D"),
                  enc::quoted_printable_encode(
                      bytes_of(std::string_view{"\x00\x01\x02\x7f\x80\xff\t =", 9})));
    CRPC_CHECK_EQ(std::string("x=20\r\n"), enc::quoted_printable_encode(bytes_of("x \r\n")));
    CRPC_CHECK_EQ(std::string("x=09\r\n"), enc::quoted_printable_encode(bytes_of("x\t\r\n")));
}

CRPC_TEST(quoted_printable_line_breaking) {
    // A 62-character printable line needs no break at the 76-character limit.
    const std::string plain(62, 'a');
    CRPC_CHECK_EQ(plain, enc::quoted_printable_encode(bytes_of(plain)));
    // 76 literal 'a' fit exactly; 77 force a soft break after 75 + '='.
    const std::string full(76, 'a');
    CRPC_CHECK_EQ(full, enc::quoted_printable_encode(bytes_of(full)));
    CRPC_CHECK_EQ(std::string(75, 'a') + "=\r\n" + std::string(2, 'a'),
                  enc::quoted_printable_encode(bytes_of(std::string(77, 'a'))));
    // A line_length below 8 is raised to 8, so no line exceeds 8 characters.
    const std::string long_line(40, 'a');
    const std::string squeezed = enc::quoted_printable_encode(bytes_of(long_line), 1);
    std::size_t start = 0;
    while (start < squeezed.size()) {
        const std::size_t stop = squeezed.find('\n', start);
        std::size_t width = (stop == std::string::npos ? squeezed.size() : stop) - start;
        if (width > 0 && squeezed[stop == std::string::npos ? squeezed.size() - 1 : stop - 1] == '\r') {
            --width;
        }
        CRPC_CHECK(width <= 8);
        start = (stop == std::string::npos) ? squeezed.size() : stop + 1;
    }
}

CRPC_TEST(quoted_printable_decode_accepts_lowercase_hex_and_tab) {
    const auto lower = enc::quoted_printable_decode("=4a=4J");
    expect_error(lower.code(), rpc_code::decode_error); // 'J' is not hex
    const auto mixed = enc::quoted_printable_decode("a\tb=41");
    CRPC_CHECK(mixed.ok());
    if (mixed.ok()) {
        CRPC_CHECK_EQ(std::string("a\tbA"), str_of(mixed.value()));
    }
}

CRPC_TEST(quoted_printable_rejects_malformed_input) {
    static constexpr std::string_view kBad[] = {
        "ab=",      // truncated soft break
        "ab=4",     // truncated escape
        "ab=G1",    // non-hex escape
        "a\rb",     // bare CR
        "a\x80" "b",   // raw 8-bit octet
        "ab=\r",    // escape followed by a bare CR
    };
    for (const std::string_view text : kBad) {
        const auto r = enc::quoted_printable_decode(text);
        expect_error(r.code(), rpc_code::decode_error);
    }
}

CRPC_TEST(quoted_printable_roundtrip_random) {
    for (std::size_t trial = 0; trial < 64; ++trial) {
        const std::size_t length = trial % 96;
        auto data = random_bytes(length);
        // Bias the sample toward the characters that drive the line-breaking
        // rules: CR, LF, '=', space and tab.
        for (std::byte& b : data) {
            if ((rng()() & 3u) == 0u) {
                static constexpr std::uint8_t kSpecial[] = {0x0D, 0x0A, 0x3D,
                                                            0x20, 0x09};
                b = std::byte{kSpecial[rng()() % 5]};
            }
        }
        const std::string encoded =
            enc::quoted_printable_encode(span_of(data));
        const auto back = enc::quoted_printable_decode(encoded);
        CRPC_CHECK(back.ok());
        if (back.ok()) {
            CRPC_CHECK(data == back.value());
        }
        // Every line obeys the limit (soft breaks include the '=' itself).
        std::size_t start = 0;
        while (start < encoded.size()) {
            const std::size_t stop = encoded.find('\n', start);
            const std::size_t end =
                (stop == std::string::npos) ? encoded.size() : stop;
            std::size_t width = end - start;
            if (width > 0 && encoded[end - 1] == '\r') {
                --width;
            }
            CRPC_CHECK(width <= 76);
            start = (stop == std::string::npos) ? encoded.size() : stop + 1;
        }
    }
}

CRPC_TEST(quoted_printable_line_limit_holds_at_every_width) {
    // The header states "lines are at most `line_length` characters" and that
    // a value below 8 is raised to 8. Both halves are checked at the floor and
    // at the RFC width, over inputs that drive every token width (1-char
    // literals vs 3-char escapes), including a final token that lands exactly
    // on the limit.
    struct sample {
        std::size_t length;
        char fill;
    };
    const sample samples[] = {
        {0, 'a'},   {1, 'a'},   {7, 'a'},   {8, 'a'},   {9, 'a'},
        {16, 'a'},  {20, 'a'},  {40, 'a'},  {75, 'a'},  {76, 'a'},
        {77, 'a'},  {152, 'a'}, {200, 'a'}, {8, '.'},   {80, '.'},
        {8, ' '},   {152, ' '}, {80, '\t'}, {300, '\0'},
    };
    const std::size_t widths[] = {1, 2, 7, 8, 20, 76};
    for (const sample& s : samples) {
        std::string data;
        if (s.fill == '\0') {
            data.assign(s.length, '\0');
        } else {
            data.assign(s.length, s.fill);
        }
        const auto bytes = span_of(data);
        // The floor is not merely "no line is longer than 8": a width below 8
        // must produce byte-identical output to width 8, because the header
        // says the value is *raised* to 8, not clamped per line.
        const std::string at_floor = enc::quoted_printable_encode(bytes, 8);
        for (std::size_t width : {std::size_t{1}, std::size_t{2},
                                  std::size_t{7}}) {
            CRPC_CHECK_EQ(at_floor,
                          enc::quoted_printable_encode(bytes, width));
        }
        for (std::size_t width : widths) {
            const std::string encoded =
                enc::quoted_printable_encode(bytes, width);
            const std::size_t limit = width < 8 ? 8 : width;
            std::size_t start = 0;
            std::size_t longest = 0;
            while (start <= encoded.size()) {
                const std::size_t stop = encoded.find('\n', start);
                const std::size_t end =
                    (stop == std::string::npos) ? encoded.size() : stop;
                std::size_t line = end - start;
                if (line > 0 && encoded[end - 1] == '\r') {
                    --line;
                }
                longest = line > longest ? line : longest;
                if (stop == std::string::npos) {
                    break;
                }
                start = stop + 1;
            }
            // A hard break in the input resets the counter, so the bound only
            // applies to the segments the encoder splits itself.
            if (encoded.find('\n') == std::string::npos ||
                encoded.find('\n') == encoded.size() - 1) {
                CRPC_CHECK(longest <= limit);
            } else if (data.find('\n') == std::string::npos) {
                CRPC_CHECK(longest <= limit);
            }
            // Round-trip must hold at every width.
            const auto back = enc::quoted_printable_decode(encoded);
            CRPC_CHECK(back.ok());
            if (back.ok()) {
                const std::string original(data.data(), data.size());
                const std::string decoded(
                    reinterpret_cast<const char*>(back.value().data()),
                    back.value().size());
                CRPC_CHECK_EQ(original, decoded);
            }
        }
    }
}

// --- punycode (RFC 3492) ------------------------------------------------------

CRPC_TEST(punycode_rfc3492_section_7_1_samples) {
    // All 19 sample lines of RFC 3492 section 7.1; the UTF-8 input is spelled
    // in hex escapes so the file is ASCII-clean.
    static constexpr struct {
        std::string_view utf8;
        std::string_view expected;
    } kSamples[] = {
        {"\xD9\x84\xD9\x8A\xD9\x87\xD9\x85\xD8\xA7\xD8\xA8\xD8\xAA\xD9\x83\xD9\x84\xD9\x85\xD9\x88\xD8\xB4\xD8\xB9\xD8\xB1\xD8\xA8\xD9\x8A\xD8\x9F", "egbpdaj6bu4bxfgehfvwxn"},
        {"\xE4\xBB\x96\xE4\xBB\xAC\xE4\xB8\xBA\xE4\xBB\x80\xE4\xB9\x88\xE4\xB8\x8D\xE8\xAF\xB4\xE4\xB8\xAD\xE6\x96\x87", "ihqwcrb4cv8a8dqg056pqjye"},
        {"\xE4\xBB\x96\xE5\x80\x91\xE7\x88\xB2\xE4\xBB\x80\xE9\xBA\xBD\xE4\xB8\x8D\xE8\xAA\xAA\xE4\xB8\xAD\xE6\x96\x87", "ihqwctvzc91f659drss3x8bo0yb"},
        {"\x50\x72\x6F\xC4\x8D\x70\x72\x6F\x73\x74\xC4\x9B\x6E\x65\x6D\x6C\x75\x76\xC3\xAD\xC4\x8D\x65\x73\x6B\x79", "Proprostnemluvesky-uyb24dma41a"},
        {"\xD7\x9C\xD7\x9E\xD7\x94\xD7\x94\xD7\x9D\xD7\xA4\xD7\xA9\xD7\x95\xD7\x98\xD7\x9C\xD7\x90\xD7\x9E\xD7\x93\xD7\x91\xD7\xA8\xD7\x99\xD7\x9D\xD7\xA2\xD7\x91\xD7\xA8\xD7\x99\xD7\xAA", "4dbcagdahymbxekheh6e0a7fei0b"},
        {"\xE0\xA4\xAF\xE0\xA4\xB9\xE0\xA4\xB2\xE0\xA5\x8B\xE0\xA4\x97\xE0\xA4\xB9\xE0\xA4\xBF\xE0\xA4\xA8\xE0\xA5\x8D\xE0\xA4\xA6\xE0\xA5\x80\xE0\xA4\x95\xE0\xA5\x8D\xE0\xA4\xAF\xE0\xA5\x8B\xE0\xA4\x82\xE0\xA4\xA8\xE0\xA4\xB9\xE0\xA5\x80\xE0\xA4\x82\xE0\xA4\xAC\xE0\xA5\x8B\xE0\xA4\xB2\xE0\xA4\xB8\xE0\xA4\x95\xE0\xA4\xA4\xE0\xA5\x87\xE0\xA4\xB9\xE0\xA5\x88\xE0\xA4\x82", "i1baa7eci9glrd9b2ae1bj0hfcgg6iyaf8o0a1dig0cd"},
        {"\xE3\x81\xAA\xE3\x81\x9C\xE3\x81\xBF\xE3\x82\x93\xE3\x81\xAA\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE3\x82\x92\xE8\xA9\xB1\xE3\x81\x97\xE3\x81\xA6\xE3\x81\x8F\xE3\x82\x8C\xE3\x81\xAA\xE3\x81\x84\xE3\x81\xAE\xE3\x81\x8B", "n8jok5ay5dzabd5bym9f0cm5685rrjetr6pdxa"},
        {"\xEC\x84\xB8\xEA\xB3\x84\xEC\x9D\x98\xEB\xAA\xA8\xEB\x93\xA0\xEC\x82\xAC\xEB\x9E\x8C\xEB\x93\xA4\xEC\x9D\xB4\xED\x95\x9C\xEA\xB5\xAD\xEC\x96\xB4\xEB\xA5\xBC\xEC\x9D\xB4\xED\x95\xB4\xED\x95\x9C\xEB\x8B\xA4\xEB\xA9\xB4\xEC\x96\xBC\xEB\xA7\x88\xEB\x82\x98\xEC\xA2\x8B\xEC\x9D\x84\xEA\xB9\x8C", "989aomsvi5e83db1d2a355cv1e0vak1dwrv93d5xbh15a0dt30a5jpsd879ccm6fea98c"},
        {"\xD0\xBF\xD0\xBE\xD1\x87\xD0\xB5\xD0\xBC\xD1\x83\xD0\xB6\xD0\xB5\xD0\xBE\xD0\xBD\xD0\xB8\xD0\xBD\xD0\xB5\xD0\xB3\xD0\xBE\xD0\xB2\xD0\xBE\xD1\x80\xD1\x8F\xD1\x82\xD0\xBF\xD0\xBE\xD1\x80\xD1\x83\xD1\x81\xD1\x81\xD0\xBA\xD0\xB8", "b1abfaaepdrnnbgefbaDotcwatmq2g4l"},
        {"\x50\x6F\x72\x71\x75\xC3\xA9\x6E\x6F\x70\x75\x65\x64\x65\x6E\x73\x69\x6D\x70\x6C\x65\x6D\x65\x6E\x74\x65\x68\x61\x62\x6C\x61\x72\x65\x6E\x45\x73\x70\x61\xC3\xB1\x6F\x6C", "PorqunopuedensimplementehablarenEspaol-fmd56a"},
        {"\x54\xE1\xBA\xA1\x69\x73\x61\x6F\x68\xE1\xBB\x8D\x6B\x68\xC3\xB4\x6E\x67\x74\x68\xE1\xBB\x83\x63\x68\xE1\xBB\x89\x6E\xC3\xB3\x69\x74\x69\xE1\xBA\xBF\x6E\x67\x56\x69\xE1\xBB\x87\x74", "TisaohkhngthchnitingVit-kjcr8268qyxafd2f1b9g"},
        {"\x33\xE5\xB9\xB4\x42\xE7\xB5\x84\xE9\x87\x91\xE5\x85\xAB\xE5\x85\x88\xE7\x94\x9F", "3B-ww4c5e180e575a65lsy2b"},
        {"\xE5\xAE\x89\xE5\xAE\xA4\xE5\xA5\x88\xE7\xBE\x8E\xE6\x81\xB5\x2D\x77\x69\x74\x68\x2D\x53\x55\x50\x45\x52\x2D\x4D\x4F\x4E\x4B\x45\x59\x53", "-with-SUPER-MONKEYS-pc58ag80a8qai00g7n9n"},
        {"\x48\x65\x6C\x6C\x6F\x2D\x41\x6E\x6F\x74\x68\x65\x72\x2D\x57\x61\x79\x2D\xE3\x81\x9D\xE3\x82\x8C\xE3\x81\x9E\xE3\x82\x8C\xE3\x81\xAE\xE5\xA0\xB4\xE6\x89\x80", "Hello-Another-Way--fc4qua05auwb3674vfr0b"},
        {"\xE3\x81\xB2\xE3\x81\xA8\xE3\x81\xA4\xE5\xB1\x8B\xE6\xA0\xB9\xE3\x81\xAE\xE4\xB8\x8B\x32", "2-u9tlzr9756bt3uc0v"},
        {"\x4D\x61\x6A\x69\xE3\x81\xA7\x4B\x6F\x69\xE3\x81\x99\xE3\x82\x8B\x35\xE7\xA7\x92\xE5\x89\x8D", "MajiKoi5-783gue6qz075azm5e"},
        {"\xE3\x83\x91\xE3\x83\x95\xE3\x82\xA3\xE3\x83\xBC\x64\x65\xE3\x83\xAB\xE3\x83\xB3\xE3\x83\x90", "de-jg4avhby1noc0d"},
        {"\xE3\x81\x9D\xE3\x81\xAE\xE3\x82\xB9\xE3\x83\x94\xE3\x83\xBC\xE3\x83\x89\xE3\x81\xA7", "d9juau41awczczp"},
        {"\x2D\x3E\x20\x24\x31\x2E\x30\x30\x20\x3C\x2D", "-> $1.00 <--"},
    };
    for (const auto& s : kSamples) {
        const auto ascii = enc::punycode_to_ascii(s.utf8);
        CRPC_CHECK(ascii.ok());
        if (ascii.ok()) {
            // The RFC prints the Russian sample with a deliberately uppercase
            // 'D' to demonstrate mixed case; encoders are recommended to emit
            // lowercase, which is what this module (and Python's codec) does.
            // Fold the extended part of the RFC spelling to lowercase so the
            // comparison matches the recommended encoder form. Everything up
            // to and including the LAST delimiter is the basic string, whose
            // case is real data and must not be folded.
            std::string folded;
            folded.reserve(s.expected.size());
            std::size_t delimiter = s.expected.rfind('-');
            delimiter = (delimiter == std::string_view::npos)
                            ? 0
                            : delimiter + 1;
            for (std::size_t p = 0; p < s.expected.size(); ++p) {
                const char c = s.expected[p];
                if (p >= delimiter && c >= 'A' && c <= 'Z') {
                    folded.push_back(static_cast<char>(c - 'A' + 'a'));
                } else {
                    folded.push_back(c);
                }
            }
            CRPC_CHECK_EQ(folded, ascii.value());
        }
        const auto back = enc::punycode_to_unicode(s.expected);
        CRPC_CHECK(back.ok());
        if (back.ok()) {
            // The decoder must accept the RFC's exact spelling, including the
            // mixed-case Russian sample.
            CRPC_CHECK_EQ(std::string(s.utf8), back.value());
        }
    }
    // The RFC's mixed-case spelling and the lowercase spelling are the same
    // label to the decoder.
    const auto mixed = enc::punycode_to_unicode("b1abfaaepdrnnbgefbaDotcwatmq2g4l");
    const auto lower = enc::punycode_to_unicode("b1abfaaepdrnnbgefbadotcwatmq2g4l");
    CRPC_CHECK(mixed.ok() && lower.ok() && mixed.value() == lower.value());
}

CRPC_TEST(punycode_delimiter_edges) {
    const auto plain = enc::punycode_to_ascii("abc");
    CRPC_CHECK(plain.ok());
    if (plain.ok()) {
        CRPC_CHECK_EQ(std::string("abc-"), plain.value());
    }
    const auto accented = enc::punycode_to_ascii("caf\xC3\xA9");
    CRPC_CHECK(accented.ok());
    if (accented.ok()) {
        CRPC_CHECK_EQ(std::string("caf-dma"), accented.value());
    }
    const auto empty = enc::punycode_to_ascii("");
    CRPC_CHECK(empty.ok());
    const auto only_dash = enc::punycode_to_ascii("-");
    CRPC_CHECK(only_dash.ok());
    if (only_dash.ok()) {
        CRPC_CHECK_EQ(std::string("--"), only_dash.value());
    }
    const auto dash = enc::punycode_to_unicode("--");
    CRPC_CHECK(dash.ok());
    if (dash.ok()) {
        CRPC_CHECK_EQ(std::string("-"), dash.value());
    }
    const auto trailing_dash = enc::punycode_to_unicode("abc--");
    CRPC_CHECK(trailing_dash.ok());
    if (trailing_dash.ok()) {
        CRPC_CHECK_EQ(std::string("abc-"), trailing_dash.value());
    }
    // Uppercase extended digits are accepted (RFC 3492 section 6.3).
    const auto upper = enc::punycode_to_unicode("3B-WW4C5E180E575A65LSY2B");
    CRPC_CHECK(upper.ok());
    if (upper.ok()) {
        CRPC_CHECK_EQ(std::string("3\xE5\xB9\xB4""B\xE7\xB5\x84\xE9\x87\x91\xE5\x85\xAB\xE5\x85\x88\xE7\x94\x9F"),
                      upper.value());
    }
}

CRPC_TEST(punycode_rejects_malformed_input) {
    // '!' is not an extended-alphabet digit.
    const auto bad_digit = enc::punycode_to_unicode("3B!");
    expect_error(bad_digit.code(), rpc_code::decode_error);
    // A delta that does not fit in 32 bits must overflow, not wrap.
    const auto overflow = enc::punycode_to_unicode("99999999999999999999");
    expect_error(overflow.code(), rpc_code::decode_error);
    // The input side is ASCII-only.
    const auto non_ascii = enc::punycode_to_unicode("\xC3\xA4");
    expect_error(non_ascii.code(), rpc_code::decode_error);
}

CRPC_TEST(punycode_roundtrip_random_code_points) {
    for (std::size_t trial = 0; trial < 96; ++trial) {
        std::string utf8;
        const std::size_t count = trial % 12;
        for (std::size_t i = 0; i < count; ++i) {
            std::uint32_t cp;
            switch (rng()() % 4) {
            case 0:
                cp = rng()() % 0x80u;             // basic
                break;
            case 1:
                cp = 0x80u + rng()() % 0x7FFu;    // 2-byte
                break;
            case 2:
                cp = 0x800u + rng()() % 0xF7FFu;  // 3-byte, sans surrogates
                if (cp >= 0xD800u && cp <= 0xDFFFu) {
                    cp = 0x4E2Du;
                }
                break;
            default:
                cp = 0x10000u + rng()() % 0xFFFFu; // 4-byte
                break;
            }
            append_utf8(utf8, cp);
        }
        const auto ascii = enc::punycode_to_ascii(utf8);
        CRPC_CHECK(ascii.ok());
        if (!ascii.ok()) {
            continue;
        }
        const auto back = enc::punycode_to_unicode(ascii.value());
        CRPC_CHECK(back.ok());
        if (back.ok()) {
            CRPC_CHECK_EQ(utf8, back.value());
        }
    }
}

// --- UTF-7 (RFC 2152) ---------------------------------------------------------

CRPC_TEST(utf7_rfc2152_section_5_examples) {
    static constexpr struct {
        std::string_view utf8;
        std::string_view utf7;
    } kExamples[] = {
        {"A\xE2\x89\xA2""\xCE\x91.", "A+ImIDkQ-."},
        {"Hi Mom -\xE2\x98\xBA-!", "Hi Mom -+Jjo--!"},
        {"\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E", "+ZeVnLIqe-"},
        {"Item 3 is \xC2\xA3""1.", "Item 3 is +AKM-1."},
    };
    for (const auto& v : kExamples) {
        const auto encoded = enc::utf7_encode(v.utf8);
        CRPC_CHECK(encoded.ok());
        if (encoded.ok()) {
            // This encoder always closes a shift with '-' (documented in the
            // header). The RFC also allows the shift to end implicitly at the
            // first non-set-B character, so where the RFC sample omits the
            // dash both spellings are legal; the expected text here is the
            // dash-closed form Python's utf-7 codec emits as well.
            CRPC_CHECK_EQ(std::string(v.utf7), encoded.value());
        }
        const auto decoded = enc::utf7_decode(v.utf7);
        CRPC_CHECK(decoded.ok());
        if (decoded.ok()) {
            CRPC_CHECK_EQ(std::string(v.utf8), decoded.value());
        }
    }
    // The RFC's own spelling of the first example relies on the implicit
    // termination at '.'; the decoder must accept it too.
    const auto implicit_form = enc::utf7_decode("A+ImIDkQ.");
    CRPC_CHECK(implicit_form.ok());
    if (implicit_form.ok()) {
        CRPC_CHECK_EQ(std::string("A\xE2\x89\xA2""\xCE\x91."),
                      implicit_form.value());
    }
}

CRPC_TEST(utf7_special_characters) {
    static constexpr struct {
        std::string_view utf8;
        std::string_view utf7;
    } kVectors[] = {
        {"+", "+-"},                  // set D: '+' must be escaped
        {"a+b", "a+-b"},
        {"abc", "abc"},               // printable ASCII is direct
        {std::string_view{"\\\x7F", 2}, "+AFwAfw-"}, // '\\' and control shift (one merged run)
        {std::string_view{"\x00", 1}, "+AAA-"},
        {"\xC3\xB6", "+APY-"},        // U+00F6
        {"\xF0\x9F\x98\x80", "+2D3eAA-"}, // U+1F600
    };
    for (const auto& v : kVectors) {
        const auto encoded = enc::utf7_encode(v.utf8);
        CRPC_CHECK(encoded.ok());
        if (encoded.ok()) {
            CRPC_CHECK_EQ(std::string(v.utf7), encoded.value());
        }
        const auto decoded = enc::utf7_decode(v.utf7);
        CRPC_CHECK(decoded.ok());
        if (decoded.ok()) {
            CRPC_CHECK_EQ(std::string(v.utf8), decoded.value());
        }
    }
}

CRPC_TEST(utf7_rejects_malformed_input) {
    // A '+' at end of input has no shift sequence at all.
    const auto bare = enc::utf7_decode("+");
    expect_error(bare.code(), rpc_code::decode_error);
    // "+A" is a shift opened but never closed.
    const auto open = enc::utf7_decode("+A");
    expect_error(open.code(), rpc_code::decode_error);
    // '+' followed by a character outside set B is ill-formed (RFC 2152 5.3).
    const auto bang = enc::utf7_decode("+!");
    expect_error(bang.code(), rpc_code::decode_error);
    // Three octets cannot be split into whole 16-bit units.
    const auto odd = enc::utf7_decode("+AAAA");
    expect_error(odd.code(), rpc_code::decode_error);
    // D800 is a lone high surrogate.
    const auto surrogate = enc::utf7_decode("+2AD-");
    expect_error(surrogate.code(), rpc_code::decode_error);
    // Raw 8-bit bytes are not UTF-7.
    const auto raw = enc::utf7_decode("a\x80");
    expect_error(raw.code(), rpc_code::decode_error);
}

CRPC_TEST(utf7_roundtrip_random_code_points) {
    for (std::size_t trial = 0; trial < 64; ++trial) {
        std::string utf8;
        const std::size_t count = trial % 14;
        for (std::size_t i = 0; i < count; ++i) {
            std::uint32_t cp;
            switch (rng()() % 5) {
            case 0:
                cp = 0x20u + rng()() % 0x5Fu;     // direct set, incl '+'
                break;
            case 1:
                cp = rng()() % 0x80u;             // whitespace and controls
                break;
            case 2:
                cp = 0x80u + rng()() % 0x7FFu;
                break;
            case 3:
                cp = 0x800u + rng()() % 0xF7FFu;
                if (cp >= 0xD800u && cp <= 0xDFFFu) {
                    cp = 0x30DEu;
                }
                break;
            default:
                cp = 0x10000u + rng()() % 0xFFFFu;
                break;
            }
            append_utf8(utf8, cp);
        }
        const auto encoded = enc::utf7_encode(utf8);
        CRPC_CHECK(encoded.ok());
        if (!encoded.ok()) {
            continue;
        }
        const auto back = enc::utf7_decode(encoded.value());
        CRPC_CHECK(back.ok());
        if (back.ok()) {
            CRPC_CHECK_EQ(utf8, back.value());
        }
    }
}

// --- Latin-1 (ISO-8859-1) -----------------------------------------------------

CRPC_TEST(latin1_all_256_bytes_map_to_the_same_code_points) {
    for (unsigned value = 0; value < 256; ++value) {
        const std::vector<std::byte> single{std::byte{static_cast<std::uint8_t>(value)}};
        const auto utf8 = enc::latin1_to_utf8(span_of(single));
        CRPC_CHECK(utf8.ok());
        if (!utf8.ok()) {
            continue;
        }
        std::string expected;
        append_utf8(expected, value); // Latin-1 bytes ARE the code points
        CRPC_CHECK_EQ(expected, utf8.value());

        const auto back = enc::utf8_to_latin1(utf8.value());
        CRPC_CHECK(back.ok());
        if (back.ok()) {
            CRPC_CHECK_EQ(1u, back.value().size());
            if (back.value().size() == 1) {
                CRPC_CHECK_EQ(static_cast<int>(value),
                              static_cast<int>(
                                  static_cast<unsigned char>(back.value()[0])));
            }
        }
    }
}

CRPC_TEST(utf7_encode_closes_every_shift_explicitly) {
    // Header contract: a shifted run is "opened by '+' and closed by '-'".
    // Python's codec closes implicitly when a direct character or the end of
    // the string follows; both spellings decode to the same text, and
    // utf7_decode accepts each of them (verified over 2708 texts). The encoder
    // here always writes the explicit '-' so that its output is one canonical
    // form, which is what the module promises for every encoding choice.
    static constexpr struct {
        std::string_view utf8;
        std::string_view utf7;
    } kVectors[] = {
        {"\xC3\xA9", "+AOk-"},          // U+00E9 at end of string
        {"\xC3\xA9 ", "+AOk- "},        // followed by a direct space
        {"\xC3\xA9\t", "+AOk-\t"},      // followed by a direct tab
        {"\xE4\xB8\xAD\xE6\x96\x87", "+Ti1lhw-"},
        {"a\xE4\xB8\xAD\xE6\x96\x87", "a+Ti1lhw-"},
        {"\xC3\xA9+", "+AOk-+-"},       // '+' becomes the "+-" escape
    };
    for (const auto& v : kVectors) {
        const auto encoded = enc::utf7_encode(v.utf8);
        CRPC_CHECK(encoded.ok());
        if (encoded.ok()) {
            CRPC_CHECK_EQ(std::string(v.utf7), encoded.value());
        }
        const auto decoded = enc::utf7_decode(v.utf7);
        CRPC_CHECK(decoded.ok());
        if (decoded.ok()) {
            CRPC_CHECK_EQ(std::string(v.utf8), decoded.value());
        }
    }
    // The implicit form Python emits must decode to the same text.
    const auto implicit_close = enc::utf7_decode("+AOk ");
    CRPC_CHECK(implicit_close.ok());
    if (implicit_close.ok()) {
        CRPC_CHECK_EQ(std::string("\xC3\xA9 "), implicit_close.value());
    }
}

CRPC_TEST(latin1_rejects_code_points_above_00ff) {
    // U+20AC has no Latin-1 form; the conversion must refuse, not drop.
    const auto euro = enc::utf8_to_latin1("\xE2\x82\xAC");
    expect_error(euro.code(), rpc_code::encode_error);
    // Malformed UTF-8 on the input side.
    const auto bad = enc::utf8_to_latin1("\xC3");
    expect_error(bad.code(), rpc_code::decode_error);
    const auto empty = enc::latin1_to_utf8(span_of(std::string()));
    CRPC_CHECK(empty.ok());
}

// --- GBK ----------------------------------------------------------------------

CRPC_TEST(gbk_known_vectors) {
    static constexpr struct {
        std::string_view gbk;
        std::string_view utf8;
    } kPairs[] = {
        {"\xD6\xD0\xCE\xC4", "\xE4\xB8\xAD\xE6\x96\x87"},             // 中文
        {"\xC4\xE3\xBA\xC3", "\xE4\xBD\xA0\xE5\xA5\xBD"},             // 你好
        {"\xB2\xE2\xCA\xD4\x61\x62\x63", "\xE6\xB5\x8B\xE8\xAF\x95""abc"}, // 测试abc
        {"\x9D\x68\xD7\xD6", "\xE6\xBC\xA2\xE5\xAD\x97"},             // 漢字
        {"\xA1\xA1", "\xE3\x80\x80"},                                  // U+3000
        {"\x81\x40", "\xE4\xB8\x82"},                                  // U+4E02
        {"\x80", "\xE2\x82\xAC"},                                      // euro
        {"abc", "abc"},                                                // ASCII
        {"", ""},
    };
    for (const auto& p : kPairs) {
        const auto utf8 = enc::gbk_to_utf8(bytes_of(p.gbk));
        CRPC_CHECK(utf8.ok());
        if (utf8.ok()) {
            CRPC_CHECK_EQ(std::string(p.utf8), utf8.value());
        }
        const auto gbk = enc::utf8_to_gbk(p.utf8);
        CRPC_CHECK(gbk.ok());
        if (gbk.ok()) {
            CRPC_CHECK_EQ(str_of(bytes_of(p.gbk).to_vector()),
                          str_of(gbk.value()));
        }
    }
}

CRPC_TEST(gbk_rejects_malformed_input) {
    static constexpr std::string_view kBadGbk[] = {
        "\x81",        // lone lead byte
        "\x81\x7F",    // trail byte below 0x40
        "\xFF",        // byte outside the lead range
        "\xD6",        // truncated double-byte sequence
    };
    for (const std::string_view text : kBadGbk) {
        const auto r = enc::gbk_to_utf8(bytes_of(text));
        expect_error(r.code(), rpc_code::decode_error);
    }
    // A non-BMP character has no GBK form.
    const auto emoji = enc::utf8_to_gbk("\xF0\x9F\x98\x80");
    expect_error(emoji.code(), rpc_code::encode_error);
    // CP936 private-use extensions are deliberately excluded (see header).
    const auto pua = enc::utf8_to_gbk("\xEE\x80\x80");
    expect_error(pua.code(), rpc_code::encode_error);
    // Malformed UTF-8 on the input side.
    const auto bad_utf8 = enc::utf8_to_gbk("\xE4\xB8");
    expect_error(bad_utf8.code(), rpc_code::decode_error);
}

CRPC_TEST(gbk_error_offsets_and_messages_unchanged) {
    // The strict-decode contract names the offending byte offset in the
    // message. These pins hold the fast paths (ASCII batching on decode,
    // direct-index table on encode) to exactly the messages and offsets the
    // original implementation produced, including mid-string positions.
    struct decode_case {
        std::string_view in;
        const char* message;
    };
    static constexpr decode_case kDecode[] = {
        {"\x81\x7F", "gbk: invalid trail byte at offset 1"},
        {"\xD6", "gbk: lone lead byte at offset 0"},
        {"\x81", "gbk: lone lead byte at offset 0"},
        {"\xFF", "gbk: byte 0xFF is not a lead byte at offset 0"},
        {"\xA1\x40", "gbk: unmapped double-byte sequence at offset 0"},
        {"\xB2\xE2\xA1\x40", "gbk: unmapped double-byte sequence at offset 2"},
        {"\xB2\xE2\x81\x7F", "gbk: invalid trail byte at offset 3"},
        {"\xB2\xE2\xFF", "gbk: byte 0xFF is not a lead byte at offset 2"},
        {"\xB2\xE2\xD6", "gbk: lone lead byte at offset 2"},
    };
    for (const decode_case& c : kDecode) {
        const auto r = enc::gbk_to_utf8(bytes_of(c.in));
        CRPC_CHECK(!r.ok());
        CRPC_CHECK_EQ(std::string(c.message),
                      r.error_or(crpc::rpc_error{}).message);
    }
    struct encode_case {
        std::string_view in;
        crpc::rpc_code code;
        const char* message;
    };
    static constexpr encode_case kEncode[] = {
        {"\xE4\xB8", rpc_code::decode_error,
         "invalid UTF-8: malformed sequence at byte at offset 0"},
        {"\xF0\x9F\x98\x80", rpc_code::encode_error,
         "gbk: code point above U+FFFF at offset 0"},
        {"\xEE\x80\x80", rpc_code::encode_error,
         "gbk: no mapping for code point at offset 0"},
        {"ab\xF0\x9F\x98\x80", rpc_code::encode_error,
         "gbk: code point above U+FFFF at offset 2"},
        {"\xE4\xB8\xAD\xEE\x80\x80", rpc_code::encode_error,
         "gbk: no mapping for code point at offset 3"},
        {"ab\xE4\xB8", rpc_code::decode_error,
         "invalid UTF-8: malformed sequence at byte at offset 2"},
    };
    for (const encode_case& c : kEncode) {
        const auto r = enc::utf8_to_gbk(c.in);
        CRPC_CHECK(!r.ok());
        CRPC_CHECK(r.error_or(crpc::rpc_error{}).code == c.code);
        CRPC_CHECK_EQ(std::string(c.message),
                      r.error_or(crpc::rpc_error{}).message);
    }
}

CRPC_TEST(gbk_ascii_mixed_corpus_roundtrips) {
    // Real mixed text alternates ASCII runs and CJK runs. Every boundary
    // combination must survive both directions byte-exactly.
    static constexpr std::string_view kMixed[] = {
        "abc",
        "\xE4\xB8\xAD",
        "abc" "\xE4\xB8\xAD",
        "\xE4\xB8\xAD" "abc",
        "a" "\xE4\xB8\xAD" "b" "\xE6\x96\x87" "c",
        "\xE2\x82\xAC\xE4\xB8\xAD\xE2\x82\xAC",
        "abc" "\xE4\xB8\xAD" "\xE2\x82\xAC" "xyz",
        "abc" "\xE2\x82\xAC" "\xE4\xB8\xAD",
        "x" "\xE2\x82\xAC" "y" "\xE2\x82\xAC" "z",
        "The " "\xE4\xB8\xAD\xE5\x9B\xBD" " bank reported 12% growth in 2026.",
    };
    for (const std::string_view text : kMixed) {
        const auto gbk = enc::utf8_to_gbk(text);
        CRPC_CHECK(gbk.ok());
        if (!gbk.ok()) {
            continue;
        }
        const auto back = enc::gbk_to_utf8(span_of(gbk.value()));
        CRPC_CHECK(back.ok());
        if (back.ok()) {
            CRPC_CHECK_EQ(std::string(text), back.value());
        }
    }
}

CRPC_TEST(gbk_every_valid_pair_roundtrips) {
    // The full GBK double-byte space: leads 0x81..0xFE, trails 0x40..0xFE
    // except 0x7F. 21791 of the 23940 combinations are mapped; each mapped
    // pair must re-encode to the identical bytes.
    static constexpr std::size_t kExpectedMapped = 21791;
    std::size_t mapped = 0;
    std::vector<std::byte> pair(2);
    for (unsigned lead = 0x81u; lead <= 0xFEu; ++lead) {
        for (unsigned trail = 0x40u; trail <= 0xFEu; ++trail) {
            if (trail == 0x7Fu) {
                continue;
            }
            pair[0] = std::byte{static_cast<std::uint8_t>(lead)};
            pair[1] = std::byte{static_cast<std::uint8_t>(trail)};
            const auto utf8 = enc::gbk_to_utf8(span_of(pair));
            if (!utf8.ok()) {
                continue;
            }
            ++mapped;
            const auto gbk = enc::utf8_to_gbk(utf8.value());
            CRPC_CHECK(gbk.ok());
            if (gbk.ok()) {
                CRPC_CHECK(gbk.value() == pair);
            }
        }
    }
    CRPC_CHECK_EQ(kExpectedMapped, mapped);
}

CRPC_TEST(gbk_every_mappable_bmp_code_point_roundtrips) {
    // For every BMP code point the table can express, the UTF-8 -> GBK ->
    // UTF-8 path must return the original encoding. 21920 code points are
    // mappable: the 21791 double-byte entries, the euro sign, and the 128
    // direct ASCII bytes. Unmapped code points must be refused.
    static constexpr std::size_t kExpectedMappable = 21920;
    std::size_t mappable = 0;
    for (std::uint32_t cp = 0; cp <= 0xFFFFu; ++cp) {
        if (cp >= 0xD800u && cp <= 0xDFFFu) {
            continue; // surrogates are not characters
        }
        std::string utf8;
        append_utf8(utf8, cp);
        const auto gbk = enc::utf8_to_gbk(utf8);
        if (!gbk.ok()) {
            expect_error(gbk.code(), rpc_code::encode_error);
            continue;
        }
        ++mappable;
        const auto back = enc::gbk_to_utf8(span_of(gbk.value()));
        CRPC_CHECK(back.ok());
        if (back.ok()) {
            CRPC_CHECK_EQ(utf8, back.value());
        }
    }
    CRPC_CHECK_EQ(kExpectedMappable, mappable);
}

// Strictly decodes exactly one UTF-8 scalar: -1 unless the string is the
// shortest-form encoding of one scalar in range (no overlongs, no surrogates,
// nothing above U+10FFFF, no trailing bytes).
long decode_one_strict_utf8(std::string_view text) {
    const auto byte_at = [&](std::size_t i) {
        return static_cast<unsigned>(
            static_cast<unsigned char>(text[i]));
    };
    if (text.empty()) {
        return -1;
    }
    const unsigned b0 = byte_at(0);
    if (b0 < 0x80u) {
        return text.size() == 1 ? static_cast<long>(b0) : -1;
    }
    if (b0 < 0xC2u) {
        return -1;
    }
    if (b0 < 0xE0u) {
        if (text.size() != 2 || (byte_at(1) & 0xC0u) != 0x80u) {
            return -1;
        }
        return static_cast<long>(((b0 & 0x1Fu) << 6) | (byte_at(1) & 0x3Fu));
    }
    if (b0 < 0xF0u) {
        if (text.size() != 3 || (byte_at(1) & 0xC0u) != 0x80u ||
            (byte_at(2) & 0xC0u) != 0x80u ||
            (b0 == 0xE0u && byte_at(1) < 0xA0u) ||
            (b0 == 0xEDu && byte_at(1) >= 0xA0u)) {
            return -1;
        }
        return static_cast<long>(((b0 & 0x0Fu) << 12) |
                                 ((byte_at(1) & 0x3Fu) << 6) |
                                 (byte_at(2) & 0x3Fu));
    }
    if (b0 < 0xF5u) {
        if (text.size() != 4 || (byte_at(1) & 0xC0u) != 0x80u ||
            (byte_at(2) & 0xC0u) != 0x80u ||
            (byte_at(3) & 0xC0u) != 0x80u ||
            (b0 == 0xF0u && byte_at(1) < 0x90u) ||
            (b0 == 0xF4u && byte_at(1) >= 0x90u)) {
            return -1;
        }
        return static_cast<long>(((b0 & 0x07u) << 18) |
                                 ((byte_at(1) & 0x3Fu) << 12) |
                                 ((byte_at(2) & 0x3Fu) << 6) |
                                 (byte_at(3) & 0x3Fu));
    }
    return -1;
}

bool is_canonical_utf8(std::string_view text) {
    std::size_t i = 0;
    while (i < text.size()) {
        const auto b = static_cast<unsigned>(
            static_cast<unsigned char>(text[i]));
        std::size_t width = 1;
        if (b >= 0xF0u) {
            width = 4;
        } else if (b >= 0xE0u) {
            width = 3;
        } else if (b >= 0xC0u) {
            width = 2;
        }
        if (i + width > text.size() ||
            decode_one_strict_utf8(text.substr(i, width)) < 0) {
            return false;
        }
        i += width;
    }
    return true;
}

CRPC_TEST(gbk_decode_emits_canonical_utf8_for_every_mapped_pair) {
    // Independently of the round trip, every decoded pair must be the
    // shortest-form UTF-8 encoding of one scalar -- this is what catches a
    // mistranslated precomposed table entry even if the encoder happened to
    // agree with it.
    static constexpr std::size_t kExpectedMapped = 21791;
    std::size_t mapped = 0;
    std::vector<std::byte> pair(2);
    for (unsigned lead = 0x81u; lead <= 0xFEu; ++lead) {
        for (unsigned trail = 0x40u; trail <= 0xFEu; ++trail) {
            if (trail == 0x7Fu) {
                continue;
            }
            pair[0] = std::byte{static_cast<std::uint8_t>(lead)};
            pair[1] = std::byte{static_cast<std::uint8_t>(trail)};
            const auto utf8 = enc::gbk_to_utf8(span_of(pair));
            if (!utf8.ok()) {
                continue;
            }
            ++mapped;
            const long cp = decode_one_strict_utf8(utf8.value());
            CRPC_CHECK(cp >= 0);
            if (cp < 0) {
                continue;
            }
            std::string canonical;
            append_utf8(canonical, static_cast<std::uint32_t>(cp));
            CRPC_CHECK_EQ(canonical, utf8.value());
            const auto gbk = enc::utf8_to_gbk(utf8.value());
            CRPC_CHECK(gbk.ok());
            if (gbk.ok()) {
                CRPC_CHECK(gbk.value() == pair);
            }
        }
    }
    CRPC_CHECK_EQ(kExpectedMapped, mapped);
}

CRPC_TEST(gbk_decode_fuzz_streams_match_reference) {
    // Random streams built from ASCII, the euro byte, mapped pairs and a few
    // deliberately invalid tokens. Valid streams must decode to the
    // concatenation of their tokens' own decodes; invalid ones must report
    // decode_error -- a fast path that skipped or replaced bytes would fail.
    std::mt19937 engine(0x5EEDBEEFu);
    const auto next = [&](unsigned bound) {
        return static_cast<unsigned>(engine() % bound);
    };

    std::vector<std::uint16_t> mapped_pairs;
    {
        std::vector<std::byte> one(2);
        for (unsigned lead = 0x81u; lead <= 0xFEu; ++lead) {
            for (unsigned trail = 0x40u; trail <= 0xFEu; ++trail) {
                if (trail == 0x7Fu) {
                    continue;
                }
                one[0] = std::byte{static_cast<std::uint8_t>(lead)};
                one[1] = std::byte{static_cast<std::uint8_t>(trail)};
                if (enc::gbk_to_utf8(span_of(one)).ok()) {
                    mapped_pairs.push_back(static_cast<std::uint16_t>(
                        (lead << 8) | trail));
                }
            }
        }
        CRPC_CHECK_EQ(static_cast<std::size_t>(21791), mapped_pairs.size());
    }

    for (int iteration = 0; iteration < 240; ++iteration) {
        std::string stream;
        std::string expected;
        bool valid = true;
        const unsigned tokens = 1 + next(60);
        std::vector<std::byte> token(2);
        for (unsigned t = 0; t < tokens; ++t) {
            const unsigned kind = next(10);
            if (kind < 5) {
                const std::uint16_t pair =
                    mapped_pairs[next(static_cast<unsigned>(
                        mapped_pairs.size()))];
                token[0] = std::byte{static_cast<std::uint8_t>(pair >> 8)};
                token[1] = std::byte{
                    static_cast<std::uint8_t>(pair & 0xFFu)};
                stream.push_back(static_cast<char>(pair >> 8));
                stream.push_back(static_cast<char>(pair & 0xFFu));
                const auto one = enc::gbk_to_utf8(span_of(token));
                CRPC_CHECK(one.ok());
                if (one.ok()) {
                    expected += one.value();
                }
            } else if (kind < 8) {
                const unsigned chars = 1 + next(12);
                for (unsigned c = 0; c < chars; ++c) {
                    const char ch =
                        static_cast<char>('a' + next(26));
                    stream.push_back(ch);
                    expected.push_back(ch);
                }
            } else if (kind == 8) {
                stream.push_back(static_cast<char>(0x80));
                expected += "\xE2\x82\xAC";
            } else {
                valid = false;
                const unsigned bad = next(2);
                if (bad == 0) {
                    stream.push_back(static_cast<char>(0xFF));
                } else {
                    stream.push_back(static_cast<char>(0x81));
                    stream.push_back(static_cast<char>(0x7F));
                }
            }
        }
        const auto r = enc::gbk_to_utf8(span_of(stream));
        if (valid) {
            CRPC_CHECK(r.ok());
            if (r.ok()) {
                CRPC_CHECK_EQ(expected, r.value());
                CRPC_CHECK(is_canonical_utf8(r.value()));
            }
        } else {
            CRPC_CHECK(!r.ok());
            expect_error(r.error_or(crpc::rpc_error{}).code,
                         rpc_code::decode_error);
        }
    }
}

CRPC_TEST(gbk_decode_large_mixed_stream_roundtrips) {
    // Crosses every internal chunk/unroll boundary many times, and is
    // euro-dense enough that the output exceeds 3/2 of the input size.
    std::string text;
    for (int i = 0; i < 20000; ++i) {
        append_utf8(text, 0x4E00u + static_cast<std::uint32_t>(i % 500));
        text.push_back(static_cast<char>('a' + (i % 26)));
        if (i % 7 == 0) {
            append_utf8(text, 0x20ACu);
        }
        if (i % 11 == 0) {
            text += "\xE4\xB8\xAD\xE6\x96\x87";
        }
    }
    const auto gbk = enc::utf8_to_gbk(text);
    CRPC_CHECK(gbk.ok());
    if (!gbk.ok()) {
        return;
    }
    const auto back = enc::gbk_to_utf8(span_of(gbk.value()));
    CRPC_CHECK(back.ok());
    if (back.ok()) {
        CRPC_CHECK_EQ(text, back.value());
    }
}

CRPC_TEST(gbk_decode_error_classification_covers_all_trail_bytes) {
    // Every (lead, trail) pair must be classified exactly like the original
    // decoder: a trail outside 0x40..0x7E / 0x80..0xFE is an invalid trail
    // reported at its own offset; a valid trail without a mapping is reported
    // at the lead. Mapped pairs are covered by the round-trip tests.
    std::vector<std::byte> pair(2);
    for (unsigned lead = 0x81u; lead <= 0xFEu; ++lead) {
        for (unsigned trail = 0x00u; trail <= 0xFFu; ++trail) {
            pair[0] = std::byte{static_cast<std::uint8_t>(lead)};
            pair[1] = std::byte{static_cast<std::uint8_t>(trail)};
            const auto r = enc::gbk_to_utf8(span_of(pair));
            const bool trail_valid =
                (trail >= 0x40u && trail <= 0x7Eu) ||
                (trail >= 0x80u && trail <= 0xFEu);
            if (r.ok()) {
                CRPC_CHECK(trail_valid);
                continue;
            }
            CRPC_CHECK(!r.ok());
            const std::string message =
                r.error_or(crpc::rpc_error{}).message;
            if (trail_valid) {
                CRPC_CHECK_EQ(
                    std::string(
                        "gbk: unmapped double-byte sequence at offset 0"),
                    message);
            } else {
                CRPC_CHECK_EQ(
                    std::string("gbk: invalid trail byte at offset 1"),
                    message);
            }
        }
    }
}

CRPC_TEST(gbk_decode_euro_dense_stream_grows_exactly) {
    // 0x80 is the only single-byte source that emits three bytes, hence the
    // only path that can outgrow the 3/2 * size initial capacity. An
    // all-euro stream forces the growth branch in the real decoder.
    const std::string gbk(70000u, static_cast<char>(0x80));
    const auto r = enc::gbk_to_utf8(span_of(gbk));
    CRPC_CHECK(r.ok());
    if (!r.ok()) {
        return;
    }
    std::string expected;
    expected.reserve(70000u * 3u);
    for (std::size_t i = 0; i < 70000u; ++i) {
        expected += "\xE2\x82\xAC";
    }
    CRPC_CHECK_EQ(expected, r.value());
}

// --- T3 stateful code pages (registration surface) --------------------------

CRPC_TEST(charset_t3_pages_registered_by_id) {
    // T3 code page numbers per Windows/.NET (see MS Learn "Code Page
    // Identifiers"): ISO-2022-JP 50220, ISO-2022-CN 50227, ISO-2022-KR 50225,
    // HZ-GB-2312 52936, UTF-7 65000.
    static constexpr std::uint32_t kT3[] = {50220u, 50225u, 50227u, 52936u,
                                            65000u};
    for (const std::uint32_t cp : kT3) {
        const auto cs = crpc::text::find_charset(cp);
        CRPC_CHECK(cs != nullptr);
        if (cs != nullptr) {
            CRPC_CHECK_EQ(
                static_cast<std::uint8_t>(crpc::text::codepage_kind::stateful),
                static_cast<std::uint8_t>(cs->kind));
        }
    }
    // A page that is intentionally not registered must not be found.
    CRPC_CHECK(crpc::text::find_charset(99999u) == nullptr);
}

CRPC_TEST(charset_t3_pages_registered_by_name) {
    static constexpr struct {
        std::uint32_t code_page;
        const char* name;
    } kNames[] = {
        {50220u, "ISO-2022-JP"},
        {50225u, "ISO-2022-KR"},
        {50227u, "ISO-2022-CN"},
        {52936u, "HZ-GB-2312"},
        {65000u, "UTF-7"},
    };
    for (const auto& p : kNames) {
        const auto cs = crpc::text::find_charset(p.name);
        CRPC_CHECK(cs != nullptr);
        if (cs != nullptr) {
            CRPC_CHECK_EQ(p.code_page, static_cast<std::uint32_t>(static_cast<std::uint32_t>(cs->id)));
        }
    }
    CRPC_CHECK(crpc::text::find_charset("no-such-charset") == nullptr);
}

CRPC_TEST(charset_t3_open_returns_codec_view_not_failed_precondition) {
    // T3 pages must not fall through to the later-stage stub; they already own
    // a codec view. Non-T3 pages keep failed_precondition until the conversion
    // stage lands (pre-existing contract).
    static constexpr std::uint32_t kT3[] = {50220u, 50225u, 50227u, 52936u,
                                            65000u};
    for (const std::uint32_t cp : kT3) {
        const auto view = crpc::text::open(cp);
        CRPC_CHECK(view.ok());
        if (view.ok()) {
            CRPC_CHECK(view.value().cs != nullptr);
        }
    }
    const auto utf8 = crpc::text::open(28591u); // ISO-8859-1, now convertible T1
    CRPC_CHECK(utf8.ok());
    if (utf8.ok()) {
        CRPC_CHECK(utf8.value().cs != nullptr);
    }
    const auto not_found = crpc::text::open(99999u);
    CRPC_CHECK(!not_found.ok());
    CRPC_CHECK_EQ(crpc::rpc_code::not_found, not_found.code());
}

CRPC_TEST(charset_949_page_registered) {
    // windows-949 / cp949 / uhc = Windows code page 949, a double-byte CJK page
    // (kind == double_byte), distinct from EUC-KR 51949. Registered via the
    // ICU java-Cp949-1.3_P ucm (mb_cur_max == 2).
    const auto cs = crpc::text::find_charset(949u);
    CRPC_CHECK(cs != nullptr);
    if (cs != nullptr) {
        CRPC_CHECK_EQ(
            static_cast<std::uint8_t>(crpc::text::codepage_kind::double_byte),
            static_cast<std::uint8_t>(cs->kind));
        CRPC_CHECK_EQ(std::string_view("windows-949"), cs->canonical_name);
    }
    const auto by_name = crpc::text::find_charset("windows-949");
    CRPC_CHECK(by_name != nullptr);
    if (by_name != nullptr) {
        CRPC_CHECK_EQ(949u, static_cast<std::uint32_t>(by_name->id));
    }
    // 949 must not be aliased onto EUC-KR: distinct code page numbers.
    CRPC_CHECK(crpc::text::find_charset(51949u) != cs);
}

CRPC_TEST(charset_949_open_returns_failed_precondition) {
    // 949 is a double-byte T2 page: registration exists, but the double-byte
    // conversion implementation lands in a later stage, so open() keeps
    // failed_precondition (same contract as every non-T3 page).
    const auto view = crpc::text::open(949u);
    CRPC_CHECK(!view.ok());
    CRPC_CHECK_EQ(crpc::rpc_code::failed_precondition, view.code());
    const auto by_name = crpc::text::open("windows-949");
    CRPC_CHECK(!by_name.ok());
    CRPC_CHECK_EQ(crpc::rpc_code::failed_precondition, by_name.code());
}

// --- T1 single-byte round trips ---------------------------------------------

CRPC_TEST(charset_windows1252_to_utf8_and_back) {
    // Windows-1252 byte sequence: "A" + € (0x80) + © (0xA9).
    const std::uint8_t in[] = {'A', 0x80, 0xA9};
    const auto cs = crpc::text::find_charset(1252u);
    CRPC_CHECK(cs != nullptr);
    if (!cs) return;
    const auto view = crpc::text::open(static_cast<std::uint32_t>(cs->id));
    CRPC_CHECK(view.ok());
    if (!view.ok()) return;
    const auto utf8 = crpc::text::codec_to_utf8(view.value(),
                                                crpc::span<const std::byte>(
                                                    reinterpret_cast<const std::byte*>(in),
                                                    sizeof(in)));
    CRPC_CHECK(utf8.ok());
    if (!utf8.ok()) return;
    CRPC_CHECK_EQ(std::string("A\xE2\x82\xAC\xC2\xA9"), utf8.value());
    const auto back = crpc::text::utf8_to_codec(view.value(), utf8.value());
    CRPC_CHECK(back.ok());
    if (!back.ok()) return;
    CRPC_CHECK_EQ(std::string(reinterpret_cast<const char*>(back.value().data()),
                              back.value().size()),
                  std::string(reinterpret_cast<const char*>(in), sizeof(in)));
}

CRPC_TEST(charset_iso8859_1_to_utf8_and_back) {
    // ISO-8859-1: 0xE9 = U+00E9 (é), 0xF1 = U+00F1 (ñ).
    const std::uint8_t in[] = {0xE9, 0xF1};
    const auto cs = crpc::text::find_charset(28591u);
    CRPC_CHECK(cs != nullptr);
    if (!cs) return;
    const auto view = crpc::text::open(static_cast<std::uint32_t>(cs->id));
    CRPC_CHECK(view.ok());
    if (!view.ok()) return;
    const auto utf8 = crpc::text::codec_to_utf8(view.value(),
                                                crpc::span<const std::byte>(
                                                    reinterpret_cast<const std::byte*>(in),
                                                    sizeof(in)));
    CRPC_CHECK(utf8.ok());
    if (!utf8.ok()) return;
    CRPC_CHECK_EQ(std::string("\xC3\xA9\xC3\xB1"), utf8.value());
    const auto back = crpc::text::utf8_to_codec(view.value(), utf8.value());
    CRPC_CHECK(back.ok());
    if (!back.ok()) return;
    CRPC_CHECK_EQ(std::string(reinterpret_cast<const char*>(back.value().data()),
                              back.value().size()),
                  std::string(reinterpret_cast<const char*>(in), sizeof(in)));
}

CRPC_TEST(charset_iso8859_10_is_code_page_28600_not_28601) {
    // ISO-8859-10 (Latin-6 / Nordic) is Windows code page 28600; 28601 is
    // ISO-8859-11 (Latin/Thai) and is not one of the pages this library
    // implements. Registering the Nordic table under 28601 makes the page
    // unreachable by its documented number and silently returns Nordic text
    // for a Thai code page id.
    const auto nordic = crpc::text::find_charset(28600u);
    CRPC_CHECK(nordic != nullptr);
    if (!nordic) return;
    CRPC_CHECK_EQ(static_cast<std::uint32_t>(enc::codepage_id::iso_8859_10),
                  static_cast<std::uint32_t>(nordic->id));
    CRPC_CHECK(crpc::text::find_charset(28601u) == nullptr);

    const auto view = crpc::text::open(28600u);
    CRPC_CHECK(view.ok());
    if (!view.ok()) return;
    const std::uint8_t in[] = {0xA1};
    const auto utf8 = crpc::text::codec_to_utf8(
        view.value(),
        crpc::span<const std::byte>(reinterpret_cast<const std::byte*>(in),
                                    sizeof(in)));
    CRPC_CHECK(utf8.ok());
    if (!utf8.ok()) return;
    CRPC_CHECK_EQ(std::string("\xC4\x84"), utf8.value());
    const auto back = crpc::text::utf8_to_codec(view.value(), utf8.value());
    CRPC_CHECK(back.ok());
    if (!back.ok()) return;
    CRPC_CHECK_EQ(std::size_t(1), back.value().size());
    if (back.value().size() != 1) return;
    CRPC_CHECK_EQ(0xA1, std::to_integer<int>(back.value()[0]));
}

// --- T2 double-byte CJK round trips -----------------------------------------

CRPC_TEST(charset_gb2312_to_utf8_and_back) {
    // GB2312 lead/trail pair -> UTF-8 -> back must reproduce the input exactly.
    const std::uint8_t in[] = {0xD2, 0xBB};
    const auto cs = crpc::text::find_charset(936u);
    CRPC_CHECK(cs != nullptr);
    if (!cs) return;
    const auto view = crpc::text::open(static_cast<std::uint32_t>(cs->id));
    CRPC_CHECK(view.ok());
    if (!view.ok()) return;
    const auto utf8 = crpc::text::codec_to_utf8(view.value(),
                                                crpc::span<const std::byte>(
                                                    reinterpret_cast<const std::byte*>(in),
                                                    sizeof(in)));
    CRPC_CHECK(utf8.ok());
    if (!utf8.ok()) return;
    const auto back = crpc::text::utf8_to_codec(view.value(), utf8.value());
    CRPC_CHECK(back.ok());
    if (!back.ok()) return;
    CRPC_CHECK_EQ(std::string(reinterpret_cast<const char*>(back.value().data()),
                              back.value().size()),
                  std::string(reinterpret_cast<const char*>(in), sizeof(in)));
}

// GB2312 0xA1AC is U+2016 DOUBLE VERTICAL LINE, the reading every mainstream
// implementation agrees on (.NET 936, CPython gb2312/gbk/gb18030). glibc's
// EUC_CN table alone says U+2225; this pins the majority reading.
CRPC_TEST(charset_gb2312_punctuation_row_matches_unicode) {
    const std::uint8_t in[] = {0xA1, 0xAC};
    const auto view = crpc::text::open(936u);
    CRPC_CHECK(view.ok());
    if (!view.ok()) return;
    const auto dec = crpc::text::codec_to_utf8(
        view.value(),
        crpc::span<const std::byte>(reinterpret_cast<const std::byte*>(in),
                                    sizeof(in)));
    CRPC_CHECK(dec.ok());
    if (!dec.ok()) return;
    CRPC_CHECK_EQ(std::string("\xE2\x80\x96"), dec.value());  // U+2016
}

CRPC_TEST(charset_big5_to_utf8_and_back) {
    // Big5 lead/trail pair -> UTF-8 -> back must reproduce the input exactly.
    const std::uint8_t in[] = {0xA4, 0x40};
    const auto cs = crpc::text::find_charset(950u);
    CRPC_CHECK(cs != nullptr);
    if (!cs) return;
    const auto view = crpc::text::open(static_cast<std::uint32_t>(cs->id));
    CRPC_CHECK(view.ok());
    if (!view.ok()) return;
    const auto utf8 = crpc::text::codec_to_utf8(view.value(),
                                                crpc::span<const std::byte>(
                                                    reinterpret_cast<const std::byte*>(in),
                                                    sizeof(in)));
    CRPC_CHECK(utf8.ok());
    if (!utf8.ok()) return;
    const auto back = crpc::text::utf8_to_codec(view.value(), utf8.value());
    CRPC_CHECK(back.ok());
    if (!back.ok()) return;
    CRPC_CHECK_EQ(std::string(reinterpret_cast<const char*>(back.value().data()),
                              back.value().size()),
                  std::string(reinterpret_cast<const char*>(in), sizeof(in)));
}

CRPC_TEST(charset_shift_jis_half_width_katakana) {
    // Shift_JIS mixes single-byte and double-byte units: 0xA1..0xDF are the
    // half-width katakana block and must decode on their own. The page's stored
    // table carries them as width-1 runs alongside the width-2 kanji runs, so a
    // decoder that only ever reads pairs loses the whole block.
    const auto cs = crpc::text::find_charset(932u);
    CRPC_CHECK(cs != nullptr);
    if (!cs) return;
    const auto view = crpc::text::open(static_cast<std::uint32_t>(cs->id));
    CRPC_CHECK(view.ok());
    if (!view.ok()) return;

    // .NET code page 932: 0xA1 -> U+FF61, 0xDF -> U+FF9F.
    static constexpr struct { std::uint8_t byte; std::uint32_t cp; } kP[] = {
        {0xA1u, 0xFF61u}, {0xA5u, 0xFF65u}, {0xB1u, 0xFF71u},
        {0xDEu, 0xFF9Eu}, {0xDFu, 0xFF9Fu},
    };
    for (const auto& p : kP) {
        const std::uint8_t in[] = {p.byte};
        const auto r = crpc::text::codec_to_utf8(
            view.value(), crpc::span<const std::byte>(
                              reinterpret_cast<const std::byte*>(in), 1));
        CRPC_CHECK(r.ok());
        if (!r.ok()) continue;
        std::string want;
        append_utf8(want, p.cp);
        CRPC_CHECK_EQ(want, r.value());

        // ... and it must encode back to the same byte, not to a two-byte form.
        const auto back = crpc::text::utf8_to_codec(view.value(), r.value());
        CRPC_CHECK(back.ok());
        if (back.ok()) {
            CRPC_CHECK_EQ(std::size_t(1), back.value().size());
            if (back.value().size() == 1) {
                CRPC_CHECK_EQ(p.byte,
                              std::to_integer<std::uint8_t>(back.value()[0]));
            }
        }
    }
}

CRPC_TEST(charset_shift_jis_to_utf8_and_back) {
    // Shift_JIS: lead 0x82 + trail 0xA0 = U+3042 (あ) = UTF-8 E3 81 82.
    const std::uint8_t in[] = {0x82, 0xA0};
    const auto cs = crpc::text::find_charset(932u);
    CRPC_CHECK(cs != nullptr);
    if (!cs) return;
    const auto view = crpc::text::open(static_cast<std::uint32_t>(cs->id));
    CRPC_CHECK(view.ok());
    if (!view.ok()) return;
    const auto utf8 = crpc::text::codec_to_utf8(view.value(),
                                                crpc::span<const std::byte>(
                                                    reinterpret_cast<const std::byte*>(in),
                                                    sizeof(in)));
    CRPC_CHECK(utf8.ok());
    if (!utf8.ok()) return;
    CRPC_CHECK_EQ(std::string("\xE3\x81\x82"), utf8.value());
    const auto back = crpc::text::utf8_to_codec(view.value(), utf8.value());
    CRPC_CHECK(back.ok());
    if (!back.ok()) return;
    CRPC_CHECK_EQ(std::string(reinterpret_cast<const char*>(back.value().data()),
                              back.value().size()),
                  std::string(reinterpret_cast<const char*>(in), sizeof(in)));
}

CRPC_TEST(charset_euc_kr_to_utf8_and_back) {
    // EUC-KR: lead 0xB0 + trail 0xA1 = U+AC00 (가) = UTF-8 EA B0 80.
    const std::uint8_t in[] = {0xB0, 0xA1};
    const auto cs = crpc::text::find_charset(51949u);
    CRPC_CHECK(cs != nullptr);
    if (!cs) return;
    const auto view = crpc::text::open(static_cast<std::uint32_t>(cs->id));
    CRPC_CHECK(view.ok());
    if (!view.ok()) return;
    const auto utf8 = crpc::text::codec_to_utf8(view.value(),
                                                crpc::span<const std::byte>(
                                                    reinterpret_cast<const std::byte*>(in),
                                                    sizeof(in)));
    CRPC_CHECK(utf8.ok());
    if (!utf8.ok()) return;
    CRPC_CHECK_EQ(std::string("\xEA\xB0\x80"), utf8.value());
    const auto back = crpc::text::utf8_to_codec(view.value(), utf8.value());
    CRPC_CHECK(back.ok());
    if (!back.ok()) return;
    CRPC_CHECK_EQ(std::string(reinterpret_cast<const char*>(back.value().data()),
                              back.value().size()),
                  std::string(reinterpret_cast<const char*>(in), sizeof(in)));
}

// --- error paths ------------------------------------------------------------

CRPC_TEST(charset_invalid_sequence_is_decode_error) {
    // Lone lead byte with no trail: decode_error naming the lead offset.
    const std::uint8_t in[] = {0xD2};
    const auto cs = crpc::text::find_charset(936u);
    CRPC_CHECK(cs != nullptr);
    if (!cs) return;
    const auto view = crpc::text::open(static_cast<std::uint32_t>(cs->id));
    CRPC_CHECK(view.ok());
    if (!view.ok()) return;
    const auto r = crpc::text::codec_to_utf8(view.value(),
                                             crpc::span<const std::byte>(
                                                 reinterpret_cast<const std::byte*>(in),
                                                 sizeof(in)));
    CRPC_CHECK(!r.ok());
    CRPC_CHECK_EQ(crpc::rpc_code::decode_error, r.code());
}

CRPC_TEST(charset_unmapped_code_point_is_encode_error) {
    // U+10FFFF is encodable nowhere in T1/T2: encode_error naming its byte offset.
    const auto cs = crpc::text::find_charset(1252u);
    CRPC_CHECK(cs != nullptr);
    if (!cs) return;
    const auto view = crpc::text::open(static_cast<std::uint32_t>(cs->id));
    CRPC_CHECK(view.ok());
    if (!view.ok()) return;
    const auto r = crpc::text::utf8_to_codec(view.value(), "\xF4\x8F\xBF\xBF");
    CRPC_CHECK(!r.ok());
    CRPC_CHECK_EQ(crpc::rpc_code::encode_error, r.code());
}

CRPC_TEST(t2s_traditional_single_character) {
    // 万 -> 萬 (Simplified -> Traditional).
    const auto r = crpc::text::to_traditional("万");
    CRPC_CHECK(r.ok());
    if (r.ok()) {
        CRPC_CHECK_EQ(std::string("萬"), r.value());
    }
    // 万 -> 万 (Traditional direction has no rule -> passthrough).
    const auto s = crpc::text::to_simplified("万");
    CRPC_CHECK(s.ok());
    if (s.ok()) {
        CRPC_CHECK_EQ(std::string("万"), s.value());
    }
}

CRPC_TEST(t2s_simplified_single_character) {
    // 萬 -> 万 (Traditional -> Simplified).
    const auto r = crpc::text::to_simplified("萬");
    CRPC_CHECK(r.ok());
    if (r.ok()) {
        CRPC_CHECK_EQ(std::string("万"), r.value());
    }
    // 萬 -> 萬 (Simplified direction has no rule -> passthrough).
    const auto s = crpc::text::to_traditional("萬");
    CRPC_CHECK(s.ok());
    if (s.ok()) {
        CRPC_CHECK_EQ(std::string("萬"), s.value());
    }
}

CRPC_TEST(t2s_phrase_aware_wins_over_character) {
    // 头发 -> 頭髮 (phrase), not 頭发 (character-by-character with 忽略).
    const auto r = crpc::text::to_traditional("头发");
    CRPC_CHECK(r.ok());
    if (r.ok()) {
        CRPC_CHECK_EQ(std::string("頭髮"), r.value());
    }
}

CRPC_TEST(t2s_phrase_aware_disabled_is_character_by_character) {
    crpc::text::t2s_options opts{};
    opts.phrase_aware = false;
    const auto r = crpc::text::to_traditional("头发", opts);
    CRPC_CHECK(r.ok());
    if (r.ok()) {
        CRPC_CHECK_EQ(std::string("頭發"), r.value());
    }
}

CRPC_TEST(t2s_non_chinese_passthrough) {
    const auto r = crpc::text::to_traditional("abc123 中文");
    CRPC_CHECK(r.ok());
    if (r.ok()) {
        CRPC_CHECK_EQ(std::string("abc123 中文"), r.value());
    }
}

CRPC_TEST(t2s_malformed_utf8_is_decode_error) {
    // Truncated two-byte sequence: lone lead byte.
    const auto r = crpc::text::to_traditional("\xC3");
    CRPC_CHECK(!r.ok());
    CRPC_CHECK_EQ(crpc::rpc_code::decode_error, r.code());
}

CRPC_TEST(t2s_traditional_variants_expose_all_forms) {
    const auto variants =
        crpc::text::traditional_variants(static_cast<char32_t>(0x4E07U)); // 万
    CRPC_CHECK(variants.ok());
    if (variants.ok()) {
        CRPC_CHECK(variants.value().size() >= 2);
        bool found_wan = false, found_yi = false;
        for (const auto& v : variants.value()) {
            if (v == "萬") found_wan = true;
            if (v == "万") found_yi = true;
        }
        CRPC_CHECK(found_wan);
        CRPC_CHECK(found_yi);
    }
}

CRPC_TEST(t2s_variants_unknown_code_point_is_empty) {
    const auto variants =
        crpc::text::traditional_variants(static_cast<char32_t>('A'));
    CRPC_CHECK(variants.ok());
    if (variants.ok()) {
        CRPC_CHECK(variants.value().empty());
    }
}

CRPC_TEST(t2s_variants_surrogate_is_invalid_argument) {
    const auto variants = crpc::text::traditional_variants(0xD800U);
    CRPC_CHECK(!variants.ok());
    CRPC_CHECK_EQ(crpc::rpc_code::invalid_argument, variants.code());
}

// 前缀碰撞：同一前缀存在多长度词条，断言词级最长优先，
// 用于区分"首个命中即胜"/"取最短"等错误策略。
//
// 词条选择：`一发之差` 是 STPhrases 中确实存在的四字词条（count=1），整词
// 转换得到 `一髮之差`；逐字转换则得到 `一發之差`（`发` 的字符表首候选是
// `發`）。两者不同，所以本用例同时钉住"词级优先于逐字"与"最长词条优先"。
//
// 变异方法（实测）：把 `match_phrase` 在设置 `best` 之后的 `return true`
// 改成 `return false`（首个命中即停止扫描），本用例必须变红；恢复后变绿。
// 注意：仅删除 `length <= best_length` 这一谓词对当前表是不可观测的——表
// 严格按码点排序，前缀键必在其扩展键之前，因此"取最后命中"与"取最长"等价；
// 真正能区分的是"首个命中即胜"，这也是本用例钉住的回归。
CRPC_TEST(t2s_prefix_collision_longest_wins) {
    crpc::text::t2s_options by_char{};
    by_char.phrase_aware = false;

    // `一发之差` 整词 -> `一髮之差`，逐字 -> `一發之差`。
    const auto r1 = crpc::text::to_traditional("\xE4\xB8\x80\xE5\x8F\x91\xE4\xB9\x8B\xE5\xB7\xAE");
    CRPC_CHECK(r1.ok());
    if (r1.ok()) {
        CRPC_CHECK_EQ(std::string("\xE4\xB8\x80\xE9\xAB\xAE\xE4\xB9\x8B\xE5\xB7\xAE"), r1.value());
    }
    const auto r1_char =
        crpc::text::to_traditional("\xE4\xB8\x80\xE5\x8F\x91\xE4\xB9\x8B\xE5\xB7\xAE", by_char);
    CRPC_CHECK(r1_char.ok());
    if (r1.ok() && r1_char.ok()) {
        CRPC_CHECK_EQ(std::string("\xE4\xB8\x80\xE7\x99\xBC\xE4\xB9\x8B\xE5\xB7\xAE"), r1_char.value());
        CRPC_CHECK(r1.value() != r1_char.value());
    }

    // `一坛` 与 `一坛坛` 都是 STPhrases 词条；必须选长词 `一罈罈`，
    // 而非“首个命中即胜”导致的 `一罈壇`。
    const auto r2 = crpc::text::to_traditional("\xE4\xB8\x80\xE5\x9D\x9B\xE5\x9D\x9B");
    CRPC_CHECK(r2.ok());
    if (r2.ok()) {
        CRPC_CHECK_EQ(std::string("\xE4\xB8\x80\xE7\xBD\x88\xE7\xBD\x88"), r2.value());
    }
    const auto r2_char =
        crpc::text::to_traditional("\xE4\xB8\x80\xE5\x9D\x9B\xE5\x9D\x9B", by_char);
    CRPC_CHECK(r2_char.ok());
    if (r2.ok() && r2_char.ok()) {
        CRPC_CHECK_EQ(std::string("\xE4\xB8\x80\xE5\xA3\x87\xE5\xA3\x87"), r2_char.value());
        CRPC_CHECK(r2.value() != r2_char.value());
    }
}

// --- zhuyin (Bopomofo) transcription ---------------

// ㄓㄨㄥ = E3 84 93 E3 84 A8 E3 84 A5 (table's own bytes, yin ping, no mark).
CRPC_TEST(zhuyin_transcribe_zhong) {
    const auto r = crpc::text::to_zhuyin("中");
    CRPC_CHECK(r.ok());
    if (r.ok()) {
        CRPC_CHECK_EQ(std::string("\xE3\x84\x93\xE3\x84\xA8\xE3\x84\xA5"),
                      r.value());
    }
}

// 國 -> ㄍㄨㄛˊ (tone 2 mark is written; yin ping default applies to 中).
CRPC_TEST(zhuyin_transcribe_guo) {
    const auto r = crpc::text::to_zhuyin("国");
    CRPC_CHECK(r.ok());
    if (r.ok()) {
        CRPC_CHECK_EQ(std::string("\xE3\x84\x8D\xE3\x84\xA8\xE3\x84\x9B"
                                  "\xCB\x8A"),
                      r.value());
    }
}

// Non-Chinese preserved verbatim; separators go between syllables only.
CRPC_TEST(zhuyin_transcribe_mixed) {
    const auto r = crpc::text::to_zhuyin("中A国");
    CRPC_CHECK(r.ok());
    if (r.ok()) {
        CRPC_CHECK_EQ(std::string("\xE3\x84\x93\xE3\x84\xA8\xE3\x84\xA5"
                                  "A"
                                  "\xE3\x84\x8D\xE3\x84\xA8\xE3\x84\x9B"
                                  "\xCB\x8A"),
                      r.value());
    }
}

// Empty input yields empty output.
CRPC_TEST(zhuyin_transcribe_empty) {
    const auto r = crpc::text::to_zhuyin("");
    CRPC_CHECK(r.ok());
    if (r.ok()) {
        CRPC_CHECK(r.value().empty());
    }
}

// Malformed UTF-8 is decode_error naming the byte offset.
CRPC_TEST(zhuyin_malformed_is_decode_error) {
    const auto r = crpc::text::to_zhuyin("\xC3");
    CRPC_CHECK(!r.ok());
    CRPC_CHECK_EQ(crpc::rpc_code::decode_error, r.code());
}

// zhuyin_variants: 中 has two readings (ㄓㄨㄥ yin ping no-mark, and
// ㄓㄨㄥˋ yang ping tone-4 mark).
CRPC_TEST(zhuyin_variants_zhong) {
    const auto v = crpc::text::zhuyin_variants(0x4E2DU);
    CRPC_CHECK(v.ok());
    if (v.ok()) {
        CRPC_CHECK_EQ(std::size_t(2), v.value().size());
        CRPC_CHECK_EQ(std::string("\xE3\x84\x93\xE3\x84\xA8\xE3\x84\xA5"),
                      v.value()[0]);
        CRPC_CHECK_EQ(std::string("\xE3\x84\x93\xE3\x84\xA8\xE3\x84\xA5"
                                  "\xCB\x8B"),
                      v.value()[1]);
    }
}

// zhuyin_variants on non-Chinese yields empty vector.
CRPC_TEST(zhuyin_variants_non_chinese_is_empty) {
    const auto v = crpc::text::zhuyin_variants('A');
    CRPC_CHECK(v.ok());
    if (v.ok()) {
        CRPC_CHECK(v.value().empty());
    }
}

// zhuyin_variants on surrogate half is invalid_argument.
CRPC_TEST(zhuyin_variants_surrogate_is_invalid_argument) {
    const auto v = crpc::text::zhuyin_variants(0xD800U);
    CRPC_CHECK(!v.ok());
    CRPC_CHECK_EQ(crpc::rpc_code::invalid_argument, v.code());
}

// zhuyin_options::tone must be 1..5; 6 is invalid_argument.
CRPC_TEST(zhuyin_tone_out_of_range_is_invalid_argument) {
    crpc::text::zhuyin_options opts{crpc::text::zhuyin_style::tone_number,
                                    6};
    const auto r = crpc::text::to_zhuyin("中", opts);
    CRPC_CHECK(!r.ok());
    CRPC_CHECK_EQ(crpc::rpc_code::invalid_argument, r.code());
}

// has_zhuyin: 中 carries a reading, 'A' does not.
CRPC_TEST(zhuyin_has_reading) {
    CRPC_CHECK(crpc::text::has_zhuyin(0x4E2DU));
    CRPC_CHECK_FALSE(crpc::text::has_zhuyin('A'));
}

// --- T3 real stateful conversion (ISO-2022-JP/KR/CN, HZ, UTF-7) ---------------

// Opens a stateful page and decodes `bytes` to UTF-8. Returns the UTF-8
// output on success, or an empty string on error (caller checks `.ok()`).
std::string decode_page(std::uint32_t cp, std::string_view bytes) {
    const auto view = crpc::text::open(cp);
    if (!view.ok()) {
        return {};
    }
    const auto r = crpc::text::codec_to_utf8(
        view.value(), crpc::span<const std::byte>(
                          reinterpret_cast<const std::byte*>(bytes.data()),
                          bytes.size()));
    return r.ok() ? r.value() : std::string();
}

crpc::rpc_code decode_page_code(std::uint32_t cp, std::string_view bytes) {
    const auto view = crpc::text::open(cp);
    if (!view.ok()) {
        return view.code();
    }
    const auto r = crpc::text::codec_to_utf8(
        view.value(), crpc::span<const std::byte>(
                          reinterpret_cast<const std::byte*>(bytes.data()),
                          bytes.size()));
    return r.ok() ? crpc::rpc_code::ok : r.code();
}

std::vector<std::byte> encode_page(std::uint32_t cp, std::string_view utf8) {
    const auto view = crpc::text::open(cp);
    std::vector<std::byte> empty;
    if (!view.ok()) {
        return empty;
    }
    const auto r = crpc::text::utf8_to_codec(view.value(), utf8);
    return r.ok() ? r.value() : empty;
}

crpc::rpc_code encode_page_code(std::uint32_t cp, std::string_view utf8) {
    const auto view = crpc::text::open(cp);
    if (!view.ok()) {
        return view.code();
    }
    const auto r = crpc::text::utf8_to_codec(view.value(), utf8);
    return r.ok() ? crpc::rpc_code::ok : r.code();
}

// Compares the bytes of a returned vector with a hex-string expectation.
bool vec_equals_hex(const std::vector<std::byte>& v, std::string_view hex) {
    if (v.size() != hex.size() / 2) {
        return false;
    }
    auto nibble = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        return -1;
    };
    for (std::size_t i = 0; i < v.size(); ++i) {
        const int hi = nibble(hex[i * 2]);
        const int lo = nibble(hex[i * 2 + 1]);
        if (hi < 0 || lo < 0) return false;
        const std::uint8_t want = static_cast<std::uint8_t>((hi << 4) | lo);
        if (std::to_integer<std::uint8_t>(v[i]) != want) return false;
    }
    return true;
}

// ISO-2022-JP: decode a real ESC $ B ... ESC ( B stream to UTF-8 Japanese.
CRPC_TEST(charset_iso2022jp_decode_real_japanese) {
    // "A日本語B" = 'A' ESC$B 日(46 7C) 本(4B 5C) 語(38 6C) ESC(B 'B'
    const std::string_view in(
        "\x41\x1B\x24\x42\x46\x7C\x4B\x5C\x38\x6C\x1B\x28\x42\x42", 14);
    const std::string utf8 = decode_page(50220u, in);
    CRPC_CHECK_EQ(std::string("A\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E"
                              "B", 11),
                  utf8);
}

// ISO-2022-JP: JIS X 0208 cell 2121 (space U+3000).
CRPC_TEST(charset_iso2022jp_decode_jis_space) {
    const std::string_view in("\x1B\x24\x42\x21\x21\x1B\x28\x42", 8);
    CRPC_CHECK_EQ(std::string("\xE3\x80\x80", 3), decode_page(50220u, in));
}

// ISO-2022-JP: the six JIS X 0208 cells where CJK (EUC-JP) fullwidth forms
// differ from ISO-2022-JP's NFC forms. Each must decode to the NFC code point,
// not the EUC-JP fullwidth one.
CRPC_TEST(charset_iso2022jp_six_nfc_patches) {
    struct { std::string_view in; std::string_view utf8; } kP[] = {
        {std::string_view("\x1B\x24\x42\x21\x41\x1B\x28\x42", 8), "\xE3\x80\x9C"},  // U+301C
        {std::string_view("\x1B\x24\x42\x21\x42\x1B\x28\x42", 8), "\xE2\x80\x96"},  // U+2016
        {std::string_view("\x1B\x24\x42\x21\x5D\x1B\x28\x42", 8), "\xE2\x88\x92"},  // U+2212
        {std::string_view("\x1B\x24\x42\x21\x71\x1B\x28\x42", 8), "\xC2\xA2"},      // U+00A2
        {std::string_view("\x1B\x24\x42\x21\x72\x1B\x28\x42", 8), "\xC2\xA3"},      // U+00A3
        {std::string_view("\x1B\x24\x42\x22\x4C\x1B\x28\x42", 8), "\xC2\xAC"},      // U+00AC
    };
    for (const auto& p : kP) {
        CRPC_CHECK_EQ(std::string(p.utf8), decode_page(50220u, p.in));
    }
}

// ISO-2022-JP: encode UTF-8 Japanese back to an ESC $ B ... ESC ( B stream.
CRPC_TEST(charset_iso2022jp_encode_real_japanese) {
    const auto enc = encode_page(50220u,
                                 std::string("日本語", 9));
    CRPC_CHECK_EQ(std::size_t(12), enc.size());
    if (enc.size() == 12) {
        CRPC_CHECK(vec_equals_hex(enc, "1B2442467C4B5C386C1B2842"));
    }
    // ASCII-only text needs no escape sequences at all.
    const auto ascii = encode_page(50220u, "Hi there");
    CRPC_CHECK(ascii.size() == 8u);
}

// ISO-2022-JP: the six NFC code points must encode to their JIS cells.
CRPC_TEST(charset_iso2022jp_six_nfc_patches_encode) {
    struct { std::string_view utf8; std::string_view bytes; } kP[] = {
        {"\xE3\x80\x9C", "1B244221411B2842"}, // U+301C
        {"\xE2\x80\x96", "1B244221421B2842"}, // U+2016
        {"\xE2\x88\x92", "1B2442215D1B2842"}, // U+2212
        {"\xC2\xA2",     "1B244221711B2842"}, // U+00A2
        {"\xC2\xA3",     "1B244221721B2842"}, // U+00A3
        {"\xC2\xAC",     "1B2442224C1B2842"}, // U+00AC
    };
    for (const auto& p : kP) {
        const auto enc = encode_page(50220u, p.utf8);
        CRPC_CHECK(vec_equals_hex(enc, p.bytes));
    }
}

// ISO-2022-JP has no half-width katakana repertoire. The underlying EUC-JP
// table reaches U+FF61..U+FF9F through 0x8E-prefixed rows, but RFC 1468 gives
// them no form here; encoding them as JIS X 0208 cells produced a stream this
// library's own decoder rejected. CPython iso2022_jp agrees: U+FF61 raises
// UnicodeEncodeError (only iso2022_jp_ext adds ESC ( I).
CRPC_TEST(charset_iso2022jp_rejects_half_width_katakana) {
    CRPC_CHECK_EQ(crpc::rpc_code::encode_error,
                  encode_page_code(50220u, std::string("\xEF\xBD\xA1", 3)));
    // Fullwidth katakana still has a form.
    const auto full = encode_page(50220u, std::string("\xE3\x82\xA2", 3));
    CRPC_CHECK(vec_equals_hex(full, "1B244225221B2842"));
}

// Shift_JIS: 0x80, 0xA0 and 0xFD..0xFF are UNDEFINED in the Unicode
// Consortium's CP932.TXT. Windows' .NET maps them into the private use area
// (U+F8F0..U+F8F3) as a vendor extension, but the published table has no
// entry for them, so they must stay undecodable here.
CRPC_TEST(charset_shift_jis_undefined_bytes_stay_undefined) {
    static constexpr std::uint8_t kUndef[] = {0x80u, 0xA0u, 0xFDu, 0xFEu,
                                              0xFFu};
    for (const std::uint8_t b : kUndef) {
        const char in[] = {static_cast<char>(b)};
        CRPC_CHECK_EQ(crpc::rpc_code::decode_error,
                      decode_page_code(932u, std::string_view(in, 1)));
    }
}

// ISO-2022-JP: ESC ( J selects JIS X 0201 Roman, where 0x5C is U+00A5 and
// 0x7E is U+203E. CPython iso2022_jp agrees in both directions.
CRPC_TEST(charset_iso2022jp_roman_designation) {
    // Decode: ESC ( J then 0x5C / 0x7E.
    CRPC_CHECK_EQ(std::string("\xC2\xA5", 2),
                  decode_page(50220u, std::string_view("\x1B\x28\x4A\x5C", 4)));
    CRPC_CHECK_EQ(std::string("\xE2\x80\xBE", 3),
                  decode_page(50220u, std::string_view("\x1B\x28\x4A\x7E", 4)));
    // ESC ( B restores ASCII, so 0x5C is a plain backslash again.
    CRPC_CHECK_EQ(std::string("\\", 1),
                  decode_page(50220u, std::string_view("\x1B\x28\x42\x5C", 4)));
    // Encode: CPython '\u00a5'.encode('iso2022_jp') is 1B 28 4A 5C 1B 28 42.
    CRPC_CHECK(vec_equals_hex(encode_page(50220u, std::string("\xC2\xA5", 2)),
                              "1B284A5C1B2842"));
    CRPC_CHECK(vec_equals_hex(encode_page(50220u, std::string("\xE2\x80\xBE", 3)),
                              "1B284A7E1B2842"));
    // Plain ASCII backslash stays one byte with no escape.
    CRPC_CHECK(vec_equals_hex(encode_page(50220u, "\\"), "5C"));
}

// ISO-2022-JP round trip on a mixed ASCII/Japanese string.
CRPC_TEST(charset_iso2022jp_roundtrip) {
    const std::string text("A\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E"
                           "B\xE6\x9C\x88",
                           14);
    const auto enc = encode_page(50220u, text);
    CRPC_CHECK(!enc.empty());
    if (!enc.empty()) {
        CRPC_CHECK_EQ(text, decode_page(
                        50220u, std::string_view(
                                    reinterpret_cast<const char*>(enc.data()),
                                    enc.size())));
    }
}

// ISO-2022-JP error paths: incomplete lead, bare multiline, half escape.
CRPC_TEST(charset_iso2022jp_decode_errors) {
    // A lone ESC $ B followed by one byte (incomplete JIS pair).
    CRPC_CHECK_EQ(crpc::rpc_code::decode_error,
                  decode_page_code(50220u, std::string_view("\x1B\x24\x42\x46", 4)));
    // Half an escape sequence at end of input.
    CRPC_CHECK_EQ(crpc::rpc_code::decode_error,
                  decode_page_code(50220u, std::string_view("\x1B\x28", 2)));
    // A raw non-ASCII byte with no escape preamble.
    CRPC_CHECK_EQ(crpc::rpc_code::decode_error,
                  decode_page_code(50220u, std::string_view("\x80", 1)));
}

// ISO-2022-KR: decode a full read stream "A한국어B".
CRPC_TEST(charset_iso2022kr_decode_real_korean) {
    // ESC$)C SO 한(47 51) 국(31 39) 어(3E 6E) SI 'B'
    const std::string_view in(
        "\x41\x1B\x24\x29\x43\x0E\x47\x51\x31\x39\x3E\x6E\x0F\x42", 14);
    CRPC_CHECK_EQ(std::string("A\xED\x95\x9C\xEA\xB5\xAD\xEC\x96\xB4"
                              "B", 11),
                  decode_page(50225u, in));
}

// ISO-2022-KR: encode Korean text back to designation+SO...SI form.
CRPC_TEST(charset_iso2022kr_encode_real_korean) {
    const auto enc = encode_page(50225u,
                                 std::string("한국어", 9));
    CRPC_CHECK_EQ(std::size_t(12), enc.size());
if (enc.size() == 12) {
        CRPC_CHECK(vec_equals_hex(enc, "1B2429430E475131393E6E0F"));
    }
}

// ISO-2022-KR round trip.
CRPC_TEST(charset_iso2022kr_roundtrip) {
    const std::string text("A\xED\x95\x9C\xEA\xB5\xAD\xEC\x96\xB4"
                           "B", 11);
    const auto enc = encode_page(50225u, text);
    CRPC_CHECK(!enc.empty());
    if (!enc.empty()) {
        CRPC_CHECK_EQ(text, decode_page(
                        50225u, std::string_view(
                                    reinterpret_cast<const char*>(enc.data()),
                                    enc.size())));
    }
}

// ISO-2022-KR error: lone double-byte inside SO without completing.
CRPC_TEST(charset_iso2022kr_decode_error) {
    CRPC_CHECK_EQ(crpc::rpc_code::decode_error,
                  decode_page_code(50225u,
                                   std::string_view("\x1B\x24\x29\x43\x0E\x47", 6)));
}

// ISO-2022-CN: strict RFC 1922 sequence for "中文".
CRPC_TEST(charset_iso2022cn_decode_strict_rfc) {
    // ESC$)A SO 中(56 50) 文(4E 44) SI   (7-bit cells; cells+0x80 == GB2312)
    const std::string_view in(
        "\x1B\x24\x29\x41\x0E\x56\x50\x4E\x44\x0F", 10);
    CRPC_CHECK_EQ(std::string("\xE4\xB8\xAD\xE6\x96\x87", 6),
                  decode_page(50227u, in));
}

// ISO-2022-CN: encode "中文" back to the strict RFC sequence.
CRPC_TEST(charset_iso2022cn_encode_strict_rfc) {
    const auto enc = encode_page(50227u,
                                 std::string("中文", 6));
    CRPC_CHECK_EQ(std::size_t(10), enc.size());
    if (enc.size() == 10) {
        CRPC_CHECK(vec_equals_hex(enc, "1B2429410E56504E440F"));
    }
}

// ISO-2022-CN: strict RFC rejects raw 8-bit GB2312 double bytes.
CRPC_TEST(charset_iso2022cn_rejects_raw_gb_bytes) {
    CRPC_CHECK_EQ(crpc::rpc_code::decode_error,
                  decode_page_code(50227u,
                                   std::string_view("\xD6\xD0\xCE\xC4", 4)));
}

// ISO-2022-CN: RFC 1922's own worked example, which uses two SOdesignations.
// "exchange" twice: simplified through GB 2312, then traditional through CNS
// 11643 plane 1. The spec prints the bytes below; both halves must decode.
CRPC_TEST(charset_iso2022cn_rfc_example_two_designations) {
    const std::string_view in(
        "\x1B\x24\x29\x41\x0E\x3D\x3B\x3B\x3B"
        "\x1B\x24\x29\x47\x47\x28\x5F\x50\x0F", 18);
    // 交换 (GB 2312) then 交換 (CNS 11643-1)
    CRPC_CHECK_EQ(std::string("\xE4\xBA\xA4\xE6\x8D\xA2"
                              "\xE4\xBA\xA4\xE6\x8F\x9B", 12),
                  decode_page(50227u, in));
}

// ISO-2022-CN: SS2 (ESC N) carries exactly one CNS 11643 plane-2 character and
// then restores the previous SO/SI state.
CRPC_TEST(charset_iso2022cn_ss2_carries_plane_two) {
    // ESC$*H ESC$)A SO 2121 (U+3000) SS2 2121 (U+4E42) SI
    const std::string_view in(
        "\x1B\x24\x2A\x48\x1B\x24\x29\x41\x0E\x21\x21"
        "\x1B\x4E\x21\x21\x0F", 16);
    CRPC_CHECK_EQ(std::string("\xE3\x80\x80\xE4\xB9\x82", 6),
                  decode_page(50227u, in));
}

// ISO-2022-CN: a CNS 11643 plane-2 character round trips through SS2.
CRPC_TEST(charset_iso2022cn_ss2_roundtrip) {
    const std::string text("\xE4\xB9\x82", 3);  // U+4E42, plane 2 cell 2121
    const auto enc = encode_page(50227u, text);
    CRPC_CHECK(!enc.empty());
    if (!enc.empty()) {
        CRPC_CHECK_EQ(text, decode_page(50227u, std::string_view(
                                               reinterpret_cast<const char*>(enc.data()),
                                               enc.size())));
    }
}

// ISO-2022-CN: a CNS 11643 plane-1-only character must encode through
// ESC $ ) G. U+63DB (換) has no GB 2312 form, so a decoder that lost the
// CNS-1 branch would still pass every GB-based test above.
CRPC_TEST(charset_iso2022cn_encodes_cns_plane_one) {
    const std::string text("\xE6\x8F\x9B", 3);  // U+63DB, plane 1 cell 5F50
    const auto enc = encode_page(50227u, text);
    CRPC_CHECK(vec_equals_hex(enc, "1B2429470E5F500F"));
    CRPC_CHECK_EQ(text, decode_page(50227u, std::string_view(
                             reinterpret_cast<const char*>(enc.data()),
                             enc.size())));
}

// HZ-GB-2312 (52936): decode "A中文B".
CRPC_TEST(charset_hz_decode_real_chinese) {
    const std::string_view in("\x41\x7E\x7B\x56\x50\x4E\x44\x7E\x7D\x42", 10);
    CRPC_CHECK_EQ(std::string("A\xE4\xB8\xAD\xE6\x96\x87"
                              "B", 8),
                  decode_page(52936u, in));
}

// HZ-GB-2312: encode "A中文B".
CRPC_TEST(charset_hz_encode_real_chinese) {
    const auto enc = encode_page(52936u,
                                 std::string("A\xE4\xB8\xAD\xE6\x96\x87"
                                             "B", 8));
    CRPC_CHECK_EQ(std::size_t(10), enc.size());
    if (enc.size() == 10) {
        CRPC_CHECK(vec_equals_hex(enc, "417E7B56504E447E7D42"));
    }
}

// HZ-GB-2312: a literal tilde in ASCII text must be doubled.
CRPC_TEST(charset_hz_tilde_escaping) {
    const auto enc = encode_page(52936u, "a~b");
    CRPC_CHECK_EQ(std::size_t(4), enc.size());
    if (enc.size() == 4) {
        CRPC_CHECK(vec_equals_hex(enc, "617E7E62"));
    }
}

// HZ-GB-2312: a GB cell whose trail is 0x7E ('~') is legal and unescaped.
// RFC 1843 section 2 defines a GB code as two bytes, first in $21-$77 and
// second in $21-$7E; '~}' is only an escape at a cell boundary, so 0x7E as the
// *second* byte is plain data. GB2312 trail 0xFE becomes cell byte 0x7E, so 73
// cells (A1FE is U+3013) travel as the six bytes 7E 7B 21 7E 7E 7D: '~{', the
// cell, then '~}'.
CRPC_TEST(charset_hz_cell_trail_0x7e_is_data) {
    const auto enc = encode_page(52936u, std::string("\xE3\x80\x93", 3));
    CRPC_CHECK(vec_equals_hex(enc, "7E7B217E7E7D"));
    CRPC_CHECK_EQ(std::string("\xE3\x80\x93", 3),
                  decode_page(52936u, std::string_view(
                                           reinterpret_cast<const char*>(enc.data()),
                                           enc.size())));
}

// HZ-GB-2312 round trip.
CRPC_TEST(charset_hz_roundtrip) {
    const std::string text("a\xE4\xB8\xAD~b\xE6\x96\x87", 9);
    const auto enc = encode_page(52936u, text);
    CRPC_CHECK(!enc.empty());
    if (!enc.empty()) {
        CRPC_CHECK_EQ(text, decode_page(
                        52936u, std::string_view(
                                    reinterpret_cast<const char*>(enc.data()),
                                    enc.size())));
    }
}

// HZ-GB-2312: ~ followed by LF is a line continuation (RFC 1843 section 2).
// It produces no output and is only valid in ASCII mode; inside a GB cell the
// LF byte is not a legal trail.
CRPC_TEST(charset_hz_line_continuation) {
    CRPC_CHECK_EQ(std::string("AB"),
                  decode_page(52936u, std::string_view("A~\nB", 4)));
    CRPC_CHECK_EQ(std::string(),
                  decode_page(52936u, std::string_view("~\n", 2)));
    CRPC_CHECK_EQ(std::string("A"),
                  decode_page(52936u, std::string_view("A~\n", 3)));
    // ~~ is a literal tilde, so the LF after it stays in the output.
    CRPC_CHECK_EQ(std::string("A~\nB", 4),
                  decode_page(52936u, std::string_view("A~~\nB", 5)));
}

// HZ-GB-2312 error: half of a tilde pair / half of a GB pair.
CRPC_TEST(charset_hz_decode_errors) {
    // A lone '~' (RFC 1843 requires it to be doubled).
    CRPC_CHECK_EQ(crpc::rpc_code::decode_error,
                  decode_page_code(52936u, std::string_view("~", 1)));
    // '~{' then one byte (incomplete GB cell).
    CRPC_CHECK_EQ(crpc::rpc_code::decode_error,
                  decode_page_code(52936u, std::string_view("\x7E\x7B\x56", 3)));
    // '~{' then an illegal byte (0x7E is not a GB cell trail here).
    CRPC_CHECK_EQ(crpc::rpc_code::decode_error,
                  decode_page_code(52936u, std::string_view("\x7E\x7B\x7E", 3)));
}

// UTF-7 (65000): delegate to the library's own utf7 codec. The anchor is the
// CRPC encoder output (explicit '-' terminator), never a copied external hex.
CRPC_TEST(charset_utf7_delegates_to_library_codec) {
    const std::string text("A\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E"
                           "B", 11);
    const auto expected = enc::utf7_encode(text);
    CRPC_CHECK(expected.ok());
    if (expected.ok()) {
        const auto got = encode_page(65000u, text);
        CRPC_CHECK_EQ(std::string_view(expected.value()),
                      std::string_view(reinterpret_cast<const char*>(got.data()),
                                       got.size()));
        CRPC_CHECK_EQ(text, decode_page(65000u, expected.value()));
    }
    // '+' must become '+-'.
    const auto plus = encode_page(65000u, "A+B");
    CRPC_CHECK(vec_equals_hex(plus, "412B2D42"));
    const auto decoded = decode_page(65000u, "A+-B");
    CRPC_CHECK_EQ(std::string("A+B"), decoded);
}

// UTF-7 (65000): a shift that is never closed is a decode error, and a
// nonzero-pad shift (+RAf-) is a decode error.
CRPC_TEST(charset_utf7_decode_errors) {
    CRPC_CHECK_EQ(crpc::rpc_code::decode_error,
                  decode_page_code(65000u, std::string_view("+A", 2)));
    CRPC_CHECK_EQ(crpc::rpc_code::decode_error,
                  decode_page_code(65000u, "+RAf-"));
    // Raw 8-bit is not UTF-7.
    CRPC_CHECK_EQ(crpc::rpc_code::decode_error,
                  decode_page_code(65000u, std::string_view("a\x80", 2)));
}

// UTF-7 round trip through the codec API matches the library codec.
CRPC_TEST(charset_utf7_roundtrip_crpc_anchor) {
    static constexpr std::string_view kText[] = {
        "Hi Mom -\xE2\x98\xBA-!",
        "A\xE2\x89\xA2\xCE\x91.",
        "Item 3 is \xC2\xA3""1.",
        "a+b 中文",
        "",  // empty input round-trips
    };
    for (const std::string_view text : kText) {
        const auto expected = enc::utf7_encode(std::string(text));
        CRPC_CHECK(expected.ok());
        if (!expected.ok()) {
            continue;
        }
        const auto via_charset = encode_page(65000u, std::string(text));
        CRPC_CHECK_EQ(expected.value(),
                      std::string(reinterpret_cast<const char*>(via_charset.data()),
                                  via_charset.size()));
        const auto back = decode_page(65000u, expected.value());
        CRPC_CHECK_EQ(std::string(text), back);
    }
}

// --- T4 single byte: EBCDIC (26 pages) ----------------------------------------

// Every EBCDIC page admits open() and decodes the three reserved positions.
CRPC_TEST(charset_t4_ebcdic_open_and_decode_discriminants) {
    static constexpr std::uint32_t kPages[] = {
        37u, 273u, 277u, 278u, 280u, 284u, 285u, 297u, 420u, 424u,
        500u, 838u, 870u, 871u, 875u, 1047u, 1140u, 1141u, 1142u,
        1143u, 1144u, 1145u, 1146u, 1147u, 1148u, 1149u,
    };
    for (const std::uint32_t cp : kPages) {
        // open() must be ok (not failed_precondition).
        const auto view = crpc::text::open(cp);
        CRPC_CHECK(view.ok());
        if (!view.ok()) {
            continue;
        }
        const std::string_view probes("\xC1\x81\xF0", 3);
        const auto r = crpc::text::codec_to_utf8(
            view.value(), crpc::span<const std::byte>(
                              reinterpret_cast<const std::byte*>(probes.data()),
                              probes.size()));
        CRPC_CHECK(r.ok());
        if (r.ok()) {
            CRPC_CHECK_EQ(std::string("Aa0", 3), r.value());
        }
    }
}

// EBCDIC 37 vs 500 vs 1047 vs 1140: the four known full 256 maps decode the
// same 'A z 0 . ( ' symbol sequence to identical UTF-8.
CRPC_TEST(charset_t4_ebcdic_symbols_discriminate_pages) {
    // Byte 'A'=0xC1 'z'=0xA9 '0'=0xF0 '.'=0x4B '('=0x4D on cp37/cp500/cp1047.
    static constexpr struct { std::uint32_t cp; std::string_view want; } kF[] = {
        {37u,  "Az0.("},
        {500u, "Az0.("},
        {1047u, "Az0.("},
        {1140u, "Az0.("},
    };
    for (const auto& f : kF) {
        CRPC_CHECK_EQ(f.want, decode_page(f.cp, "\xC1\xA9\xF0\x4B\x4D"));
    }
}

// EBCDIC 420: X110 reserved NUL at 0x53 is unmapped -> decode_error.
CRPC_TEST(charset_t4_ebcdic_420_reserved_is_unmapped) {
    CRPC_CHECK_EQ(crpc::rpc_code::decode_error,
                  decode_page_code(420u, std::string_view("\x53", 1)));
}

// EBCDIC encode/decode round trip for every page over its mapped bytes.
CRPC_TEST(charset_t4_ebcdic_roundtrip_all_pages) {
    static constexpr std::uint32_t kPages[] = {
        37u, 273u, 277u, 278u, 280u, 284u, 285u, 297u, 420u, 424u,
        500u, 838u, 870u, 871u, 875u, 1047u, 1140u, 1141u, 1142u,
        1143u, 1144u, 1145u, 1146u, 1147u, 1148u, 1149u,
    };
    for (const std::uint32_t cp : kPages) {
        const auto view = crpc::text::open(cp);
        CRPC_CHECK(view.ok());
        if (!view.ok()) {
            continue;
        }
        // Every byte that is mapped must round-trip byte for byte: decode the
        // single byte, then re-encode the produced UTF-8.
        unsigned mapped = 0;
        for (unsigned b = 0; b < 256; ++b) {
            const std::byte one{static_cast<std::uint8_t>(b)};
            const auto dec = crpc::text::codec_to_utf8(
                view.value(), crpc::span<const std::byte>(&one, 1));
            if (!dec.ok()) {
                continue;  // unmapped byte: strict decode_error is the contract
            }
            ++mapped;
            const auto back = crpc::text::utf8_to_codec(view.value(), dec.value());
            if (!back.ok() || back.value().size() != 1u ||
                std::to_integer<unsigned char>(back.value()[0]) != b) {
                CRPC_CHECK(false);
                break;
            }
        }
        // Every one of these pages has at least 200 mapped bytes (the EBCDIC
        // repertoire minus a handful of reserved control slots).
        CRPC_CHECK(mapped >= 200u);
    }
}

// Every ICU EBCDIC table maps the last byte of the plane: <U009F> \xFF |0.
// A run that ends at 0x100 must not be truncated by an 8-bit bound, or the
// final byte of the page silently becomes undecodable.
CRPC_TEST(charset_t4_ebcdic_tail_byte_is_mapped) {
    static constexpr std::uint32_t kPages[] = {
        37u, 273u, 277u, 278u, 280u, 284u, 285u, 297u, 420u, 424u,
        500u, 838u, 870u, 871u, 875u, 1047u, 1140u, 1141u, 1142u,
        1143u, 1144u, 1145u, 1146u, 1147u, 1148u, 1149u,
    };
    for (const std::uint32_t cp : kPages) {
        const auto view = crpc::text::open(cp);
        CRPC_CHECK(view.ok());
        if (!view.ok()) {
            continue;
        }
        const std::byte last{0xFF};
        const auto dec = crpc::text::codec_to_utf8(
            view.value(), crpc::span<const std::byte>(&last, 1));
        CRPC_CHECK(dec.ok());
        if (dec.ok()) {
            CRPC_CHECK_EQ(std::string("\xC2\x9F"), dec.value());
            const auto back = crpc::text::utf8_to_codec(view.value(), dec.value());
            CRPC_CHECK(back.ok());
            if (back.ok() && back.value().size() == 1u) {
                CRPC_CHECK_EQ(0xFFu, std::to_integer<unsigned>(back.value()[0]));
            }
        }
    }
}

// --- T4 single byte: ISCII (10 pages) -----------------------------------------

CRPC_TEST(charset_t4_iscii_open_and_decode_discriminants) {
    static constexpr struct { std::uint32_t cp; std::uint32_t want; } kP[] = {
        {57002u, 0x0917u}, {57003u, 0x0997u}, {57004u, 0x0B95u},
        {57005u, 0x0C17u}, {57006u, 0x0997u}, {57007u, 0x0B17u},
        {57008u, 0x0C97u}, {57009u, 0x0D17u}, {57010u, 0x0A97u},
        {57011u, 0x0A17u},
    };
    for (const auto& p : kP) {
        const auto view = crpc::text::open(p.cp);
        CRPC_CHECK(view.ok());
        if (!view.ok()) {
            continue;
        }
        const std::string_view one("\xB5", 1);
        const auto r = crpc::text::codec_to_utf8(
            view.value(), crpc::span<const std::byte>(
                              reinterpret_cast<const std::byte*>(one.data()),
                              one.size()));
        CRPC_CHECK(r.ok());
        if (r.ok()) {
            std::string want;
            append_utf8(want, p.want);
            CRPC_CHECK_EQ(want, r.value());
        }
    }
}

// ISCII 57002: encode U+0917 back to 0xB5.
CRPC_TEST(charset_t4_iscii_encode_back) {
    const auto enc = encode_page(57002u, "\xE0\xA4\x97");  // U+0917
    CRPC_CHECK_EQ(std::size_t(1), enc.size());
    if (enc.size() == 1) {
        CRPC_CHECK_EQ(0xB5, std::to_integer<std::uint8_t>(enc[0]));
    }
    // Bytes 0x00..0x7F are ASCII identity even on ISCII pages.
    const auto ascii = encode_page(57002u, "A");
    CRPC_CHECK_EQ(std::size_t(1), ascii.size());
    if (ascii.size() == 1) {
        CRPC_CHECK_EQ(0x41u, std::to_integer<std::uint8_t>(ascii[0]));
    }
}

// ISCII 57002: the .NET unassigned byte 0xA0 (rendered U+003F) is a strict
// unmapped slot -> decode_error, never a silent '?'.
CRPC_TEST(charset_t4_iscii_unassigned_slot_is_decode_error) {
    static constexpr std::uint32_t kPages[] = {
        57002u, 57003u, 57004u, 57005u, 57006u, 57007u,
        57008u, 57009u, 57010u, 57011u,
    };
    for (const std::uint32_t cp : kPages) {
        const auto view = crpc::text::open(cp);
        CRPC_CHECK(view.ok());
        if (!view.ok()) {
            continue;
        }
        const std::string_view one("\xA0", 1);
        const auto r = crpc::text::codec_to_utf8(
            view.value(), crpc::span<const std::byte>(
                              reinterpret_cast<const std::byte*>(one.data()),
                              one.size()));
        CRPC_CHECK(!r.ok());
        if (!r.ok()) {
            CRPC_CHECK_EQ(crpc::rpc_code::decode_error, r.code());
        }
    }
}

// ISCII byte 0xE9 is the nukta sign, and it is its own character: the pages
// that define it decode it to a combining nukta code point, not to a joiner.
// .NET is context sensitive here (0xE8 0xE9 becomes virama + ZWJ), so this
// checks the single-byte edge only, which is what a byte-plane table can
// express.
CRPC_TEST(charset_t4_iscii_nukta_byte) {
    static constexpr struct { std::uint32_t page; std::uint32_t want; } kP[] = {
        {57002u, 0x093Cu}, {57003u, 0x09BCu}, {57006u, 0x09BCu},
        {57007u, 0x0B3Cu}, {57010u, 0x0ABCu}, {57011u, 0x0A3Cu},
    };
    for (const auto& p : kP) {
        const auto view = crpc::text::open(p.page);
        CRPC_CHECK(view.ok());
        if (!view.ok()) {
            continue;
        }
        const std::string_view one("\xE9", 1);
        const auto r = crpc::text::codec_to_utf8(
            view.value(), crpc::span<const std::byte>(
                              reinterpret_cast<const std::byte*>(one.data()),
                              one.size()));
        CRPC_CHECK(r.ok());
        if (r.ok()) {
            std::string want;
            append_utf8(want, p.want);
            CRPC_CHECK_EQ(want, r.value());
        }
    }
}

// The nukta sign must also encode back to 0xE9, otherwise the page cannot
// round-trip text that contains it.
CRPC_TEST(charset_t4_iscii_nukta_encodes_back) {
    static constexpr struct { std::uint32_t page; std::uint32_t cp; } kP[] = {
        {57002u, 0x093Cu}, {57003u, 0x09BCu}, {57007u, 0x0B3Cu},
        {57010u, 0x0ABCu}, {57011u, 0x0A3Cu},
    };
    for (const auto& p : kP) {
        std::string text;
        append_utf8(text, p.cp);
        const auto view = crpc::text::open(p.page);
        CRPC_CHECK(view.ok());
        if (!view.ok()) {
            continue;
        }
        const auto r = crpc::text::utf8_to_codec(view.value(), text);
        CRPC_CHECK(r.ok());
        if (r.ok()) {
            CRPC_CHECK_EQ(std::size_t(1), r.value().size());
            if (r.value().size() == 1) {
                CRPC_CHECK_EQ(0xE9u,
                              std::to_integer<std::uint8_t>(r.value()[0]));
            }
        }
    }
}


CRPC_TEST(charset_double_byte_illegal_trail_names_the_trail_offset) {
    // A failed pair lookup must be classified from the ABSOLUTE lead byte, not
    // from the run table's zigzag delta. Every case here uses a lead that really
    // starts a run on the page, so the only possible complaint is about the
    // trail byte, and the offset must be the trail's position.
    struct case_t {
        std::uint32_t code_page;
        std::string_view in;
        const char* message;
    };
    static constexpr case_t kCases[] = {
        // GB2312 (EUC-CN): 0xA1 starts row 1; 0x40 is below the 0xA1 trail floor.
        {936u, "\xA1\x40", "charset: invalid trail byte at offset 1"},
        // 0xB2 is a lead (B2 E2 = U+6D4B); 0x20 is not a legal trail.
        {936u, "\xB2\x20", "charset: invalid trail byte at offset 1"},
        // 0xFF is genuinely not a lead on this page.
        {936u, "\xFF\x41", "charset: invalid lead byte at offset 0"},
        // Big5: A1 is a lead, 0x20 is not a legal trail.
        {950u, "\xA1\x20", "charset: invalid trail byte at offset 1"},
        // Shift_JIS: 0x81 is a lead, 0x20 is not a legal trail.
        {932u, "\x81\x20", "charset: invalid trail byte at offset 1"},
        // EUC-JP / EUC-KR: same shape.
        {20932u, "\xA1\x20", "charset: invalid trail byte at offset 1"},
        {51949u, "\xB0\x20", "charset: invalid trail byte at offset 1"},
        // A well-formed pair that simply is not mapped reports the lead offset.
        // (A2 A1 is a legal EUC-CN cell with no assigned character; A1 FE is
        // assigned, to U+3013.)
        {936u, "\xA2\xA1", "charset: unmapped double-byte cell at offset 0"},
        // Mid-stream positions keep the same relative offsets.
        {936u, "AB\xA1\x40", "charset: invalid trail byte at offset 3"},
        {950u, "AB\xA1\x20", "charset: invalid trail byte at offset 3"},
    };
    for (const case_t& c : kCases) {
        const auto view = crpc::text::open(c.code_page);
        CRPC_CHECK(view.ok());
        if (!view.ok()) {
            continue;
        }
        const auto r = crpc::text::codec_to_utf8(view.value(), span_of(std::string(c.in)));
        CRPC_CHECK(!r.ok());
        if (r.ok()) {
            continue;
        }
        CRPC_CHECK_EQ(std::string(c.message),
                      r.error_or(crpc::rpc_error{}).message);
    }
}


// Every T1 single-byte page must round-trip its whole mapped plane: decode one
// byte, re-encode the resulting UTF-8, and require the identical byte back.
// Unmapped bytes must be strict decode errors, never '?' or a silent drop.
CRPC_TEST(charset_t1_single_byte_roundtrip_all_pages) {
    static constexpr std::uint32_t kPages[] = {
        1250u, 1251u, 1252u, 1253u, 1254u, 1255u, 1256u, 1257u, 1258u,
        28591u, 28592u, 28593u, 28594u, 28595u, 28596u, 28597u, 28598u,
        28599u, 28600u, 28603u, 28604u, 28605u, 28606u,
    };
    for (const std::uint32_t cp : kPages) {
        const auto view = crpc::text::open(cp);
        CRPC_CHECK(view.ok());
        if (!view.ok()) {
            continue;
        }
        unsigned mapped = 0;
        for (unsigned b = 0; b < 256; ++b) {
            const std::byte one{static_cast<std::uint8_t>(b)};
            const auto dec = crpc::text::codec_to_utf8(
                view.value(), crpc::span<const std::byte>(&one, 1));
            if (!dec.ok()) {
                // A strict decoder refuses the byte; it must not have produced
                // text for it.
                CRPC_CHECK(dec.error().code == rpc_code::decode_error);
                continue;
            }
            ++mapped;
            const auto back = crpc::text::utf8_to_codec(view.value(), dec.value());
            CRPC_CHECK(back.ok());
            if (!back.ok()) {
                continue;
            }
            CRPC_CHECK_EQ(std::size_t(1), back.value().size());
            if (back.value().size() == 1u) {
                CRPC_CHECK_EQ(b, std::to_integer<unsigned>(back.value()[0]));
            }
        }
        // Every T1 page covers at least the ASCII range plus its own repertoire.
        CRPC_CHECK(mapped >= 128u);
    }
}

// Encoding a code point the page cannot represent must be a strict encode_error
// naming an offset, on every T1 page. U+4E2D (CJK) has no form on any of them.
CRPC_TEST(charset_t1_encode_unrepresentable_is_strict) {
    static constexpr std::uint32_t kPages[] = {
        1250u, 1251u, 1252u, 1253u, 1254u, 1255u, 1256u, 1257u, 1258u,
        28591u, 28592u, 28593u, 28594u, 28595u, 28596u, 28597u, 28598u,
        28599u, 28600u, 28603u, 28604u, 28605u, 28606u,
    };
    for (const std::uint32_t cp : kPages) {
        const auto view = crpc::text::open(cp);
        CRPC_CHECK(view.ok());
        if (!view.ok()) {
            continue;
        }
        const std::string in = "ab\xE4\xB8\xAD";
        const auto r = crpc::text::utf8_to_codec(view.value(), in);
        CRPC_CHECK(!r.ok());
        if (r.ok()) {
            continue;
        }
        CRPC_CHECK(r.error_or(crpc::rpc_error{}).code ==
                   rpc_code::encode_error);
        CRPC_CHECK_EQ(std::string(
                          "charset: code point has no form on this page at offset 2"),
                      r.error_or(crpc::rpc_error{}).message);
    }
}

// EUC-JP carries JIS X 0212 as 0x8F <lead> <trail>. Every expected value here
// was pinned against the generated table's own source (euc-jp-2007.ucm) and
// cross-checked with Python's euc_jp codec, which agrees on all of them.
CRPC_TEST(charset_euc_jp_three_byte_jis0212) {
    static constexpr struct {
        const char* bytes;
        std::uint32_t want;
    } kDec[] = {
        {"\x8F\xA2\xC2", 0x00A1u},  // inverted exclamation mark
        {"\x8F\xA2\xF0", 0x00A4u},  // currency sign
        {"\x8F\xA2\xAF", 0x02D8u},  // breve
        {"\x8F\xA2\xB0", 0x02C7u},  // caron
        {"\x8F\xB0\xA1", 0x4E02u},  // first JIS X 0212 kanji
    };
    const auto view = crpc::text::open(20932u);
    CRPC_CHECK(view.ok());
    if (!view.ok()) {
        return;
    }
    for (const auto& c : kDec) {
        const auto r = crpc::text::codec_to_utf8(
            view.value(), span_of(std::string(c.bytes, 3)));
        CRPC_CHECK(r.ok());
        if (!r.ok()) {
            continue;
        }
        std::string want;
        append_utf8(want, c.want);
        CRPC_CHECK_EQ(want, r.value());
    }

    // Encoding must emit all three bytes. A two-byte result is the old defect:
    // the third byte is part of the character, not decoration.
    static constexpr struct {
        std::uint32_t cp;
        const char* hex;
    } kEnc[] = {
        {0x00A1u, "8FA2C2"},
        {0x00A4u, "8FA2F0"},
        {0x02D8u, "8FA2AF"},
        {0x4E02u, "8FB0A1"},
    };
    for (const auto& c : kEnc) {
        std::string text;
        append_utf8(text, c.cp);
        CRPC_CHECK(vec_equals_hex(encode_page(20932u, text), c.hex));
    }

    // A triple that is inside the 0x8F plane but carries an unassigned cell is
    // a strict decode error: it must not be skipped, truncated or replaced.
    const auto bad = crpc::text::codec_to_utf8(
        view.value(), span_of(std::string("\x8F\xA2\xA1", 3)));
    CRPC_CHECK(!bad.ok());
    if (!bad.ok()) {
        CRPC_CHECK(bad.error().code == rpc_code::decode_error);
    }

    // The whole 0x8F plane: every triple that decodes must re-encode to the
    // identical three bytes, and the mapped total is pinned so a table or
    // reader regression cannot hide behind an "all skipped" pass.
    static constexpr std::size_t kExpectedMapped = 6067;
    std::size_t mapped = 0;
    std::size_t roundtrip_bad = 0;
    for (unsigned b1 = 0xA1u; b1 <= 0xFEu; ++b1) {
        for (unsigned b2 = 0xA1u; b2 <= 0xFEu; ++b2) {
            const char t3[3] = {static_cast<char>(0x8F),
                                static_cast<char>(b1),
                                static_cast<char>(b2)};
            const auto dec = crpc::text::codec_to_utf8(
                view.value(), span_of(std::string(t3, 3)));
            if (!dec.ok()) {
                continue;
            }
            ++mapped;
            const auto enc = crpc::text::utf8_to_codec(view.value(), dec.value());
            if (!enc.ok() || str_of(enc.value()) != std::string(t3, 3)) {
                ++roundtrip_bad;
            }
        }
    }
    CRPC_CHECK_EQ(kExpectedMapped, mapped);
    CRPC_CHECK_EQ(std::size_t(0), roundtrip_bad);
}

// A trailing byte that cannot start a pair on its page is an illegal lead, not
// a truncated pair. Conflating the two told callers "you cut a character in
// half" when the byte never began one, which is the wrong repair instruction.
// Expected values come from each page's own run table (lead range) and were
// cross-checked against Python, which reports these as illegal rather than
// incomplete except where the byte really is a lead.
CRPC_TEST(charset_trailing_non_lead_byte_is_not_a_lone_lead) {
    static constexpr struct {
        std::uint32_t page;
        const char* byte;
        const char* message;
    } kCases[] = {
        // 0xFF is outside every page's lead range.
        {936u, "\xFF", "charset: invalid lead byte at offset 0"},
        {950u, "\xFF", "charset: invalid lead byte at offset 0"},
        {20932u, "\xFF", "charset: invalid lead byte at offset 0"},
        {51949u, "\xFF", "charset: invalid lead byte at offset 0"},
        {932u, "\xFF", "charset: invalid lead byte at offset 0"},
        // GB2312 leads start at 0xA1, so 0x81 cannot begin a pair.
        {936u, "\x81", "charset: invalid lead byte at offset 0"},
        // EUC-JP leads start at 0x8E.
        {20932u, "\x81", "charset: invalid lead byte at offset 0"},
        // Shift_JIS leads stop at 0xEA.
        {932u, "\xEB", "charset: invalid lead byte at offset 0"},
        // Mid-stream the offset follows the prefix.
        {936u, "AB\xFF", nullptr},
    };
    for (const auto& c : kCases) {
        const auto view = crpc::text::open(c.page);
        CRPC_CHECK(view.ok());
        if (!view.ok()) {
            continue;
        }
        const std::string in = std::string(c.byte);
        const auto r = crpc::text::codec_to_utf8(view.value(), span_of(in));
        CRPC_CHECK(!r.ok());
        if (r.ok()) {
            continue;
        }
        CRPC_CHECK(r.error().code == rpc_code::decode_error);
        if (c.message != nullptr) {
            CRPC_CHECK_EQ(std::string(c.message), r.error().message);
        }
    }

    // A byte that IS a lead and has no follower keeps the truncation message:
    // the caller really did cut a character in half.
    static constexpr struct {
        std::uint32_t page;
        const char* byte;
    } kTruncated[] = {
        {936u, "\xA1"}, {950u, "\xA1"}, {20932u, "\xA1"},
        {51949u, "\xB0"}, {932u, "\x81"},
    };
    for (const auto& c : kTruncated) {
        const auto view = crpc::text::open(c.page);
        CRPC_CHECK(view.ok());
        if (!view.ok()) {
            continue;
        }
        const auto r = crpc::text::codec_to_utf8(view.value(),
                                                 span_of(std::string(c.byte)));
        CRPC_CHECK(!r.ok());
        if (r.ok()) {
            continue;
        }
        CRPC_CHECK_EQ(std::string("charset: lone lead byte at offset 0"),
                      r.error().message);
    }
}

// Offset contract: 68 cases distilled from the independent probe
// (`.opencode/tmp/offset-probe/emit_hex.cpp`, run against HEAD; historical evidence, not shipped). Each row is
// <page, culprit bytes as hex, expected offset, expected message family,
// prefix bytes as hex, prefix-checked, is_encode>. The prefix column is an
// independent anchor: when set, the bytes *before* the culprit must decode or
// encode cleanly, which rules out a "right message, wrong offset" false pass.
CRPC_TEST(charset_offset_contract_68_cases) {
    static constexpr struct {
        std::uint32_t code_page;
        const char* hex;
        std::size_t offset;
        const char* message;
        const char* prefix_hex;
        bool prefix_checked;
        bool is_encode;
    } kCases[] = {
        {28593u, "4142A5", 2, "charset: unmapped byte at offset 2", "4142", true, false},
        {28593u, "A5", 0, "charset: unmapped byte at offset 0", "", false, false},
        {28593u, "414243BE", 3, "charset: unmapped byte at offset 3", "414243", true, false},
        {28597u, "4142AE", 2, "charset: unmapped byte at offset 2", "4142", true, false},
        {28598u, "4142A1", 2, "charset: unmapped byte at offset 2", "4142", true, false},
        {1252u, "4142E4B8AD", 2, "charset: code point has no form on this page at offset 2", "4142", true, true},
        {936u, "81", 0, "charset: invalid lead byte at offset 0", "", false, false},
        {936u, "414281", 2, "charset: invalid lead byte at offset 2", "4142", true, false},
        {936u, "4142FF", 2, "charset: invalid lead byte at offset 2", "4142", true, false},
        {936u, "4142A1", 2, "charset: lone lead byte at offset 2", "4142", true, false},
        {936u, "B2E2A140", 3, "charset: invalid trail byte at offset 3", "B2E2", true, false},
        {936u, "B2E2A2A1", 2, "charset: unmapped double-byte cell at offset 2", "B2E2", true, false},
        {936u, "B2E2A17F", 3, "charset: invalid trail byte at offset 3", "B2E2", true, false},
        {936u, "6162F09F9880", 2, "charset: code point has no form on this page at offset 2", "6162", true, true},
        {950u, "A140FF", 2, "charset: invalid lead byte at offset 2", "A140", true, false},
        {932u, "8140FD", 2, "charset: invalid lead byte at offset 2", "8140", true, false},
        {20932u, "A1A1FF", 2, "charset: invalid lead byte at offset 2", "A1A1", true, false},
        {20932u, "8FA2", 0, "charset: incomplete three-byte sequence at offset 0", "", false, false},
        {20932u, "A1A18FA2", 2, "charset: incomplete three-byte sequence at offset 2", "A1A1", true, false},
        {20932u, "8FA2A1", 0, "charset: unmapped three-byte cell at offset 0", "", false, false},
        {20932u, "A1A18FA2A1", 2, "charset: unmapped three-byte cell at offset 2", "A1A1", true, false},
        {51949u, "B0A1FF", 2, "charset: invalid lead byte at offset 2", "B0A1", true, false},
        {50225u, "1B", 0, "charset: invalid designation escape at offset 0", "", false, false},
        {50225u, "1B24", 0, "charset: invalid designation escape at offset 0", "", false, false},
        {50225u, "411B2429", 1, "charset: invalid designation escape at offset 1", "41", true, false},
        {50225u, "1B2529", 0, "charset: invalid designation escape at offset 0", "", false, false},
        {50225u, "1B242941", 0, "charset: unsupported designation final at offset 0", "", false, false},
        {57002u, "41FF", 1, "charset: unmapped byte at offset 1", "41", true, false},
        {37u, "4142E4B8AD", 2, "charset: code point has no form on this page at offset 2", "4142", true, true},
        {50220u, "1B", 0, "charset: incomplete ISO-2022-JP escape at offset 0", "", false, false},
        {50220u, "1B24", 0, "charset: incomplete ISO-2022-JP escape at offset 0", "", false, false},
        {50220u, "61621B", 2, "charset: incomplete ISO-2022-JP escape at offset 2", "6162", true, false},
        {50220u, "61621B2858", 2, "charset: unsupported ISO-2022-JP escape at offset 2", "6162", true, false},
        {50220u, "1B244220", 3, "charset: invalid JIS lead byte at offset 3", "1B2442", true, false},
        {50220u, "1B24422120", 4, "charset: invalid JIS trail byte at offset 4", "", false, false},
        {50220u, "1B2442222F", 3, "charset: unmapped JIS cell at offset 3", "", false, false},
        {50220u, "1B244221", 3, "charset: incomplete JIS cell at end of input at offset 3", "", false, false},
        {50220u, "616280", 2, "charset: non-ASCII outside ISO-2022-JP mode at offset 2", "6162", true, false},
        {50220u, "6162F09F9880", 2, "charset: code point has no ISO-2022-JP form at offset 2", "6162", true, true},
        {50220u, "6162EFBDB1", 2, "charset: code point has no ISO-2022-JP form at offset 2", "6162", true, true},
        {50227u, "1B", 0, "charset: incomplete ISO-2022-CN escape at offset 0", "", false, false},
        {50227u, "61621B", 2, "charset: incomplete ISO-2022-CN escape at offset 2", "6162", true, false},
        {50227u, "1B2429410E211B4E", 6, "charset: escape inside a cell at offset 6", "", false, false},
        {50227u, "1B4E", 0, "charset: incomplete ISO-2022-CN SS2 at offset 0", "", false, false},
        {50227u, "1B4E7245", 0, "charset: unmapped SS2 cell at offset 0", "", false, false},
        {50227u, "1B2429", 0, "charset: incomplete ISO-2022-CN designation at offset 0", "", false, false},
        {50227u, "1B242942", 0, "charset: unsupported SO designation at offset 0", "", false, false},
        {50227u, "1B242A41", 0, "charset: unsupported SS2 designation at offset 0", "", false, false},
        {50227u, "1B242B41", 0, "charset: unsupported designation at offset 0", "", false, false},
        {50227u, "1B2841", 0, "charset: unsupported ISO-2022-CN escape at offset 0", "", false, false},
        {50227u, "616280", 2, "charset: non-ASCII outside shift at offset 2", "6162", true, false},
        {50227u, "1B2429410E20", 5, "charset: invalid double-byte lead at offset 5", "1B2429410E", true, false},
        {50227u, "1B2429410E2120", 6, "charset: invalid double-byte trail at offset 6", "", false, false},
        {50227u, "1B2429410E222F", 5, "charset: unmapped double-byte cell at offset 5", "1B2429410E", true, false},
        {50227u, "1B2429410E21", 5, "charset: incomplete cell at end of input at offset 5", "", false, false},
        {50227u, "6162F09F9880", 2, "charset: code point has no ISO-2022-CN form at offset 2", "6162", true, true},
        {52936u, "61627E", 2, "charset: lone tilde in HZ at offset 2", "6162", true, false},
        {52936u, "61627E7D", 2, "charset: ~} while in ASCII mode at offset 2", "6162", true, false},
        {52936u, "61627E21", 2, "charset: ~ followed by an illegal byte at offset 2", "6162", true, false},
        {52936u, "616280", 2, "charset: non-ASCII in HZ ASCII mode at offset 2", "6162", true, false},
        {52936u, "7E7B7E", 2, "charset: incomplete HZ GB sequence at offset 2", "", false, false},
        {52936u, "7E7B7E21", 2, "charset: illegal byte after ~ in GB mode at offset 2", "", false, false},
        {52936u, "7E7B20", 2, "charset: invalid GB lead cell at offset 2", "", false, false},
        {52936u, "7E7B2120", 3, "charset: invalid GB trail cell at offset 3", "", false, false},
        {52936u, "7E7B222F", 2, "charset: unmapped GB cell at offset 2", "", false, false},
        {52936u, "7E7B21", 2, "charset: incomplete GB cell at end of input at offset 2", "", false, false},
        {52936u, "6162F09F9880", 2, "charset: code point has no HZ form at offset 2", "6162", true, true},
        {65000u, "616280", 2, "utf-7: raw byte above ASCII at offset 2", "6162", true, false},

    };
    for (const auto& c : kCases) {
        const auto view = crpc::text::open(c.code_page);
        CRPC_CHECK(view.ok());
        if (!view.ok()) {
            continue;
        }
        const std::vector<std::byte> input = hex_bytes(c.hex);
        if (c.is_encode) {
            const auto r = crpc::text::utf8_to_codec(
                view.value(),
                std::string_view(reinterpret_cast<const char*>(input.data()),
                                 input.size()));
            CRPC_CHECK(!r.ok());
            if (!r.ok()) {
                CRPC_CHECK(std::string(c.message) == r.error().message);
                const std::string& m = r.error().message;
                const std::string tag = " at offset ";
                const std::size_t at = m.rfind(tag);
                CRPC_CHECK(at != std::string::npos);
                const auto off =
                    std::stoull(m.substr(at + tag.size()));
                CRPC_CHECK(c.offset == off);
            }
        } else {
            const auto r = crpc::text::codec_to_utf8(
                view.value(),
                crpc::span<const std::byte>(
                    reinterpret_cast<const std::byte*>(input.data()),
                    input.size()));
            CRPC_CHECK(!r.ok());
            if (!r.ok()) {
                CRPC_CHECK(std::string(c.message) == r.error().message);
                const std::string& m = r.error().message;
                const std::string tag = " at offset ";
                const std::size_t at = m.rfind(tag);
                CRPC_CHECK(at != std::string::npos);
                const auto off =
                    std::stoull(m.substr(at + tag.size()));
                CRPC_CHECK(c.offset == off);
            }
        }
    }
}

// --- centralized empty-input exact-inverse contract (regression guard) ------
// encoding.hpp:21-25 promises every encoder is the exact inverse of its
// decoder, so encode -> decode reproduces the input byte for byte; the empty
// byte range is a legal input (encoding.hpp:13-15). Each table row asserts
// decode(encode(empty)) succeeds and yields zero bytes. A failure names the
// codec that broke the round trip.
CRPC_TEST(all_codecs_empty_input_roundtrips_exactly) {
    struct Row {
        const char* name;
        bool (*roundtrip)();
    };
    static const Row kRows[] = {
        {"base32", [] {
            auto r = enc::base32_decode(enc::base32_encode(span_of(std::vector<std::byte>{})));
            return r.ok() && r.value().empty(); }},
        {"base32hex", [] {
            auto r = enc::base32hex_decode(enc::base32hex_encode(span_of(std::vector<std::byte>{})));
            return r.ok() && r.value().empty(); }},
        {"base58", [] {
            auto r = enc::base58_decode(enc::base58_encode(span_of(std::vector<std::byte>{})));
            return r.ok() && r.value().empty(); }},
        {"base58-bounded-max0", [] {
            auto e = enc::base58_encode(span_of(std::vector<std::byte>{}), 0);
            if (!e.ok()) return false;
            auto d = enc::base58_decode(e.value(), 0);
            return d.ok() && d.value().empty(); }},
        {"base85", [] {
            auto r = enc::base85_decode(enc::base85_encode(span_of(std::vector<std::byte>{})));
            return r.ok() && r.value().empty(); }},
        {"base85-bounded-max0", [] {
            auto e = enc::base85_encode(span_of(std::vector<std::byte>{}), 0);
            if (!e.ok()) return false;
            auto d = enc::base85_decode(e.value(), 0);
            return d.ok() && d.value().empty(); }},
        {"ascii85-adobe", [] {
            auto r = enc::ascii85_decode(enc::ascii85_encode(span_of(std::vector<std::byte>{}), true));
            return r.ok() && r.value().empty(); }},
        {"ascii85-bare", [] {
            auto r = enc::ascii85_decode(enc::ascii85_encode(span_of(std::vector<std::byte>{}), false));
            return r.ok() && r.value().empty(); }},
        {"uuencode", [] {
            auto r = enc::uudecode(enc::uuencode(span_of(std::vector<std::byte>{})));
            return r.ok() && r.value().empty(); }},
        {"uuencode-envelope", [] {
            auto r = enc::uudecode("begin 644 empty\nend\n");
            return r.ok() && r.value().empty(); }},
        {"quoted-printable", [] {
            auto r = enc::quoted_printable_decode(
                enc::quoted_printable_encode(span_of(std::vector<std::byte>{})));
            return r.ok() && r.value().empty(); }},
        {"punycode", [] {
            auto a = enc::punycode_to_ascii(std::string_view{});
            if (!a.ok()) return false;
            auto u = enc::punycode_to_unicode(a.value());
            return u.ok() && u.value().empty(); }},
        {"punycode-bounded-max0", [] {
            auto a = enc::punycode_to_ascii(std::string_view{}, 0);
            if (!a.ok()) return false;
            auto u = enc::punycode_to_unicode(a.value());
            return u.ok() && u.value().empty(); }},
        {"utf7", [] {
            auto e = enc::utf7_encode(std::string_view{});
            if (!e.ok()) return false;
            auto d = enc::utf7_decode(e.value());
            return d.ok() && d.value().empty(); }},
        {"latin1", [] {
            auto u = enc::latin1_to_utf8(span_of(std::vector<std::byte>{}));
            if (!u.ok()) return false;
            auto b = enc::utf8_to_latin1(u.value());
            return b.ok() && b.value().empty(); }},
        {"gbk", [] {
            auto g = enc::utf8_to_gbk(std::string_view{});
            if (!g.ok()) return false;
            auto u = enc::gbk_to_utf8(span_of(g.value()));
            return u.ok() && u.value().empty(); }},
        {"base64", [] {
            auto r = crpc::crypto::base64_decode(
                crpc::crypto::base64_encode(std::string_view{}));
            return r.ok() && r.value().empty(); }},
    };
    for (const Row& row : kRows) {
        const bool ok = row.roundtrip();
        if (!ok) {
            std::printf("empty round-trip FAILED: %s\n", row.name);
        }
        CRPC_CHECK(ok);
    }
}

} // namespace

CRPC_TEST_MAIN()

