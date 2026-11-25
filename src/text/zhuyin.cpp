// CRPC -- Bopomofo (zhuyin) transcription. See include/crpc/text/zhuyin.hpp.
//
// The generated table (src/text/zhuyin_table.inc) is laid out for a direct scan:
//
//   * kDelta codes the covered code points as gaps from kCodePointBase, so a
//     code point's index is found by binary search over the prefix sums rather
//     than by subtracting a base and hoping the code point exists;
//   * kStart[i] .. kStart[i+1] is character i's run of form-pool indices
//     (kIds), most common first;
//   * kFormOffset[j] .. kFormOffset[j+1] is form j's byte range in kFormText,
//     minus the trailing NUL that terminates it.
//
// Everything is read with explicit lengths. kFormText is a C string literal, so
// a strlen/NTBS path would be wrong twice over: the forms are separated by NUL
// rather than terminated by one, and MSVC resolves escapes when it builds the
// array, so the source spelling of a byte is not its element count.
//
// The forms already carry their own tone mark; nothing here strips or invents
// one. `render` only re-spells a tone when the caller asked for a style whose
// spelling differs from what the table stores.
#include <crpc/text/zhuyin.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <crpc/text/utf.hpp>

// The generated data defines crpc::text::zhuyin_table itself, so it must be
// included at namespace scope, not from inside crpc::text. The quoted form
// resolves next to this source file, like pinyin_table.inc does.
#include "zhuyin_table.inc"

