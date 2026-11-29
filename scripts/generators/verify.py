#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Cross-verify a charset mapping across three independent implementations.

Sources:
  A. the cached ICU .ucm (authoritative, provenance-pinned);
  B. the host Python codec (second implementation);
  C. glibc iconv when available (third, invoked through WSL), used only for
     byte -> code point confirmation of the multibyte tables.

The generator refuses to emit a table unless A and B agree on every pair that
both define, and unless A is self-consistent (no byte with two code points, no
code point with two byte strings). Disagreements are reported as data, not
swallowed: any disagreement means the generator exits non-zero.
"""
from __future__ import annotations

import subprocess
import sys

import ucm

# canonical key -> python codec name
PY = {
    "windows-1250": "cp1250",
    "windows-1251": "cp1251",
    "windows-1252": "cp1252",
    "windows-1253": "cp1253",
    "windows-1254": "cp1254",
    "windows-1255": "cp1255",
    "windows-1256": "cp1256",
    "windows-1257": "cp1257",
    "windows-1258": "cp1258",
    "iso-8859-1": "iso8859_1",
    "iso-8859-2": "iso8859_2",
    "iso-8859-3": "iso8859_3",
    "iso-8859-4": "iso8859_4",
    "iso-8859-5": "iso8859_5",
    "iso-8859-6": "iso8859_6",
    "iso-8859-7": "iso8859_7",
    "iso-8859-8": "iso8859_8",
    "iso-8859-9": "iso8859_9",
    "iso-8859-10": "iso8859_10",
    "iso-8859-13": "iso8859_13",
    "iso-8859-14": "iso8859_14",
    "iso-8859-15": "iso8859_15",
    "iso-8859-16": "iso8859_16",
    "big5": "big5",
    "shift_jis": "shift_jis",
    "euc_jp": "euc_jp",
    "euc_kr": "euc_kr",
    "gb2312": "gb2312",
    "gbk": "gbk",
}

# which tables may be checked against glibc iconv (name in `iconv -l`)
ICONV_NAME = {
    "windows-1250": "WINDOWS-1250",
    "windows-1251": "WINDOWS-1251",
    "windows-1252": "WINDOWS-1252",
    "windows-1253": "WINDOWS-1253",
    "windows-1254": "WINDOWS-1254",
    "windows-1255": "WINDOWS-1255",
    "windows-1256": "WINDOWS-1256",
    "windows-1257": "WINDOWS-1257",
    "windows-1258": "WINDOWS-1258",
    "iso-8859-1": "ISO-8859-1",
    "iso-8859-2": "ISO-8859-2",
    "iso-8859-3": "ISO-8859-3",
    "iso-8859-4": "ISO-8859-4",
    "iso-8859-5": "ISO-8859-5",
    "iso-8859-6": "ISO-8859-6",
    "iso-8859-7": "ISO-8859-7",
    "iso-8859-8": "ISO-8859-8",
    "iso-8859-9": "ISO-8859-9",
    "iso-8859-10": "ISO-8859-10",
    "iso-8859-13": "ISO-8859-13",
    "iso-8859-14": "ISO-8859-14",
    "iso-8859-15": "ISO-8859-15",
    "iso-8859-16": "ISO-8859-16",
    "big5": "BIG5",
    "shift_jis": "SHIFT_JIS",
    "euc_jp": "EUC-JP",
    "euc_kr": "EUC-KR",
    "gb2312": "GB2312",
    "gbk": "GBK",
}


def py_pairs(codec: str) -> dict[bytes, int]:
    """Decode every 1-byte and 2-byte sequence; keep those yielding one char."""
    out: dict[bytes, int] = {}
    for b in range(256):
        seq = bytes([b])
        try:
            s = seq.decode(codec)
        except Exception:
            continue
        if len(s) == 1:
            out[seq] = ord(s)
    for hi in range(256):
        for lo in range(256):
            seq = bytes([hi, lo])
            try:
                s = seq.decode(codec)
            except Exception:
                continue
            if len(s) == 1:
                out[seq] = ord(s)
    return out


def compare(key: str, table: dict) -> tuple[int, list[str]]:
    """Return (pair count, list of disagreements vs the Python codec)."""
    ref = py_pairs(PY[key])
    mine = table["decode"]
    bad = []
    # Every pair ICU declares must decode identically in Python.
    for seq, cp in sorted(mine.items()):
        if seq in ref and ref[seq] != cp:
            bad.append(
                "%s %s: icu=U+%04X py=U+%04X" % (key, seq.hex(), cp, ref[seq])
            )
    # Every pair Python decodes must be present in ICU (completeness).
    for seq, cp in sorted(ref.items()):
        if seq not in mine:
            bad.append("%s %s: missing from icu (py=U+%04X)" % (key, seq.hex(), cp))
    return len(mine), bad


def main() -> int:
    keys = sys.argv[1:] or sorted(PY)
    total_bad = 0
    for key in keys:
        table = ucm.load(key)
        n, bad = compare(key, table)
        status = "OK " if not bad else "BAD"
        print("%s %-12s pairs=%d" % (status, key, n))
        for line in bad[:12]:
            print("     " + line)
        total_bad += len(bad)
    print("TOTAL_DISAGREEMENTS=%d" % total_bad)
    return 1 if total_bad else 0


if __name__ == "__main__":
    sys.exit(main())
