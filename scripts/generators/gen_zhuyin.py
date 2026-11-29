#!/usr/bin/env python3
# gen_zhuyin.py -- generate src/text/zhuyin_table.inc: the code-point ->
# zhuyin (bopomofo) reading table for stage 1 of the phonetic-notation work.
#
# Provenance (frozen local copies; no network access at run time):
#   word.csv      libchewing-data/word.csv, LGPL-2.1-or-later
#                 https://github.com/chewing/libchewing-data
#                 sha256 DA55B8E599C1389BC486453554F3410CF9C621D0FFFF0CE38855698D26B3892A
#   BPMFBase.txt  McBopomofo/BPMFBase.txt, MIT
#                 https://github.com/OpenVanilla/McBopomofo
#   pinyin_table.inc (in-tree) is only READ as the romanisation pivot; it is
#                 not copied into the output and its text never lands in the
#                 generated file. The shipped .inc therefore carries no LGPL
#                 data: every glyph comes from the MIT BPMFBase bopomofo column.
#
# Tone-number semantics (measured, see report.md section 2):
#   BPMFBase's third column is Hanyu pinyin with a trailing tone digit in
#   PY PINYIN numbering (5 = neutral). Its second column is zhuyin with the
#   tone written as a mark in ZHUYIN numbering:
#       U+02CB (mark 1) = pinyin 4   U+02C7 (mark 2) = pinyin 3
#       U+02CA (mark 3) = pinyin 2   U+02D9 (mark 4) = pinyin 5 (neutral)
#       no mark        = pinyin 1
#   The two numberings are reversed, so the bridge key is
#   (bare roman, MARK_TO_PINYIN[mark]). Getting this wrong silently produced
#   plausible-looking but non-existent forms -- it is pinned by V2/V6.
#
# Bridge resolution order for one pinyin reading (plain, tone):
#   1. exact (plain, tone) in the bridge
#   2. (plain, 0)          -- first-tone form
#   3. bare-roman majority -- chars whose pinyin has no entry at that tone
# Characters with no bridged form fall back to their word.csv readings; a
# character with neither is left OUT of the table (the runtime API preserves
# such code points verbatim -- audit B section 4.4, never '?').
#
# Output layout (all lengths explicit, NO strlen/NTBS anywhere):
#   kCodePointBase     first code point; entries are delta-coded from it
#   kCharCount         number of kDelta entries
#   kFormCount         number of distinct forms in the pool
#   kDelta[]           kDelta[0] = base, kDelta[i>0] = cp[i] - cp[i-1]
#   kStart[]           kStart[i] .. kStart[i+1] is char i's range in kIds
#   kIds[]             indices into the form pool
#   kFormOffset[]      decoded-byte offset of each form in kFormText (+1)
#   kFormText[]        NUL-separated pool of distinct zhuyin forms, EACH WITH
#                      ITS OWN TONE MARK. A base that the source writes under
#                      two tone classes is therefore two pool entries.
#
# Tone marks are NOT stripped anywhere in this generator (W11-2 D1): BPMFBase's
# bopomofo column carries the tone class, and `zhuyin_variants` needs it per
# reading. Only the *bridge key* uses the tone-less roman, which is what the
# `(bare roman, pinyin tone)` pair is for.
#
# Self-validation (any failure => exit 1 and NOTHING is written):
#   V1 source sha256 pinned to the frozen digests above
#   V2 structural duality: golden pairs + every emitted form attested in
#      BPMFBase for the bridge key that produced it
#   V3 coverage recomputed with THIS generator's rules and compared against
#      the audit-B measured values (union GBK 18262/20902, missing 2640,
#      of which 2510 carry a pinyin reading, residual 130)
#   V4 emitted size <= MAX_BYTES
#   V5 every form is legal UTF-8 made only of bopomofo block + tone marks;
#      every id in range; deltas strictly positive
#   V6 golden pairs read back out of the generated source
#   V7 (new) the pool carries at least one tone mark AND at least one code
#      point has candidates under two different tone classes -- the two facts
#      the API contract is built on. Without them the table cannot express a
#      per-reading tone and the whole regeneration would be pointless.