namespace crpc {
namespace text {

namespace {

namespace table = zhuyin_table;

constexpr std::uint32_t kExtensionAFirst = 0x3400U;
constexpr std::uint32_t kExtensionALast = 0x4DBFU;
constexpr std::uint32_t kUnifiedFirst = 0x4E00U;
constexpr std::uint32_t kUnifiedLast = 0x9FFFU;
constexpr std::uint32_t kMaxCodePoint = 0x10FFFFU;

// Tone marks, in Hanyu-pinyin numbering. The zhuyin mark set is these four
// modifier letters; tone 1 (yin ping) is written with no mark at all.
constexpr char32_t kMarkTone2 = 0x02C7U;  // ˊ
constexpr char32_t kMarkTone3 = 0x02CAU;  // ˇ
constexpr char32_t kMarkTone4 = 0x02CBU;  // ˋ
constexpr char32_t kMarkTone5 = 0x02D9U;  // ˙

bool is_chinese(std::uint32_t code_point) noexcept {
    return (code_point >= kExtensionAFirst && code_point <= kExtensionALast) ||
           (code_point >= kUnifiedFirst && code_point <= kUnifiedLast);
}

// Index of `code_point` among the table's delta-coded code points, or -1.
//
// The table has no entry for uncovered code points, so subtracting a base and
// indexing would silently read a neighbour's range; kDelta is walked as a prefix
// sum instead, stopping at the first code point past the target.
//
// kDelta[0] IS the first covered code point (U+4E00), not a gap from
// kCodePointBase (U+3400); the generator documents that and pins it.
std::ptrdiff_t find_index(std::uint32_t code_point) noexcept {
    if (code_point < table::kDelta[0]) {
        return -1;
    }
    std::uint32_t covered = table::kDelta[0];
    for (std::uint32_t i = 0; i < table::kCharCount; ++i) {
        if (i != 0) {
            covered += table::kDelta[i];
        }
        if (covered == code_point) {
            return static_cast<std::ptrdiff_t>(i);
        }
        if (covered > code_point) {
            return -1;
        }
    }
    return -1;
}

struct reading_range {
    const std::uint16_t* ids = nullptr;
    std::size_t count = 0;
};

reading_range readings_of(std::uint32_t code_point) noexcept {
    const std::ptrdiff_t index = find_index(code_point);
    if (index < 0) {
        return reading_range{};
    }
    const std::size_t begin = table::kStart[static_cast<std::size_t>(index)];
    const std::size_t end = table::kStart[static_cast<std::size_t>(index) + 1U];
    return reading_range{table::kIds + begin, end - begin};
}

// One form, as a view into the pool. The generator writes raw UTF-8 and the
// offset array counts decoded bytes, so the extent comes from the offsets and
// never from a terminator.
std::string_view form_at(std::uint16_t id) noexcept {
    const std::size_t begin = table::kFormOffset[id];
    const std::size_t end = table::kFormOffset[id + 1U];
    return std::string_view(table::kFormText + begin, end - begin - 1U);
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

// The tone mark for `tone`, or U+0000 for tone 1 (which carries no mark).
char32_t mark_of(std::uint8_t tone) noexcept {
    switch (tone) {
    case 2:
        return kMarkTone2;
    case 3:
        return kMarkTone3;
    case 4:
        return kMarkTone4;
    case 5:
        return kMarkTone5;
    default:
        return 0;
    }
}

// Length in bytes of `text`'s last UTF-8 sequence, or 0 for empty input.
std::size_t tail_utf8_length(std::string_view text) noexcept {
    if (text.empty()) {
        return 0;
    }
    std::size_t i = text.size() - 1;
    while (i > 0 && (static_cast<unsigned char>(text[i]) & 0xC0U) == 0x80U) {
        --i;
    }
    return text.size() - i;
}

// Decodes one UTF-8 sequence that starts at `text[0]`; `len` is its byte count.
char32_t decode_utf8_prefix(std::string_view text, std::size_t len) noexcept {
    const unsigned char first = static_cast<unsigned char>(text[0]);
    if ((first & 0x80U) == 0) {
        return first;
    }
    if ((first & 0xE0U) == 0xC0U && len >= 2) {
        return (static_cast<char32_t>(first & 0x1FU) << 6) |
               (static_cast<unsigned char>(text[1]) & 0x3FU);
    }
    if ((first & 0xF0U) == 0xE0U && len >= 3) {
        return (static_cast<char32_t>(first & 0x0FU) << 12) |
               ((static_cast<unsigned char>(text[1]) & 0x3FU) << 6) |
               (static_cast<unsigned char>(text[2]) & 0x3FU);
    }
    if ((first & 0xF8U) == 0xF0U && len >= 4) {
        return (static_cast<char32_t>(first & 0x07U) << 18) |
               ((static_cast<unsigned char>(text[1]) & 0x3FU) << 12) |
               ((static_cast<unsigned char>(text[2]) & 0x3FU) << 6) |
               (static_cast<unsigned char>(text[3]) & 0x3FU);
    }
    return 0;
}

bool is_tone_mark(char32_t value) noexcept {
    return value == kMarkTone2 || value == kMarkTone3 || value == kMarkTone4 ||
           value == kMarkTone5;
}

// Length in bytes of the tone mark that ends `form`, or 0 if it has none.
std::size_t trailing_mark_length(std::string_view form) noexcept {
    if (form.empty()) {
        return 0;
    }
    const std::size_t len = tail_utf8_length(form);
    if (is_tone_mark(decode_utf8_prefix(form.substr(form.size() - len), len))) {
        return len;
    }
    return 0;
}

// The tone class a stored form carries, in Hanyu-pinyin numbering. The table's
// mark is the zhuyin one and runs the other way (mark1 = py4, mark2 = py3,
// mark3 = py2, mark4 = py5), so it has to be mapped back; an unmarked form is
// yin ping (py1).
std::uint8_t tone_of_form(std::string_view form) noexcept {
    const std::size_t len = trailing_mark_length(form);
    if (len == 0) {
        return 1;
    }
    const char32_t mark =
        decode_utf8_prefix(form.substr(form.size() - len), len);
    switch (mark) {
    case kMarkTone2:
        return 2;
    case kMarkTone3:
        return 3;
    case kMarkTone4:
        return 4;
    case kMarkTone5:
        return 5;
    default:
        return 1;
    }
}

// Renders one table form in the requested style.
//
// `plain` returns the table's own bytes: the mark is already part of the form.
// `with_tone_mark` and `tone_number` substitute the caller's class for whatever
// the source wrote, which is why they take a scalar tone -- the table has one
// class per READING and a whole-text axis cannot express that. Tone 1 writes no
// mark, so it strips the source's mark and adds nothing.
std::string render_marked(std::string_view form, std::uint8_t tone) {
    const char32_t mark = mark_of(tone);
    const std::size_t mark_len = trailing_mark_length(form);
    std::string out(form.substr(0, form.size() - mark_len));
    if (mark != 0) {
        append_utf8(out, mark);
    }
    return out;
}

std::string render(std::string_view form, zhuyin_style style, std::uint8_t tone) {
    if (style == zhuyin_style::plain) {
        return std::string(form);
    }
    if (style == zhuyin_style::tone_number) {
        std::string out(form);
        out.push_back(static_cast<char>('0' + tone));
        return out;
    }
    return render_marked(form, tone);
}

std::string invalid_tone(std::uint8_t tone) {
    std::string out = "zhuyin tone must be 1..5, got ";
    out.push_back(static_cast<char>('0' + (tone / 10U) % 10U));
    out.push_back(static_cast<char>('0' + tone % 10U));
    return out;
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

// Decodes strict UTF-8 into code points. The grammar (overlong forms,
// surrogates, truncation, > U+10FFFF) belongs to `utf8_to_utf16`; this only
// folds surrogate pairs back together.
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

class writer {
public:
    writer(std::string_view separator) noexcept : separator_(separator) {}

    // A syllable separator goes immediately before every syllable except the
    // first one written, so "中A国" with "-" is "ㄓㄨㄥA-ㄍㄨㄛ" (the preserved A
    // is copied verbatim, and the separator still marks the syllable after it).
    void syllable(std::string_view text) {
        if (!out_.empty()) {
            out_.append(separator_);
        }
        out_.append(text);
    }

    void literal(char32_t code_point) { append_utf8(out_, code_point); }

    std::string take() { return std::move(out_); }

private:
    std::string out_;
    std::string_view separator_;
};

} // namespace

result<std::string> to_zhuyin(std::string_view utf8_text, zhuyin_options options) {
    if (options.tone < 1 || options.tone > 5) {
        return rpc_error{rpc_code::invalid_argument, invalid_tone(options.tone)};
    }
    const auto code_points = decode_code_points(utf8_text);
    if (!code_points.ok()) {
        return code_points.error();
    }

    writer out(options.separator);
    for (const char32_t code_point : code_points.value()) {
        const std::uint32_t value = code_point;
        if (!is_chinese(value)) {
            if (options.keep_non_chinese) {
                out.literal(code_point);
            }
            continue;
        }
        const reading_range range = readings_of(value);
        if (range.count == 0) {
            // No reading in the table: copy the character rather than inventing
            // one. keep_non_chinese deliberately does not drop it, because it IS
            // Chinese text.
            out.literal(code_point);
            continue;
        }
        out.syllable(render(form_at(range.ids[0]), options.style, options.tone));
    }
    return out.take();
}

result<std::vector<std::string>> zhuyin_variants(char32_t code_point,
                                                 zhuyin_style style) {
    const std::uint32_t value = code_point;
    if (value > kMaxCodePoint || (value >= 0xD800U && value <= 0xDFFFU)) {
        return rpc_error{rpc_code::invalid_argument, invalid_code_point(value)};
    }
    if (!is_chinese(value)) {
        return std::vector<std::string>{};
    }
    const reading_range range = readings_of(value);
    std::vector<std::string> out;
    out.reserve(range.count);
    for (std::size_t i = 0; i < range.count; ++i) {
        // Each candidate keeps the tone class the table stores for it. There is
        // no scalar tone parameter: the reading list IS the tone list, and a
        // single caller-supplied class would collapse a heteronym's readings
        // onto one class. A style only re-spells that class; `plain` is the
        // table's own bytes.
        if (style == zhuyin_style::plain) {
            out.push_back(std::string(form_at(range.ids[i])));
        } else if (style == zhuyin_style::with_tone_mark) {
            const std::uint8_t table_tone = tone_of_form(form_at(range.ids[i]));
            out.push_back(render_marked(form_at(range.ids[i]), table_tone));
        } else {
            const std::uint8_t table_tone = tone_of_form(form_at(range.ids[i]));
            std::string s(form_at(range.ids[i]));
            s.push_back(static_cast<char>('0' + table_tone));
            out.push_back(s);
        }
    }
    return out;
}

bool has_zhuyin(char32_t code_point) noexcept {
    const std::uint32_t value = code_point;
    if (value > kMaxCodePoint || (value >= 0xD800U && value <= 0xDFFFU)) {
        return false;
    }
    return readings_of(value).count != 0;
}

} // namespace text
} // namespace crpc
