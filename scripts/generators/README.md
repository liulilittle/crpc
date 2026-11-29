# Table generators

Every `.inc` under `src/text/` is generated; none is edited by hand. These
scripts produce them, so a table fix and a generator fix land together (a
missing generator is how `D-14` — a hand-corrected table silently reverted by
the next re-run — happens).

## What is here

| Script | Writes |
|---|---|
| `gen_codepages.py` | `src/text/codepages_table.inc` |
| `gen_registry.py` | `charset_canonical.inc`, `charset_dotnet.inc`, `charset_java.inc`, `charset_entries.inc`, `charset_alias_off.inc`, `charset_alias_pool.inc` |
| `gen_t34_tables.py` | `charset_t34.inc` (EBCDIC + ISCII) |
| `gen_cns.py` | `charset_cns.inc` (CNS 11643 planes 1-2) |
| `gen_gbk.py` | `gbk_table.inc` |
| `gen_unicode.py` | `unicode_data.inc` |
| `gen_t2s.py` | `t2s_table.inc` |
| `gen_zhuyin.py` | `zhuyin_table.inc` |
| `gen_pinyin.py` | `pinyin_table.inc` |

`ucm.py`, `verify.py` and `dotnet_aliases.py` are shared helpers of
`gen_codepages.py` / `gen_registry.py`.

## Running

```sh
python scripts/generators/gen_t2s.py        # writes src/text/t2s_table.inc
git diff --stat src/text/t2s_table.inc      # must be empty for a clean re-run
```

`paths.py` derives the repository root from the script's own location, so a
checkout works anywhere. The third-party **source data** is not in the
repository (17 MB of UCD, ICU `.ucm`, dictionary and phonetic corpora). It is
read from `CRPC_GEN_DATA`, defaulting to the historical
`<repo>/.opencode/tmp` layout.

## Source data each generator needs

| Generator | Path under `CRPC_GEN_DATA` | Size |
|---|---|---|
| `gen_codepages.py` | `codepages/ucm/` (34 ICU `.ucm`), `codepages/ucm_manifest.json`, `codepages/{CodePageNameMappings,PreferredCodePageNames}.csv` | 3.0 MB |
| `gen_t34_tables.py` | `t34-audit-b/ucm/` (26 `.ucm`), `t34-audit-b/byteplane_ref.txt` | 265 KB |
| `gen_cns.py` | `reverify4/cns11643_raw.txt` | 419 KB |
| `gen_unicode.py` | `unicode-replay/ucd/` (8 UCD files, Unicode 16.0.0) | 5.1 MB |
| `gen_t2s.py` | `t2s/dictionary/` (OpenCC `STCharacters.txt`, `TSCharacters.txt`, `STPhrases.txt`, `TSPhrases.txt`) | 2.0 MB |
| `gen_zhuyin.py` | `audit-b-phonetic/` (BPMFBase + word.csv corpora) | 7.3 MB |
| `gen_pinyin.py` | the `pypinyin` 0.55.0 package (from site-packages, not the data dir) | — |
| `gen_gbk.py` | Python's own `gbk` codec | — |
| `gen_registry.py` | reuses `gen_codepages.py`'s data | — |

UPSTREAM.md records where each corpus came from and its pinned revision.

## Verification

Each generator writes to `src/text/` directly and prints its own counts.
Re-running on unchanged inputs must produce a byte-identical file: compare
`git hash-object --path <p> <p>` before and after (the working tree is CRLF for
some files under `core.autocrlf`; the blob is LF). Every generator also
re-checks its own source counts and exits non-zero rather than emitting a
truncated table.

Several generators additionally self-validate: `gen_unicode.py` runs the
UCD's `NormalizationTest.txt` and `GraphemeBreakTest.txt`; `gen_t2s.py` checks
every phrase key against its source, and `gen_registry.py` refuses to write a
row count below its floor.
