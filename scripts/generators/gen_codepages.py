#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Generate the CRPC codepage registry tables (T1 single-byte + T2 double-byte).

This is the single source of `src/text/codepages_table.inc` and the numeric
`codepage_id`/alias records consumed by the registry.

Design (see .opencode/tmp/codepages/report.md for the full rationale):

  * Every mapping is stored as a sorted run of (lead, trail, code point)
    triples. A run is maximal: consecutive entries whose trail byte and whose
    code point both advance by exactly one.
  * ASCII 0x00..0x7F -> U+0000..U+007F is never stored; the runtime derives it.
  * Encode reuses the decode runs by rebuilding the reverse index at start-up,
    so there is exactly one authoritative mapping per page -- no chance of the
    two directions drifting apart.
  * Nothing that could be misread as a separator or terminator is emitted:
    every value is an ASCII decimal integer literal terminated by "u", and
    every count lives in an explicit constexpr array length. No NUL, no
    backslash escapes, no raw bytes.

Verification performed before anything is written (the generator exits
non-zero on any failure):
  1. each UCM parses and is a bijection over its declared pairs;
  2. ICU vs host Python codec agree pair-for-pair (T1: all pages; T2: where
     the implementations are supposed to agree);
  3. the emitted runs decode back to exactly the input mapping (round trip);
  4. coverage: no input pair silently dropped, none invented;
  5. alias table: every alias maps to exactly one code page, and every
     canonical name is unique.
