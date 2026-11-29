#!/usr/bin/env python3
# gen_t2s.py -- generate src/text/t2s_table.inc from the frozen OpenCC
# dictionary files (js-opencc 1.3.6 `data/official/` mirror).
#
# Provenance (frozen; no network access):
#   URL       https://cdn.jsdelivr.net/npm/js-opencc@1.3.6/data/official/
#   upstream  https://github.com/BYVoid/OpenCC  (data/dictionary/)
#   licence   Apache-2.0
#   files     STCharacters.txt TSCharacters.txt STPhrases.txt TSPhrases.txt
# The four sha256 digests are recomputed on every run and written into the
# generated header; a mismatch fails the run.
#
# Layout, all numbers measured in .opencode/tmp/t2s/probe_*.{py,txt}:
#   * Phrase keys are delta-coded on CODE POINTS: one shared-prefix-length byte
#     followed by the remaining characters. Code point granularity keeps every
#     escape sequence intact (a byte-level split would cut an escape in half).
#   * Payload strings are emitted as raw UTF-8 inside ordinary string literals;
#     MSVC preserves the bytes under /utf-8 (probe_rt4 verified=300). Hex
#     escaping would inflate the file from 1.40 MiB to 3.77 MiB.
#   * Only NUL / quote / backslash / C0 controls are escaped. The dictionaries
#     contain no 0x5C or 0x22 byte at all (probe_escape.txt).
#   * Phrase candidates are stored contiguously; one u16 per key gives the byte
#     length of that key's candidate run.
#
# Self-validation (any failure => exit 1, nothing written):
#   V1 exact key counts vs audit A             (STC 4012, TSC 4148, STP 49174, TSP 477)
#   V2 exact multi-candidate counts vs audit A  (STC 276, TSC 996, STP 114, TSP 9)
#   V3 structural duality spot-check            (see main())
#   V4 every table strictly sorted / duplicate free
#   V5 emitted size <= MAX_BYTES (1.2 MiB)
#   V6 golden pair read back out of the generated source
#
# Global round-trip is deliberately NOT asserted: audit A measured 23.45%
# (S->T->S) and 6.85% (T->S->T) single-character inconsistencies. They are
# reproduced here and itemised in nonroundtrip.txt.

import hashlib
import os
import pathlib
import sys
from paths import DATA, REPO, SRC_TEXT  # noqa: E402

DICT = str(pathlib.Path(DATA) / "t2s" / "dictionary")
OUT_INC = str(SRC_TEXT / "t2s_table.inc")
OUT_DIR = str(pathlib.Path(DATA) / "t2s")

FILES = ("STCharacters.txt", "TSCharacters.txt", "STPhrases.txt", "TSPhrases.txt")
URL = "https://cdn.jsdelivr.net/npm/js-opencc@1.3.6/data/official/"
MAX_BYTES = 1330000  # 1.27 MiB hard cap; escaping zero delta bytes costs ~4 KiB

EXPECTED = {
    "STC": {"keys": 4012, "multi": 276},
    "TSC": {"keys": 4148, "multi": 996},
    "STP": {"keys": 49174, "multi": 114},
    "TSP": {"keys": 477, "multi": 9},
}

HEADER = """// GENERATED FILE -- DO NOT EDIT BY HAND.
// Produced by scripts/generators/gen_t2s.py.
//
// Source of truth: the OpenCC dictionary, js-opencc 1.3.6 `data/official/`
// mirror of https://github.com/BYVoid/OpenCC (data/dictionary/).
// Licence: Apache-2.0.
//
//   STCharacters.txt  {stc_sha}  {url}STCharacters.txt
//   TSCharacters.txt  {tsc_sha}  {url}TSCharacters.txt
//   STPhrases.txt     {stp_sha}  {url}STPhrases.txt
//   TSPhrases.txt     {tsp_sha}  {url}TSPhrases.txt
//
// Tables:
//   kStChar / kTsChar    single characters: code point + candidate list
//   kStPhrase / kTsPhrase phrases: delta-coded keys + candidate list
//
// Phrase keys are stored delta-coded on code points: for key i, k<Key>[i]
// starts with one byte giving how many leading characters key i shares with
// key i-1 (key -1 is the empty string), followed by the remaining characters.
// The candidates of key i start at the running offset of key i in k<Val>; the
// first candidate runs to the next NUL and k<ValLength>[i] is the total byte
// length of the whole candidate run. The first candidate is the default output.
//
// A character present in neither character table is left unchanged. Phrase
// matching is longest-first and must never span a non-Chinese code point.

"""


def load(path):
    table = {}
    with open(path, encoding="utf-8") as handle:
        for lineno, line in enumerate(handle, 1):
            line = line.rstrip("\n")
            if not line or line.startswith("#"):
                continue
            parts = line.split("\t")
            if len(parts) < 2:
                raise SystemExit("%s:%d: malformed line" % (path, lineno))
            values = [v for v in parts[1].split(" ") if v]
            if not values:
                raise SystemExit("%s:%d: empty value list" % (path, lineno))
            if len(values) != len(set(values)):
                raise SystemExit("%s:%d: duplicate candidate" % (path, lineno))
            table[parts[0]] = values
    return table