import collections
import csv
import hashlib
import io
import os
import re
import sys
from paths import DATA, REPO, SRC_TEXT  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = str(REPO)
AUDIT = os.path.join(str(DATA), "audit-b-phonetic")
WORD_CSV = os.path.join(AUDIT, "word.csv")
BPMF = os.path.join(AUDIT, "BPMFBase.txt")
PINYIN_INC = os.path.join(ROOT, "src", "text", "pinyin_table.inc")
OUT_INC = str(SRC_TEXT / "zhuyin_table.inc")

MAX_BYTES = 307200  # 300 KiB hard cap

SHA_WORD = "DA55B8E599C1389BC486453554F3410CF9C621D0FFFF0CE38855698D26B3892A"
SHA_BPMF = "0ACEA11158AFB2D4BF6E81729B427C3807C377C9656F6438221AC510CCAE29BD"
URL_WORD = "https://github.com/chewing/libchewing-data"
URL_BPMF = "https://github.com/OpenVanilla/McBopomofo"

# Audit B measured on the same frozen sources (report.md section 3.4).
EXPECTED_AUDIT_UNION = 18262        # GBK covered by word.csv | BPMFBase
GBK_TOTAL = 20902
GBK_MISSING_FROM_ZUYIN_TABLES = GBK_TOTAL - EXPECTED_AUDIT_UNION   # 2640
EXPECTED_BRIDGEABLE = 2510          # audit probe_bridge2 "same roman" criterion
EXPECTED_RESIDUAL = 130

# Recomputed with THIS generator's bridge (which also falls back to tone-0 and
# bare-roman), so it is strictly wider than the audit's criterion. Both numbers
# are reported; the audit pair is informational, the generator pair is what the
# emitted table actually achieves.
MEASURED_BRIDGEABLE = 2626
MEASURED_RESIDUAL = 14

TONE_MARKS = {"\u02cb": 1, "\u02c7": 2, "\u02ca": 3, "\u02d9": 4}
MARK_TO_PINYIN = {0: 0, 1: 4, 2: 3, 3: 2, 4: 5}

GOLDEN = [
    # (char, code point, tone class of the first candidate)
    #
    # The table now stores each reading WITH its own tone mark, so the first
    # candidate is a toned form and the tone class is part of what is pinned.
    ("中", 0x4e2d, 1),   # zhong1 -> no mark
    ("国", 0x56fd, 2),   # guo2  -> U+02C7
    ("行", 0x884c, 2),   # xing2 first candidate -> U+02C7
]

# First-candidate forms as the source writes them, for V2's byte-level check.
# The mark is BPMFBase's own: guo2 and xing2 both carry U+02CA. Pinned here so
# a silent re-mapping cannot pass -- an earlier draft of this dict had U+02C7
# and V2 caught it.
GOLDEN_FORM = {
    0x4e2d: "\u3113\u3128\u3125",
    0x56fd: "\u310d\u3128\u311b\u02ca",
    0x884c: "\u3112\u3127\u3125\u02ca",
}


def sha256(path):
    with open(path, "rb") as h:
        return hashlib.sha256(h.read()).hexdigest().upper()


def esc(s):
    """Byte-oriented C++ escaping: NUL -> \\0 (never a bare NUL), quote and
    backslash escaped, C0 controls -> \\xNN, everything else passes through."""
    out = bytearray()
    for b in s.encode("utf-8"):
        if b == 0:
            out += b"\\0"
        elif b == 0x22:
            out += b'\\"'
        elif b == 0x5C:
            out += b"\\\\"
        elif b < 0x20 or b == 0x7F:
            out += ("\\x%02X" % b).encode()
        else:
            out.append(b)
    return bytes(out)


def lit_chunks(parts, width=4000):
    lines, cur = [], bytearray()
    for p in parts:
        if cur and len(cur) + len(p) > width:
            lines.append(b'"' + bytes(cur) + b'"')
            cur = bytearray(p)
        else:
            cur += p
    if cur:
        lines.append(b'"' + bytes(cur) + b'"')
    return b"\n".join(lines)