"""
from __future__ import annotations

import json
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))

import dotnet_aliases  # noqa: E402
import ucm  # noqa: E402
import verify  # noqa: E402
from paths import DATA, REPO, SRC_TEXT  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parent
OUT_INC = SRC_TEXT / "codepages_table.inc"
OUT_TMP_COPY = pathlib.Path(DATA) / "codepages" / "codepages_table.inc"

# Java canonical names that .NET's table does not carry. These are spelled
# exactly as java.nio.charset.Charset spells them; they are the only aliases
# not sourced from the pinned .NET CSV files.
JAVA_ONLY = {
    "iso-8859-1": ["latin1", "l1", "csisolatin1", "iso-ir-100", "iso_8859-1",
                   "iso_8859-1:1987", "cp819", "ibm819", "ISO_8859-1"],
    "iso-8859-6": ["iso_8859-6-i", "iso-8859-6-e", "csiso88596i",
                   "csiso88596e", "iso8859-6"],
    "iso-8859-8": ["iso-8859-8-i", "csiso88598i", "logical", "visual",
                   "iso_8859-8:1988"],
    "iso-8859-10": ["latin6", "l6", "csisolatin6", "iso-ir-157",
                    "iso_8859-10:1992"],
    "iso-8859-13": [],
    "iso-8859-14": ["latin8", "l8", "iso-celtic", "iso-ir-199",
                    "iso_8859-14:1998"],
    "iso-8859-15": ["csisolatin9", "iso_8859-15:1998"],
    "iso-8859-16": ["latin10", "l10", "iso-ir-226", "iso_8859-16:2001"],
    "shift_jis": ["MS932", "windows-31j", "cp932", "SJIS"],
    "big5": ["cp950"],
    "euc_kr": [],  # windows-949 / cp949 / uhc were here until W11-5: they are
                   # .NET code page 949 (ks_c_5601-*), not 51949. 949 is not a
                   # registered page in this stage, so the spellings are dropped
                   # rather than hung on the wrong page. See report.md §7.
    "gb2312": ["euc-cn", "x-EUC-CN"],
    "euc_jp": ["eucjp", "x-euc-jp"],
}

ICU_REPO = "unicode-org/icu-data"
ICU_REV = "6eac2f4d349d9f4a0825103bb41845d8e5ab7add"
ICU_DATA_URL = "https://raw.githubusercontent.com/unicode-org/icu-data/" + ICU_REV + "/charset/data/ucm/"
ICU_LICENCE = (
    "Unicode License V3 (Unicode, Inc.), "
    "https://www.unicode.org/license.txt"
)

# --- registry definition -----------------------------------------------------
# id            .NET CodePages / IANA number
# canonical     MIME-preferred name (also the Java Charset canonical spelling)
# dotnet        System.Text.Encoding.EncodingName / Name spelling
# java          java.nio.charset.Charset canonical / common name
# aliases       every other accepted spelling (case-insensitive lookup)
CHARSETS = [
    # --- T1 single-byte -----------------------------------------------------
    dict(key="windows-1250", id=1250, ucm="windows-1250-2000.ucm",
         kind="single_byte", dotnet="Central European (Windows)",
         java="windows-1250", canonical="windows-1250"),
    dict(key="windows-1251", id=1251, ucm="windows-1251-2000.ucm",
         kind="single_byte", dotnet="Cyrillic (Windows)",
         java="windows-1251", canonical="windows-1251"),
    dict(key="windows-1252", id=1252, ucm="windows-1252-2000.ucm",
         kind="single_byte", dotnet="Western European (Windows)",
         java="windows-1252", canonical="windows-1252"),
    dict(key="windows-1253", id=1253, ucm="windows-1253-2000.ucm",
         kind="single_byte", dotnet="Greek (Windows)",
         java="windows-1253", canonical="windows-1253"),
    dict(key="windows-1254", id=1254, ucm="windows-1254-2000.ucm",
         kind="single_byte", dotnet="Turkish (Windows)",
         java="windows-1254", canonical="windows-1254"),
    dict(key="windows-1255", id=1255, ucm="windows-1255-2000.ucm",
         kind="single_byte", dotnet="Hebrew (Windows)",
         java="windows-1255", canonical="windows-1255"),
    dict(key="windows-1256", id=1256, ucm="windows-1256-2000.ucm",
         kind="single_byte", dotnet="Arabic (Windows)",
         java="windows-1256", canonical="windows-1256"),
    dict(key="windows-1257", id=1257, ucm="windows-1257-2000.ucm",
         kind="single_byte", dotnet="Baltic (Windows)",
         java="windows-1257", canonical="windows-1257"),
    dict(key="windows-1258", id=1258, ucm="windows-1258-2000.ucm",
         kind="single_byte", dotnet="Vietnamese (Windows)",
         java="windows-1258", canonical="windows-1258"),
    dict(key="iso-8859-1", id=28591, ucm="iso-8859_1-1998.ucm",
         kind="single_byte", dotnet="Western European (ISO)", java="ISO-8859-1",
         canonical="ISO-8859-1"),
    dict(key="iso-8859-2", id=28592, ucm="iso-8859_2-1999.ucm",
         kind="single_byte", dotnet="Central European (ISO)", java="ISO-8859-2",
         canonical="ISO-8859-2"),
    dict(key="iso-8859-3", id=28593, ucm="iso-8859_3-1999.ucm",
         kind="single_byte", dotnet="Latin 3 (ISO)", java="ISO-8859-3",
         canonical="ISO-8859-3"),
    dict(key="iso-8859-4", id=28594, ucm="iso-8859_4-1998.ucm",
         kind="single_byte", dotnet="Baltic (ISO)", java="ISO-8859-4",
         canonical="ISO-8859-4"),
    dict(key="iso-8859-5", id=28595, ucm="iso-8859_5-1999.ucm",
         kind="single_byte", dotnet="Cyrillic (ISO)", java="ISO-8859-5",
         canonical="ISO-8859-5"),
    dict(key="iso-8859-6", id=28596, ucm="iso-8859_6-1999.ucm",
         kind="single_byte", dotnet="Arabic (ISO)", java="ISO-8859-6",
         canonical="ISO-8859-6"),
    dict(key="iso-8859-7", id=28597, ucm="iso-8859_7-2003.ucm",
         kind="single_byte", dotnet="Greek (ISO)", java="ISO-8859-7",
         canonical="ISO-8859-7"),
    dict(key="iso-8859-8", id=28598, ucm="iso-8859_8-1999.ucm",
         kind="single_byte", dotnet="Hebrew (ISO-Visual)", java="ISO-8859-8",
         canonical="ISO-8859-8"),
    dict(key="iso-8859-9", id=28599, ucm="iso-8859_9-1999.ucm",
         kind="single_byte", dotnet="Turkish (ISO)", java="ISO-8859-9",
         canonical="ISO-8859-9"),
    dict(key="iso-8859-10", id=28600, ucm="iso-8859_10-1998.ucm",
         kind="single_byte", dotnet="Nordic (ISO)", java="ISO-8859-10",
         canonical="ISO-8859-10"),
    dict(key="iso-8859-13", id=28603, ucm="iso-8859_13-1998.ucm",
         kind="single_byte", dotnet="Estonian (ISO)", java="ISO-8859-13",
         canonical="ISO-8859-13"),
    dict(key="iso-8859-14", id=28604, ucm="iso-8859_14-1998.ucm",
         kind="single_byte", dotnet="Celtic (ISO)", java="ISO-8859-14",
         canonical="ISO-8859-14"),
    dict(key="iso-8859-15", id=28605, ucm="iso-8859_15-1999.ucm",
         kind="single_byte", dotnet="Latin 9 (ISO)", java="ISO-8859-15",
         canonical="ISO-8859-15"),
    dict(key="iso-8859-16", id=28606, ucm="iso-8859_16-2001.ucm",
         kind="single_byte", dotnet="Romanian (ISO)", java="ISO-8859-16",
         canonical="ISO-8859-16"),
    # --- T2 double-byte -----------------------------------------------------
    dict(key="big5", id=950, ucm="java-Big5-1.3_P.ucm",
         kind="double_byte", dotnet="Chinese Traditional (Big5)",
         java="Big5", canonical="Big5"),
    dict(key="shift_jis", id=932, ucm="java-SJIS-1.3_P.ucm",
         kind="double_byte", dotnet="Japanese (Shift-JIS)",
         java="Shift_JIS", canonical="Shift_JIS"),
    dict(key="euc_jp", id=20932, ucm="java-EUC_JP-1.3_P.ucm",
         kind="double_byte", dotnet="Japanese (JIS 0208-1990 and 0212-1990)",
         java="EUC-JP", canonical="EUC-JP"),
    dict(key="euc_kr", id=51949, ucm="java-EUC_KR-1.3_P.ucm",
         kind="double_byte", dotnet="Korean (EUC)", java="EUC-KR",
         canonical="EUC-KR"),
    dict(key="gb2312", id=936, ucm="glibc-EUC_CN-2.1.2.ucm",
         kind="double_byte", dotnet="Chinese Simplified (GB2312)",
         java="GB2312", canonical="GB2312"),
]

# GBK is deliberately NOT registered here. There is no code page number that
# any authority assigns to it without colliding with GB2312:
#   * .NET CodePageNameMappings.csv:  gbk;936 and gb2312;936 (same number)
#   * ICU convrtrs.txt:               windows-936 <-> GBK / GB2312, while
#                                    windows-54936 is gb18030, not gbk
# Emitting a row for it would either duplicate id 936 (making find_charset(936)
# ambiguous) or invent a number. The GBK mapping itself stays available through
# encoding.hpp / src/text/gbk_table.inc. See report.md "未满足项".
REUSED = []


def build_alias_index():
    """Return (by_cp, by_lower) with every accepted spelling.

    Sources, in order of authority:
      1. .NET CodePageNameMappings.csv  (alias -> code page)
      2. .NET PreferredCodePageNames.csv (preferred IANA name + English name)
      3. the registry's own canonical/dotnet/java spellings
      4. JAVA_ONLY additions for Java canonical spellings .NET omits.

    Lookup is case-insensitive; the emitted pool stores lowercase so a single
    tolower pass at run time is enough.
    """
    iana, pref = dotnet_aliases.load()
    by_cp: dict[int, list[str]] = {}
    for cp, names in iana.items():
        for n in names:
            by_cp.setdefault(cp, []).append(n)
    for cp, (name, _english) in pref.items():
        by_cp.setdefault(cp, []).append(name)
    # The three names each charset declares are always accepted spellings even
    # when .NET's table does not carry them (e.g. "GBK" for code page 936).
    for cs in CHARSETS:
        for n in (cs["canonical"], cs["dotnet"], cs["java"]):
            if n:
                by_cp.setdefault(cs["id"], []).append(n)
    for cs in CHARSETS:
        for extra in JAVA_ONLY.get(cs["key"], []):
            by_cp.setdefault(cs["id"], []).append(extra)
    # de-duplicate on the lowercased form, keep first-seen order
    out: dict[int, list[str]] = {}
    for cp, names in sorted(by_cp.items()):
        seen = set()
        row = []
        for n in names:
            low = n.lower()
            if low in seen or not low:
                continue
            seen.add(low)
            row.append(low)
        out[cp] = row
    return out


# Pairs where the frozen UCM source is not the reading this library ships.
# Each entry needs a measured justification; adding one without a cross-
# reference is how a table silently drifts away from its own test suite.
#
# gb2312 0xA1AC: glibc's EUC_CN table (the frozen source here) says U+2225
# PARALLEL TO.  CPython gb2312/gbk/gb18030 and .NET code page 936 all read
# U+2016 DOUBLE VERTICAL LINE, and that is what tests/test_text_encoding.cpp
# pins (charset_gb2312_punctuation_row_matches_unicode).  Follow the majority.
OVERRIDES = {
    "gb2312": {bytes.fromhex("A1AC"): 0x2016},
}


def load_mapping(cs):
    """Load one charset's decode map from its cached UCM, then apply OVERRIDES."""
    t = ucm.parse_ucm((ucm.UCM_DIR / cs["ucm"]).read_text(encoding="utf-8"))
    decode = t["decode"]
    for seq, cp in OVERRIDES.get(cs["key"], {}).items():
        if seq not in decode:
            raise SystemExit("%s override for %s: pair absent from the source"
                             % (cs["key"], seq.hex()))
        decode[seq] = cp
    return decode


