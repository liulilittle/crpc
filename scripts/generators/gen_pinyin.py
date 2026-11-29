# -*- coding: utf-8 -*-
"""Regenerate src/text/pinyin_table.inc from pypinyin 0.55.0 and compare.

The original generator (.opencode/tmp/pinyin/gen_pinyin.py) is not in the
repository, so this rebuilds it from the data layout documented in pinyin.cpp:

  kSyllables          : id -> {toned, plain, numbered}
  kReadingStart[i]    : first reading id of code point (kCodePointBase + i)
  kReadingIds         : reading ids, most common first, as pypinyin lists them
  kPhraseChars        : every word's tail characters (first char is the bucket)
  kPhraseStart[i]     : index into kPhraseChars where word i starts
  kPhraseReadingStart : index into kPhraseReadingIds, or kNoPhraseReading
  kPhraseReadingIds   : explicit readings for words that differ from defaults
  kPhraseBucketStart  : 0x3400-relative bucket offsets

The syllable order is: codepoints U+3400..U+9FFF in numeric order, readings in
pypinyin's listed order, then any reading only phrases_dict introduces.
"""
import io
import json
import os
import re
import unicodedata

import pypinyin
from paths import DATA, REPO, SRC_TEXT  # noqa: E402

D = os.path.dirname(pypinyin.__file__)
PD = json.load(io.open(os.path.join(D, "pinyin_dict.json"), encoding="utf-8"))
PH = json.load(io.open(os.path.join(D, "phrases_dict.json"), encoding="utf-8"))

OUT = str(SRC_TEXT / "pinyin_table.inc")
COMMITTED = str(SRC_TEXT / "pinyin_table.inc")

BASE = 0x3400
COUNT = 27648
MAXPHRASE = 10
NOSENT = 0xFFFF

# ---- syllables ---------------------------------------------------------------
order, idx = [], {}
for cp in range(BASE, 0xA000):
    k = str(cp)
    if k not in PD:
        continue
    for r in PD[k].split(","):
        if r and r not in idx:
            idx[r] = len(order)
            order.append(r)
for word in PH:
    for slot in PH[word]:
        for r in slot:
            if r and r not in idx:
                idx[r] = len(order)
                order.append(r)

if len(order) != 1522:
    raise SystemExit("syllable count %d != 1522" % len(order))


MARK_TONE = {
    "\u0304": 1,  # macron
    "\u0301": 2,  # acute
    "\u030c": 3,  # caron
    "\u0300": 4,  # grave
}


CIRCUMFLEX_E = "\u00ea\u1ec1\u1ebf\u1ec5\u1ec7"


def is_circumflex_e(text):
    """'ê' with any tone mark, precomposed or as a combining sequence."""
    if not text:
        return False
    if text[0] in CIRCUMFLEX_E:
        return True
    return unicodedata.normalize("NFC", text)[:1] == "\u00ea"


def split_tone(toned):
    """Return (plain, tone) for one syllable.

    Two spellings deviate from plain NFD stripping:
      * u-umlaut is written 'v' (lv, lve), not 'u';
      * the circumflex-e family keeps '\u00ea' as its plain form and carries
        the tone as a digit, so '\u1ec1' -> ('\u00ea', 4).
    """
    if is_circumflex_e(toned):
        decomposed = unicodedata.normalize("NFD", toned)
        tone = 0
        for ch in decomposed:
            if ch in MARK_TONE:
                tone = MARK_TONE[ch]
            elif ch == "\u0302":
                continue
        return "\u00ea", tone

    plain = unicodedata.normalize("NFD", toned)
    tone = 0
    kept = []
    umlaut = False
    for ch in plain:
        if ch in MARK_TONE:
            tone = MARK_TONE[ch]
        elif ch == "\u0308":
            umlaut = True
        elif not ("\u0300" <= ch <= "\u036f"):
            kept.append(ch)
    plain = unicodedata.normalize("NFC", "".join(kept))
    if umlaut:
        plain = plain.replace("u", "v").replace("U", "V")
    return plain, tone


def numbered_form(toned):
    plain, tone = split_tone(toned)
    return "%s%d" % (plain, tone if tone else 5)


# ---- per-character readings --------------------------------------------------
char_readings = {}
for cp in range(BASE, BASE + COUNT):
    k = str(cp)
    if k not in PD:
        char_readings[cp] = []
        continue
    char_readings[cp] = [idx[r] for r in PD[k].split(",") if r]

reading_start = []
reading_ids = []
for cp in range(BASE, BASE + COUNT):
    reading_start.append(len(reading_ids))
    reading_ids.extend(char_readings[cp])
reading_start.append(len(reading_ids))

# ---- phrases -----------------------------------------------------------------
words = [w for w in PH if 2 <= len(w) <= MAXPHRASE and
         all(BASE <= ord(c) < BASE + COUNT for c in w)]
words.sort(key=lambda w: (ord(w[0]), -len(w), w))
print("words in range:", len(words))

phrase_chars = []
phrase_start = []
phrase_reading_start = []
phrase_reading_ids = []
for w in words:
    phrase_start.append(len(phrase_chars))
    phrase_chars.extend(ord(c) for c in w[1:])
    # A slot may list several acceptable readings ('朝阳' has zhao/chao);
    # the table stores one id per character, so take the first.
    explicit = [idx[slot[0]] for slot in PH[w]]
    default = [char_readings[ord(c)][0] if char_readings[ord(c)] else None
               for c in w]
    if None in default:
        explicit = explicit or []
    if explicit and explicit != default:
        phrase_reading_start.append(len(phrase_reading_ids))
        phrase_reading_ids.extend(explicit)
    else:
        phrase_reading_start.append(NOSENT)
