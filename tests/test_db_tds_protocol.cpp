// CRPC -- TDS login-phase codec tests.
//
// Every case is a byte-level statement about the protocol: the header is
// big-endian where the login body is little-endian, LOGIN7 offsets are measured in
// bytes while string lengths are measured in characters, and a password is
// obfuscated before it is sent. Each of those is silent when wrong.
#include "test_framework.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <string>
#include <string_view>
#include <vector>

#include <crpc/db/tds/protocol.hpp>
#include <crpc/error.hpp>
#include <crpc/span.hpp>
#include <crpc/text/utf.hpp>

namespace {

// OOM injection for the noexcept decode family. A test arms a one-shot failure
// at the Nth allocation larger than the Debug CRT's 16-byte container proxy, so
// the exact allocation inside a specific noexcept function is failed. The
// global override is flag-controlled: while disarmed it only forwards to malloc
// and never fails, so test/PROBE infrastructure allocations are unaffected.
std::atomic<int> g_tds_oom_injections{0};
int g_tds_oom_arm_at = 0; // 0 = disarmed; N = fail the Nth >16-byte allocation
int g_tds_oom_counter = 0;

} // namespace

void* operator new(std::size_t size) {
    if (size > 16 && g_tds_oom_arm_at > 0) {
        if (++g_tds_oom_counter == g_tds_oom_arm_at) {
            g_tds_oom_arm_at = 0;
            g_tds_oom_injections.fetch_add(1, std::memory_order_relaxed);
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
    try {
        return ::operator new(size);
    } catch (...) {
        return nullptr;
    }
}
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept {
    try {
        return ::operator new(size);
    } catch (...) {
        return nullptr;
    }
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

namespace {

using crpc::db::tds::done_token;
using crpc::db::tds::encryption_mode;
using crpc::db::tds::login7;
using crpc::db::tds::packet_header;
using crpc::db::tds::packet_type;
using crpc::db::tds::prelogin;
using crpc::db::tds::prelogin_option;
using crpc::db::tds::rpc_parameter;
using crpc::db::tds::rpc_request;
using crpc::db::tds::token;
using crpc::db::tds::token_reader;
using crpc::db::tds::token_type;

[[nodiscard]] crpc::span<const std::byte> view(const std::vector<std::byte>& data) noexcept {
    return crpc::span<const std::byte>(data.data(), data.size());
}

[[nodiscard]] std::string hex(const std::vector<std::byte>& data, std::size_t from = 0,
                              std::size_t count = static_cast<std::size_t>(-1)) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    const std::size_t end = count == static_cast<std::size_t>(-1)
                                ? data.size()
                                : std::min(data.size(), from + count);
    for (std::size_t i = from; i < end; ++i) {
        const auto byte = static_cast<std::uint8_t>(data[i]);
        out.push_back(digits[byte >> 4]);
        out.push_back(digits[byte & 0x0f]);
    }
    return out;
}

void put_be16(std::vector<std::byte>& out, std::uint16_t value) {
    out.push_back(static_cast<std::byte>((value >> 8) & 0xffu));
    out.push_back(static_cast<std::byte>(value & 0xffu));
}

void put_u16_le(std::vector<std::byte>& out, std::uint16_t value) {
    out.push_back(static_cast<std::byte>(value & 0xffu));
    out.push_back(static_cast<std::byte>((value >> 8) & 0xffu));
}

void put_u32(std::vector<std::byte>& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<std::byte>((value >> (8 * i)) & 0xffu));
    }
}

void put_be32(std::vector<std::byte>& out, std::uint32_t value) {
    out.push_back(static_cast<std::byte>((value >> 24) & 0xffu));
    out.push_back(static_cast<std::byte>((value >> 16) & 0xffu));
    out.push_back(static_cast<std::byte>((value >> 8) & 0xffu));
    out.push_back(static_cast<std::byte>(value & 0xffu));
}

void put_text(std::vector<std::byte>& out, std::string_view text) {
    const std::vector<std::byte> encoded = crpc::db::tds::utf16le(text);
    out.insert(out.end(), encoded.begin(), encoded.end());
}

[[nodiscard]] std::uint16_t le16_at(const std::vector<std::byte>& data, std::size_t at) noexcept {
    return static_cast<std::uint16_t>(
        static_cast<std::uint8_t>(data[at]) |
        (static_cast<std::uint16_t>(static_cast<std::uint8_t>(data[at + 1])) << 8));
}

[[nodiscard]] std::uint8_t u8_at(const std::vector<std::byte>& data, std::size_t at) noexcept {
    return static_cast<std::uint8_t>(data[at]);
}

// Arms a one-shot OOM at the Nth >16-byte allocation and disarms it on scope exit.
// The counter is reset on arming so the target ordinal is stable regardless of
// earlier allocations in the process.
struct oom_arm {
    explicit oom_arm(int nth) noexcept {
        g_tds_oom_counter = 0;
        g_tds_oom_injections.store(0, std::memory_order_relaxed);
        g_tds_oom_arm_at = nth;
    }
    ~oom_arm() { g_tds_oom_arm_at = 0; }
    oom_arm(const oom_arm&) = delete;
    oom_arm& operator=(const oom_arm&) = delete;
    [[nodiscard]] bool fired() const noexcept {
        return g_tds_oom_injections.load(std::memory_order_relaxed) >= 1;
    }
};

void put_le16_vec(std::vector<std::byte>& out, std::uint16_t value) {
    out.push_back(static_cast<std::byte>(value & 0xffu));
    out.push_back(static_cast<std::byte>((value >> 8) & 0xffu));
}

[[maybe_unused]] void put_le32_vec(std::vector<std::byte>& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<std::byte>((value >> (8 * i)) & 0xffu));
    }
}