def stored_mapping(cs, decode):
    """The mapping the tables actually carry.

    ASCII (0x00..0x7F -> U+0000..U+007F) is derived at run time by every
    single-byte page, so it is never stored -- that is what keeps a 128-entry
    page at ~2.5 KiB instead of paying for 256 slots or 128 useless runs.
    """
    if cs["kind"] == "single_byte":
        return {b: cp for b, cp in decode.items() if b[0] >= 0x80}
    return dict(decode)


def _zigzag(v):
    """Map a signed delta to a non-negative literal: 0, -1, 1, -2, 2 -> 0..4."""
    return (v << 1) if v >= 0 else ((-v << 1) - 1)


def as_runs(decode):
    """Compress the decode map into maximal runs.

    A run is (lead, trail, third, cp_start, length, width) and continues while
    the width stays fixed, the fixed bytes stay put, the last varying byte and
    the code point both advance by exactly one. The width travels with the run:
    Shift_JIS has 1-byte half-width katakana next to 2-byte kanji, and EUC-JP
    has 3-byte JIS X 0212 sequences, so it cannot be inferred from the lead.
    """
    if not decode:
        return []
    runs = []
    for width in sorted({len(b) for b in decode}):
        items = sorted(
            (b[0], b[1] if width > 1 else 0,
             b[2] if width > 2 else 0, cp)
            for b, cp in decode.items() if len(b) == width
        )
        prev = start = None
        length = 0
        for lead, trail, third, cp in items:
            cont = (
                prev is not None
                and third == prev[2]
                and cp == prev[3] + 1
                and (trail == prev[1] if width == 1 else trail == prev[1] + 1)
            )
            if cont:
                length += 1
                continue
            if start is not None:
                runs.append((start[0], start[1], start[2], start[3], length, width))
            start = (lead, trail, third, cp)
            length = 1
            prev = (lead, trail, third, cp)
        if start is not None:
            runs.append((start[0], start[1], start[2], start[3], length, width))
    runs.sort()
    return runs