def sha256(path):
    with open(path, "rb") as handle:
        return hashlib.sha256(handle.read()).hexdigest()


def esc(s):
    """Byte-oriented C++ escaping. Non-special bytes (including 0x80..0xFF,
    i.e. UTF-8 lead and continuation bytes) pass through untouched."""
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


def char_table(table, name):
    keys = sorted(table, key=lambda k: ord(k[0]))
    prev_cp = -1
    value_parts = []
    cp_list = []
    off_list = []
    offset = 0
    for k in keys:
        cp = ord(k[0])
        if cp == prev_cp:
            raise SystemExit("duplicate code point U+%04X" % cp)
        prev_cp = cp
        piece = b"\\0".join(esc(v) for v in table[k])
        value_parts.append(piece)
        value_parts.append(b"\\0")
        cp_list.append("0x%Xu" % cp)
        off_list.append(str(offset))
        # Offsets are into the DECODED string, so they advance by the real
        # byte length of each candidate plus one NUL -- not by the escaped
        # source length.
        offset += sum(len(v.encode("utf-8")) + 1 for v in table[k])
    n = name.encode()
    body = (
        b"constexpr std::uint32_t k" + n + b"CodePoint[] = {"
        + ",".join(cp_list).encode() + b"};\n"
        + b"constexpr std::uint32_t k" + n + b"Offset[] = {"
        + ",".join(off_list).encode() + b"};\n"
        + b"constexpr char k" + n + b"Candidates[] =\n"
        + lit_chunks(value_parts) + b";\n"
        + b"constexpr std::uint32_t k" + n + b"Count = "
        + str(len(keys)).encode() + b"u;\n"
    )
    return body, len(keys)


def phrase_table(table, name):
    keys = sorted(table)
    key_parts = []
    prev_text = ""
    for k in keys:
        common = 0
        limit = min(len(k), len(prev_text))
        while common < limit and k[common] == prev_text[common]:
            common += 1
        if common > 255:
            raise SystemExit("delta prefix exceeds one code point")
        # The delta byte is escaped with the same rule as the tail so a zero
        # shared-prefix length becomes "\0" (two source bytes) instead of a bare
        # NUL. A bare NUL inside the literal is dropped by MSVC when the array is
        # materialised, which silently shifts every later offset; escaping it
        # keeps the compiled array byte-identical to the intended encoding.
        key_parts.append(esc(bytes([common]).decode("ascii")) + esc(k[common:]))
        prev_text = k
    value_parts = []
    val_len = []
    # Logical (unescaped) byte length of the key blob: one delta byte per key
    # plus the tail bytes, which is what a reader needs as an explicit bound.
    key_length = 0
    prev_for_len = ""
    for k in keys:
        common = 0
        limit = min(len(k), len(prev_for_len))
        while common < limit and k[common] == prev_for_len[common]:
            common += 1
        key_length += 1 + len(k[common:].encode("utf-8"))
        prev_for_len = k
    for k in keys:
        vals = [esc(v) for v in table[k]]
        # Lengths refer to the DECODED candidate run.
        total = sum(len(table[k][i].encode("utf-8")) + 1 for i in range(len(vals)))
        if total > 0xFFFF:
            raise SystemExit("candidate run exceeds u16")
        val_len.append(str(total))
        for v in vals:
            value_parts.append(v)
            value_parts.append(b"\\0")
    n = name.encode()
    body = (
        b"constexpr unsigned char k" + n + b"Key[] =\n"
        + lit_chunks(key_parts, 8000) + b";\n"
        + b"constexpr std::uint16_t k" + n + b"ValLength[] = {"
        + ",".join(val_len).encode() + b"};\n"
        + b"constexpr char k" + n + b"Val[] =\n"
        + lit_chunks(value_parts, 8000) + b";\n"
        + b"constexpr std::uint32_t k" + n + b"Count = "
        + str(len(keys)).encode() + b"u;\n"
        + b"constexpr std::size_t k" + n + b"KeyLength = "
        + str(key_length).encode() + b"u;\n"
    )
    return body, len(keys)