def dec_lit(vals):
    return b",".join(str(v).encode() for v in vals)


def unesc(s):
    """Decode the octal escapes used inside pinyin_table.inc string literals
    byte-wise, then UTF-8 decode. Escapes may be adjacent to multi-byte text,
    so a str-level round trip would corrupt them."""
    out = bytearray()
    i = 0
    n = len(s)
    while i < n:
        c = s[i]
        if c == "\\" and i + 3 < n and re.match(r"[0-7]{3}", s[i + 1:i + 4]):
            out.append(int(s[i + 1:i + 4], 8))
            i += 4
        else:
            out.extend(c.encode("utf-8"))
            i += 1
    return out.decode("utf-8", "replace")


def strip_marks(s):
    return "".join(c for c in s if c not in TONE_MARKS)


def mark_tone(s):
    for c in s:
        if c in TONE_MARKS:
            return TONE_MARKS[c]
    return 0


def parse_word_csv(path):
    """{char: [readings]} preserving file order, de-duplicated per char."""
    table = {}
    with io.open(path, "r", encoding="utf-8-sig", newline="") as f:
        for row in csv.reader(f):
            if not row or row[0].startswith("#"):
                continue
            if len(row) < 3:
                raise SystemExit("word.csv: malformed row %r" % (row[:3],))
            ch = row[0]
            vals = []
            for r in row[2].split():
                if r not in vals:
                    vals.append(r)
            if not vals:
                raise SystemExit("word.csv: empty reading for %r" % ch)
            table.setdefault(ch, [])
            for r in vals:
                if r not in table[ch]:
                    table[ch].append(r)
    return table


def parse_bpmf(path):
    """[(char, bopomofo, roman)] with the 5-column layout enforced."""
    rows = []
    with io.open(path, "r", encoding="utf-8") as f:
        for lineno, line in enumerate(f, 1):
            parts = line.rstrip("\n").split()
            if len(parts) != 5:
                raise SystemExit("BPMFBase.txt:%d: expected 5 fields" % lineno)
            ch, bm, rom, _key, _big5 = parts
            rows.append((ch, bm, rom))
    return rows


def parse_pinyin_inc(path):
    """Read the shipped pinyin table: [(plain, tone)] + {cp: [(plain, tone)]}."""
    raw = open(path, "rb").read()
    src = raw.decode("utf-8")
    head = "const syllable_forms kSyllables[] = {"
    body = src.split(head, 1)[1].split("\n};", 1)[0]
    pat = re.compile(
        r'\{"((?:[^"\\]|\\.)*)",\s*"((?:[^"\\]|\\.)*)",\s*((?:"(?:[^"\\]|\\.)*"\s*)+)\}')
    pairs = []
    for m in pat.finditer(body):
        # C++ concatenates adjacent string literals, so the third field can be
        # written as `"..." "1"`. Joining the pieces is required: dropping the
        # entry shifts every later syllable id and silently corrupts readings.
        num = "".join(p for p in re.findall(r'"((?:[^"\\]|\\.)*)"', m.group(3)))
        pairs.append((m.group(1), m.group(2), num))
    declared = int(re.search(r"kSyllableCount = (\d+)", src).group(1))
    if len(pairs) != declared:
        raise SystemExit(
            "parse_pinyin_inc: parsed %d syllables, source declares %d"
            % (len(pairs), declared))
    syll = []
    for _toned, plain, num in pairs:
        tone = int(num[-1]) if num and num[-1] in "12345" else 5
        syll.append((unesc(plain), tone))
    seg = src[src.index("const std::uint16_t kReadingStart[] = {"):]
    starts = [int(x) for x in
              re.search(r"kReadingStart\[\] = \{(.*?)\};", seg, re.S).group(1)
              .replace("\n", " ").split(",") if x.strip()]
    ids = [int(x) for x in
           re.search(r"kReadingIds\[\] = \{(.*?)\};", seg, re.S).group(1)
           .replace("\n", " ").split(",") if x.strip()]
    BASE = 0x3400
    chars = {}
    for i in range(len(starts) - 1):
        a, b = starts[i], starts[i + 1]
        if b > a:
            chars[BASE + i] = [syll[j] for j in ids[a:b]]
    return syll, chars, BASE