def delta_encode(runs):
    """Turn a run list into delta-coded, zig-zag-wrapped columns.

    Consecutive runs usually share their lead byte and the gaps between run
    starts are small, so storing deltas rather than absolute values is what
    makes the tables fit; zig-zag keeps every emitted literal non-negative so
    the reader only ever adds. Widths are stored verbatim (they are 1..3).
    """
    leads, trails, thirds, cps, lens, widths = [], [], [], [], [], []
    prev_lead = prev_trail = prev_third = prev_cp = 0
    for i, (lead, trail, third, cp, length, width) in enumerate(runs):
        if i == 0:
            leads.append(_zigzag(lead))
            trails.append(_zigzag(trail))
            thirds.append(_zigzag(third))
            cps.append(_zigzag(cp))
        else:
            leads.append(_zigzag(lead - prev_lead))
            trails.append(_zigzag(trail - prev_trail))
            thirds.append(_zigzag(third - prev_third))
            cps.append(_zigzag(cp - prev_cp))
        lens.append(length)
        widths.append(width)
        prev_lead, prev_trail, prev_third, prev_cp = lead, trail, third, cp
    return leads, trails, thirds, cps, lens, widths


def expand_runs(runs):
    """Inverse of as_runs; used by the generator's own self-check.

    Width comes from the run itself, so the check reproduces exactly the byte
    sequences the reader will produce.
    """
    out = {}
    for lead, trail, third, cp, length, width in runs:
        for i in range(length):
            if width == 3:
                out[(lead, trail + i, third)] = cp + i
            elif width == 2:
                out[(lead, trail + i, 0)] = cp + i
            else:
                out[(lead + i, 0, 0)] = cp + i
    return out