void put_be32_vec(std::vector<std::byte>& out, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<std::byte>((value >> (24 - 8 * i)) & 0xffu));
    }
}

// One COLMETADATA column. NVARCHAR (0xE7) carries a 2-byte max length plus a
// five-byte collation; fixed-width types carry no type-specific bytes.
[[maybe_unused]] void put_oom_colmeta(std::vector<std::byte>& out, std::uint8_t type,
                     std::string_view name, std::uint16_t max_length = 0) {
    out.push_back(static_cast<std::byte>(token_type::colmetadata));
    put_le16_vec(out, 1);
    put_be32_vec(out, 0); // user type
    put_le16_vec(out, 1); // flags
    out.push_back(static_cast<std::byte>(type));
    if (type == 0xE7 || type == 0xEF || type == 0xA7 || type == 0xAF) {
        put_le16_vec(out, max_length);
        for (int i = 0; i < 5; ++i) {
            out.push_back(std::byte{0}); // collation
        }
    }
    out.push_back(static_cast<std::byte>(name.size()));
    put_text(out, name);
}

} // namespace

CRPC_TEST(tds_header_is_big_endian) {
    std::vector<std::byte> buffer(crpc::db::tds::header_size);
    packet_header header;
    header.type = packet_type::login7;
    header.status = static_cast<std::uint8_t>(crpc::db::tds::packet_status::eom);
    header.length = 0x0123;
    header.spid = 0x4567;
    header.packet_id = 1;

    std::size_t written = 0;
    CRPC_CHECK(crpc::db::tds::encode_header(crpc::span<std::byte>(buffer.data(), buffer.size()),
                                            header, written)
                   .ok());
    CRPC_CHECK_EQ(std::size_t{8}, written);
    // Type, status, then the length big-endian.
    CRPC_CHECK_EQ(std::string("1001012345670100"), hex(buffer));

    packet_header decoded;
    CRPC_CHECK(crpc::db::tds::decode_header(view(buffer), decoded).ok());
    CRPC_CHECK_EQ(static_cast<int>(packet_type::login7), static_cast<int>(decoded.type));
    CRPC_CHECK_EQ(0x0123, static_cast<int>(decoded.length));
    CRPC_CHECK_EQ(0x4567, static_cast<int>(decoded.spid));
    CRPC_CHECK(decoded.is_eom());
}

CRPC_TEST(tds_header_rejects_a_lying_length) {
    std::vector<std::byte> short_length = {std::byte{0x10}, std::byte{0}, std::byte{0},
                                           std::byte{0x04}, std::byte{0}, std::byte{0},
                                           std::byte{1}, std::byte{0}};
    packet_header header;
    CRPC_CHECK_FALSE(crpc::db::tds::decode_header(view(short_length), header).ok());

    // A header may be decoded before its payload has arrived: the length is reported,
    // not enforced, because the caller reads the payload separately. A length below
    // the header size is still refused above, since no packet can be that short.
    std::vector<std::byte> payload_pending = {std::byte{0x10}, std::byte{0}, std::byte{0x10},
                                              std::byte{0x00}, std::byte{0}, std::byte{0},
                                              std::byte{1}, std::byte{0}};
    CRPC_CHECK(crpc::db::tds::decode_header(view(payload_pending), header).ok());
    CRPC_CHECK_EQ(0x1000, static_cast<int>(header.length));
}

CRPC_TEST(tds_prelogin_round_trip) {
    prelogin value;
    value.encryption = encryption_mode::not_supported;
    value.thread_id = 0x11223344;
    value.mars = 0;

    std::vector<std::byte> payload;
    CRPC_CHECK(crpc::db::tds::encode_prelogin(payload, value).ok());
    // Four options plus the terminator.
    CRPC_CHECK_EQ(std::size_t{4 * 5 + 1}, payload.size() - (6 + 1 + 4 + 1));

    prelogin decoded;
    CRPC_CHECK(crpc::db::tds::decode_prelogin(view(payload), decoded).ok());
    CRPC_CHECK_EQ(static_cast<int>(encryption_mode::not_supported),
                  static_cast<int>(decoded.encryption));
    CRPC_CHECK_EQ(std::uint32_t{0x11223344}, decoded.thread_id);
    CRPC_CHECK_EQ(static_cast<int>(0x0f), static_cast<int>(decoded.version_major));
}

CRPC_TEST(tds_password_obfuscation) {
    // "abc" = 61 62 63 -> nibble swap 16 26 36 -> XOR A5 = B3 83 93.
    const std::vector<std::uint8_t> encoded = crpc::db::tds::obfuscate_password("abc");
    // Two bytes per character: swap each byte of the UTF-16LE unit, then XOR 0xA5.
    // The high byte of an ASCII character is zero, so it becomes 0xA5.
    CRPC_CHECK_EQ(std::size_t{6}, encoded.size());
    CRPC_CHECK_EQ(0xB3, static_cast<int>(encoded[0]));
    CRPC_CHECK_EQ(0xA5, static_cast<int>(encoded[1]));
    CRPC_CHECK_EQ(0x83, static_cast<int>(encoded[2]));
    CRPC_CHECK_EQ(0xA5, static_cast<int>(encoded[3]));
    CRPC_CHECK_EQ(0x93, static_cast<int>(encoded[4]));
    CRPC_CHECK_EQ(0xA5, static_cast<int>(encoded[5]));
}

