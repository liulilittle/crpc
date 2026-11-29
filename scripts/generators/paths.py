# -*- coding: utf-8 -*-
"""Repository and source-data roots shared by the table generators.

REPO is derived from this file's location, so a checkout works anywhere.
DATA holds the third-party source files (Unicode Character Database, ICU
.ucm tables, OpenCC dictionaries, pypinyin data, ..). It defaults to the
historical <repo>/.opencode/tmp layout and can be overridden:

    set CRPC_GEN_DATA=D:\\gen-data
    python scripts/generators/gen_codepages.py

See scripts/generators/README.md for what each generator needs.
"""
import os
import pathlib

REPO = pathlib.Path(__file__).resolve().parents[2]
DATA = pathlib.Path(os.environ.get("CRPC_GEN_DATA", REPO / ".opencode" / "tmp"))
SRC_TEXT = REPO / "src" / "text"


def require(path):
    """Fails loudly instead of producing a truncated table."""
    if not pathlib.Path(path).exists():
        raise SystemExit(
            "missing source data: %s\n"
            "run scripts/generators/fetch_sources.py or set CRPC_GEN_DATA"
            % path)
    return path


def require_digest(path, expected_sha256):
    """Fail loudly if the source data's sha256 does not match the pinned
    digest.  A generator must never silently emit a table from tampered or
    truncated source data."""
    import hashlib
    p = pathlib.Path(path)
    if not p.exists():
        raise SystemExit(
            "missing source data: %s\n"
            "run scripts/generators/fetch_sources.py or set CRPC_GEN_DATA"
            % path)
    actual = hashlib.sha256(p.read_bytes()).hexdigest()
    if actual != expected_sha256:
        raise SystemExit(
            "source data digest mismatch for %s:\n"
            "  expected %s\n"
            "  actual   %s\n"
            "refuse to regenerate from possibly-tampered input" % (path,
                                                                  expected_sha256,
                                                                  actual))
    return path