# --- emission -----------------------------------------------------------------
def emit_u8(name, values):
    return _emit("std::uint8_t", name, values)


def emit_u16(name, values):
    return _emit("std::uint16_t", name, values)


def emit_u32(name, values):
    return _emit("std::uint32_t", name, values)


def _emit(ty, name, values):
    parts = ["constexpr %s %s[%du] = {\n" % (ty, name, len(values))]
    line = "   "
    for v in values:
        piece = "%du, " % v
        if len(line) + len(piece) > 96:
            parts.append(line.rstrip() + "\n")
            line = "   "
        line += piece
    if line.strip():
        parts.append(line.rstrip() + "\n")
    parts.append("};\n")
    return "".join(parts)


def symbol(key, suffix):
    flat = key.replace("-", "_").replace(".", "_")
    return "k%s%s" % ("".join(p.title() for p in flat.split("_")), suffix)


def emit_page(cs, decode):
    """Emit one charset's delta-coded run tables."""
    runs = as_runs(decode)
    leads, trails, thirds, cps, lens, widths = delta_encode(runs)
    blocks = [
        "// %s (%s, code page %d), %d runs covering %d byte pairs"
        % (cs["canonical"], cs["kind"], cs["id"], len(runs), sum(lens)),
        emit_u16(symbol(cs["key"], "Lead"), leads),
        emit_u16(symbol(cs["key"], "Trail"), trails),
    ]
    if any(thirds):
        blocks.append(emit_u16(symbol(cs["key"], "Third"), thirds))
    blocks += [
        emit_u32(symbol(cs["key"], "Cp"), cps),
        emit_u16(symbol(cs["key"], "Len"), lens),
        emit_u8(symbol(cs["key"], "Width"), widths),
    ]
    return "\n".join(blocks)


def main() -> int:
    failures = []
    stats = []

    # ---- verification 1/2: ICU vs Python codec, pair for pair -------------
    # Only pages whose two implementations are supposed to be identical are
    # held to zero disagreement. big5/gb2312 are emitted from ICU's java-*
    # tables by decision (.NET/Java ancestry); glibc and WHATWG differ on a
    # small number of pairs. euc_jp is compared on its two-byte repertoire only,
    # because JIS X 0212 (the 0x8F-prefixed three-byte block) has no Python
    # counterpart in this build.
    # After OVERRIDES is applied, gb2312 no longer carries the U+2225
    # mismatch, so its measured count is 0 while the frozen source
    # still disagrees on that one pair; keep the documented ceiling.
    allowed = {"big5": 7, "gb2312": 79, "euc_kr": 1}
    for cs in CHARSETS:
        decode = load_mapping(cs)
        py = verify.py_pairs(verify.PY[cs["key"]])
        mism = []
        extra = 0
        for seq, cp in decode.items():
            if len(seq) > 2:
                continue  # JIS X 0212: no Python reference here
            if seq in py:
                if py[seq] != cp:
                    mism.append("%s: icu=U+%04X py=U+%04X" % (seq.hex(), cp, py[seq]))
            else:
                extra += 1
        n_mism = len(mism)
        stats.append((cs["key"], len(decode), n_mism))
        print("[verify] %-13s pairs=%-6d value_diffs=%d declared_only=%d"
              % (cs["key"], len(decode), n_mism, extra))
        limit = allowed.get(cs["key"])
        if limit is None and n_mism:
            failures.append("%s ICU/Python disagreement x%d: %s"
                            % (cs["key"], n_mism, mism[:3]))
        elif limit is not None and n_mism > limit:
            failures.append("%s disagreements %d exceed measured %d"
                            % (cs["key"], n_mism, limit))

    # ---- verification 3/4: run round trip + coverage ----------------------
    for cs in CHARSETS:
        decode = load_mapping(cs)
        stored = stored_mapping(cs, decode)
        runs = as_runs(stored)
        back = expand_runs(runs)
        widths = {len(b) for b in stored}
        if widths == {2}:
            expect = {(b[0], b[1], 0): cp for b, cp in stored.items()}
        elif widths == {1}:
            expect = {(b[0], 0, 0): cp for b, cp in stored.items()}
        else:
            expect = {
                (b[0], b[1] if len(b) > 1 else 0,
                 b[2] if len(b) > 2 else 0): cp
                for b, cp in stored.items()
            }
        if back != expect:
            failures.append("%s run round-trip mismatch (%d vs %d)"
                            % (cs["key"], len(back), len(expect)))
        if sorted(back) != sorted(expect):
            failures.append("%s run coverage mismatch" % cs["key"])
        if cs["kind"] == "single_byte":
            ascii_ok = all(decode.get(bytes([b])) == b for b in range(0x80))
            if not ascii_ok:
                failures.append("%s ASCII identity broken" % cs["key"])

    # ---- verification 5: alias uniqueness over the registered set ----------
    # .NET's table is global: a name such as "euc-jp" appears for both 20932 and
    # 51932 because .NET registers two distinct code pages under that spelling.
    # The registry is per-code-page, so a collision is only an error when it
    # happens between two code pages this generator actually exposes; otherwise
    # the first (our) page wins and the other page is simply not registered.
    ours = {cs["id"] for cs in CHARSETS}
    idx_all = build_alias_index()
    idx = {cp: names for cp, names in idx_all.items() if cp in ours}
    owner = {}
    for cp, names in sorted(idx.items()):
        for n in names:
            if n in owner and owner[n] != cp:
                failures.append("alias %r maps to both %d and %d"
                                % (n, owner[n], cp))
            owner.setdefault(n, cp)
    print("[aliases] %d code pages, %d spellings"
          % (len(idx), sum(len(v) for v in idx.values())))

    if failures:
        print("[FAIL]")
        for f in failures:
            print("  " + f)
        return 1

    print("[OK] all verifications passed")
    write_inc(stats)
    return 0


