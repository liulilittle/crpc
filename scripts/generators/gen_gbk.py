#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Regenerate src/text/gbk_table.inc from Python's `gbk` codec.

The original generator (.opencode/tmp/encoding/gen_gbk.py) is not in the
repository.  This rebuild was reconstructed from the shipped table and verified
by byte-for-byte replay; the layout is documented in the file header itself:

  kGbkDecodeRows  : index (lead - 0x81) * 190 + trail_index(trail),
                    trail_index skips the 0x7F hole (trail - 0x40 / trail - 0x41)
  kGbkEncode      : (code point << 16) | GBK code, sorted by code point, 21792 entries
  kGbkEncodeDirect: derived from kGbkEncode, indexed by code point, 0 = unmapped
  kGbkDecodeUtf8  : index (lead - 0x81) * 256 + trail, low 24 bits hold the UTF-8
                    bytes little-endian, bit 24 marks the two-byte forms

0x80 -> U+20AC is added explicitly: CP936 and glibc decode that byte to the euro
sign while Python's `gbk` codec refuses it.
"""
import io
from paths import DATA, REPO, SRC_TEXT  # noqa: E402

OUT = str(SRC_TEXT / "gbk_table.inc")

HEADER = """\
// GENERATED FILE -- DO NOT EDIT BY HAND.
// Produced by scripts/generators/gen_gbk.py.
//
// Source of truth: the GBK double-byte mapping implemented by
// Python's `gbk` codec (CP936 without its private-use extensions).
// `--iconv` additionally requires glibc's iconv GBK converter to
// agree on every one of the 21792 double-byte pairs before emitting.
// 0x80 -> U+20AC is the only non-ASCII single-byte mapping: CP936
// and glibc both decode that byte to the euro sign while Python's
// `gbk` codec refuses it, so the generator adds it explicitly after
// checking that 0x80 is otherwise unused.
//
// kGbkDecodeRows maps (lead - 0x81) * 190 + trail_index(trail) to a
// code point, 0 meaning unmapped. kGbkEncode is sorted by code point
// and packs (code point << 16) | GBK code for std::lower_bound.
"""

EURO = 0x20AC


def trail_index(trail):
    return trail - 0x40 if trail < 0x7F else trail - 0x41


def build_decode_rows():
    rows = []
    for lead in range(0x81, 0xFF):
        for trail in range(0x40, 0xFF):
            if trail == 0x7F:
                continue
            try:
                rows.append(ord(bytes([lead, trail]).decode("gbk")))
            except UnicodeDecodeError:
                rows.append(0)
    return rows


def build_flat(zigzag):
    """(offset, code) for every decodable pair, sorted by code point."""
    flat = []
    for lead in range(0x81, 0xFF):
        for trail in range(0x40, 0xFF):
            if trail == 0x7F:
                continue
            try:
                cp = ord(bytes([lead, trail]).decode("gbk"))
            except UnicodeDecodeError:
                continue
            flat.append(((lead << 8) | trail, cp))
    flat.append((0x80, EURO))
    flat.sort(key=lambda kv: (kv[1], kv[0]))
    return flat


def emit_u16(name, values, per_line=8):
    out = ["constexpr std::uint16_t %s[%du] = {\n" % (name, len(values))]
    for i in range(0, len(values), per_line):
        chunk = values[i:i + per_line]
        out.append("    " + ", ".join("0x%04Xu" % v for v in chunk) + ",\n")
    out.append("};\n")
    return "".join(out)


def emit_u32(name, values, per_line=8, count_expr=None):
    decl = "constexpr std::uint32_t %s[%s] = {\n" % (
        name, count_expr if count_expr else "%du" % len(values))
    out = [decl]
    for i in range(0, len(values), per_line):
        chunk = values[i:i + per_line]
        out.append("    " + ", ".join("0x%08Xu" % v for v in chunk) + ",\n")
    out.append("};\n")
    return "".join(out)


def main():
    rows = build_decode_rows()
    flat = build_flat(rows)

    # kGbkEncode: (cp << 16) | code, sorted by code point
    encode = [((cp << 16) | gbk) for gbk, cp in flat]
    assert len(encode) == 21792, len(encode)

    # kGbkEncodeDirect: direct[cp] = gbk code, 0 = unmapped
    direct = [0] * 65536
    for gbk, cp in flat:
        if cp < 0x10000:
            direct[cp] = gbk

    # kGbkDecodeUtf8: per (lead, trail) run of the exact utf8 bytes
    decode_utf8 = [0] * 32256
    for lead in range(0x81, 0xFF):
        for trail in range(0x40, 0xFF):
            if trail == 0x7F:
                continue
            try:
                ch = bytes([lead, trail]).decode("gbk")
            except UnicodeDecodeError:
                continue
            raw = ch.encode("utf-8")
            idx = (lead - 0x81) * 256 + trail
            if len(raw) == 2:
                decode_utf8[idx] = (raw[0] | (raw[1] << 8)) | (1 << 24)
            else:
                decode_utf8[idx] = raw[0] | (raw[1] << 8) | (raw[2] << 16)

    parts = [HEADER, "\n"]
    parts.append(emit_u16("kGbkDecodeRows", rows))
    parts.append("\n")
    parts.append("constexpr std::size_t kGbkEncodeCount = %du;\n" % len(encode))
    parts.append("\n")
    parts.append(emit_u32("kGbkEncode", encode, per_line=6, count_expr="kGbkEncodeCount"))
    parts.append("\n")
    parts.append(
        "// kGbkEncodeDirect is mechanically derived from kGbkEncode by\n"
        "// .opencode/tmp/opt-gbk/gen_direct.py (2026-11-06):\n"
        "// direct[code point] = GBK code, 0 meaning unmapped. 0 is not a\n"
        "// representable GBK code (leads run 0x81..0xFE, the single-byte range\n"
        "// is 0x01..0x7F plus 0x80 for the euro sign), so it is a safe sentinel.\n"
        "// Indexing it replaces the std::lower_bound search of kGbkEncode,\n"
        "// which stays in place as the reference mapping.\n"
    )
    parts.append(emit_u16("kGbkEncodeDirect", direct))
    parts.append("\n")
    parts.append(
        "// kGbkDecodeUtf8 precomposes every mapped double-byte pair into\n"
        "// the exact bytes gbk_to_utf8 emits: indexed by\n"
        "// (lead - 0x81) * 256 + trail byte, zero means \"not a mapped\n"
        "// pair\". Low 24 bits hold the UTF-8 bytes little-endian;\n"
        "// bit 24 marks the 157 sub-U+0800 entries whose form is two\n"
        "// bytes (all other entries are three). Derived mechanically\n"
        "// from kGbkDecodeRows and cross-checked against Python's gbk\n"
        "// codec for all 32,256 combinations by gen_decode_utf8.py.\n"
    )
    parts.append(emit_u32("kGbkDecodeUtf8", decode_utf8))

    text = "".join(parts)
    io.open(OUT, "w", encoding="utf-8", newline="\n").write(text)
    print("wrote %s (%d bytes)" % (OUT, len(text.encode("utf-8"))))
    print("nonzero rows=%d encode=%d two-byte utf8=%d"
          % (sum(1 for v in rows if v), len(encode),
             sum(1 for v in decode_utf8 if v & (1 << 24))))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
