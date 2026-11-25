// CRPC -- Simplified Chinese <-> Traditional Chinese conversion.
// See include/crpc/text/t2s.hpp for the contract; this file is only the
// lookup engine plus the four public entry points.
//
// The generated table (src/text/t2s_table.inc) stores:
//
//   * kStCharCodePoint / kTsCharCodePoint : sorted code points;
//   * kStCharOffset    / kTsCharOffset    : byte offsets into the candidate
//     blob, one per key plus a final end offset;
//   * kStCharCandidates/ kTsCharCandidates: NUL-separated candidates, first
//     candidate first;
//   * kStPhraseKey / kTsPhraseKey : delta-coded keys, one leading byte giving
//     how many characters the key shares with its predecessor, then the UTF-8
//     bytes of the remaining characters, each key terminated by one NUL byte;
//   * kStPhraseVal / kTsPhraseVal : NUL-separated values in key order;
//   * kStPhraseValLength / kTsPhraseValLength : total byte length of each
//     key's value run.
//
// Both directions use the same greedy scan as src/text/pinyin.cpp: walk the
// text, and at each position try the longest phrase that starts there; if none
// matches, convert that single code point. A phrase match can never span a
// non-Chinese code point, because only a run of consecutive Chinese code
// points is searched. A code point with no rule is copied verbatim.
#include <crpc/text/t2s.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <crpc/text/utf.hpp>

// The generated data defines crpc::text::t2s_table itself, so it must be
// included at namespace scope, not from inside crpc::text.
#include "t2s_table.inc"