CRPC_TEST(tds_utf16_round_trip) {
    const std::string text = "crpc\xE5\xAF\x86\xE7\xA0\x81"; // "crpc" + two CJK chars
    const std::vector<std::byte> encoded = crpc::db::tds::utf16le(text);
    CRPC_CHECK_EQ(std::size_t{12}, encoded.size());
    CRPC_CHECK_EQ(text, crpc::db::tds::from_utf16le(view(encoded)));

    // A code point above the BMP becomes a surrogate pair and comes back intact.
    const std::string emoji = "\xF0\x9F\x98\x80"; // U+1F600
    const std::vector<std::byte> pair = crpc::db::tds::utf16le(emoji);
    CRPC_CHECK_EQ(std::size_t{4}, pair.size());
    CRPC_CHECK_EQ(emoji, crpc::db::tds::from_utf16le(view(pair)));
}

CRPC_TEST(tds_utf16le_rejects_malformed_utf8) {
    // B2: 出站编码不再把 RFC 3629 禁止的字节序列静默变成码元；非法输入
    // fail-closed（空返回），与严格 API 的 decode_error 契约对照。
    const std::string_view malformed[] = {
        "\xF0",             // 4 字节序列截断于 1
        "\xF0\x9F",         // 4 字节序列截断于 2
        "\xF0\x9F\x98",     // 4 字节序列截断于 3
        "\xE2\x41\xAC",     // 3 字节续字节被 ASCII 打断
        "\xF0\x9F\x41\x80", // 4 字节续字节被 ASCII 打断
        "\x41\xC0\x80\x42", // 内嵌 overlong NUL（原实现洗白成真 U+0000）
        "\xF5",             // 非法前导（超 U+10FFFF 区间）
        "\xED\xA0\x80",     // 孤立高代理编码 U+D800
        "\xED\xBF\xBF",     // 孤立低代理编码 U+DFFF
    };
    for (const std::string_view bytes : malformed) {
        const auto strict = crpc::text::utf8_to_utf16le(bytes);
        CRPC_CHECK_FALSE(strict.ok()); // 判别力守护：这些输入确实非法
        const auto tds = crpc::db::tds::utf16le(bytes);
        CRPC_CHECK(tds.empty()); // 红证命题：手写解码此处产出非空
    }
}

CRPC_TEST(tds_utf16le_matches_strict_on_valid_boundaries) {
    struct valid_case {
        std::string input;
        std::string expected_hex;
    };
    const std::vector<valid_case> cases = {
        {std::string("\x7F", 1), "7f00"},                 // U+007F
        {std::string("\xC2\x80", 2), "8000"},             // U+0080
        {std::string("\xDF\xBF", 2), "ff07"},             // U+07FF
        {std::string("\xE0\xA0\x80", 3), "0008"},         // U+0800
        {std::string("\xEF\xBF\xBF", 3), "ffff"},         // U+FFFF
        {std::string("\xF0\x90\x80\x80", 4), "00d800dc"}, // U+10000
        {std::string("\xF4\x8F\xBF\xBF", 4), "ffdbffdf"}, // U+10FFFF
        {std::string("\xF0\x9F\x98\x80", 4), "3dd800de"}, // U+1F600 emoji
        {std::string("A\0B", 3), "410000004200"},         // 内嵌真 NUL
    };
    for (const auto& item : cases) {
        const auto strict = crpc::text::utf8_to_utf16le(item.input);
        CRPC_REQUIRE(strict.ok());
        const auto tds = crpc::db::tds::utf16le(item.input);
        CRPC_CHECK_EQ(hex(strict.value()), hex(tds)); // 与严格 API 逐字节一致
        CRPC_CHECK_EQ(item.expected_hex, hex(tds));   // 固定引用值
    }
}

CRPC_TEST(tds_utf16le_ascii_unchanged) {
    // 不该变时不变：纯 ASCII 出站编码逐字节保持（每字符 = 值 + 00 高字节）。
    const std::string ascii = "Hello ASCII 123";
    const auto strict = crpc::text::utf8_to_utf16le(ascii);
    CRPC_REQUIRE(strict.ok());
    const auto tds = crpc::db::tds::utf16le(ascii);
    CRPC_CHECK_EQ(hex(strict.value()), hex(tds));
    CRPC_CHECK_EQ(ascii.size() * 2, tds.size());
    for (std::size_t i = 0; i < ascii.size(); ++i) {
        CRPC_CHECK_EQ(static_cast<std::uint8_t>(ascii[i]),
                      static_cast<std::uint8_t>(tds[2 * i]));
        CRPC_CHECK_EQ(std::uint8_t{0}, static_cast<std::uint8_t>(tds[2 * i + 1]));
    }
}

