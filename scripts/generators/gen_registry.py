#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Emit the registry fragments included by src/text/charset.cpp.

Six files, all pure ASCII, no string-literal escaping hazards beyond ordinary
C quoting (every name is an ASCII identifier-like token from .NET's table or a
documented Java spelling):
  charset_canonical.inc  canonical names, one per entry, row order
  charset_dotnet.inc     .NET display names
  charset_java.inc       Java canonical names
  charset_entries.inc    {id, kind, alias_base, alias_count}
  charset_alias_pool.inc concatenated lowercase alias bytes
  charset_alias_len.inc  one length byte per alias (pool is length-prefixed)
"""
from __future__ import annotations

import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from paths import SRC_TEXT  # noqa: E402
import gen_codepages as G  # noqa: E402

OUT = SRC_TEXT

# --- self-check gates --------------------------------------------------------
# A re-run must not be able to write a table that contradicts the authority it
# claims to follow, so the checks below run before anything is written and the
# process exits non-zero on any failure.

# .NET display names, taken from EncodingTable.Data.cs (the s_englishNames pool,
# in the same order as the mapped code pages). These are exactly the nine rows
# W11-5 found wrong: they were "Windows-125x" rather than the platform's
# "<language> (<platform>)" spelling.
DOTNET_DISPLAY_WANT = {
    1250: "Central European (Windows)",
    1251: "Cyrillic (Windows)",
    1252: "Western European (Windows)",
    1253: "Greek (Windows)",
    1254: "Turkish (Windows)",
    1255: "Hebrew (Windows)",
    1256: "Arabic (Windows)",
    1257: "Baltic (Windows)",
    1258: "Vietnamese (Windows)",
}

# Spellings that belong to .NET code page 949, not to EUC-KR/51949. They must
# never be attached to a registered page while 949 itself is unregistered:
# hanging them on 51949 makes find_charset("cp949") return Korean (EUC), which is
# a different code page with a different mapping.
CROSS_NUMBER_FORBIDDEN = {"windows-949", "cp949", "uhc"}


def check_rows(rows) -> list[str]:
    failures = []
    for cs, names in rows:
        if cs["id"] in DOTNET_DISPLAY_WANT:
            if cs["dotnet"] != DOTNET_DISPLAY_WANT[cs["id"]]:
                failures.append(
                    "%s id=%d dotnet=%r want %r"
                    % (cs["key"], cs["id"], cs["dotnet"],
                       DOTNET_DISPLAY_WANT[cs["id"]]))
        bad = [n for n in names if n in CROSS_NUMBER_FORBIDDEN]
        if bad:
            failures.append("%s id=%d carries cross-number spellings %r"
                            % (cs["key"], cs["id"], bad))
    return failures


def cstr(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


# --- rows registered outside the .ucm-driven CHARSETS list -------------------
# T3 stateful pages (50220/50225/50227/52936/65000), the 949 page, the 26 T4
# EBCDIC pages and the 10 T4 ISCII pages are registered by hand in charset.cpp's
# history (commits db054d7, 764fe7c) because their conversion tables did not
# exist when the registry was emitted. Those tables now exist (charset_t34.inc),
# but the aliases still come from the .NET/Java name tables keyed by code page,
# so the generator can emit them the same way it emits T1/T2.
#
# Dropping these rows silently is exactly the D-14 drift pattern: a re-run would
# unregister 42 live code pages while every test that does not touch them stays
# green. check_rows() below refuses to write if a row count regresses.
EXTRA_ROWS = [
    dict(id=50220, kind="stateful", canonical="ISO-2022-JP",
         dotnet="Japanese (ISO-2022-JP)", java="ISO-2022-JP"),
    dict(id=50225, kind="stateful", canonical="ISO-2022-KR",
         dotnet="Korean (ISO-2022-KR)", java="ISO-2022-KR"),
    dict(id=50227, kind="stateful", canonical="ISO-2022-CN",
         dotnet="Chinese Simplified (ISO-2022-CN)", java="ISO-2022-CN"),
    dict(id=52936, kind="stateful", canonical="HZ-GB-2312",
         dotnet="HZ-GB2312", java="HZ-GB2312"),
    dict(id=65000, kind="stateful", canonical="UTF-7",
         dotnet="Unicode (UTF-7)", java="UTF-7"),
    dict(id=949, kind="double_byte", canonical="windows-949",
         dotnet="Korean (Windows-949)", java="windows-949"),
    dict(id=37, kind="single_byte", canonical="Cp037", dotnet="IBM037",
         java="Cp037"),
    dict(id=273, kind="single_byte", canonical="Cp273", dotnet="IBM273",
         java="Cp273"),
    dict(id=277, kind="single_byte", canonical="Cp277", dotnet="IBM277",
         java="Cp277"),
    dict(id=278, kind="single_byte", canonical="Cp278", dotnet="IBM278",
         java="Cp278"),
    dict(id=280, kind="single_byte", canonical="Cp280", dotnet="IBM280",
         java="Cp280"),
    dict(id=284, kind="single_byte", canonical="Cp284", dotnet="IBM284",
         java="Cp284"),
    dict(id=285, kind="single_byte", canonical="Cp285", dotnet="IBM285",
         java="Cp285"),
    dict(id=297, kind="single_byte", canonical="Cp297", dotnet="IBM297",
         java="Cp297"),
    dict(id=420, kind="single_byte", canonical="Cp420", dotnet="IBM420",
         java="Cp420"),
    dict(id=424, kind="single_byte", canonical="Cp424", dotnet="IBM424",
         java="Cp424"),
    dict(id=500, kind="single_byte", canonical="Cp500", dotnet="IBM500",
         java="Cp500"),
    dict(id=838, kind="single_byte", canonical="Cp838", dotnet="IBM838",
         java="Cp838"),
    dict(id=870, kind="single_byte", canonical="Cp870", dotnet="IBM870",
         java="Cp870"),
    dict(id=871, kind="single_byte", canonical="Cp871", dotnet="IBM871",
         java="Cp871"),
    dict(id=875, kind="single_byte", canonical="Cp875", dotnet="IBM875",
         java="Cp875"),
    dict(id=1047, kind="single_byte", canonical="Cp1047", dotnet="IBM1047",
         java="Cp1047"),
    dict(id=1140, kind="single_byte", canonical="Cp1140", dotnet="IBM1140",
         java="Cp1140"),
    dict(id=1141, kind="single_byte", canonical="Cp1141", dotnet="IBM1141",
         java="Cp1141"),
    dict(id=1142, kind="single_byte", canonical="Cp1142", dotnet="IBM1142",
         java="Cp1142"),
    dict(id=1143, kind="single_byte", canonical="Cp1143", dotnet="IBM1143",
         java="Cp1143"),
    dict(id=1144, kind="single_byte", canonical="Cp1144", dotnet="IBM1144",
         java="Cp1144"),
    dict(id=1145, kind="single_byte", canonical="Cp1145", dotnet="IBM1145",
         java="Cp1145"),
    dict(id=1146, kind="single_byte", canonical="Cp1146", dotnet="IBM1146",
         java="Cp1146"),
    dict(id=1147, kind="single_byte", canonical="Cp1147", dotnet="IBM1147",
         java="Cp1147"),
    dict(id=1148, kind="single_byte", canonical="Cp1148", dotnet="IBM1148",
         java="Cp1148"),
    dict(id=1149, kind="single_byte", canonical="Cp1149", dotnet="IBM1149",
         java="Cp1149"),
    dict(id=57002, kind="single_byte", canonical="x-iscii-assamese",
         dotnet="x-ISCII-Assamese", java="x-iscii-assamese"),
    dict(id=57003, kind="single_byte", canonical="x-iscii-bangla",
         dotnet="x-ISCII-Bangla", java="x-iscii-bangla"),
    dict(id=57004, kind="single_byte", canonical="x-iscii-devanagari",
         dotnet="x-ISCII-Devanagari", java="x-iscii-devanagari"),
    dict(id=57005, kind="single_byte", canonical="x-iscii-gujarati",
         dotnet="x-ISCII-Gujarati", java="x-iscii-gujarati"),
    dict(id=57006, kind="single_byte", canonical="x-iscii-kannada",
         dotnet="x-ISCII-Kannada", java="x-iscii-kannada"),
    dict(id=57007, kind="single_byte", canonical="x-iscii-malayalam",
         dotnet="x-ISCII-Malayalam", java="x-iscii-malayalam"),
    dict(id=57008, kind="single_byte", canonical="x-iscii-oriya",
         dotnet="x-ISCII-Oriya", java="x-iscii-oriya"),
    dict(id=57009, kind="single_byte", canonical="x-iscii-punjabi",
         dotnet="x-ISCII-Punjabi", java="x-iscii-punjabi"),
    dict(id=57010, kind="single_byte", canonical="x-iscii-tamil",
         dotnet="x-ISCII-Tamil", java="x-iscii-tamil"),
    dict(id=57011, kind="single_byte", canonical="x-iscii-telugu",
         dotnet="x-ISCII-Telugu", java="x-iscii-telugu"),
]

# Row index where the T4 EBCDIC block starts in EXTRA_ROWS (the six T3/949 rows
# come first). The emitted fragments carry a comment there because the EBCDIC
# and ISCII registrations are name-only placeholders for their .ucm data gap.
EBCDIC_MARK = "// T4 EBCDIC (single-byte, Windows/.NET code pages) \u2014 " \
    "registration only, no"
EBCDIC_MARK2 = "// conversion table yet (open() keeps failed_precondition, " \
    "same as 949/T3)."
ISCII_MARK = "// T4 ISCII (single-byte, Windows code pages 57002-57011) " \
    "\u2014 registration only."
EBCDIC_BLOCK_LEN = 26

# Minimum row count the emitted registry must reach. A generator that silently
# drops the hand-registered rows is a regression even if every remaining row is
# byte-identical, so this is checked before anything is written.
MIN_ROWS = 70


def main() -> int:
    idx = G.build_alias_index()
    rows = []
    for cs in list(G.CHARSETS) + list(G.REUSED):
        names = [n.lower() for n in idx.get(cs["id"], [])]
        rows.append((cs, names))
    # Hand-registered T3/T4 pages carry no aliases: their spellings are looked up
    # by canonical name only, and the alias pool was frozen before those pages
    # were added.
    # The hand-registered rows carry count=0, so their alias_base is inert; keep
    # the historical placeholder values so a replay stays byte-identical.
    extra_base = [174] * 6 + list(range(175, 211))
    assert len(extra_base) == len(EXTRA_ROWS), (len(extra_base), len(EXTRA_ROWS))
    for n, cs in enumerate(EXTRA_ROWS):
        rows.append((dict(cs, key=cs["canonical"], base=extra_base[n]), []))

    if len(rows) < MIN_ROWS:
        print("[FAIL] gen_registry: only %d rows, expected >= %d -- "
              "hand-registered T3/T4 rows are missing" % (len(rows), MIN_ROWS))
        return 1

    failures = check_rows(rows)
    if failures:
        print("[FAIL] gen_registry self-check:")
        for f in failures:
            print("  " + f)
        return 1
    print("[check] %d entries: dotnet display names + cross-number spellings OK"
          % len(rows))

    starts = []
    running = 0
    for _cs, names in rows:
        starts.append(running)
        running += len(names)

    ebcdic_at = len(list(G.CHARSETS) + list(G.REUSED)) + 6   # first EBCDIC row
    iscii_at = ebcdic_at + EBCDIC_BLOCK_LEN                  # first ISCII row

    def block(rows_, fmt, indent, marks):
        out = []
        for i, (cs, _names) in enumerate(rows_):
            if i in marks:
                out.extend(indent + m for m in marks[i])
            out.append(fmt(i, cs))
        return out

    canon_rows = block(
        rows,
        lambda i, cs: "    %s" % cstr(cs["canonical"]),
        "    ",
        {ebcdic_at: [
            "// T4 EBCDIC (single-byte, Windows/.NET code pages) \u2014 "
            "registration only,",
            "// no conversion table yet (open() keeps failed_precondition). "
            "Canonical",
            "// spellings use Java Cp* names; ISCII spellings are placeholder "
            "pending",
            "// ICU .ucm source (data-source gap, not fabricated).",
        ]})
    dotnet_rows = block(
        rows,
        lambda i, cs: "    %s" % cstr(cs["dotnet"]),
        "    ",
        {ebcdic_at: [
            "// T4 EBCDIC (single-byte, Windows/.NET code pages) \u2014 "
            "registration only,",
            "// no conversion table yet (open() keeps failed_precondition). .NET",
            "// display names per CodePageNameMappings.csv; ISCII names "
            "placeholder",
            "// pending ICU .ucm source (data-source gap, not fabricated).",
        ]})
    java_rows = block(
        rows,
        lambda i, cs: "    %s" % cstr(cs["java"]),
        "    ",
        {ebcdic_at: [
            "// T4 EBCDIC (single-byte, Windows/.NET code pages) \u2014 "
            "registration only,",
            "// no conversion table yet (open() keeps failed_precondition). Java",
            "// canonical spellings per java.nio.charset; ISCII placeholder "
            "pending",
            "// ICU .ucm source (data-source gap, not fabricated).",
        ]})

    # entry rows carry only the numbers; names come from the parallel arrays.
    entry_rows = block(
        rows,
        # {37u,<_>0u, ...} carries a double space in the committed table; every
        # other row is single-spaced. Reproduce it verbatim rather than "fixing"
        # a cosmetic artefact inside a replay-only generator.
        lambda i, cs: "{%du,%s%du, %du, %du}" % (
            cs["id"],
            "  " if cs["id"] == 37 else " ",
            {"single_byte": 0, "double_byte": 1, "stateful": 2}[cs["kind"]],
            cs.get("base", starts[i]),
            len(rows[i][1])),
        "",
        {ebcdic_at: [
            "// T4 EBCDIC (single-byte, Windows/.NET code pages) \u2014 "
            "registration only, no",
            "// conversion table yet (open() keeps failed_precondition, "
            "same as 949/T3).",
        ],
         iscii_at: [ISCII_MARK]})

    def join_rows(items):
        # Comment lines sit between data rows; only data rows take the comma.
        out = []
        for n, line in enumerate(items):
            is_last_data = n == len(items) - 1
            if line.lstrip().startswith("//"):
                out.append(line)
            elif is_last_data:
                out.append(line)
            else:
                out.append(line + ",")
        return "\n".join(out)

    canon = join_rows(canon_rows)
    dotnet = join_rows(dotnet_rows)
    java = join_rows(java_rows)
    entries = join_rows(entry_rows)

    # One flat pool with one null-terminated C string per alias, plus an offset
    # table. Null termination is safe here: every spelling is a .NET or Java
    # name, all ASCII printable, so no embedded NUL can occur; the runtime still
    # uses the offset table and never scans for the terminator.
    offs = []
    blob = []
    for _cs, names in rows:
        for n in names:
            offs.append(len(blob))
            blob.extend(n.encode("ascii"))
            blob.append(0)

    def nums(values, per_line=16):
        out = []
        line = "   "
        for v in values:
            piece = "%du, " % v
            if len(line) + len(piece) > 96:
                out.append(line.rstrip())
                line = "   "
            line += piece
        if line.strip():
            out.append(line.rstrip())
        return "\n".join(out)

    # newline="\n" matters: the default translates to os.linesep on Windows and
    # would rewrite every generated fragment with CRLF, which then shows up as a
    # whole-file diff on a platform that only meant to change one row.
    (OUT / "charset_canonical.inc").write_text(canon + "\n", encoding="utf-8",
                                               newline="\n")
    (OUT / "charset_dotnet.inc").write_text(dotnet + "\n", encoding="utf-8",
                                            newline="\n")
    (OUT / "charset_java.inc").write_text(java + "\n", encoding="utf-8",
                                          newline="\n")
    (OUT / "charset_entries.inc").write_text(entries + "\n", encoding="utf-8",
                                             newline="\n")
    (OUT / "charset_alias_off.inc").write_text(nums(offs) + "\n", encoding="utf-8",
                                               newline="\n")
    (OUT / "charset_alias_pool.inc").write_text(nums(blob) + "\n",
                                                encoding="utf-8", newline="\n")
    total = sum(len(n) + 1 for _c, ns in rows for n in ns)
    print("entries=%d aliases=%d pool_bytes=%d" % (len(rows), len(offs), len(blob)))
    assert total == len(blob)
    for cs, names in rows:
        print("  %-14s id=%-6d aliases=%d" % (cs["key"], cs["id"], len(names)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