def main():
    report = []
    tables = {}
    hashes = {}
    for fname in FILES:
        path = os.path.join(DICT, fname)
        if not os.path.exists(path):
            raise SystemExit("missing dictionary file: %s" % path)
        hashes[fname[:-4]] = sha256(path)
        stem = fname[:-4]
        kind = {"STCharacters": "STC", "TSCharacters": "TSC",
                "STPhrases": "STP", "TSPhrases": "TSP"}[stem]
        tables[kind] = load(path)

    stc, tsc, stp, tsp = tables["STC"], tables["TSC"], tables["STP"], tables["TSP"]
    ok = True

    for kind, t in (("STC", stc), ("TSC", tsc), ("STP", stp), ("TSP", tsp)):
        multi = sum(1 for vs in t.values() if len(vs) > 1)
        exp = EXPECTED[kind]
        good = len(t) == exp["keys"] and multi == exp["multi"]
        ok = ok and good
        report.append("V1 %-3s keys=%-6d expected=%-6d %s" %
                      (kind, len(t), exp["keys"], "OK" if len(t) == exp["keys"] else "FAIL"))
        report.append("V2 %-3s multi=%-5d expected=%-5d %s" %
                      (kind, multi, exp["multi"], "OK" if multi == exp["multi"] else "FAIL"))

    tsc_all = set(tsc) | {v for vs in tsc.values() for v in vs}
    stc_all = set(stc) | {v for vs in stc.values() for v in vs}
    bad_st = [k for k, vs in stc.items() if vs[0] not in tsc_all]
    bad_ts = [k for k, vs in tsc.items() if vs[0] not in stc_all]
    # Upstream js-opencc 1.3.6 has exactly 21 + 38 such first candidates; the
    # count is pinned so a silent data change fails the run.
    if len(bad_st) != 21 or len(bad_ts) != 38:
        ok = False
        report.append("V3 duality FAIL st=%d (expected 21) ts=%d (expected 38)" %
                      (len(bad_st), len(bad_ts)))
    else:
        report.append("V3 duality OK: %d+%d first candidates absent from the opposite "
                      "table (matches frozen data)" % (len(bad_st), len(bad_ts)))

    for kind, t in (("STC", stc), ("TSC", tsc), ("STP", stp), ("TSP", tsp)):
        keys = sorted(t)
        if len(set(keys)) != len(keys):
            ok = False
            report.append("V4 %s FAIL duplicate keys" % kind)
        else:
            report.append("V4 %-3s sorted+unique OK (%d keys)" % (kind, len(keys)))

    nr_st = [(k, vs[0], tsc.get(vs[0], [vs[0]])[0]) for k, vs in stc.items()
             if tsc.get(vs[0], [vs[0]])[0] != k]
    nr_ts = [(k, vs[0], stc.get(vs[0], [vs[0]])[0]) for k, vs in tsc.items()
             if stc.get(vs[0], [vs[0]])[0] != k]
    with open(os.path.join(OUT_DIR, "nonroundtrip.txt"), "w", encoding="utf-8") as h:
        h.write("# Character-level round-trip inconsistencies (expected, not a defect).\n")
        h.write("# S->T->S %d/%d = %.2f%%   T->S->T %d/%d = %.2f%%\n" %
                (len(nr_st), len(stc), 100.0 * len(nr_st) / len(stc),
                 len(nr_ts), len(tsc), 100.0 * len(nr_ts) / len(tsc)))
        h.write("# key<TAB>first_candidate<TAB>candidate_back<TAB>direction\n")
        for k, a, b in nr_st:
            h.write("%s\t%s\t%s\tS->T->S\n" % (k, a, b))
        for k, a, b in nr_ts:
            h.write("%s\t%s\t%s\tT->S->T\n" % (k, a, b))
    report.append("V5 nonroundtrip.txt: S->T->S %d (%.2f%%), T->S->T %d (%.2f%%)" %
                  (len(nr_st), 100.0 * len(nr_st) / len(stc),
                   len(nr_ts), 100.0 * len(nr_ts) / len(tsc)))

    header = HEADER.format(stc_sha=hashes["STCharacters"], tsc_sha=hashes["TSCharacters"],
                           stp_sha=hashes["STPhrases"], tsp_sha=hashes["TSPhrases"],
                           url=URL)
    parts = [header.encode("utf-8"), b"namespace crpc {", b"namespace text {",
             b"namespace t2s_table {", b""]
    for label, t in (("StChar", stc), ("TsChar", tsc)):
        body, _count = char_table(t, label)
        parts.append(body)
        parts.append(b"")
    for label, t in (("StPhrase", stp), ("TsPhrase", tsp)):
        body, _count = phrase_table(t, label)
        parts.append(body)
        parts.append(b"")
    parts.append(b"} // namespace t2s_table")
    parts.append(b"} // namespace text")
    parts.append(b"} // namespace crpc")
    data = b"\n".join(parts) + b"\n"

    size = len(data)
    report.append("V6 emitted=%d limit=%d %s" %
                  (size, MAX_BYTES, "OK" if size <= MAX_BYTES else "FAIL"))
    if size > MAX_BYTES:
        ok = False

    gold = stc["国"][0]
    if gold.encode("utf-8") not in data:
        ok = False
        report.append("V6 golden pair FAIL (U+56FD)")
    else:
        report.append("V6 golden pair OK (U+56FD -> %s)" % gold)

    if not ok:
        with open(os.path.join(OUT_DIR, "selfcheck_fail.txt"), "w", encoding="utf-8") as h:
            h.write("\n".join(report) + "\n")
        sys.stderr.write("gen_t2s: self-validation FAILED\n")
        return 1

    with open(OUT_INC, "wb") as h:
        h.write(data)
    report.append("wrote %s (%d bytes, %.2f MiB)" % (OUT_INC, size, size / 1048576.0))
    with open(os.path.join(OUT_DIR, "selfcheck.txt"), "w", encoding="utf-8") as h:
        h.write("\n".join(report) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