CRPC_TEST(tds_login7_layout) {
    login7 value;
    value.host_name = "host";
    value.user_name = "sa";
    value.password = "pw";
    value.application_name = "crpc";
    value.server_name = "srv";
    value.database = "db";

    std::vector<std::byte> packet;
    CRPC_CHECK(crpc::db::tds::encode_login7(packet, value).ok());
    CRPC_CHECK(packet.size() > 94);

    // Total length is a 32-bit little-endian field at offset 0.
    const std::uint32_t total = static_cast<std::uint32_t>(static_cast<std::uint8_t>(packet[0])) |
                                (static_cast<std::uint32_t>(static_cast<std::uint8_t>(packet[1])) << 8) |
                                (static_cast<std::uint32_t>(static_cast<std::uint8_t>(packet[2])) << 16) |
                                (static_cast<std::uint32_t>(static_cast<std::uint8_t>(packet[3])) << 24);
    CRPC_CHECK_EQ(static_cast<std::uint32_t>(packet.size()), total);

    // TDS version 7.4 little-endian.
    CRPC_CHECK_EQ(std::uint32_t{0x74000004u},
                  static_cast<std::uint32_t>(static_cast<std::uint8_t>(packet[4])) |
                      (static_cast<std::uint32_t>(static_cast<std::uint8_t>(packet[5])) << 8) |
                      (static_cast<std::uint32_t>(static_cast<std::uint8_t>(packet[6])) << 16) |
                      (static_cast<std::uint32_t>(static_cast<std::uint8_t>(packet[7])) << 24));

    const auto pair_at = [&](std::size_t offset) {
        const std::uint16_t field = static_cast<std::uint16_t>(
            static_cast<std::uint8_t>(packet[offset]) |
            (static_cast<std::uint16_t>(static_cast<std::uint8_t>(packet[offset + 1])) << 8));
        return field;
    };
    // Host name: offset 94 (nothing precedes it), four characters.
    CRPC_CHECK_EQ(0x005E, static_cast<int>(pair_at(36)));
    CRPC_CHECK_EQ(4, static_cast<int>(pair_at(38)));
    // The password length is in characters, and its bytes are obfuscated: the
    // plaintext "pw" must not appear anywhere in the packet.
    CRPC_CHECK_EQ(2, static_cast<int>(pair_at(46)));
    for (std::size_t i = 0; i + 1 < packet.size(); ++i) {
        const bool plain = static_cast<std::uint8_t>(packet[i]) == 'p' &&
                           static_cast<std::uint8_t>(packet[i + 1]) == 'w';
        CRPC_CHECK_FALSE(plain);
    }
}

CRPC_TEST(tds_login7_length_fields_count_utf16_units) {
    // Every LOGIN7 string carries a USHORT *character* count measured in UTF-16
    // code units, not UTF-8 bytes and not Unicode code points (protocol.hpp:14-15).
    // A BMP character outside ASCII is 2 UTF-8 bytes but 1 UTF-16 code unit.
    const std::string umlauts = "\xC3\x84\xC3\x84\xC3\x84\xC3\x84\xC3\x84\xC3\x84\xC3\x84\xC3\x84"; // 8 x U+00C4
    CRPC_CHECK_EQ(std::size_t{16}, umlauts.size());  // UTF-8 byte count
    CRPC_CHECK_EQ(std::size_t{8},
                  crpc::db::tds::utf16le(umlauts).size() / 2); // UTF-16 code-unit count

    login7 value;
    value.user_name = umlauts;
    value.password = umlauts;
    std::vector<std::byte> packet;
    CRPC_REQUIRE(crpc::db::tds::encode_login7(packet, value).ok());

    // LOGIN7 fixed layout: host pair @36, user pair @40 (length @42),
    // password pair @44 (length @46). See tds_login7_layout.
    CRPC_CHECK_EQ(8, static_cast<int>(le16_at(packet, 42)));  // user_name
    CRPC_CHECK_EQ(8, static_cast<int>(le16_at(packet, 46)));  // password
}

CRPC_TEST(tds_login7_surrogate_pair_is_two_units) {
    // The decisive discriminant: U+1F600 is ONE Unicode code point and FOUR UTF-8
    // bytes, but TWO UTF-16 code units. Writing a byte count (4) or a code-point
    // count (1) would both be wrong; the wire field must read 2.
    const std::string emoji = "\xF0\x9F\x98\x80"; // U+1F600
    CRPC_CHECK_EQ(std::size_t{4}, emoji.size());
    CRPC_CHECK_EQ(std::size_t{2}, crpc::db::tds::utf16le(emoji).size() / 2);

    login7 value;
    value.user_name = emoji;
    value.password = emoji;
    std::vector<std::byte> packet;
    CRPC_REQUIRE(crpc::db::tds::encode_login7(packet, value).ok());
    CRPC_CHECK_EQ(2, static_cast<int>(le16_at(packet, 42)));  // user_name
    CRPC_CHECK_EQ(2, static_cast<int>(le16_at(packet, 46)));  // password
}

CRPC_TEST(tds_login7_ascii_and_empty_lengths_regression) {
    // Normal paths must stay correct: ASCII is one unit per byte, empty is zero.
    login7 ascii;
    ascii.host_name = "abcdefgh";
    ascii.user_name = "abcd";
    ascii.password = "abcdefgh";
    std::vector<std::byte> packet;
    CRPC_REQUIRE(crpc::db::tds::encode_login7(packet, ascii).ok());
    CRPC_CHECK_EQ(8, static_cast<int>(le16_at(packet, 38)));  // host_name
    CRPC_CHECK_EQ(4, static_cast<int>(le16_at(packet, 42)));  // user_name
    CRPC_CHECK_EQ(8, static_cast<int>(le16_at(packet, 46)));  // password

    login7 empty;
    std::vector<std::byte> empty_packet;
    CRPC_REQUIRE(crpc::db::tds::encode_login7(empty_packet, empty).ok());
    CRPC_CHECK_EQ(0, static_cast<int>(le16_at(empty_packet, 42)));
    CRPC_CHECK_EQ(0, static_cast<int>(le16_at(empty_packet, 46)));
}