namespace crpc {
namespace text {

namespace {

namespace table = t2s_table;

constexpr std::uint32_t kExtensionAFirst = 0x3400U;
constexpr std::uint32_t kExtensionALast = 0x4DBFU;
constexpr std::uint32_t kUnifiedFirst = 0x4E00U;
constexpr std::uint32_t kUnifiedLast = 0x9FFFU;
constexpr std::uint32_t kMaxCodePoint = 0x10FFFFU;

bool is_chinese(std::uint32_t code_point) noexcept {
    return (code_point >= kExtensionAFirst && code_point <= kExtensionALast) ||
           (code_point >= kUnifiedFirst && code_point <= kUnifiedLast);
}

// Index of `code_point` in a sorted code-point array, or -1 when absent.
std::ptrdiff_t find_code_point(const std::uint32_t* code_points,
                               std::size_t count,
                               std::uint32_t code_point) noexcept {
    const auto it = std::lower_bound(code_points, code_points + count, code_point);
    if (it == code_points + count || *it != code_point) {
        return -1;
    }
    return it - code_points;
}
// A half-open byte range of a candidate/value blob.
struct byte_range {
    std::size_t begin = 0;
    std::size_t end = 0;
};

// The candidate blob of a character table. `offset` has one entry per key, so
// the last key's run ends at the end of the blob rather than at a sentinel.
std::size_t char_blob_size(bool traditional) noexcept {
    return traditional ? sizeof(table::kStCharCandidates) - 1U
                       : sizeof(table::kTsCharCandidates) - 1U;
}

byte_range char_candidates(bool traditional, std::uint32_t code_point) noexcept {
    // `traditional` means the OUTPUT script. The lookup key is the INPUT script,
    // so to_traditional reads the Simplified-keyed (St) tables and to_simplified
    // reads the Traditional-keyed (Ts) tables.
    if (traditional) {
        const std::ptrdiff_t index =
            find_code_point(table::kStCharCodePoint, table::kStCharCount, code_point);
        if (index < 0) {
            return byte_range{};
        }
        // The offset array has one entry per key; the last run ends at the blob.
        const std::size_t end = (static_cast<std::size_t>(index) + 1U < table::kStCharCount)
                                    ? table::kStCharOffset[index + 1]
                                    : char_blob_size(true);
        return byte_range{table::kStCharOffset[index], end};
    }
    const std::ptrdiff_t index =
        find_code_point(table::kTsCharCodePoint, table::kTsCharCount, code_point);
    if (index < 0) {
        return byte_range{};
    }
    const std::size_t end = (static_cast<std::size_t>(index) + 1U < table::kTsCharCount)
                                ? table::kTsCharOffset[index + 1]
                                : char_blob_size(false);
    return byte_range{table::kTsCharOffset[index], end};
}

const char* char_blob(bool traditional) noexcept {
    return traditional ? table::kStCharCandidates : table::kTsCharCandidates;
}

const char* phrase_value_blob(bool traditional) noexcept {
    return traditional ? table::kStPhraseVal : table::kTsPhraseVal;
}

std::size_t phrase_value_size(bool traditional) noexcept {
    return traditional ? sizeof(table::kStPhraseVal) - 1U
                       : sizeof(table::kTsPhraseVal) - 1U;
}

// Decodes strict UTF-8 into code points, reusing the module that owns the
// grammar (`utf8_to_utf16`) and folding surrogate pairs back together.
result<std::vector<char32_t>> decode_code_points(std::string_view text) {
    const auto units = utf8_to_utf16(text);
    if (!units.ok()) {
        return units.error();
    }
    const std::u16string& value = units.value();
    std::vector<char32_t> out;
    out.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        const std::uint32_t unit = value[i];
        if (unit >= 0xD800U && unit <= 0xDBFFU) {
            // utf8_to_utf16 never emits an unpaired surrogate, so the next unit
            // exists and is a low surrogate.
            const std::uint32_t low = value[i + 1];
            out.push_back(static_cast<char32_t>(0x10000U + ((unit - 0xD800U) << 10) +
                                               (low - 0xDC00U)));
            ++i;
        } else {
            out.push_back(static_cast<char32_t>(unit));
        }
    }
    return out;
}

void append_utf8(std::string& out, char32_t code_point) {
    const std::uint32_t value = code_point;
    if (value < 0x80U) {
        out.push_back(static_cast<char>(value));
    } else if (value < 0x800U) {
        out.push_back(static_cast<char>(0xC0U | (value >> 6)));
        out.push_back(static_cast<char>(0x80U | (value & 0x3FU)));
    } else if (value < 0x10000U) {
        out.push_back(static_cast<char>(0xE0U | (value >> 12)));
        out.push_back(static_cast<char>(0x80U | ((value >> 6) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | (value & 0x3FU)));
    } else {
        out.push_back(static_cast<char>(0xF0U | (value >> 18)));
        out.push_back(static_cast<char>(0x80U | ((value >> 12) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | ((value >> 6) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | (value & 0x3FU)));
    }
}

std::size_t utf8_width(std::uint32_t code_point) noexcept {
    if (code_point < 0x80U) {
        return 1;
    }
    if (code_point < 0x800U) {
        return 2;
    }
    if (code_point < 0x10000U) {
        return 3;
    }
    return 4;
}

// Walks the delta-coded key blob once, handing every decoded key to `sink`.
// Returning false from the sink stops the walk, so matching stays linear in
// the number of keys visited rather than in the size of the whole table.
//
// Framing, as generated by gen_t2s.py: each key is one byte giving how many
// characters it shares with its predecessor, then the UTF-8 bytes of the
// remaining characters. There is no separator byte; the tail's length is
// derived from the previous key (the shared prefix) plus this key's own new
// characters, which is why the walker keeps `previous` decoded rather than
// re-scanning the blob.
//
// The blob is never read through a `const char*`/NTBS path. The generator emits
// raw UTF-8 into string literals and escapes only a zero shared-prefix length as
// `\0`; MSVC drops bare 0x00 bytes from such a literal, which silently shifts
// every later offset (measured: the array is exactly the source with each 0x00
// removed). The literal is therefore decoded here into an explicit-length buffer,
// bounded by the generator-declared logical length.
template <typename Sink>
void for_each_phrase_key(bool traditional, Sink&& sink) {
    const std::uint32_t key_count =
        traditional ? table::kStPhraseCount : table::kTsPhraseCount;
    const std::size_t limit =
        traditional ? sizeof(table::kStPhraseKey) : sizeof(table::kTsPhraseKey);
    const unsigned char* key_blob =
        reinterpret_cast<const unsigned char*>(
            traditional ? table::kStPhraseKey : table::kTsPhraseKey);

    // Resolve the literal's escape rules (`\0`, `\\`, `\"`, `\xNN`) so one logical
    // byte maps to one element regardless of how many source bytes it occupied.
    const std::size_t logical_limit =
        traditional ? table::kStPhraseKeyLength : table::kTsPhraseKeyLength;
    static thread_local std::vector<unsigned char> decoded;
    decoded.clear();
    decoded.reserve(logical_limit + 1U);
    for (std::size_t i = 0; i < limit; ++i) {
        const unsigned char byte = key_blob[i];
        if (byte == 0x5CU && i + 1U < limit) {
            const unsigned char next = key_blob[i + 1U];
            if (next == '0') {
                decoded.push_back(0U);
                ++i;
                continue;
            }
            if (next == '\\') {
                decoded.push_back(0x5CU);
                ++i;
                continue;
            }
            if (next == '"') {
                decoded.push_back(0x22U);
                ++i;
                continue;
            }
            if (next == 'x') {
                auto hex = [](unsigned char c) -> int {
                    if (c >= '0' && c <= '9') return c - '0';
                    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
                    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
                    return 0;
                };
                if (i + 3U < limit) {
                    decoded.push_back(static_cast<unsigned char>(
                        (hex(key_blob[i + 2U]) << 4) | hex(key_blob[i + 3U])));
                    i += 3U;
                    continue;
                }
            }
        }
        decoded.push_back(byte);
    }
    decoded.push_back(0U);
    const std::size_t decoded_limit = decoded.size() - 1U;

    // The value stream: `val_length[i]` is the byte length of key i's whole
    // candidate run, and the run is NUL-terminated, so the total is one byte
    // longer than the sum. This is read with an explicit bound as well.
    const char* value_blob = phrase_value_blob(traditional);
    const std::uint16_t* val_length =
        traditional ? table::kStPhraseValLength : table::kTsPhraseValLength;
    const std::size_t value_limit = phrase_value_size(traditional);

    std::size_t cursor = 0;
    std::vector<char32_t> previous;
    for (std::uint32_t index = 0; index < key_count; ++index) {
        if (cursor >= decoded_limit) {
            return;
        }
        const std::size_t shared_chars = decoded[cursor++];
        // The shared prefix is copied from the previous key, then the tail is
        // read one whole UTF-8 character at a time. `key_end` is where the
        // next key's prefix byte starts, so the loop stops on the blob end.
        const std::size_t key_begin = cursor;

        std::vector<char32_t> chars;
        chars.reserve(shared_chars + 4U);
        for (std::size_t i = 0; i < shared_chars; ++i) {
            chars.push_back(previous[i]);
        }
        // The tail length is not stored, but it is exactly this key's new
        // characters, and the next key's prefix byte sits right after them.
        // A key of `n` characters contributes `1 + (n - shared_chars)` bytes,
        // so the walk needs one more piece of information: how many characters
        // this key has. The generator emits keys in sorted order, which is what
        // makes the delta decodable at all -- but it does not store the count.
        // What IS available is the phrase *value* run length, and a key's value
        // is that same phrase written in the other script, so the two have the
        // same character count. k<Val> is NUL-separated, so the first candidate
        // of key i has exactly as many characters as the key itself.
        // The tail length is not stored, but it is exactly this key's new
        // characters, and the next key's prefix byte sits right after them.
        // A key of `n` characters contributes `1 + (n - shared_chars)` bytes,
        // so the walk needs one more piece of information: how many characters
        // this key has. The generator emits keys in sorted order, which is what
        // makes the delta decodable at all -- but it does not store the count.
        // What IS available is the phrase *value* run length, and a key's value
        // is that same phrase written in the other script, so the two have the
        // same character count. k<Val> is NUL-separated, so the first candidate
        // of key i has exactly as many characters as the key itself.
        std::size_t value_offset = 0;
        for (std::uint32_t k = 0; k < index; ++k) {
            value_offset += val_length[k];
        }
        const char* first_value = value_blob + value_offset;
        const std::size_t run_length = val_length[index];
        if (value_offset > value_limit || run_length > value_limit - value_offset) {
            return;
        }
        const std::size_t value_bytes =
            static_cast<std::size_t>(
                std::find(first_value, first_value + run_length, '\0') -
                first_value);
        std::size_t value_chars = 0;
        for (std::size_t k = 0; k < value_bytes;) {
            const unsigned char lead =
                static_cast<unsigned char>(first_value[k]);
            k += lead < 0x80U ? 1U : lead < 0xE0U ? 2U : lead < 0xF0U ? 3U : 4U;
            ++value_chars;
        }
#ifdef T2S_TRACE
        std::fprintf(stderr, "TRACE key#%u shared=%zu value_chars=%zu\n",
                     index, shared_chars, value_chars);
        std::fflush(stderr);
#endif

        while (chars.size() < value_chars) {
            if (cursor >= decoded_limit) {
                return;
            }
            const unsigned char lead = decoded[cursor];
            std::uint32_t cp = 0;
            std::size_t width = 0;
            if (lead < 0x80U) {
                cp = lead;
                width = 1;
            } else if (lead < 0xE0U) {
                cp = lead & 0x1FU;
                width = 2;
            } else if (lead < 0xF0U) {
                cp = lead & 0x0FU;
                width = 3;
            } else {
                cp = lead & 0x07U;
                width = 4;
            }
            if (cursor + width > decoded_limit) {
                return;
            }
            for (std::size_t k = 1; k < width; ++k) {
                cp = (cp << 6) | (decoded[cursor + k] & 0x3FU);
            }
            chars.push_back(cp);
            cursor += width;
        }
        (void)key_begin;

        if (!sink(index, chars)) {
            return;
        }
        previous.swap(chars);
    }
}

// Longest phrase starting at `position`, as a byte range in the value blob.
// Only `run_end` bounds the search, so a phrase can never start before the
// current maximal run of Chinese code points or cross out of it.
byte_range match_phrase(const std::vector<char32_t>& code_points,
                        std::size_t run_end,
                        std::size_t position,
                        bool traditional,
                        std::size_t* matched_length) {
#ifdef T2S_MUTANT
    (void)code_points;
    (void)run_end;
    (void)position;
    (void)traditional;
    *matched_length = 0;
    return byte_range{};
#else
    byte_range best{};
    std::size_t best_length = 0;
    const std::uint16_t* val_length =
        traditional ? table::kStPhraseValLength : table::kTsPhraseValLength;
    for_each_phrase_key(traditional, [&](std::uint32_t index,
                                        const std::vector<char32_t>& key) {
        const std::size_t length = key.size();
        if (length <= best_length || position + length > run_end) {
            return true;
        }
        for (std::size_t i = 0; i < length; ++i) {
            if (code_points[position + i] != key[i]) {
                return true;
            }
        }
#ifdef T2S_TRACE
        std::fprintf(stderr, "TRACE match at index=%u len=%zu\n", index, length);
#endif
        std::size_t value_offset = 0;
        for (std::uint32_t k = 0; k < index; ++k) {
            value_offset += val_length[k];
        }
        // `val_length` covers the whole candidate run, which is NUL-terminated;
        // the emitted text stops at the first NUL so the terminator is never
        // copied into the output.
        const char* value_begin = phrase_value_blob(traditional) + value_offset;
        const char* value_stop = value_begin + val_length[index];
        const std::size_t first_nul =
            static_cast<std::size_t>(std::find(value_begin, value_stop, '\0') - value_begin);
        best.begin = value_offset;
        best.end = value_offset + first_nul;
        best_length = length;
        return true;
    });
    *matched_length = best_length;
    return best;
#endif
}

std::string invalid_code_point(std::uint32_t value) {
    constexpr char digits[] = "0123456789ABCDEF";
    std::string out = "not a Unicode scalar value: U+";
    char buffer[8] = {};
    int used = 0;
    do {
        buffer[used++] = digits[value & 0xFU];
        value >>= 4;
    } while (value != 0 && used < static_cast<int>(sizeof(buffer)));
    while (used > 0) {
        out.push_back(buffer[--used]);
    }
    return out;
}

std::string convert(const std::vector<char32_t>& code_points,
                    bool traditional,
                    const t2s_options& options) {
    std::string out;
    out.reserve(code_points.size() * 3U + 1U);

    // Runs are precomputed once: a phrase match can only live inside the run it
    // starts in, so a lookbehind per character would be redundant work.
    std::size_t position = 0;
    const std::size_t size = code_points.size();
    while (position < size) {
        const std::uint32_t code_point =
            static_cast<std::uint32_t>(code_points[position]);

        std::size_t run_end = position;
        while (run_end < size &&
               is_chinese(static_cast<std::uint32_t>(code_points[run_end]))) {
            ++run_end;
        }

        std::size_t consumed = 0;
        byte_range replacement{};
        if (options.phrase_aware) {
            replacement =
                match_phrase(code_points, run_end, position, traditional, &consumed);
        }
        if (consumed != 0) {
            out.append(phrase_value_blob(traditional) + replacement.begin,
                       phrase_value_blob(traditional) + replacement.end);
            position += consumed;
            continue;
        }

        if (is_chinese(code_point)) {
            const byte_range candidates = char_candidates(traditional, code_point);
            if (candidates.begin != candidates.end) {
                // First candidate only: the alternatives are what the
                // *_variants functions are for.
                const char* blob = char_blob(traditional);
                const std::size_t first_end =
                    static_cast<std::size_t>(
                        std::find(blob + candidates.begin, blob + candidates.end, '\0') -
                        blob);
                out.append(blob + candidates.begin, blob + first_end);
                ++position;
                continue;
            }
            // A Chinese code point this direction has no rule for is already
            // the same glyph in both scripts: copy it rather than invent one.
        }

        append_utf8(out, code_points[position]);
        ++position;
    }
    return out;
}

} // namespace

result<std::string> to_traditional(std::string_view utf8_text, t2s_options options) {
    const auto code_points = decode_code_points(utf8_text);
    if (!code_points.ok()) {
        return code_points.error();
    }
    return convert(code_points.value(), /*traditional=*/true, options);
}

result<std::string> to_simplified(std::string_view utf8_text, t2s_options options) {
    const auto code_points = decode_code_points(utf8_text);
    if (!code_points.ok()) {
        return code_points.error();
    }
    return convert(code_points.value(), /*traditional=*/false, options);
}

result<std::vector<std::string>> traditional_variants(char32_t code_point) {
    const std::uint32_t value = code_point;
    if (value > kMaxCodePoint || (value >= 0xD800U && value <= 0xDFFFU)) {
        return rpc_error{rpc_code::invalid_argument, invalid_code_point(value)};
    }
    if (!is_chinese(value)) {
        return std::vector<std::string>{};
    }
    const byte_range range = char_candidates(true, value);
    if (range.begin == range.end) {
        return std::vector<std::string>{};
    }
    const char* blob = char_blob(true);
    std::vector<std::string> out;
    std::size_t begin = range.begin;
    while (begin < range.end) {
        const std::size_t end = static_cast<std::size_t>(
            std::find(blob + begin, blob + range.end, '\0') - blob);
        out.emplace_back(blob + begin, blob + end);
        begin = end + 1;
    }
    return out;
}

result<std::vector<std::string>> simplified_variants(char32_t code_point) {
    const std::uint32_t value = code_point;
    if (value > kMaxCodePoint || (value >= 0xD800U && value <= 0xDFFFU)) {
        return rpc_error{rpc_code::invalid_argument, invalid_code_point(value)};
    }
    if (!is_chinese(value)) {
        return std::vector<std::string>{};
    }
    const byte_range range = char_candidates(false, value);
    if (range.begin == range.end) {
        return std::vector<std::string>{};
    }
    const char* blob = char_blob(false);
    std::vector<std::string> out;
    std::size_t begin = range.begin;
    while (begin < range.end) {
        const std::size_t end = static_cast<std::size_t>(
            std::find(blob + begin, blob + range.end, '\0') - blob);
        out.emplace_back(blob + begin, blob + end);
        begin = end + 1;
    }
    return out;
}

} // namespace text
} // namespace crpc