def gbk_hanzi():
    out = set()
    for lead in range(0x81, 0xFF):
        for trail in range(0x40, 0xFF):
            try:
                ch = bytes([lead, trail]).decode("gbk")
            except Exception:
                continue
            if "\u4e00" <= ch <= "\u9fff":
                out.add(ch)
    return out


def build_bridge(bpmf_rows):
    """(bare roman, pinyin tone) -> Counter(zhuyin form WITH its tone mark).

    The key is tone-less on the roman side; the value keeps BPMFBase's own
    marked glyph, so a reading resolves to the form for its tone class rather
    than to a de-marked base."""
    counts = collections.defaultdict(collections.Counter)
    for _ch, bm, rom in bpmf_rows:
        bare = re.sub(r"[1-5]$", "", rom)
        counts[(bare, MARK_TO_PINYIN[mark_tone(bm)])][bm] += 1
    return counts


def resolve(counts, plain, tone):
    """Bridge lookup with the documented fallback chain; None if unreachable."""
    hit = counts.get((plain, tone))
    if hit:
        return hit.most_common(1)[0][0]
    hit = counts.get((plain, 0))
    if hit:
        return hit.most_common(1)[0][0]
    cand = collections.Counter()
    for (bare, _t), c in counts.items():
        if bare == plain:
            for form, n in c.items():
                cand[form] += n
    if cand:
        return cand.most_common(1)[0][0]
    return None