CRPC_TEST(tds_rpc_name_length_fields_count_utf16_units) {
    // RPC carries the same class of field: ProcName is a US_VARCHAR whose count
    // is the number of UTF-16 code units (MS-TDS 2.2.6.13 / 2.2.5.5.2), and a
    // parameter name is a B_VARCHAR with the same unit basis.
    const std::string umlauts = "\xC3\x84\xC3\x84\xC3\x84\xC3\x84\xC3\x84\xC3\x84\xC3\x84\xC3\x84"; // 8 x U+00C4
    rpc_request req;
    req.proc_name = umlauts;
    rpc_parameter param;
    param.name = umlauts;
    param.info.type = 0x38; // INT4: fixed width, no value length prefix
    req.params.push_back(param);
    std::vector<std::byte> body;
    CRPC_REQUIRE(crpc::db::tds::encode_rpc(body, req).ok());
    // ProcName: USHORT count at byte 0, then 16 UTF-16LE bytes, then option flags.
    CRPC_CHECK_EQ(8, static_cast<int>(le16_at(body, 0)));
    // Param name: BYTE count at byte 20 (2 + 16 + 2 flags).
    CRPC_CHECK_EQ(8, static_cast<int>(u8_at(body, 20)));
}

CRPC_TEST(tds_rpc_name_surrogate_pair_is_two_units) {
    // Same discriminant for RPC: emoji is 1 code point / 4 UTF-8 bytes / 2 units.
    const std::string emoji = "\xF0\x9F\x98\x80"; // U+1F600
    rpc_request req;
    req.proc_name = emoji;
    rpc_parameter param;
    param.name = emoji;
    param.info.type = 0x38;
    req.params.push_back(param);
    std::vector<std::byte> body;
    CRPC_REQUIRE(crpc::db::tds::encode_rpc(body, req).ok());
    // ProcName count at 0, 4 UTF-16LE bytes, option flags at 6, param name at 8.
    CRPC_CHECK_EQ(2, static_cast<int>(le16_at(body, 0)));
    CRPC_CHECK_EQ(2, static_cast<int>(u8_at(body, 8)));
}

CRPC_TEST(tds_rpc_ascii_and_empty_name_lengths_regression) {
    rpc_request req;
    req.proc_name = "dbo.usp_Test";
    rpc_parameter param;
    param.name = "@p1";
    param.info.type = 0x38;
    req.params.push_back(param);
    std::vector<std::byte> body;
    CRPC_REQUIRE(crpc::db::tds::encode_rpc(body, req).ok());
    CRPC_CHECK_EQ(12, static_cast<int>(le16_at(body, 0)));
    CRPC_CHECK_EQ(3, static_cast<int>(u8_at(body, 28))); // 2 + 24 name + 2 flags

    rpc_request empty;
    std::vector<std::byte> empty_body;
    CRPC_REQUIRE(crpc::db::tds::encode_rpc(empty_body, empty).ok());
    // Empty proc name writes a zero-length US_VARCHAR (no proc-id switch when proc_id == 0).
    CRPC_CHECK_EQ(0, static_cast<int>(le16_at(empty_body, 0)));
}

CRPC_TEST(tds_tokens_login_phase) {
    // LOGINACK, then ENVCHANGE(database), then DONE.
    std::vector<std::byte> payload;
    payload.push_back(static_cast<std::byte>(token_type::loginack));
    std::vector<std::byte> ack;
    ack.push_back(std::byte{1});  // interface
    put_be32(ack, 0x74000004u);   // server TDS version
    ack.push_back(std::byte{4});  // program name, four characters
    put_text(ack, "srv1");
    ack.push_back(std::byte{0x0f}); // version 15.0.2000 (four bytes)
    ack.push_back(std::byte{0x00});
    ack.push_back(std::byte{0x07});
    ack.push_back(std::byte{0xd0});
    put_u16_le(payload, static_cast<std::uint16_t>(ack.size()));
    payload.insert(payload.end(), ack.begin(), ack.end());

    payload.push_back(static_cast<std::byte>(token_type::envchange));
    std::vector<std::byte> env;
    env.push_back(std::byte{1}); // database
    env.push_back(std::byte{2}); // new value, two characters
    put_text(env, "db");
    env.push_back(std::byte{0}); // old value, empty
    put_u16_le(payload, static_cast<std::uint16_t>(env.size()));
    payload.insert(payload.end(), env.begin(), env.end());

    payload.push_back(static_cast<std::byte>(token_type::done));
    put_be16(payload, 0x0000); // status
    put_be16(payload, 0x0000); // current command
    put_u32(payload, 0);      // row count high
    put_u32(payload, 0);      // row count low

    token_reader reader(view(payload));
    token first;
    CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                  static_cast<int>(reader.next(first)));
    CRPC_CHECK_EQ(static_cast<int>(token::kind::login_ack), static_cast<int>(first.type));
    CRPC_CHECK_EQ(std::uint32_t{0x74000004u}, first.ack.tds_version);
    CRPC_CHECK_EQ(std::string("srv1"), first.ack.program_name);
    CRPC_CHECK_EQ(std::size_t{4}, first.ack.server_version.size());

    token second;
    CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                  static_cast<int>(reader.next(second)));
    CRPC_CHECK_EQ(static_cast<int>(token::kind::env_change), static_cast<int>(second.type));
    CRPC_CHECK_EQ(std::string("db"), second.env.new_value);

    token third;
    CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                  static_cast<int>(reader.next(third)));
    CRPC_CHECK_EQ(static_cast<int>(token::kind::done), static_cast<int>(third.type));
    CRPC_CHECK_FALSE(third.done.more_results());
    CRPC_CHECK_EQ(static_cast<int>(token_reader::result::end),
                  static_cast<int>(reader.next(third)));
}

