#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Parse ICU .ucm CHARMAP tables into a canonical decode/encode mapping.

UCM grammar used here (the subset emitted by ICU's genucm/gentest tools):

    <code_set_name>            "name"
    <mb_cur_max>               1 | 2 | 4
    <mb_cur_min>               n
    <icu:state>                lead-range :state ...
    <subchar>                  \\xNN ...

    CHARMAP
    <Uxxxx> \\xNN[ \\xNN]... |0
    <Uxxxx> \\xNN[ \\xNN]... |1   # fallback, not an exact mapping
    END CHARMAP

Only |0 (exact, one-to-one) entries are accepted as mappings; |1/|2/|3 are
fallback/substitution records and must never enter the strict codec tables.
The parse is deliberately conservative: anything it does not understand is a
hard error rather than a guess, because a wrong byte is worse than no table.
"""
from __future__ import annotations

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent
# The ICU .ucm corpus lives with the other third-party source data, not next
# to this helper: gen_codepages passes DATA via CRPC_GEN_DATA.
UCM_DIR = pathlib.Path(
    __import__("os").environ.get(
        "CRPC_GEN_UCM", pathlib.Path(__file__).resolve().parents[2]
        / ".opencode" / "tmp" / "codepages" / "ucm"))

_HEX_ESCAPES = re.compile(r"\\x([0-9A-Fa-f]{1,2})")
_U_LINE = re.compile(
    r"^<U([0-9A-Fa-f]+)>\s+(?P<bytes>(?:\\[xX][0-9A-Fa-f]{1,2}\s*)+)\|(?P<flag>\d+)\s*$"
)
_NAME_LINE = re.compile(r'^<code_set_name>\s+"([^"]+)"')
_STATE_LINE = re.compile(r"^<icu:state>\s*(.+)$")
_MBMAX_LINE = re.compile(r"^<mb_cur_max>\s+(\d+)\s*$")
_NAME_ALT = re.compile(r'^<code_set_name>\s+(?:"([^"]+)"|(\S+))')


class UcmError(Exception):
    pass


def _decode_escapes(token: str) -> bytes:
    """Turn a run of \\xNN escapes into bytes, rejecting anything else."""
    if not token:
        raise UcmError("empty byte sequence")
    out = bytearray()
    pos = 0
    while pos < len(token):
        m = _HEX_ESCAPES.match(token, pos)
        if not m:
            raise UcmError("unsupported escape in %r at %d" % (token, pos))
        out.append(int(m.group(1), 16))
        pos = m.end()
        while pos < len(token) and token[pos].isspace():
            pos += 1
    return bytes(out)


def parse_ucm(text: str) -> dict:
    """Return {code_set_name, mb_cur_max, decode, encode}.

    decode maps bytes -> code point (int); encode maps code point -> bytes.
    Only |0 entries are kept. A duplicate byte with two code points, or a
    duplicate code point with two byte strings, is an error: the table must be
    a bijection over the pairs it declares.
    """
    code_set_name = None
    mb_cur_max = None
    in_charmap = False
    decode: dict[bytes, int] = {}
    encode: dict[int, bytes] = {}
    skipped_fallback = 0
    for lineno, raw in enumerate(text.splitlines(), 1):
        line = raw.strip()
        if not line:
            continue
        if line == "CHARMAP":
            in_charmap = True
            continue
        if line == "END CHARMAP":
            in_charmap = False
            continue
        if not in_charmap:
            m = _NAME_ALT.match(line)
            if m:
                code_set_name = m.group(1) or m.group(2)
                continue
            m = _MBMAX_LINE.match(line)
            if m:
                mb_cur_max = int(m.group(1))
                continue
            _STATE_LINE.match(line)  # state lines are informational here
            continue
        if line.startswith("#") or not line.startswith("<U"):
            continue
        m = _U_LINE.match(line)
        if not m:
            raise UcmError("%s:%d unparsable CHARMAP line %r" % (text, lineno, line))
        flag = int(m.group("flag"))
        if flag != 0:
            skipped_fallback += 1
            continue
        cp = int(m.group(1), 16)
        seq = _decode_escapes(m.group("bytes").strip())
        if cp > 0x10FFFF or (0xD800 <= cp <= 0xDFFF):
            raise UcmError("%s:%d invalid code point U+%04X" % (text, lineno, cp))
        if seq in decode and decode[seq] != cp:
            raise UcmError(
                "%s:%d byte %s already maps to U+%04X, now U+%04X"
                % (text, lineno, seq.hex(), decode[seq], cp)
            )
        if cp in encode and encode[cp] != seq:
            raise UcmError(
                "%s:%d U+%04X already maps to %s, now %s"
                % (text, lineno, cp, encode[cp].hex(), seq.hex())
            )
        decode[seq] = cp
        encode[cp] = seq
    if code_set_name is None:
        raise UcmError("missing <code_set_name>")
    return {
        "code_set_name": code_set_name,
        "mb_cur_max": mb_cur_max,
        "decode": decode,
        "encode": encode,
        "skipped_fallback": skipped_fallback,
    }


def load(key: str) -> dict:
    manifest = __import__("json").loads((ROOT / "ucm_manifest.json").read_text())
    name = next(n for n, f in manifest["files"].items() if f["key"] == key)
    return parse_ucm((UCM_DIR / name).read_text(encoding="utf-8", errors="strict"))


if __name__ == "__main__":
    t = parse_ucm((UCM_DIR / "windows-1252-2000.ucm").read_text())
    print(t["code_set_name"], t["mb_cur_max"], len(t["decode"]), t["skipped_fallback"])
    t = parse_ucm((UCM_DIR / "java-Big5-1.3_P.ucm").read_text())
    print(t["code_set_name"], t["mb_cur_max"], len(t["decode"]), t["skipped_fallback"])
    t = parse_ucm((UCM_DIR / "glibc-EUC_CN-2.1.2.ucm").read_text())
    print(t["code_set_name"], t["mb_cur_max"], len(t["decode"]), t["skipped_fallback"])
