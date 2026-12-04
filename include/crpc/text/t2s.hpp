// CRPC -- Simplified Chinese <-> Traditional Chinese conversion.
//
// Data source
// -----------
// The mapping tables are generated (not hand-written) from the OpenCC
// dictionary, js-opencc 1.3.6 `data/official/` mirror of
// https://github.com/BYVoid/OpenCC (Apache-2.0). Provenance, the four source
// sha256 digests and the table layout are recorded in the generated file
// itself (`src/text/t2s_table.inc`), produced by
// `scripts/generators/gen_t2s.py`.
//
// Direction is explicit
// ---------------------
// `to_traditional` expects Simplified input and consults STCharacters /
// STPhrases; `to_simplified` expects Traditional input and consults
// TSCharacters / TSPhrases. There is deliberately no "auto-detect the script"
// mode and no inverse-with-fallback: both would have to guess silently, which
// this library refuses to do.
//
// The two directions are NOT inverses. The character tables only cover code
// points that differ between the scripts, so a code point absent from a table
// is passed through unchanged, and several code points map many-to-one or
// one-to-many. Measured on the shipped tables: S -> T -> S disagrees with the
// input for 941 / 4012 characters (23.45%), T -> S -> T for 284 / 4148 (6.85%),
// e.g. `㓰 -> 劃 -> 划`. This is a property of the data, not a bug; callers
// that need an exact round trip must keep the original text.
//
// No silent substitution
// ----------------------
//   * a code point with no rule in either table is copied verbatim: it is
//     already the same glyph in both scripts, so replacing it with '?' would
//     destroy ordinary text;
//   * malformed UTF-8 is `rpc_code::decode_error` naming the byte offset,
//     never U+FFFD and never a dropped byte;
//   * there is no '?' fallback anywhere in this module.
//
// Candidates
// ----------
// A code point may have several target forms (`里` has `裏`, `里`, `哩`; `万`
// has `萬`, `万`). The string-level functions emit the first candidate only;
// `traditional_variants` / `simplified_variants` expose all of them so the
// caller can decide.
#ifndef CRPC_TEXT_T2S_HPP
#define CRPC_TEXT_T2S_HPP

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <crpc/config.hpp>
#include <crpc/error.hpp>

namespace crpc {
namespace text {

struct t2s_options {
    // True (the default): inside a maximal run of Chinese code points the
    // longest known word wins before any character is converted, so `皇后` is
    // `皇后` and not `皇後`, and `头发` is `頭髮`. False converts character by
    // character, which is strictly worse output; it exists so the word tables
    // can be measured against the character tables rather than assumed.
    bool phrase_aware = true;
};

// Converts Simplified Chinese to Traditional Chinese. Non-Chinese code points
// are copied unchanged, and Chinese code points without a rule are copied
// unchanged as well (see the header comment). Malformed UTF-8 is
// `rpc_code::decode_error`.
[[nodiscard]] CRPC_API result<std::string>
to_traditional(std::string_view utf8_text, t2s_options options = {});

// Converts Traditional Chinese to Simplified Chinese, under exactly the same
// rules as `to_traditional`, reading the TS tables instead of the ST ones.
[[nodiscard]] CRPC_API result<std::string>
to_simplified(std::string_view utf8_text, t2s_options options = {});

// Every target form of one code point, most common first, so the first element
// is what the string-level function emits. A non-Chinese code point, or a
// Chinese one with no rule in that direction, yields an empty vector rather
// than an invented identity entry. A surrogate half or a value above U+10FFFF
// is `invalid_argument`: neither is a code point.
[[nodiscard]] CRPC_API result<std::vector<std::string>>
traditional_variants(char32_t code_point);
[[nodiscard]] CRPC_API result<std::vector<std::string>>
simplified_variants(char32_t code_point);

} // namespace text
} // namespace crpc

#endif // CRPC_TEXT_T2S_HPP