CRPC_TEST(tds_error_token_is_decoded) {
    std::vector<std::byte> payload;
    payload.push_back(static_cast<std::byte>(token_type::error));
    std::vector<std::byte> body;
    put_u32(body, 18456); // ERROR numerics are little-endian
    body.push_back(std::byte{1}); // state
    body.push_back(std::byte{14}); // severity
    put_u16_le(body, 9); // US_VARCHAR: a little-endian character count
    put_text(body, "bad login");
    body.push_back(std::byte{3});
    put_text(body, "srv");
    body.push_back(std::byte{0}); // procedure, empty
    put_u32(body, 1);             // line, little-endian
    put_u16_le(payload, static_cast<std::uint16_t>(body.size()));
    payload.insert(payload.end(), body.begin(), body.end());

    token_reader reader(view(payload));
    token decoded;
    CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                  static_cast<int>(reader.next(decoded)));
    CRPC_CHECK_EQ(static_cast<int>(token::kind::error), static_cast<int>(decoded.type));
    CRPC_CHECK_EQ(std::uint32_t{18456}, decoded.error.number);
    CRPC_CHECK_EQ(static_cast<int>(14), static_cast<int>(decoded.error.severity));
    CRPC_CHECK_EQ(std::string("bad login"), decoded.error.message);
    CRPC_CHECK_EQ(std::string("srv"), decoded.error.server_name);
    CRPC_CHECK_EQ(std::uint32_t{1}, decoded.error.line);
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::failed_precondition),
                  static_cast<int>(crpc::db::tds::map_error_number(decoded.error.number)));
}

CRPC_TEST(tds_unknown_token_is_skipped) {
    // An unmodelled token must not desynchronise the stream: it carries a length.
    std::vector<std::byte> payload;
    payload.push_back(std::byte{0xE4}); // an unhandled token type
    put_u16_le(payload, 3);
    payload.push_back(std::byte{1});
    payload.push_back(std::byte{2});
    payload.push_back(std::byte{3});
    payload.push_back(static_cast<std::byte>(token_type::done));
    put_be16(payload, 0);
    put_be16(payload, 0);
    put_u32(payload, 7); // row count low
    put_u32(payload, 0); // row count high
    token_reader reader(view(payload));
    token skipped;
    CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                  static_cast<int>(reader.next(skipped)));
    CRPC_CHECK_EQ(static_cast<int>(token::kind::unknown), static_cast<int>(skipped.type));

    token done;
    CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                  static_cast<int>(reader.next(done)));
    CRPC_CHECK_EQ(static_cast<int>(token::kind::done), static_cast<int>(done.type));
    CRPC_CHECK_EQ(std::uint64_t{7}, done.done.row_count);
}

CRPC_TEST(tds_decodes_a_real_login_rejection) {
    // Bytes captured from SQL Server 2022 (16.0.4305.5) rejecting a login:
    //   AA 54 00 | number 18456, state 1, class 14, "Login failed for user 'sa'.",
    //   server "LIULILTE", no procedure, line 1 | FD DONE(error, 0 rows)
    // Kept verbatim because a hand-built token is exactly how a length convention
    // bug hides: this one is the server's own framing.
    static const unsigned char raw[] = {
        0xaa, 0x54, 0x00, 0x18, 0x48, 0x00, 0x00, 0x01, 0x0e, 0x1b, 0x00, 0x4c, 0x00, 0x6f, 0x00,
        0x67, 0x00, 0x69, 0x00, 0x6e, 0x00, 0x20, 0x00, 0x66, 0x00, 0x61, 0x00, 0x69, 0x00, 0x6c,
        0x00, 0x65, 0x00, 0x64, 0x00, 0x20, 0x00, 0x66, 0x00, 0x6f, 0x00, 0x72, 0x00, 0x20, 0x00,
        0x75, 0x00, 0x73, 0x00, 0x65, 0x00, 0x72, 0x00, 0x20, 0x00, 0x27, 0x00, 0x73, 0x00, 0x61,
        0x00, 0x27, 0x00, 0x2e, 0x00, 0x08, 0x4c, 0x00, 0x49, 0x00, 0x55, 0x00, 0x4c, 0x00, 0x49,
        0x00, 0x4c, 0x00, 0x54, 0x00, 0x45, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0xfd, 0x02, 0x00,
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    };
    std::vector<std::byte> payload(sizeof raw);
    for (std::size_t i = 0; i < sizeof raw; ++i) {
        payload[i] = static_cast<std::byte>(raw[i]);
    }
    token_reader reader(crpc::span<const std::byte>(payload.data(), payload.size()));
    token first;
    CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                  static_cast<int>(reader.next(first)));
    CRPC_CHECK_EQ(static_cast<int>(token::kind::error), static_cast<int>(first.type));
    CRPC_CHECK_EQ(std::uint32_t{18456}, first.error.number);
    CRPC_CHECK_EQ(std::uint8_t{14}, first.error.severity);
    CRPC_CHECK_EQ(std::string("Login failed for user 'sa'."), first.error.message);
    CRPC_CHECK_EQ(std::string("LIULILTE"), first.error.server_name);
    CRPC_CHECK_EQ(std::uint32_t{1}, first.error.line);

    token second;
    CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                  static_cast<int>(reader.next(second)));
    CRPC_CHECK_EQ(static_cast<int>(token::kind::done), static_cast<int>(second.type));
    CRPC_CHECK(second.done.error());
    CRPC_CHECK_EQ(std::uint64_t{0}, second.done.row_count);

    token third;
    CRPC_CHECK_EQ(static_cast<int>(token_reader::result::end),
                  static_cast<int>(reader.next(third)));
}