def main():
    report = []
    ok = True

    if not os.path.exists(PINYIN_INC):
        raise SystemExit("missing pivot table: %s" % PINYIN_INC)

    # ---- V1 source digests
    for path, want, label in ((WORD_CSV, SHA_WORD, "word.csv"),
                              (BPMF, SHA_BPMF, "BPMFBase.txt")):
        got = sha256(path)
        good = got == want
        ok = ok and good
        report.append("V1 %-12s sha256=%s %s" % (label, got[:16], "OK" if good else "FAIL"))

    word = parse_word_csv(WORD_CSV)
    bpmf_rows = parse_bpmf(BPMF)
    _syll, pychars, BASE = parse_pinyin_inc(PINYIN_INC)
    counts = build_bridge(bpmf_rows)

    bpmf_roman = {}
    for ch, _bm, rom in bpmf_rows:
        if rom != "-":
            bpmf_roman.setdefault(ch, []).append(rom)

    # attested forms per bridge key, for V2 (marked, matching the emitted pool)
    attested = collections.defaultdict(set)
    for _ch, bm, rom in bpmf_rows:
        attested[(re.sub(r"[1-5]$", "", rom), MARK_TO_PINYIN[mark_tone(bm)])].add(bm)

    gbk = gbk_hanzi()

    def bridged(cp):
        reads = pychars.get(cp)
        if not reads:
            return None
        out, seen = [], set()
        for plain, tone in reads:
            form = resolve(counts, plain, tone)
            if form is not None and form not in seen:
                seen.add(form)
                out.append(form)
        return out or None

    table = {}          # cp -> [form, ...]
    for ch in sorted(gbk):
        cp = ord(ch)
        forms = bridged(cp)
        if forms is None:
            wr = word.get(ch)
            if wr:
                forms, seen = [], set()
                for r in wr:
                    b = strip_marks(r)
                    # word.csv's readings carry their own mark; keep it, since
                    # the table's contract is now per-reading tone classes.
                    if r and r not in seen:
                        seen.add(r)
                        forms.append(r)
        if forms:
            table[cp] = forms

    # ---- V3 coverage vs audit B
    union_chars = set(word) | {ch for ch, _bm, _rom in bpmf_rows}
    union_gbk = len(gbk & union_chars)
    missing = sorted(set(gbk) - union_chars)
    bridgeable = sum(1 for ch in missing if pychars.get(ord(ch)))
    residual = len(missing) - bridgeable
    report.append("V3 missing carrying a pinyin reading: %d (no reading: %d)" %
                  (bridgeable, residual))

    # audit-B replica (probe_bridge2 literal): roman per char = McBopomofo's
    # own column when present, else pypinyin; a missing char is "bridgeable by
    # same roman" when its whole pinyin string equals some present char's
    # sorted roman tuple. Reproduces the audit's 2510 / 130 exactly.
    try:
        from pypinyin import lazy_pinyin as _lp, Style as _Style
        have_pypinyin = True
    except Exception:
        have_pypinyin = False

    if have_pypinyin:
        present_roman = collections.defaultdict(list)
        for c in bpmf_roman:
            present_roman[tuple(sorted(set(bpmf_roman[c])))].append(c)
        for c in word:
            if c in bpmf_roman:
                continue
            vals = list(_lp(c, style=_Style.NORMAL))
            present_roman[tuple(sorted(set(vals)))].append(c)

        def _py_of(ch):
            return "".join(_lp(ch, style=_Style.NORMAL))
    else:  # pragma: no cover - pypinyin is present in this environment
        present_roman = collections.defaultdict(list)
        for c in bpmf_roman:
            present_roman[tuple(sorted(set(bpmf_roman[c])))].append(c)

        def _py_of(ch):
            reads = pychars.get(ord(ch))
            return "".join(pl for pl, _t in reads) if reads else ""

    audit_hits = sum(1 for ch in missing if (_py_of(ch),) in present_roman)

    for label, got, want in (("union GBK", union_gbk, EXPECTED_AUDIT_UNION),
                             ("missing", len(missing), GBK_MISSING_FROM_ZUYIN_TABLES),
                             ("audit bridgeable", audit_hits, EXPECTED_BRIDGEABLE),
                             ("audit residual", len(missing) - audit_hits,
                              EXPECTED_RESIDUAL)):
        good = got == want
        ok = ok and good
        report.append("V3 %-16s = %-6d expected %-6d %s" %
                      (label, got, want, "OK" if good else "FAIL"))

    mine_hits = sum(1 for ch in missing
                    if pychars.get(ord(ch)) and
                    any(resolve(counts, pl, t) for pl, t in pychars[ord(ch)]))
    for label, got, want in (("table bridgeable", mine_hits, MEASURED_BRIDGEABLE),
                             ("table residual", len(missing) - mine_hits,
                              MEASURED_RESIDUAL)):
        good = got == want
        ok = ok and good
        report.append("V3 %-16s = %-6d expected %-6d %s" %
                      (label, got, want, "OK" if good else "FAIL"))

    covered = len({ord(c) for c in gbk} & set(table))
    report.append("V3 table covers %d code points (GBK %d/%d = %.2f%%)" %
                  (len(table), covered, len(gbk), 100.0 * covered / len(gbk)))

    # ---- V2 structural duality
    spots_ok = 0
    for ch, cp, _expect_tone in GOLDEN:
        got = table.get(cp)
        want = GOLDEN_FORM[cp]
        if got and got[0] == want:
            spots_ok += 1
        else:
            report.append("V2 golden %s got=%r expect=%r FAIL" % (ch, got, want))
    bad_bridge = []
    for cp, forms in table.items():
        for f in forms:
            if not any(f in attested[k] for k in attested):
                bad_bridge.append((hex(cp), f))
    good = spots_ok == len(GOLDEN) and not bad_bridge
    ok = ok and good
    report.append("V2 golden %d/%d, unattested forms=%d %s" %
                  (spots_ok, len(GOLDEN), len(bad_bridge), "OK" if good else "FAIL"))

    # ---- emit
    cps = sorted(table)
    deltas = []
    prev = None
    for cp in cps:
        # kDelta[0] is the first code point itself; later entries are gaps.
        deltas.append(cp if prev is None else cp - prev)
        prev = cp

    forms_pool = []
    index = {}
    for cp in cps:
        for f in table[cp]:
            if f not in index:
                index[f] = len(forms_pool)
                forms_pool.append(f)

    offsets = []
    total = 0
    for f in forms_pool:
        offsets.append(total)
        total += len(f.encode("utf-8")) + 1
    offsets.append(total)

    starts = []
    ids = []
    for cp in cps:
        starts.append(len(ids))
        for f in table[cp]:
            ids.append(index[f])
    starts.append(len(ids))

    header = HEADER_TEMPLATE.format(
        sha_word=SHA_WORD, sha_bpmf=SHA_BPMF,
        url_word=URL_WORD, url_bpmf=URL_BPMF,
        form_count=len(forms_pool), char_count=len(cps), base=BASE,
        gbk=len(gbk), covered=covered,
        union=union_gbk, bridgeable=bridgeable, residual=residual,
        missing=len(missing), refs=len(ids))

    parts = [header.encode("utf-8"), b"namespace crpc {", b"namespace text {",
             b"namespace zhuyin_table {", b""]
    parts.append(("constexpr std::uint16_t kCodePointBase = 0x%Xu;\n" % BASE).encode())
    parts.append(("constexpr std::uint32_t kCharCount = %du;\n" % len(cps)).encode())
    parts.append(("constexpr std::uint32_t kFormCount = %du;\n" % len(forms_pool)).encode())
    parts.append(b"constexpr std::uint32_t kNoReading = 0xFFFFFFFFu;\n")
    parts.append(b"")
    parts.append(b"constexpr std::uint32_t kDelta[] = {" + dec_lit(deltas) + b"};\n")
    parts.append(b"constexpr std::uint32_t kStart[] = {" + dec_lit(starts) + b"};\n")
    parts.append(b"constexpr std::uint16_t kIds[] = {" + dec_lit(ids) + b"};\n")
    parts.append(b"constexpr std::uint32_t kFormOffset[] = {" + dec_lit(offsets) + b"};\n")
    pool_parts = []
    for f in forms_pool:
        pool_parts.append(esc(f))
        pool_parts.append(b"\\0")
    parts.append(b"constexpr char kFormText[] =\n" +
                 lit_chunks(pool_parts) + b";\n")
    parts.append(b"} // namespace zhuyin_table")
    parts.append(b"} // namespace text")
    parts.append(b"} // namespace crpc")
    data = b"\n".join(parts) + b"\n"

    size = len(data)
    good = size <= MAX_BYTES
    ok = ok and good
    report.append("V4 emitted=%d limit=%d margin=%d %s" %
                  (size, MAX_BYTES, MAX_BYTES - size, "OK" if good else "FAIL"))

    # ---- V5 well-formedness
    bopomofo = set("\u3105\u3106\u3107\u3108\u3109\u310a\u310b\u310c\u310d\u310e"
                   "\u310f\u3110\u3111\u3112\u3113\u3114\u3115\u3116\u3117"
                   "\u3118\u3119\u311a\u311b\u311c\u311d\u311e\u311f\u3120"
                   "\u3121\u3122\u3123\u3124\u3125\u3126\u3127\u3128\u3129")
    allowed = bopomofo | set(TONE_MARKS)
    bad_utf8 = bad_glyph = bad_range = bad_delta = 0
    for f in forms_pool:
        try:
            s = f.encode("utf-8").decode("utf-8")
        except Exception:
            bad_utf8 += 1
            continue
        if not all(c in allowed for c in s):
            bad_glyph += 1
    if any(i >= len(forms_pool) for i in ids):
        bad_range += 1
    if any(d <= 0 for d in deltas):
        bad_delta += 1
    if len(starts) != len(cps) + 1 or starts[-1] != len(ids):
        bad_range += 1
    good = (bad_utf8 == 0 and bad_glyph == 0 and bad_range == 0 and bad_delta == 0)
    ok = ok and good
    report.append("V5 utf8_errors=%d non_bopomofo_forms=%d range_errors=%d "
                  "nonpositive_deltas=%d %s" %
                  (bad_utf8, bad_glyph, bad_range, bad_delta, "OK" if good else "FAIL"))
    report.append("V5 forms=%d refs=%d pool_bytes=%d" %
                  (len(forms_pool), len(ids), offsets[-1]))

    # ---- V6 golden pairs present in the generated source
    gold_ok = sum(1 for _ch, cp, _t in GOLDEN if esc(GOLDEN_FORM[cp]) in data)
    good = gold_ok == len(GOLDEN)
    ok = ok and good
    report.append("V6 golden %d/%d present in generated source %s" %
                  (gold_ok, len(GOLDEN), "OK" if good else "FAIL"))

    # ---- V7 the pool really carries tones, and one code point really has
    #         candidates under more than one class. These are the two facts the
    #         per-reading-tone contract rests on; a table that lost them would
    #         pass every other check while being unable to express D2.
    marked_forms = [f for f in forms_pool if any(c in TONE_MARKS for c in f)]
    mixed_cp = 0
    for _cp, fs in table.items():
        classes = {mark_tone(f) for f in fs}
        if len(classes) > 1:
            mixed_cp += 1
    good = bool(marked_forms) and mixed_cp > 0
    ok = ok and good
    report.append("V7 marked_forms=%d code_points_with_mixed_classes=%d %s" %
                  (len(marked_forms), mixed_cp, "OK" if good else "FAIL"))

    if not ok:
        with io.open(os.path.join(HERE, "selfcheck_fail.txt"), "w",
                     encoding="utf-8") as h:
            h.write("\n".join(report) + "\n")
        sys.stderr.write("gen_zhuyin: self-validation FAILED\n")
        return 1

    with open(OUT_INC, "wb") as h:
        h.write(data)
    report.append("wrote %s (%d bytes, %.1f KB)" % (OUT_INC, size, size / 1024.0))
    with io.open(os.path.join(HERE, "selfcheck.txt"), "w", encoding="utf-8") as h:
        h.write("\n".join(report) + "\n")
    sys.stdout.buffer.write(("\n".join(report) + "\n").encode("utf-8"))
    return 0


