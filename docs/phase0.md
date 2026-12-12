# Phase 0: extraction (Condemned 2: Bloodshot)

All game data stays in `source/` (git-ignored). This file records only facts and hashes.
Values marked TBD are filled from the dump and the XEX header, never copied from *Condemned*.

## Source dump

- GOD container `534507EF\00007000\1628CD263F62D5DFA186` + `1628CD263F62D5DFA186.data\Data0000`–`Data0042`
  (44 files, 7,315,525,632 bytes), copied from the owner's Google Drive into `source\god\`.
- Title Update: none supplied. Target: base `default.xex` (pinned until the owner says otherwise).
- Per-file SHA-256: `source\god\SHA256SUMS.txt` (local), summarised below once verified.

## Pipeline

1. GOD → raw GDF image (`tools/god2iso.py`). Sector-offset flag: TBD.
2. Extract (`tools/gdf_extract.py`). File count / total bytes: TBD.
3. Decrypt / decompress the xex (`XexTool -e u -c u` or `tools/xex_unpack.py`): TBD.

## Hashes (sha256)

| File | Size | sha256 |
|---|---|---|
| GOD header `1628CD263F62D5DFA186` | 45,056 | TBD |
| default.xex | TBD | TBD |
| default_unpacked.xex | TBD | TBD |

## XEX facts (TBD)

Title ID (folder says 534507EF; confirm from header), media ID, version, build timestamp, load address,
entry point, image size, page size, TLS slots, default stack, import libraries with record counts and
versions, XDK static libraries, disc contents.