// --- noexcept OOM-injection regression ---------------------------------------
//
// The noexcept decode family used to let a wire-driven allocation failure cross
// its noexcept boundary and call std::terminate. Each case arms a one-shot OOM
// at the allocation inside a specific noexcept function, and asserts the reader
// reported resource_exhausted (code 13) instead of terminating. A control decode
// with no injection first proves the token decodes normally.
//
// The arm ordinal is calibrated per token class (Debug CRT, MSVC x64 /MDd).
// oom_arm resets the counter at construction, which is after the control decode
// and (for ROW/NBCROW) after COLMETADATA was consumed. Ordinals therefore count
// only the armed decode:
//   COLMETADATA:    alloc#1 = out.reserve(count) in read_colmetadata
//   ROW-NVARCHAR:   alloc#1 = from_utf16le reserve in read_one
//   ROW-INT64:      alloc#1 = std::to_string allocation in read_one
//   NBCROW:         alloc#2 = values.push_back in read_row (alloc#1 = bitmap_)
//   LOGINACK-ENVCHANGE (packet_size, long value): alloc#2 = next()'s own
//     new_value copy-assign (:1837); alloc#1 = b_varchar()'s from_utf16le.
//   b_varchar (LOGINACK program): alloc#1 = b_varchar's from_utf16le reserve.
#if !defined(CRPC_SHARED)

CRPC_TEST(tds_oom_colmetadata_returns_resource_exhausted) {
    std::vector<std::byte> payload;
    put_oom_colmeta(payload, 0xE7, "col", 20);

    // Control: normal allocation decodes the column.
    {
        token_reader reader(view(payload));
        token decoded;
        CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                      static_cast<int>(reader.next(decoded)));
        CRPC_CHECK_EQ(std::string("col"), decoded.columns[0].name);
    }

    // read_colmetadata()'s out.reserve(count) is the first >16-byte allocation.
    token_reader reader(view(payload));
    token decoded;
    {
        oom_arm arm(1);
        CRPC_CHECK_EQ(static_cast<int>(token_reader::result::error),
                      static_cast<int>(reader.next(decoded)));
        CRPC_CHECK(arm.fired());
    }
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::resource_exhausted),
                  static_cast<int>(reader.error()));
}

CRPC_TEST(tds_oom_row_nvarchar_returns_resource_exhausted) {
    std::vector<std::byte> payload;
    put_oom_colmeta(payload, 0xE7, "s", 20);
    payload.push_back(static_cast<std::byte>(token_type::row));
    put_le16_vec(payload, 20); // 10 ASCII chars = 20 UTF-16LE bytes
    put_text(payload, "abcdefghij");

    // Control: the NVARCHAR value decodes to its text form.
    {
        token_reader reader(view(payload));
        token meta;
        CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                      static_cast<int>(reader.next(meta)));
        token row;
        CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                      static_cast<int>(reader.next(row)));
        CRPC_CHECK_EQ(std::string("abcdefghij"), row.values[0]);
    }

    // alloc#1 is read_one's from_utf16le reserve for the NVARCHAR value.
    token_reader reader(view(payload));
    token meta;
    CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                  static_cast<int>(reader.next(meta)));
    token row;
    {
        oom_arm arm(1);
        CRPC_CHECK_EQ(static_cast<int>(token_reader::result::error),
                      static_cast<int>(reader.next(row)));
        CRPC_CHECK(arm.fired());
    }
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::resource_exhausted),
                  static_cast<int>(reader.error()));
}

CRPC_TEST(tds_oom_row_int64_returns_resource_exhausted) {
    std::vector<std::byte> payload;
    put_oom_colmeta(payload, 0x7F, "big");
    payload.push_back(static_cast<std::byte>(token_type::row));
    put_le32_vec(payload, 123);
    put_le32_vec(payload, 0);

    // Control: the INT8 value decodes via std::to_string.
    {
        token_reader reader(view(payload));
        token meta;
        CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                      static_cast<int>(reader.next(meta)));
        token row;
        CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                      static_cast<int>(reader.next(row)));
        CRPC_CHECK_EQ(std::string("123"), row.values[0]);
    }

    // alloc#1 is read_one's std::to_string allocation for the INT8 value.
    token_reader reader(view(payload));
    token meta;
    CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                  static_cast<int>(reader.next(meta)));
    token row;
    {
        oom_arm arm(1);
        CRPC_CHECK_EQ(static_cast<int>(token_reader::result::error),
                      static_cast<int>(reader.next(row)));
        CRPC_CHECK(arm.fired());
    }
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::resource_exhausted),
                  static_cast<int>(reader.error()));
}

