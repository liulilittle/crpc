# Upstream sources and pinned revisions

Each row names the corpus a generator consumes, where it came from, and the
revision it was pinned to. The generators re-verify content hashes where the
format carries them (`.ucm` manifest, `.inc` file headers); this file is the
human-readable companion.

## ICU `.ucm` charmap tables

- Used by: `gen_codepages.py` (T1/T2 pages), `gen_t34_tables.py` (EBCDIC).
- Source: `https://github.com/unicode-org/icu-data`, directory
  `charset/data/ucm/`.
- Pinned revision: `6eac2f4d349d9f4a0825103bb41845d8e5ab7add`.
- Per-file sha256: `codepages/ucm_manifest.json`.
- Licence: Unicode License V3 (`ICU_DATA_LICENSE`).

## .NET code page name tables

- Used by: `dotnet_aliases.py` (and through it `gen_registry.py`).
- Source: `https://github.com/dotnet/runtime`, `src/libraries/System.Text.Encoding.CodePages/src/Data/`.
- Pinned: by content hash in `report.md` (the file itself records the sha256
  of both CSVs on load).
- Files: `CodePageNameMappings.csv`, `PreferredCodePageNames.csv`.

## ISCII byte planes

- Used by: `gen_t34_tables.py`.
- Source: `System.Text.Encoding.CodePages` `Encoding.GetEncoding(57002..57011)`,
  captured per byte (`byteplane_ref.txt`, UTF-16).
- Pinned: content hash printed into the `charset_t34.inc` header.

## CNS 11643

- Used by: `gen_cns.py`.
- Source: Unicode Consortium `CNS11643.TXT`, table version 2.0.
- Pinned: by content hash in the generated header.

## Unicode Character Database

- Used by: `gen_unicode.py`.
- Version: **16.0.0**.
- Files: `UnicodeData.txt`, `SpecialCasing.txt`, `CaseFolding.txt`,
  `PropList.txt`, `DerivedCoreProperties.txt`, `DerivedNormalizationProps.txt`,
  `auxiliary/GraphemeBreakProperty.txt`, `emoji/emoji-data.txt`, plus the
  conformance files `NormalizationTest.txt` and `GraphemeBreakTest.txt`.
- Source: `https://www.unicode.org/Public/16.0.0/ucd/`.
- Self-validation: the generator replays both conformance files before emitting.

## OpenCC dictionaries

- Used by: `gen_t2s.py`.
- Version: js-opencc **1.3.6**, `data/official/` (mirror of OpenCC
  `data/dictionary/`).
- Source: `https://cdn.jsdelivr.net/npm/js-opencc@1.3.6/data/official/`,
  upstream `https://github.com/BYVoid/OpenCC`.
- Licence: Apache-2.0.
- Per-file sha256: recorded in the `t2s_table.inc` header.

## Phonetic corpora

- Used by: `gen_zhuyin.py`.
- libchewing data (`word.csv`, LGPL-2.1):
  `https://github.com/chewing/libchewing-data`.
- McBopomofo `BPMFBase.txt` (MIT): `https://github.com/OpenVanilla/McBopomofo`.
- The bridge into zhuyin readings reuses `pinyin_table.inc`, so the two tables
  must be regenerated in that order.

## pypinyin

- Used by: `gen_pinyin.py` (and `gen_zhuyin.py` for the syllable bridge).
- Version: **0.55.0**, read from the installed package's `pinyin_dict.json`
  and `phrases_dict.json`.
- Not part of the data directory: install it (`pip install pypinyin==0.55.0`).