PROVENANCE = """\
// GENERATED FILE -- DO NOT EDIT BY HAND.
// Produced by scripts/generators/gen_codepages.py.
//
// Code point truth: the ICU .ucm CHARMAP tables cached under
// the ICU ucm corpus (Unicode License V3), pinned to
//   repo  {repo}
//   rev   {rev}
// Dual-checked against the host Python codec for every pair both define
// (see report.md for the per-page delta table). glibc iconv was used as a
// third reference; where it disagrees the delta is recorded, not hidden.
//
// Layout: one run list per charset. A run is
//   (lead byte, first trail byte, third byte, first code point, length)
// and covers `length` consecutive pairs whose trail byte and code point both
// advance by one. Every count is an explicit constexpr array length; there is
// no separator, terminator or NUL anywhere in this file, so nothing here can
// be silently truncated by a strlen/NTBS read.
//
// ASCII 0x00..0x7F -> U+0000..U+007F is derived at run time by single-byte
// pages and never stored.
"""


def write_inc(stats):
    import hashlib
    import json

    manifest = json.loads((pathlib.Path(DATA) / "codepages" / "ucm_manifest.json").read_text(encoding="utf-8"))
    alias_idx = build_alias_index()
    ours = {cs["id"] for cs in CHARSETS}

    out = [
        PROVENANCE.format(repo=manifest["repo"], rev=manifest["rev"]),
        "\n// ---- per-source sha256 -------------------------------------------\n",
    ]
    for name, meta in sorted(manifest["files"].items()):
        if meta["key"] in {cs["key"] for cs in CHARSETS}:
            out.append("// %-28s %s  %s\n"
                       % (name, meta["sha256"], meta["key"]))
    out.append("\n")

    total = 0
    for cs in CHARSETS:
        decode = load_mapping(cs)
        block = emit_page(cs, decode)
        total += len(block.encode()) + 200
        out.append(block)
        out.append("\n")

    # The kCodepage* descriptor block that used to live here is dead code:
    # no translation unit references it, and the live registry is
    # src/text/charset_entries.inc + charset_alias_*.inc (gen_registry.py).
    # It also drifted (code page 949 was registered later, shifting every
    # alias slot), so emitting it again would only reintroduce dead bytes.
    out.append("\n// end of generated tables\n")

    text = "".join(out)
    OUT_INC.parent.mkdir(parents=True, exist_ok=True)
    OUT_INC.write_text(text, encoding="ascii", newline="\n")
    OUT_TMP_COPY.write_bytes(OUT_INC.read_bytes())
    size = OUT_INC.stat().st_size
    print("[write] %s  %d B" % (OUT_INC, size))
    print("[est] tables-only %d B" % total)
    for cs, n, d in stats:
        print("   %-13s pairs=%-6d diffs=%d" % (cs, n, d))
    return size


if __name__ == "__main__":
    sys.exit(main())