CRPC_TEST(tds_oom_nbcrow_returns_resource_exhausted) {
    std::vector<std::byte> payload;
    payload.push_back(static_cast<std::byte>(token_type::colmetadata));
    put_le16_vec(payload, 2);
    for (int i = 0; i < 2; ++i) {
        put_be32_vec(payload, 0);
        put_le16_vec(payload, 1);
        payload.push_back(static_cast<std::byte>(0x38)); // INT4
        payload.push_back(std::byte{0});                 // empty name
    }
    payload.push_back(static_cast<std::byte>(token_type::nbc_row));
    payload.push_back(std::byte{0}); // null bitmap: no NULLs
    put_le32_vec(payload, 5);
    put_le32_vec(payload, 6);

    // Control: both INT4 values decode.
    {
        token_reader reader(view(payload));
        token meta;
        CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                      static_cast<int>(reader.next(meta)));
        token row;
        CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                      static_cast<int>(reader.next(row)));
        CRPC_CHECK_EQ(std::string("5"), row.values[0]);
        CRPC_CHECK_EQ(std::string("6"), row.values[1]);
    }

    // alloc#2 is read_row's values.push_back for the first column (alloc#1 = bitmap_).
    token_reader reader(view(payload));
    token meta;
    CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                  static_cast<int>(reader.next(meta)));
    token row;
    {
        oom_arm arm(2);
        CRPC_CHECK_EQ(static_cast<int>(token_reader::result::error),
                      static_cast<int>(reader.next(row)));
        CRPC_CHECK(arm.fired());
    }
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::resource_exhausted),
                  static_cast<int>(reader.error()));
}

CRPC_TEST(tds_oom_loginack_envchange_returns_resource_exhausted) {
    // ENVCHANGE(packet_size) with a long value: b_varchar()'s from_utf16le
    // reserve is alloc#1, and next()'s own `new_value = text` copy-assign is
    // alloc#2. Failing alloc#2 exercises the next() catch itself, which only
    // works after the six helper catches are in place.
    std::vector<std::byte> payload;
    payload.push_back(static_cast<std::byte>(token_type::envchange));
    std::vector<std::byte> env;
    env.push_back(std::byte{4}); // packet_size
    const std::string long_value = "123456789012345678901234567890";
    env.push_back(static_cast<std::byte>(long_value.size()));
    put_text(env, long_value);
    env.push_back(std::byte{0}); // old value empty
    put_le16_vec(payload, static_cast<std::uint16_t>(env.size()));
    payload.insert(payload.end(), env.begin(), env.end());

    // Control: the envchange decodes with the long new value.
    {
        token_reader reader(view(payload));
        token decoded;
        CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                      static_cast<int>(reader.next(decoded)));
        CRPC_CHECK_EQ(std::string(long_value), decoded.env.new_value);
    }

    token_reader reader(view(payload));
    token decoded;
    {
        oom_arm arm(2); // next()'s `new_value = text` copy-assign at :1837
        CRPC_CHECK_EQ(static_cast<int>(token_reader::result::error),
                      static_cast<int>(reader.next(decoded)));
        CRPC_CHECK(arm.fired());
    }
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::resource_exhausted),
                  static_cast<int>(reader.error()));
}

// b_varchar() is reached from many tokens; failing its from_utf16le reserve
// (alloc#1 of a LOGINACK program name) must also survive. This case is the
// mutation target: removing b_varchar's catch turns it RED.
CRPC_TEST(tds_oom_b_varchar_returns_resource_exhausted) {
    std::vector<std::byte> payload;
    payload.push_back(static_cast<std::byte>(token_type::loginack));
    std::vector<std::byte> ack;
    ack.push_back(std::byte{1});      // interface
    put_be32_vec(ack, 0x74000004u);   // version
    const std::string program = "long-program-name-over-sso-threshold";
    ack.push_back(static_cast<std::byte>(program.size()));
    put_text(ack, program);
    for (int i = 0; i < 4; ++i) {
        ack.push_back(std::byte{0}); // version bytes
    }
    put_le16_vec(payload, static_cast<std::uint16_t>(ack.size()));
    payload.insert(payload.end(), ack.begin(), ack.end());

    // Control: program name decodes.
    {
        token_reader reader(view(payload));
        token decoded;
        CRPC_CHECK_EQ(static_cast<int>(token_reader::result::token_ready),
                      static_cast<int>(reader.next(decoded)));
        CRPC_CHECK_EQ(std::string(program), decoded.ack.program_name);
    }

    token_reader reader(view(payload));
    token decoded;
    {
        oom_arm arm(1); // b_varchar's from_utf16le reserve
        CRPC_CHECK_EQ(static_cast<int>(token_reader::result::error),
                      static_cast<int>(reader.next(decoded)));
        CRPC_CHECK(arm.fired());
    }
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::resource_exhausted),
                  static_cast<int>(reader.error()));
}

#endif // !CRPC_SHARED

CRPC_TEST_MAIN()
