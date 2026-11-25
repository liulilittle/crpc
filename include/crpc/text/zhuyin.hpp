// CRPC -- Bopomofo (zhuyin) transcription.
//
// Data source
// -----------
// The table is generated (not hand-written) from two frozen local copies:
//   * `McBopomofo/BPMFBase.txt` (MIT) supplies every glyph string;
//   * `chewing/libchewing-data/word.csv` (LGPL-2.1-or-later) is used only as a
//     coverage cross-check and a reading-list fallback at generation time, so no
//     LGPL text is reproduced in the shipped table.
// The romanisation pivot is the existing `src/text/pinyin_table.inc`
// (MIT/Unihan-derived), read at generation time and never copied here. The
// generator and its provenance header live in the generated file itself
// (`src/text/zhuyin_table.inc`) and in `.opencode/tmp/zhuyin/gen_zhuyin.py`.
//
// Coverage
// --------
// The table covers U+4E00..U+9FA5: 20888 of the 20902 GBK hanzi (99.93%). Fourteen
// code points (e.g. U+5159, U+7505, U+950A) carry no reading in either source and
// are absent from the table by construction. A code point that is absent --
// whether it is one of those fourteen, Extension A, or not Chinese at all -- is
// COPIED VERBATIM. There is no '?' fallback and no U+FFFD anywhere in this module:
// a lost character is worse than a missing transcription.
//
// What the table stores
// ---------------------
// Every entry is one READING WITH ITS OWN TONE MARK, taken from BPMFBase's
// bopomofo column. The mark is part of the form, so a base syllable the source
// writes under two tone classes appears in the pool twice and a heteronym's
// candidates can differ in tone class (行 -> xing2 / hang2 / heng2). Nothing is
// inferred at run time: the forms, their order and their bytes are the table.
//
//   * `plain` returns those bytes exactly; the tone mark is already in them.
//   * `with_tone_mark` and `tone_number` exist for callers that want a tone
//     written the same way for every syllable regardless of what the source
//     attests. They need a tone class, which is `zhuyin_options::tone`; it is
//     applied uniformly and deliberately does NOT come from the table, because
//     the table's per-reading classes are not a whole-text style axis. When the
//     requested style would add nothing (tone 1 with `with_tone_mark`, which has
//     no mark) the table's own bytes are returned unchanged.
//   * The default style is `plain`, so `to_zhuyin(text)` reproduces the table
//     exactly. That is the only zero-inference mode and it is the default.
//
// Candidates are ordered most common first, matching `pinyin_table.inc`; the
// first candidate is what the string-level function emits.
//
// No word-level disambiguation
// ----------------------------
// The table is character-level only. Heteronyms are a list of readings ("行" has
// xing / hang / heng); context does not choose among them, so "银行" is the
// concatenation of each character's first reading, which is not necessarily the
// reading of the word. Word-aware output needs a phrase table; that is a separate
// piece of work and is not claimed here.
//
// Strict input
// ------------
// Input must be well-formed UTF-8 (the grammar `text/utf.hpp` owns and this
// module reuses). Malformed input is `rpc_code::decode_error` naming the byte
// offset, never a silent replacement.
#ifndef CRPC_TEXT_ZHUYIN_HPP
#define CRPC_TEXT_ZHUYIN_HPP

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <crpc/config.hpp>
#include <crpc/error.hpp>

namespace crpc {
namespace text {

// How a syllable is written.
//
//   plain         ㄓㄨㄥˊ  the table's own bytes, tone mark included
//   with_tone_mark ㄓㄨㄥˊ  the caller's tone class written after the syllable's
//                          last symbol, replacing the table's mark; tone 1 has
//                          no mark, so it falls back to the table's own bytes
//   tone_number    ㄓㄨㄥ2  an Arabic digit appended; neutral tone is 5
//
// The three styles differ only in how `zhuyin_options::tone` is expressed.
// `plain` is the table's own projection and ignores `tone`.
enum class zhuyin_style : std::uint8_t {
    plain,
    with_tone_mark,
    tone_number,
};

struct zhuyin_options {
    zhuyin_style style = zhuyin_style::plain;

    // The tone class used when `style` is `with_tone_mark` or `tone_number`,
    // 1..5 in Hanyu-pinyin numbering (5 = neutral). Values outside 1..5 are
    // rejected with `invalid_argument`. Ignored by `plain`, whose bytes come
    // from the table and already carry their own mark.
    //
    // This is a whole-text style axis, not a per-reading override: it applies
    // the same class to every syllable, because a string has no reading-level
    // ground truth to draw on. The table's own per-reading classes are what
    // `plain` returns and what `zhuyin_variants` exposes.
    std::uint8_t tone = 1;

    // Written immediately before a syllable when an earlier syllable has
    // already been written, and nowhere else. So "中国" with "-" is "ㄓㄨㄥ-ㄍㄨㄛ",
    // and preserved text is copied verbatim without separators of its own:
    // "中A国" is "ㄓㄨㄥA-ㄍㄨㄛ".
    std::string_view separator = "";

    // When false, non-Chinese code points are dropped from the output. It has
    // no effect on a Chinese character: one the table has no reading for is
    // always preserved (see the header comment).
    bool keep_non_chinese = true;
};

// Transcribes `utf8_text` character by character. A Chinese character emits its
// first candidate; anything else is copied or dropped as described above.
// Non-Chinese code points and unreadable Chinese ones are never replaced by a
// placeholder.
[[nodiscard]] CRPC_API result<std::string> to_zhuyin(std::string_view utf8_text,
                                                     zhuyin_options options = {});

// Every reading of one code point, most common first, each carrying the tone
// class the table stores for it. The count is whatever the table holds -- it is
// not a fixed 2 or 3, and it is not affected by `style` because a style only
// spells a tone, it does not select readings. A non-Chinese code point, or a
// Chinese one the table has no reading for, yields an empty vector. A surrogate
// half or a value above U+10FFFF is `invalid_argument`: neither is a code point.
[[nodiscard]] CRPC_API result<std::vector<std::string>> zhuyin_variants(
    char32_t code_point, zhuyin_style style = zhuyin_style::plain);

// True when the table holds at least one reading for `code_point`.
[[nodiscard]] CRPC_API bool has_zhuyin(char32_t code_point) noexcept;

} // namespace text
} // namespace crpc

#endif // CRPC_TEXT_ZHUYIN_HPP