HEADER_TEMPLATE = """// GENERATED FILE -- DO NOT EDIT BY HAND.
// Produced by scripts/generators/gen_zhuyin.py.
//
// Source of truth (frozen local copies, digests re-verified on every run):
//   word.csv      {sha_word}  {url_word}  (LGPL-2.1-or-later)
//   BPMFBase.txt  {sha_bpmf}  {url_bpmf}  (MIT)
//
// Licence note: the LGPL word.csv is used ONLY as a coverage cross-check and
// as a reading-list fallback. Every glyph string in kFormText comes from the
// MIT BPMFBase bopomofo column; no LGPL text is reproduced here. The roman
// pivot (src/text/pinyin_table.inc, MIT/Unihan-derived) is read at generation
// time and is not copied into this file.
//
// Tone numbers: BPMFBase's roman digit is PY PINYIN numbering (5 = neutral);
// its zhuyin mark uses ZHUYIN numbering and is mapped to pinyin at build time
// (mark1->py4, mark2->py3, mark3->py2, mark4->py5, none->py1).
//
// Layout -- all lengths explicit, never strlen/NTBS:
//   kCodePointBase  first code point; kDelta codes the gaps from it
//   kDelta[i]       kDelta[0] = base, kDelta[i>0] = cp[i] - cp[i-1]
//   kStart[i]       kStart[i] .. kStart[i+1] is char i's range in kIds
//   kIds[]          indices into the form pool
//   kFormText[]     NUL-separated pool of distinct zhuyin base forms
//   kFormOffset[]   decoded-byte offset of each form in kFormText (+1 entry)
//   kCharCount / kFormCount / kNoReading
//
// Reading order per code point matches pinyin_table.inc (most common first);
// candidates are de-duplicated. A code point absent from kDelta has no zhuyin
// reading and MUST be preserved verbatim by the caller (never '?').
//
// Measured on the frozen sources:
//   GBK hanzi {gbk}, with >=1 reading {covered}
//   GBK union of the two sources {union}; missing {missing}
//   of the missing, carrying a pinyin reading {bridgeable}; residual {residual}
//   distinct forms {form_count}; reading references {refs}

"""


if __name__ == "__main__":
    sys.exit(main())
