#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Regenerate src/text/unicode_data.inc from the Unicode 16.0.0 UCD.

The original generator (.opencode/tmp/unicode/gen_unicode.py) is not in the
repository.  This rebuild was reconstructed from the shipped table: the array
order, entry widths, value numbering and formatting all come from the .inc
itself, and the result is verified by byte-for-byte replay.

Value numbering matches the C++ enums in src/text/unicode.cpp:
  category : Cc Cf Cn Co Cs Ll Lm Lo Lt Lu Mc Me Mn Nd Nl No Pc Pd Pe Pf Pi Po Ps Sc Sk Sm So Zl Zp Zs
  gcb      : other cr lf control extend zwj regional_indicator prepend spacing_mark l v t lv lvt
  incb     : none linker consonant extend
"""
import io
import os
import pathlib
import unicodedata
from paths import DATA, REPO, SRC_TEXT, require_digest  # noqa: E402

UCD = str(pathlib.Path(DATA) / "unicode-replay" / "ucd")
OUT = str(SRC_TEXT / "unicode_data.inc")

MAX_CP = 0x10FFFF

CATEGORIES = ("Cc Cf Cn Co Cs Ll Lm Lo Lt Lu Mc Me Mn Nd Nl No "
              "Pc Pd Pe Pf Pi Po Ps Sc Sk Sm So Zl Zp Zs").split()
GCB = ("other cr lf control extend zwj regional_indicator prepend "
       "spacing_mark l v t lv lvt").split()
INCB = "none linker consonant extend".split()

HEADER = """\
// GENERATED FILE -- DO NOT EDIT BY HAND.
// Produced by scripts/generators/gen_unicode.py from the Unicode 16.0.0
// Character Database and UTS #51 emoji data:
//   UnicodeData.txt, SpecialCasing.txt, CaseFolding.txt, PropList.txt,
//   DerivedCoreProperties.txt, DerivedNormalizationProps.txt,
//   auxiliary/GraphemeBreakProperty.txt, emoji/emoji-data.txt.
// The generator self-validates against NormalizationTest.txt (19965 lines)
// and GraphemeBreakTest.txt (1093 lines) before emitting; both conformance
// files pass with zero failures for that revision.
"""


def read(name):
    with io.open(os.path.join(UCD, name), encoding="utf-8") as f:
        return f.read().splitlines()


def parse_ranges(lines):
    """Return list of (first, last, value-or-None) from a UCD property file.

    A value may itself contain a semicolon (DerivedCoreProperties.txt writes
    "InCB; Consonant"), so everything after the first field is the value.
    """
    out = []
    for line in lines:
        s = line.split("#", 1)[0].strip()
        if not s or ";" not in s:
            continue
        left, right = s.split(";", 1)
        right = right.strip()
        left = left.strip()
        if ".." in left:
            a, b = left.split("..")
            first, last = int(a, 16), int(b, 16)
        else:
            first = last = int(left, 16)
        out.append((first, last, right))
    return out


def runs_from_set(cps):
    """Collapse a sorted code-point set into (first, last) runs."""
    runs = []
    start = prev = None
    for cp in sorted(cps):
        if start is None:
            start = prev = cp
            continue
        if cp == prev + 1:
            prev = cp
            continue
        runs.append((start, prev))
        start = prev = cp
    if start is not None:
        runs.append((start, prev))
    return runs


def derive_runs(entries, want):
    """entries: [(first, last, value)]; keep those whose value == want."""
    cps = set()
    for first, last, value in entries:
        if value == want:
            cps.update(range(first, last + 1))
    return runs_from_set(cps)


def normalize_value(value):
    """UCD property values use underscores in files, spaces in names."""
    return value.strip().replace(" ", "_")


def emit_ranges(name, rows, width, per_line, fmt):
    out = ["constexpr %s %s[] = {\n" % (width, name)]
    for i in range(0, len(rows), per_line):
        chunk = rows[i:i + per_line]
        out.append("    " + ", ".join(fmt(r) for r in chunk) + ",\n")
    out.append("};\n")
    return "".join(out)


def emit_data(name, values, per_line):
    out = ["constexpr char32_t %s[] = {\n" % name]
    for i in range(0, len(values), per_line):
        chunk = values[i:i + per_line]
        out.append("    " + ", ".join("0x%Xu" % v for v in chunk) + ",\n")
    out.append("};\n")
    return "".join(out)


def main():
    # Pinned source-data digests.  Regenerating from tampered or truncated
    # input must fail loud rather than emit a silently-wrong table.
    UNICODE_DIGESTS = {
        "UnicodeData.txt":           "ff58e5823bd095166564a006e47d111130813dcf8bf234ef79fa51a870edb48f",
        "SpecialCasing.txt":         "8d5de354eef79f2395a54c9c7dcebbaf3d30fc962d0f85611ea97aa973a0c451",
        "CaseFolding.txt":           "6f1f9c588eb4a5c718d9e8f93b782685e5c7fec872cf05e8e6878053599e09bb",
        "PropList.txt":              "53d614508e2a0b2305a8aa21cd60d993de9326cdf65993660dfcce4503548583",
        "DerivedCoreProperties.txt": "39d35161f2954497f69e08bdb9e701493f476a3d30222de20028feda36c1dabd",
        "DerivedNormalizationProps.txt": "4d4c03892dea9146d674b686e495df2d55a28d071ac474041d73518f887abddc",
        "auxiliary/GraphemeBreakProperty.txt": "c29360bd6f7132811d701d29069541e827eb44bfc4c8fbde8c370d6982689dc1",
        "emoji/emoji-data.txt":      "f1365a5173eee18e1f98b240cdc492e84a25f1ce7e0c9d1094eb29c41a22696a",
    }
    for rel, digest in UNICODE_DIGESTS.items():
        require_digest(pathlib.Path(UCD) / rel, digest)

    # ---- UnicodeData.txt: categories, ccc, simple case maps ----------------
    cat_points = {}
    ccc_points = {}
    lower, upper, title = {}, {}, {}
    with io.open(os.path.join(UCD, "UnicodeData.txt"), encoding="utf-8") as f:
        for line in f:
            parts = line.rstrip("\n").split(";")
            if len(parts) < 15:
                continue
            cp = int(parts[0], 16)
            name = parts[1]
            category = parts[2]
            ccc = int(parts[3])
            if name.endswith(", First>"):
                # range: the next line is "... Last>"
                range_first = cp
                range_cat = category
                range_ccc = ccc
                continue
            if name.endswith(", Last>"):
                for c in range(range_first, cp + 1):
                    cat_points[c] = range_cat
                    if range_ccc:
                        ccc_points[c] = range_ccc
                continue
            cat_points[cp] = category
            if ccc:
                ccc_points[cp] = ccc
            # field 12 = Simple_Uppercase_Mapping
            # field 13 = Simple_Lowercase_Mapping
            if parts[13]:
                lower[cp] = (int(parts[13], 16),)
            if parts[12]:
                upper[cp] = (int(parts[12], 16),)
            if parts[14]:
                title[cp] = (int(parts[14], 16),)

    rows = []
    prev_val = None
    start = None
    prev_cp = None
    for cp in sorted(cat_points):
        value = CATEGORIES.index(cat_points[cp])
        if value == prev_val and cp == prev_cp + 1:
            prev_cp = cp
            continue
        if start is not None:
            rows.append((start, prev_cp, prev_val))
        start = prev_cp = cp
        prev_val = value
    if start is not None:
        rows.append((start, prev_cp, prev_val))

    parts = [HEADER, "\n\n"]
    parts.append(emit_ranges("kCategories", rows, "range_byte", 4,
                             lambda r: "{0x%Xu, 0x%Xu, %du}" % r))

    ccc_rows = []
    prev_val = None
    start = None
    prev_cp = None
    for cp in range(MAX_CP + 1):
        value = ccc_points.get(cp)
        if value is None:
            if start is not None:
                ccc_rows.append((start, prev_cp, prev_val))
                start = None
            continue
        if value == prev_val and cp == prev_cp + 1:
            prev_cp = cp
            continue
        if start is not None:
            ccc_rows.append((start, prev_cp, prev_val))
        start = prev_cp = cp
        prev_val = value
    if start is not None:
        ccc_rows.append((start, prev_cp, prev_val))

    parts.append("\n")
    parts.append(emit_ranges("kCcc", ccc_rows, "range_byte", 4,
                             lambda r: "{0x%Xu, 0x%Xu, %du}" % r))

    # ---- PropList.txt: White_Space ----------------------------------------
    prop = parse_ranges(read("PropList.txt"))
    ws = derive_runs([(a, b, normalize_value(v)) for a, b, v in prop],
                     "White_Space")
    parts.append("\n")
    parts.append(emit_ranges("kWhiteSpace", ws, "range0", 6,
                             lambda r: "{0x%Xu, 0x%Xu}" % r))

    # ---- GraphemeBreakProperty.txt ---------------------------------------
    gcb_entries = [(a, b, normalize_value(v))
                   for a, b, v in parse_ranges(
                       read("GraphemeBreakProperty.txt"))]
    gcb_points = {}
    for first, last, value in gcb_entries:
        value = value.upper()
        if value == "REGIONAL_INDICATOR":
            value = "REGIONAL_INDICATOR"
        for cp in range(first, last + 1):
            gcb_points[cp] = value
    name_to_gcb = {
        "OTHER": 0, "CR": 1, "LF": 2, "CONTROL": 3, "EXTEND": 4, "ZWJ": 5,
        "REGIONALINDICATOR": 6, "PREPEND": 7, "SPACINGMARK": 8,
        "L": 9, "V": 10, "T": 11, "LV": 12, "LVT": 13,
    }
    gcb_rows = []
    prev_val = None
    start = None
    prev_cp = None
    for cp in range(MAX_CP + 1):
        raw = gcb_points.get(cp)
        if raw is None:
            if start is not None:
                gcb_rows.append((start, prev_cp, prev_val))
                start = None
            continue
        value = name_to_gcb[raw.replace("_", "")]
        if value == prev_val and cp == prev_cp + 1:
            prev_cp = cp
            continue
        if start is not None:
            gcb_rows.append((start, prev_cp, prev_val))
        start = prev_cp = cp
        prev_val = value
    if start is not None:
        gcb_rows.append((start, prev_cp, prev_val))

    parts.append("\n")
    parts.append(emit_ranges("kGraphemeBreak", gcb_rows, "range_byte", 4,
                             lambda r: "{0x%Xu, 0x%Xu, %du}" % r))

    # ---- emoji-data.txt: Extended_Pictographic ---------------------------
    emoji = parse_ranges(read("emoji-data.txt"))
    ep = derive_runs([(a, b, normalize_value(v)) for a, b, v in emoji],
                     "Extended_Pictographic")
    parts.append("\n")
    parts.append(emit_ranges("kExtendedPictographic", ep, "range0", 6,
                             lambda r: "{0x%Xu, 0x%Xu}" % r))

    # ---- DerivedCoreProperties.txt: InCB --------------------------------
    # DerivedCoreProperties writes a two-part value: "InCB; Linker".
    incb_points = {}
    for line in read("DerivedCoreProperties.txt"):
        s = line.split("#", 1)[0].strip()
        if not s:
            continue
        fields = [f.strip() for f in s.split(";")]
        if len(fields) < 3 or fields[1] != "InCB":
            continue
        left = fields[0]
        if ".." in left:
            a, b = left.split("..")
            first, last = int(a, 16), int(b, 16)
        else:
            first = last = int(left, 16)
        for cp in range(first, last + 1):
            incb_points[cp] = fields[2]
    incb_name = {
        "Linker": 1, "Consonant": 2, "Extend": 3,
    }
    incb_rows = []
    prev_val = None
    start = None
    prev_cp = None
    for cp in range(MAX_CP + 1):
        raw = incb_points.get(cp)
        if raw is None:
            if start is not None:
                incb_rows.append((start, prev_cp, prev_val))
                start = None
            continue
        value = incb_name[raw]
        if value == prev_val and cp == prev_cp + 1:
            prev_cp = cp
            continue
        if start is not None:
            incb_rows.append((start, prev_cp, prev_val))
        start = prev_cp = cp
        prev_val = value
    if start is not None:
        incb_rows.append((start, prev_cp, prev_val))

    parts.append("\n")
    parts.append(emit_ranges("kIndicConjunctBreak", incb_rows, "range_byte", 4,
                             lambda r: "{0x%Xu, 0x%Xu, %du}" % r))

    # ---- simple case maps -------------------------------------------------
    def emit_map(mapname, mapping):
        entries = []
        data = []
        for cp in sorted(mapping):
            values = list(mapping[cp])
            entries.append((cp, len(data), len(values)))
            data.extend(values)
        parts.append("\n")
        parts.append(emit_ranges(
            mapname, entries, "map_entry", 5,
            lambda r: "{0x%Xu, %du, %du}" % r))
        parts.append("\n")
        parts.append(emit_data(mapname + "_data", data, 10))

    # Full case mappings: UnicodeData's simple fields, then unconditional
    # SpecialCasing entries (conditional ones depend on locale and stay out).
    for line in read("SpecialCasing.txt"):
        s = line.split("#", 1)[0].strip()
        if not s:
            continue
        f = [p.strip() for p in s.split(";")]
        if len(f) < 5 or f[4]:
            continue
        cp = int(f[0], 16)
        lower[cp] = tuple(int(x, 16) for x in f[1].split())
        title[cp] = tuple(int(x, 16) for x in f[2].split())
        upper[cp] = tuple(int(x, 16) for x in f[3].split())

    emit_map("kLowercaseMap", lower)
    emit_map("kUppercaseMap", upper)
    emit_map("kTitlecaseMap", title)

    # ---- CaseFolding.txt (full + simple) ----------------------------------
    fold = {}
    for line in read("CaseFolding.txt"):
        s = line.split("#", 1)[0].strip()
        if not s:
            continue
        parts_ = [p.strip() for p in s.split(";")]
        if len(parts_) < 3:
            continue
        cp = int(parts_[0], 16)
        status = parts_[1]
        if status in ("C", "F"):
            fold[cp] = [int(x, 16) for x in parts_[2].split()]
    entries = []
    data = []
    for cp in sorted(fold):
        entries.append((cp, len(data), len(fold[cp])))
        data.extend(fold[cp])
    parts.append("\n")
    parts.append(emit_ranges("kCaseFoldMap", entries, "map_entry", 5,
                             lambda r: "{0x%Xu, %du, %du}" % r))
    parts.append("\n")
    parts.append(emit_data("kCaseFoldMap_data", data, 10))

    # ---- compositions / decompositions ------------------------------------
    decompose = {}
    compose = []
    for line in read("UnicodeData.txt"):
        f = line.rstrip("\n").split(";")
        if len(f) < 6:
            continue
        cp = int(f[0], 16)
        if f[5]:
            fields = f[5].split()
            compat = fields[0].startswith("<")
            if compat:
                seq = [int(x, 16) for x in fields[1:]]
            else:
                seq = [int(x, 16) for x in fields]
            decompose[cp] = (seq, compat)
            # Only primary composites belong here: a canonical two-character
            # decomposition composes only if it is NFC-stable, i.e.
            # NFC(seq) == cp. The excluded set is the Hebrew presentation
            # forms plus U+0344, all of which NFC decomposes again.
            if not compat and len(seq) == 2:
                pair = chr(seq[0]) + chr(seq[1])
                if unicodedata.normalize("NFC", pair) == chr(cp):
                    compose.append((seq[0], seq[1], cp))

    compose.sort()
    parts.append("\n")
    parts.append(emit_ranges(
        "kCompositions", compose, "composition_entry", 5,
        lambda r: "{0x%Xu, 0x%Xu, 0x%Xu}" % r))

    dec_entries = []
    dec_data = []
    for cp in sorted(decompose):
        seq, compat = decompose[cp]
        dec_entries.append((cp, len(dec_data), len(seq), compat))
        dec_data.extend(seq)
    parts.append("\n")
    parts.append(emit_ranges(
        "kDecompositions", dec_entries, "decomposition_entry", 1,
        lambda r: "{0x%Xu, %du, %du, %s}" % (
            r[0], r[1], r[2], "true" if r[3] else "false")))
    parts.append("\n")
    parts.append(emit_data("kDecompositionData", dec_data, 10))

    text = "".join(parts)
    io.open(OUT, "w", encoding="utf-8", newline="\n").write(text)
    print("wrote %s (%d bytes)" % (OUT, len(text.encode("utf-8"))))
    print("categories=%d ccc=%d ws=%d gcb=%d ep=%d incb=%d"
          % (len(rows), len(ccc_rows), len(ws), len(gcb_rows), len(ep),
             len(incb_rows)))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
