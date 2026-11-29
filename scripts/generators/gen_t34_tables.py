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

    # Pinned source-data digests.  Regenerating from tampered or truncated
    # input must fail loud rather than emit a silently-wrong table.
    from paths import require_digest
    T34_UCM = {
        37:   ("ibm-37_P100-1999.ucm",   "8ec1b7019dfdab88bc1b607486d928f2de0ace9fa7b5726056fe46c0ce167e15"),
        273:  ("ibm-273_P100-1999.ucm",   "0a8fb7cc194d50daccc4b5b73af0892341854233865574d0f53b09567a56be49"),
        277:  ("ibm-277_P100-1999.ucm",   "8f212969d38fa5a685a85daffb2187f27dc82d10872d79908a0eadc7a5021db3"),
        278:  ("ibm-278_P100-1999.ucm",   "17ca20985ba3e18bf71c392cbbf44ec5412b54d319b1f4ae8378c6a6b3dae9dd"),
        280:  ("ibm-280_P100-1999.ucm",   "88d76b3adaf20abcb45b1b66d41bb43d3eeee7126284102afd3aefb7851376fc"),
        284:  ("ibm-284_P100-1999.ucm",   "a19fc6ff58a98ad4f656312384ef99f6c4bd9792a4b26b6496aa9c711a41c5dd"),
        285:  ("ibm-285_P100-1999.ucm",   "823ae6a766081b952757823367aee64c2376650e9d3160e19513745eac6e82fe"),
        297:  ("ibm-297_P100-1999.ucm",   "b597986b401c21cf7365a4d3801f6bb31894a4e67396a74bb17d67512e519c80"),
        420:  ("ibm-420_X110-1999.ucm",   "bda13a3422a0d53aebc76a3d48ef28d5bdc447339deeae873c3e8d95f217ff40"),
        424:  ("ibm-424_P100-1995.ucm",   "7813d646109b201edce7629f0026b53e0091bc4ffa7147ab81afa760afd0b237"),
        500:  ("ibm-500_P100-1999.ucm",   "1370a76b4a7f6e1d85e404e1bc29be49367312c6bc5eea5d707a9dfe3626c0df"),
        838:  ("ibm-838_P100-1995.ucm",   "c8b075f2a78c8b0aecb406ff98f1709a05352c1c0ef5349028ba314cd0235261"),
        870:  ("ibm-870_P100-1999.ucm",   "b75f0ab1f64ce37d69d51d62fdf357116b1b1f6ae67d164f5ff4af3bba86adc5"),
        871:  ("ibm-871_P100-1999.ucm",   "05ac7ae91ac8e3edcb4877d17ab0d1e2cb9a2ca4f30575ba1db951b01e4ac095"),
        875:  ("ibm-875_P100-1995.ucm",   "c77699ab4daffc76b16f7201c2204b64703180073d0efcf2dab696fb8a3b4a3d"),
        1047: ("ibm-1047_P100-1995.ucm", "f6de10bcf4f3316a05e9bba055999c1062a0a0c1968d937a724ed0a72e0f1e55"),
        1140: ("ibm-1140_P100-1997.ucm", "8f95b217dc6eec1bf0c694b29e952098922e09184a8956d35b3d2061f9e82e24"),
        1141: ("ibm-1141_P100-1997.ucm", "20f4a0d39aac9d4533b63e01d7cb3c8a2745415218a11008cb65e21dafcb29db"),
        1142: ("ibm-1142_P100-1997.ucm", "7cc8cb357d427480d20e02995013bae08501fd1f88cc9d6a17c26ad1c3a35ccc"),
        1143: ("ibm-1143_P100-1997.ucm", "15f34e47ba48e5037e65077bae4d894c7032ff2ff9667e5390bf1dd3d239c9c6"),
        1144: ("ibm-1144_P100-1997.ucm", "05f90508a3ef58d322ce0f723b6b6d55b004ea4ffdb920e765fb267b93b3c811"),
        1145: ("ibm-1145_P100-1997.ucm", "19214813c8cda58eb02d17b3d33a9c3681265ec33be0d3f0fb884019f6ab34ca"),
        1146: ("ibm-1146_P100-1997.ucm", "47cdab6c14ff793a3d0b611c78a5298ed9bf9b79431ad2a4086b9537a1775fe3"),
        1147: ("ibm-1147_P100-1997.ucm", "a0ff0dc559e6ccc00fa1c461be3eb458b4fe23a6c2d66a13ac62eeaaeb9f54d0"),
        1148: ("ibm-1148_P100-1997.ucm", "f0f393fa3274ce5e1a966a3ccfb7416051427b98194f19bbb5efc79938007e9e"),
        1149: ("ibm-1149_P100-1997.ucm", "a9cd03b4d79ef568c8674d2dd24c7920cd33e06cb27bd84a950c9136ae460448"),
    }
    BYTEPLANE_DIGEST = "337208ddbd3543be76ca6ebd5e0f4bebbf9f6548f15decb36bb530075eecfd9e"
    for cp, (name, digest) in sorted(T34_UCM.items()):
        require_digest(UCM_DIR / name, digest)
    require_digest(BYTEPLANE, BYTEPLANE_DIGEST)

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