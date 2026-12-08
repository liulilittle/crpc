// CRPC -- base64 implementation.
#include <crpc/crypto/base64.hpp>

#include <cstdint>

namespace crpc {
namespace crypto {
namespace {

constexpr char alphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

[[nodiscard]] int decode_char(char c) noexcept {
    if (c >= 'A' && c <= 'Z') {
        return c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return c - 'a' + 26;
    }
    if (c >= '0' && c <= '9') {
        return c - '0' + 52;
    }
    if (c == '+') {
        return 62;
    }
    if (c == '/') {
        return 63;
    }
    return -1;
}

} // namespace

std::string base64_encode(span<const std::byte> data) {
    std::string out;
    out.reserve(((data.size() + 2) / 3) * 4);
    const auto* bytes = reinterpret_cast<const unsigned char*>(data.data());
    std::size_t i = 0;
    while (i + 3 <= data.size()) {
        const std::uint32_t block = (static_cast<std::uint32_t>(bytes[i]) << 16) |
                                    (static_cast<std::uint32_t>(bytes[i + 1]) << 8) |
                                    static_cast<std::uint32_t>(bytes[i + 2]);
        out.push_back(alphabet[(block >> 18) & 0x3Fu]);
        out.push_back(alphabet[(block >> 12) & 0x3Fu]);
        out.push_back(alphabet[(block >> 6) & 0x3Fu]);
        out.push_back(alphabet[block & 0x3Fu]);
        i += 3;
    }
    const std::size_t remaining = data.size() - i;
    if (remaining == 1) {
        const std::uint32_t block = static_cast<std::uint32_t>(bytes[i]) << 16;
        out.push_back(alphabet[(block >> 18) & 0x3Fu]);
        out.push_back(alphabet[(block >> 12) & 0x3Fu]);
        out.append("==", 2);
    } else if (remaining == 2) {
        const std::uint32_t block = (static_cast<std::uint32_t>(bytes[i]) << 16) |
                                    (static_cast<std::uint32_t>(bytes[i + 1]) << 8);
        out.push_back(alphabet[(block >> 18) & 0x3Fu]);
        out.push_back(alphabet[(block >> 12) & 0x3Fu]);
        out.push_back(alphabet[(block >> 6) & 0x3Fu]);
        out.push_back('=');
    }
    return out;
}

std::string base64_encode(std::string_view text) {
    return base64_encode(span<const std::byte>(
        reinterpret_cast<const std::byte*>(text.data()), text.size()));
}

result<std::string> base64_decode(std::string_view text) {
    // Whitespace is skipped so PEM blocks and line-wrapped SASL payloads decode.
    // Everything else is collected first so padding and tail-bit rules can be
    // checked against the whole input before any byte is produced: a malformed
    // string is refused, never partially decoded (base64.hpp).
    std::string significant;
    significant.reserve(text.size());
    for (const char c : text) {
        if (c == '\r' || c == '\n' || c == ' ' || c == '\t') {
            continue;
        }
        significant.push_back(c);
    }

    // A canonical encoding is a whole number of 4-character groups. Padding
    // only ever occupies the tail of the last group.
    if (significant.size() % 4u != 0u) {
        return rpc_error{rpc_code::decode_error, "base64 length is not valid"};
    }

    std::size_t data_end = significant.size();
    while (data_end > 0 && significant[data_end - 1] == '=') {
        --data_end;
    }
    const std::size_t padding = significant.size() - data_end;
    if (padding > 2) {
        return rpc_error{rpc_code::decode_error, "base64 has more than two padding characters"};
    }
    // Padding can only come last; an '=' inside the data is malformed.
    for (std::size_t i = 0; i < data_end; ++i) {
        if (significant[i] == '=') {
            return rpc_error{rpc_code::decode_error, "base64 has data after its padding"};
        }
    }

    int last_value = 0;
    std::string out;
    out.reserve((data_end / 4) * 3);
    std::uint32_t accumulator = 0;
    int bits = 0;
    for (std::size_t i = 0; i < data_end; ++i) {
        const int value = decode_char(significant[i]);
        if (value < 0) {
            return rpc_error{rpc_code::decode_error, "base64 has a character outside its alphabet"};
        }
        last_value = value;
        accumulator = (accumulator << 6) | static_cast<std::uint32_t>(value);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<char>((accumulator >> bits) & 0xFFu));
        }
    }
    if (data_end == 0) {
        return rpc_error{rpc_code::decode_error, "base64 has no data"};
    }

    // Canonical encodings zero the unused low bits of the final sextet: with
    // one padding char the last 2 bits are unused, with two the last 4 are.
    // Accepting a non-zero tail would let AB== and AA== decode to the same
    // byte, which a signature verifier must not treat as interchangeable.
    if (padding == 1 && (last_value & 0x03) != 0) {
        return rpc_error{rpc_code::decode_error, "base64 has non-zero trailing bits"};
    }
    if (padding == 2 && (last_value & 0x0F) != 0) {
        return rpc_error{rpc_code::decode_error, "base64 has non-zero trailing bits"};
    }
    // A leftover of six bits means the input was not a whole number of bytes.
    if (bits >= 6) {
        return rpc_error{rpc_code::decode_error, "base64 length is not valid"};
    }
    return out;
}

} // namespace crypto
} // namespace crpc