phrase_start.append(len(phrase_chars))

bucket = []
for cp in range(BASE, BASE + COUNT):
    n = sum(1 for w in words if ord(w[0]) < cp)
    bucket.append(n)
bucket.append(len(words))

print("syllables %d | readings %d | phrases %d | chars %d | explicit %d" %
      (len(order), len(reading_ids), len(words), len(phrase_chars),
       len(phrase_reading_ids)))

# ---- emit --------------------------------------------------------------------
lines = []
lines.append("// Generated by scripts/generators/gen_pinyin.py -- do not edit.")
lines.append("//")
lines.append("// Source: pypinyin 0.55.0 (pinyin_dict + phrases_dict), MIT licence,")
lines.append("// derived from the Unicode Unihan readings database.")
lines.append("//")
lines.append("//   pinyin_dict   : %d characters" % len(PD))
lines.append("//   phrases_dict  : %d words" % len(PH))
def is_cjk(cp):
    return 0x3400 <= cp <= 0x4DBF or 0x4E00 <= cp <= 0x9FFF


shipped = sum(1 for cp in range(BASE, 0xA000) if str(cp) in PD)
noread = sum(1 for cp in range(BASE, 0xA000)
             if is_cjk(cp) and not char_readings[cp])
lines.append("//   shipped chars : %d in U+3400..U+9FFF (%d without a reading)"
             % (shipped, noread))
lines.append("//   shipped words : %d (%d carry an explicit reading list)"
             % (len(words), sum(1 for s in phrase_reading_start if s != NOSENT)))
gbk = 0
gbk_noread = 0
for cp in range(BASE, 0xA000):
    try:
        chr(cp).encode("gbk")
    except Exception:
        continue
    gbk += 1
    if not char_readings[cp]:
        gbk_noread += 1
lines.append("//   GBK hanzi     : %d, %d of them without a reading here"
             % (gbk, gbk_noread))
lines.append("//   distinct syllables: %d" % len(order))
lines.append("//   max word length   : %d characters"
             % max(len(w) for w in words))
lines.append("")
lines.append("namespace crpc {")
lines.append("namespace text {")
lines.append("namespace pinyin_table {")
lines.append("")
lines.append("// Toned form, tone-less form and tone-number form of one reading.")
lines.append("struct syllable_forms {")
lines.append("    const char* toned;")
lines.append("    const char* plain;")
lines.append("    const char* numbered;")
lines.append("};")
lines.append("")
lines.append("constexpr std::uint16_t kCodePointBase = 0x%04X;" % BASE)
lines.append("constexpr std::uint16_t kCodePointCount = %d;" % COUNT)
lines.append("constexpr std::uint8_t kMaxPhraseChars = %d;" % MAXPHRASE)
lines.append("constexpr std::uint16_t kPhraseCount = %d;" % len(words))
lines.append("// Sentinel: the word's readings are the per-character defaults.")
lines.append("constexpr std::uint16_t kNoPhraseReading = 0x%04X;" % NOSENT)
lines.append("")


def c_escape(s):
    out = []
    for ch in s:
        b = ch.encode("utf-8")
        for byte in b:
            if 0x20 <= byte < 0x7F and byte not in (0x22, 0x5C):
                out.append(chr(byte))
            else:
                out.append("\\%03o" % byte)
    return "".join(out)


lines.append("const syllable_forms kSyllables[] = {")
for r in order:
    p, _tone = split_tone(r)
    num = numbered_form(r)
    if is_circumflex_e(r):
        literal = '"%s" "%s"' % (c_escape(p), num[len(p):])
    else:
        literal = '"%s"' % c_escape(num)
    lines.append('    {"%s", "%s", %s},' % (c_escape(r), c_escape(p), literal))
lines.append("};")
lines.append("constexpr std::uint16_t kSyllableCount = %d;" % len(order))
lines.append("")


def emit_array(name, ctype, values, per_line=24):
    suffix = "U" if ctype == "std::uint32_t" else ""
    lines.append("const %s %s[] = {" % (ctype, name))
    for i in range(0, len(values), per_line):
        chunk = values[i:i + per_line]
        lines.append("    " + ", ".join(str(v) + suffix for v in chunk) + ",")
    lines.append("};")
    lines.append("")


emit_array("kReadingStart", "std::uint16_t", reading_start)
emit_array("kReadingIds", "std::uint16_t", reading_ids)
lines.append("// Phrase keys, first character omitted (the bucket index implies it).")
lines.append("// Entry i covers code points [kPhraseStart[i], kPhraseStart[i + 1]).")
emit_array("kPhraseChars", "std::uint16_t", phrase_chars)
emit_array("kPhraseStart", "std::uint32_t", phrase_start, per_line=16)
emit_array("kPhraseReadingStart", "std::uint16_t", phrase_reading_start)
emit_array("kPhraseReadingIds", "std::uint16_t", phrase_reading_ids)
emit_array("kPhraseBucketStart", "std::uint16_t", bucket)

lines.append("} // namespace pinyin_table")
lines.append("} // namespace text")
lines.append("} // namespace crpc")
lines.append("")

body = "\n".join(lines)
io.open(OUT, "w", encoding="utf-8", newline="\n").write(body)
print("wrote", OUT, len(body), "bytes")
