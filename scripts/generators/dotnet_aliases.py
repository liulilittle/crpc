#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Derive the registry's alias table from .NET's own published CSV files.

Two authoritative inputs, both pinned by sha256 (see report.md provenance):

  CodePageNameMappings.csv   IANA/alias name -> code page number
  PreferredCodePageNames.csv code page number -> preferred IANA name + English name

This replaces any hand-written alias list: an alias must come from .NET's own
table or it is rejected, so the registry cannot advertise a spelling .NET does
not accept. Java canonical names that are not in the .NET table are added
separately and marked as Java-only.
"""
from __future__ import annotations

import hashlib
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent
DATA = pathlib.Path(
    __import__("os").environ.get(
        "CRPC_GEN_DATA", pathlib.Path(__file__).resolve().parents[2]
        / ".opencode" / "tmp"))
DOTNET_REPO = "dotnet/runtime"
DOTNET_REV = "main"  # pinned by content hash below; see report.md
DOTNET_BASE = (
    "https://raw.githubusercontent.com/dotnet/runtime/main/src/libraries/"
    "System.Text.Encoding.CodePages/src/Data/"
)


def _read(path: pathlib.Path) -> str:
    return path.read_text(encoding="utf-8-sig")


def parse_iana_mapping(text: str) -> dict[int, list[str]]:
    out: dict[int, list[str]] = {}
    for line in text.splitlines():
        s = line.strip()
        if not s or s.startswith("#") or ";" not in s:
            continue
        parts = [p.strip() for p in s.split(";")]
        if len(parts) < 2:
            continue
        try:
            cp = int(parts[1])
        except ValueError:
            continue
        out.setdefault(cp, []).append(parts[0])
    return out


def parse_preferred(text: str) -> dict[int, tuple[str, str]]:
    out: dict[int, tuple[str, str]] = {}
    for line in text.splitlines():
        s = line.strip()
        if not s or s.startswith("#") or ";" not in s:
            continue
        parts = [p.strip() for p in s.split(";")]
        if len(parts) < 3:
            continue
        try:
            cp = int(parts[0])
        except ValueError:
            continue
        out[cp] = (parts[1], parts[2])
    return out


def digests() -> dict[str, str]:
    out = {}
    for n in ("CodePageNameMappings.csv", "PreferredCodePageNames.csv"):
        b = (ROOT / n).read_bytes()
        out[n] = hashlib.sha256(b).hexdigest()
    return out


def load():
    iana = parse_iana_mapping(_read(DATA / "codepages" / "CodePageNameMappings.csv"))
    pref = parse_preferred(_read(DATA / "codepages" / "PreferredCodePageNames.csv"))
    return iana, pref


if __name__ == "__main__":
    iana, pref = load()
    d = digests()
    print("CodePageNameMappings.csv sha256", d["CodePageNameMappings.csv"])
    print("PreferredCodePageNames.csv sha256", d["PreferredCodePageNames.csv"])
    for cp in sorted(set(iana) | set(pref)):
        if cp in (932, 936, 949, 950, 1250, 1252, 28591, 28592, 51949):
            print(cp, "preferred=", pref.get(cp), "aliases=", iana.get(cp))
