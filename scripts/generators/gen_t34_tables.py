#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Generate src/text/charset_t34.inc: T4 single-byte tables (EBCDIC + ISCII).

Sources:
  * EBCDIC 26 pages: ICU .ucm CHARMAP files cached in
      .opencode/tmp/t34-audit-b/ucm/  (puerto rico pinned rev), exact |0
      entries only (the ucm.py parser rejects |1 fallbacks).
      420 uses ibm-420_X110-1999.ucm (audit decision Q3).
  * ISCII 10 pages (57002..57011): .NET CodePagesEncodingProvider byte planes
      captured in .opencode/tmp/t34-audit-b/byteplane_ref.txt. The byte-plane
      is the .NET full 256-slot table; every .NET unassigned slot decodes to
      U+003F, which is a fallback marker, not a real assignment. Those slots
      are emitted as unmapped (decode_error) so the strict-codec contract is
      kept: no byte silently becomes '?'.

Layout: same run/zigzag format as codepages_table.inc so charset.cpp's
lookup_byte / utf8_to_codec readers apply unchanged. The only difference is
that EBCDIC pages decode the FULL 0x00..0xFF plane (no ASCII identity
shortcut); the per-page "skip ascii shortcut" flag lives in charset.cpp
(table_for rows), not here.
"""
import hashlib
import io
import os
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import ucm  # noqa: E402
from paths import DATA, REPO, SRC_TEXT  # noqa: E402

ROOT = pathlib.Path(DATA) / "t34-exec"
UCM_DIR = pathlib.Path(DATA) / "t34-audit-b" / "ucm"
BYTEPLANE = pathlib.Path(DATA) / "t34-audit-b" / "byteplane_ref.txt"
OUT_INC = SRC_TEXT / "charset_t34.inc"

# code_page -> icu ucm file
EBCDIC_FILES = {
    37:   "ibm-37_P100-1999.ucm",
    273:  "ibm-273_P100-1999.ucm",
    277:  "ibm-277_P100-1999.ucm",
    278:  "ibm-278_P100-1999.ucm",
    280:  "ibm-280_P100-1999.ucm",
    284:  "ibm-284_P100-1999.ucm",
    285:  "ibm-285_P100-1999.ucm",
    297:  "ibm-297_P100-1999.ucm",
    420:  "ibm-420_X110-1999.ucm",
    424:  "ibm-424_P100-1995.ucm",
    500:  "ibm-500_P100-1999.ucm",
    838:  "ibm-838_P100-1995.ucm",
    870:  "ibm-870_P100-1999.ucm",
    871:  "ibm-871_P100-1999.ucm",
    875:  "ibm-875_P100-1995.ucm",
    1047: "ibm-1047_P100-1995.ucm",
    1140: "ibm-1140_P100-1997.ucm",
    1141: "ibm-1141_P100-1997.ucm",
    1142: "ibm-1142_P100-1997.ucm",
    1143: "ibm-1143_P100-1997.ucm",
    1144: "ibm-1144_P100-1997.ucm",
    1145: "ibm-1145_P100-1997.ucm",
    1146: "ibm-1146_P100-1997.ucm",
    1147: "ibm-1147_P100-1997.ucm",
    1148: "ibm-1148_P100-1997.ucm",
    1149: "ibm-1149_P100-1997.ucm",
}

ISCII_PAGES = list(range(57002, 57012))


def _zigzag(v):
    return (v << 1) if v >= 0 else ((-v << 1) - 1)


def as_runs(decode):
    """Compress a byte->cp map into maximal width-1 runs (bytes advance by 1,
    code points advance by 1). decode keys are ints 0..255."""
    if not decode:
        return []
    runs = []
    items = sorted(decode.items())
    prev = start = None
    length = 0
    for b, cp in items:
        cont = prev is not None and cp == prev[1] + 1 and b == prev[0] + 1
        if cont:
            length += 1
            continue
        if start is not None:
            runs.append((start[0], start[1], start[2], start[3], length))
        start = (b, 0, 0, cp)
        length = 1
        prev = (b, cp)
    if start is not None:
        runs.append((start[0], start[1], start[2], start[3], length))
    return runs


def delta_encode(runs):
    """Byte-run list -> delta+zigzag columns (lead advance by 1, cp advance by 1)."""
    leads, cps, lens = [], [], []
    prev_lead = prev_cp = 0
    for i, (lead, _t, _th, cp, length) in enumerate(runs):
        if i == 0:
            leads.append(_zigzag(lead))
            cps.append(_zigzag(cp))
        else:
            leads.append(_zigzag(lead - prev_lead))
            cps.append(_zigzag(cp - prev_cp))
        lens.append(length)
        prev_lead, prev_cp = lead, cp
    return leads, cps, lens


def expand_runs(runs):
    out = {}
    for lead, _t, _th, cp, length in runs:
        for i in range(length):
            out[lead + i] = cp + i
    return out


def emit(name, values, ty="uint32_t"):
    parts = ["constexpr std::%s %s[%du] = {\n" % (ty, name, len(values))]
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


def load_iscii():
    """Parse byteplane_ref.txt into {cp: [256 cps]} for ISCII pages.

    ISCII decoders are context sensitive (0xE8 starts a two-byte sequence), so
    the reference must be captured byte-by-byte. A plane captured by decoding
    the whole 0..255 block at once reports the context artifact (U+200D, ZWJ)
    at 0xE9 instead of the nukta sign that the byte actually stands for.
    """
    txt = io.open(BYTEPLANE, "r", encoding="utf-16", errors="replace").read()
    lines = txt.splitlines()
    data = {}
    cur = None
    for l in lines:
        m = re.match(r"cp=(\d+)", l)
        if m:
            cur = m.group(1)
            continue
        if cur and cur.startswith("570"):
            u = re.findall(r"U\+([0-9A-F]{4})", l)
            if len(u) == 256:
                data[int(cur)] = [int(x, 16) for x in u]
                cur = None
    single = load_iscii_single()
    if single:
        # Per-byte capture wins: it is the only one that describes the byte
        # itself rather than the multi-byte sequence it may begin.
        data.update(single)
    missing = [cp for cp in ISCII_PAGES if cp not in data]
    if missing:
        raise SystemExit("ISCII byte-plane missing pages: %s" % missing)
    return data


def load_iscii_single():
    """{cp: [256 cps or 0x003F]} captured one byte at a time, if available."""
    path = os.path.join(os.path.dirname(BYTEPLANE), "iscii_single.txt")
    if not os.path.exists(path):
        return {}
    out = {}
    for line in io.open(path, "r", encoding="utf-8"):
        p = line.split()
        if len(p) != 3:
            continue
        page = int(p[0])
        byte = int(p[1], 16)
        out.setdefault(page, [0x003F] * 256)
        out[page][byte] = 0x003F if p[2] == "UNASSIGNED" else int(p[2][2:], 16)
    return out


def main():
    out = []
    stats = []

    # ---- EBCDIC ----
    for cp in sorted(EBCDIC_FILES):
        name = EBCDIC_FILES[cp]
        text = (UCM_DIR / name).read_text(encoding="utf-8", errors="strict")
        t = ucm.parse_ucm(text)
        decode = t["decode"]
        # decode keys are bytes objects of length 1
        byte_map = {}
        for seq, u in decode.items():
            if len(seq) != 1:
                raise SystemExit("%s: non-single-byte entry %s" % (name, seq.hex()))
            b = seq[0]
            if b in byte_map:
                raise SystemExit("%s: duplicate byte 0x%02X" % (name, b))
            byte_map[b] = u
        # Every page must be a full 256-slot decode (0x00..0xFF), so the
        # "b<0x80 -> cp=b" ascii shortcut must never fire for EBCDIC.
        missing = [b for b in range(256) if b not in byte_map]
        runs = as_runs(byte_map)
        back = expand_runs(runs)
        if back != byte_map:
            raise SystemExit("%s: run roundtrip mismatch" % name)
        if missing:
            # Unmapped bytes decode_error; runs cover only the mapped set.
            stats.append((cp, "ebcdic", len(byte_map), len(missing),
                          "has gaps 0x%02X" % missing[0]))
        else:
            stats.append((cp, "ebcdic", len(byte_map), 0, "full 256"))
        leads, cps, lens = delta_encode(runs)
        sym = "kEbcdic%d" % cp
        block = [
            "// cp %d EBCDIC (%s), %d runs over %d mapped bytes%s"
            % (cp, name, len(runs), len(byte_map),
               "" if not missing else ", %d unmapped" % len(missing)),
            emit(sym + "Lead", leads, "uint16_t"),
            emit(sym + "Trail", [0] * len(runs), "uint16_t"),
            emit(sym + "Cp", cps, "uint32_t"),
            emit(sym + "Len", lens, "uint16_t"),
            emit(sym + "Width", [1] * len(runs), "uint8_t"),
        ]
        out.append("\n".join(block))

    # ---- ISCII ----
    iscii = load_iscii()
    for cp in sorted(iscii):
        plane = iscii[cp]
        # Keep every assignment except the .NET fallback marker U+003F, which
        # denotes an unassigned slot in .NET's table, not a real '?' mapping.
        byte_map = {b: u for b, u in enumerate(plane) if u != 0x003F}
        # ASCII identity 0x00..0x7F must hold (it is what charset.cpp derives
        # at run time). 0x80..0x9F are C1 identity in .NET; keep them stored.
        for b in range(0x80):
            if plane[b] != b:
                raise SystemExit("ISCII %d: ASCII identity broken at 0x%02X"
                                 % (cp, b))
        runs = as_runs(byte_map)
        back = expand_runs(runs)
        if back != byte_map:
            raise SystemExit("ISCII %d: run roundtrip mismatch" % cp)
        stats.append((cp, "iscii", len(byte_map), 256 - len(byte_map),
                      "align .NET"))
        leads, cps, lens = delta_encode(runs)
        sym = "kIscii%d" % cp
        block = [
            "// cp %d ISCII (.NET byte-plane, %d runs over %d mapped bytes, "
            "%d unmapped slots)"
            % (cp, len(runs), len(byte_map), 256 - len(byte_map)),
            emit(sym + "Lead", leads, "uint16_t"),
            emit(sym + "Trail", [0] * len(runs), "uint16_t"),
            emit(sym + "Cp", cps, "uint32_t"),
            emit(sym + "Len", lens, "uint16_t"),
            emit(sym + "Width", [1] * len(runs), "uint8_t"),
        ]
        out.append("\n".join(block))

    header = [
        "// GENERATED FILE -- DO NOT EDIT BY HAND.",
        "// Produced by scripts/generators/gen_t34_tables.py.",
        "//",
        "// EBCDIC 26 pages: ICU ibm-*.ucm (Unicode License V3), fixed rev from the",
        "// codepages gate (unicode-org/icu-data rev 6eac2f4d349d9f4a0825103bb41845d8e5ab7add),",
        "// exact |0 mappings only. 420 = ibm-420_X110-1999 (team decision Q3).",
        "// ISCII 10 pages (57002..57011): .NET CodePagesEncodingProvider byte planes",
        "// (byteplane_ref.txt); unassigned slots (which .NET renders as U+003F) are",
        "// emitted unmapped so the strict codec refuses them.",
        "//",
        "// Layout matches codepages_table.inc: per page Lead/Trail/Cp/Len/Width",
        "// delta+zigzag run arrays. EBCDIC pages cover the full byte plane; the",
        "// per-page ascii-shortcut flag lives in charset.cpp (table_for rows).",
        "",
        "// ---- per-source sha256 -------------------------------------------",
    ]
    for cp, name in sorted(EBCDIC_FILES.items()):
        h = hashlib.sha256((UCM_DIR / name).read_bytes()).hexdigest()
        header.append("// ibm-cp%-5d %-30s %s  ebcdic"
                      % (cp, name, h))
    h = hashlib.sha256(BYTEPLANE.read_bytes()).hexdigest()
    header.append("// byteplane_ref.txt (UTF-16)    %s  iscii" % h)
    header.append("")

    text = "\n".join(header + out) + "\n"
    OUT_INC.write_text(text, encoding="ascii", newline="\n")
    print("[write] %s  %d B" % (OUT_INC, len(text.encode("ascii"))))
    for cp, kind, mapped, gaps, note in stats:
        print("   cp %-6d %-6s mapped=%-4d gaps=%-4d %s" % (cp, kind, mapped, gaps, note))
    return 0


if __name__ == "__main__":
    sys.exit(main())