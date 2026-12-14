# Phase 0: extraction (Condemned 2: Bloodshot) — 2026-12-11

All game data stays in `source/` (git-ignored). This file records only facts and hashes.
Every value below was read from the owner's own dump on the dev PC, not copied from *Condemned*.

## Target

**Base `default.xex`, version 0.0.0.1.** No Title Update was supplied (no `.xexp` anywhere in the dump or
the Drive folder). Every guest address in this project is for this build.

## Pipeline

1. GOD container `534507EF\00007000\1628CD263F62D5DFA186` + `1628CD263F62D5DFA186.data\Data0000`–`Data0042`
   (44 files, 7,315,525,632 bytes) downloaded from the owner's Google Drive into `source\god\`; every
   size matched; per-file SHA-256 in `source\god\SHA256SUMS.txt`.
2. GOD → raw GDF image with `tools/god2iso.py`: GDF magic at 0x10000, **sector-offset fix not needed
   (flag clear)**. `source\condemned2.iso` = 7,279,616,000 bytes.
3. `tools/gdf_extract.py` → `source\game\`: 86 files, 65 folders, 7,279,317,482 bytes.
4. `XexTool -e u -c u -o default_unpacked.xex default.xex` (Team-Resurgent/XexTool `latest` release,
   commit ed52481, reports "XexTool v7.0"; there is no `v7.0` tag). Output: "retail unencrypted
   uncompressed". XEX compression stays 1 (basic = raw blocks), so the size is unchanged.

## Hashes (sha256)

| File | Size | sha256 |
|---|---|---|
| GOD header `1628CD263F62D5DFA186` | 45,056 | FB8B60B8220C8E651E8C0C963DBD3BA3B5265696891B618C60943965DEB33B8E |
| default.xex | 10,137,600 | 554B2AE2C3ABFE6F33D6B7C7616E89C725C8008CFF675F481A6DF918110310FD |
| default_unpacked.xex | 10,137,600 | E56BC0089E9614A03D1BC9CA4AF14BF41B18ADC4F69C4EA8762AD5C92DADEDAA |
| XexTool-windows-x64.zip (tool) | 204,885 | E0C8CB74E98E3B87F147786688D9AB13DD755D1FCF5BADC621BC66A4E89501E5 |
| XexTool.exe (tool) | 456,704 | 6BEE827CE254275B2BF9E0AF9AFF0670310CDE2D965E32A3A3B3280CEDF85753 |

## XEX facts

- Name "Condemned 2: Bloodshot", original PE name `Yeti_Xenon_F.exe`
- Title ID **534507EF** (SE-2031), media ID 2FAB9433, version 0.0.0.1 (base 0.0.0.1), disc 1 of 1
- Retail, Title Module, XGD2 only, all regions; uses game voice channel; PAL50 incompatible
- Build timestamp 0x47B8A8C1 = 2008-02-17
- Load address 0x82000000, entry point **0x821791F8**, image size 0xA00000, page size 0x10000
- Export table 0x828C8FAC, default stack 0x40000, 64 TLS slots (data size 16, raw data 0x82972800)
- Sections (0x10000 pages): header/resource 0x82000000–0x82110000, **code 0x82110000–0x828E0000**
  (about 7.8 MB), data 0x828E0000–0x82980000, header/resource 0x82980000–0x82A00000
- One resource, 0x82980000–0x829F23DF, named `534507EF` (XDBF/SPA: achievements, Phase 4)
- Imports: `xam.xex` (152 records), `xboxkrnl.exe` (268 records), both **v2.0.6683.0**
- Static libs, all **XDK 2.0.6534.1**: XAPILIB, XBOXKRNL, LIBCMT, D3D9, D3DX9, XNET, XONLINE, XGRAPHC,
  XAUD, X3DAUD, XMP, XHV
  - vs *Condemned* (2.0.2099): no XACT, XMEDIA, XUIRUN/XUIRNDR/XUIVIDE, XRTLLIB; adds XHV (voice).
    No XUI runtime library linked: the UI is likely not XUI (re-verify before porting the PC
    Settings menu approach, spec §8).
- Ratings ESRB M, PEGI 18, OFLC MA15

## Disc contents

| Path | Size |
|---|---|
| `Layer01.Arch02` | 2,517,228,532 |
| `Layer02.Arch02` | 1,695,172,956 |
| `game\` | 79 files, 3,049,540,632 |
| `$systemupdate\` | 1 file, 7,237,632 |
| `default.xex` | 10,137,600 |
| `autoexec.cfg` | 83 (`DisableMaterialsFromFile 1`, `GPUGuardBand 2`, `LoadUnprefetchedResources 0`) |
| `default.archcfg` | 47 (`d:\Game`, `d:\Layer02.Arch02`, `d:\Layer01.Arch02`) |
| `cmdline.txt` | 0 |

Archive extension is `.Arch02` (vs *Condemned*'s `.Arch00`): the archive format changed (spec §15, re-verify).
No `MaxFPS` in `autoexec.cfg`, unlike *Condemned*.

## Launcher manifest

`launcher/src/manifest.rs` lists the 85 files of the game partition that the port reads, with
their sizes and SHA-256 (7,272,079,850 bytes). It covers every extracted file except
`$systemupdate\` and was computed from `source\game\` on 2026-12-14.
