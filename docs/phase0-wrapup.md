# Phase 0 wrap-up: Tooling & Extraction (2026-12-11)

| Spec item (§6, §17.0) | State | Where |
|---|---|---|
| Dump verified and hashed | Done: 44 GOD files, exact sizes, SHA-256 per file | `docs/phase0.md`, `source\god\SHA256SUMS.txt` (local) |
| Target build pinned | Base `default.xex` v0.0.0.1 (no Title Update exists in the dump) | `docs/phase0.md` |
| GOD → ISO → files → unpacked xex | Done (sector-offset flag clear; XexTool `latest` = v7.0) | `docs/phase0.md` |
| XEX facts recorded | Done: title 534507EF, media 2FAB9433, XDK 2.0.6534.1, imports 152 xam + 268 xboxkrnl (v2.0.6683.0) | `docs/phase0.md` |
| Fork branches `condemned2` | Done: XenonRecomp (5 commits on top), XenosRecomp (same as `condemned`) | `docs/project-notes.md` |
| XenonAnalyse → `switch_tables.toml` | 455 tables + 1 found by `find_missed_tables.py` | `tools/switch_tables.toml` |
| Helpers, setjmp/longjmp, invalid_instructions | All verified in Condemned 2's own image | `tools/config.toml` |
| 0 unsupported / 0 switch errors / 0 splits / 0 `// ERROR` | **Done** | `docs/recomp-status.md` |
| `Condemned2Recomp` static library | **Builds: 0 errors, 0 warnings** (clang-cl RelWithDebInfo, 19 s, 131 MB) | `recomp/CMakeLists.txt` |

## Verified
- `powershell -ExecutionPolicy Bypass -File tools\recomp.ps1 -NoBuild` → `exit=0 functions=40210 sub_0=0`,
  `unrecognized: 0 total`, `switch errors: 0`, no other output; `// ERROR` lines: 0.
- `cmake --build build\main --target Condemned2Recomp --parallel` → 161/161 steps, 0 errors, 0 warnings.
- `switch_report.py`: 0 failing; `find_missed_tables.py`: 0; `find_split_functions.py`: 0.
- Hardware: dev PC, RTX 5090 (driver 621.24), clang 23.1.5, CMake 4.4.4, Ninja 1.13.2, VS 2022 BT 14.44, SDK 26100.

## Not done (and why)
- **Host-only build + CI-style ctest** (§17.0 "from day one"): not run yet. The full configure passes;
  next step is `-DCONDEMNED2_HOST_ONLY=ON` + `ctest`, and porting any Condemned game-data tests to
  Condemned 2 values (achievement test references Condemned's xex; launcher manifest still Condemned's).
- `tools/fetch_sdks.py` SDKs not fetched (upscalers, NRD, Vulkan, etc.): needed from Phase 2/4, a new
  download for the owner to approve.
- XenosRecomp's own submodules (dxc-bin, smol-v, xxHash, zstd) not initialised; only `fmt` was needed to configure.
- Distinct Condemned 2 icon badge, launcher hashes / title ID: Phase 7 items, tracked in `open-items.md`.

## Engine differences already seen (risk register §15)
- Archives are `Layer01.Arch02` / `Layer02.Arch02` (+ loose `game\`), not `.Arch00`: new archive version.
- No XUI libraries linked (no XUIRUN/XUIRNDR): the PC Settings menu plan (§8) must be re-thought.
- No `MaxFPS` in `autoexec.cfg`; Bink sections (BINK, BINKDATA, BINKBSS) in the xex: movies are likely Bink, not WMV.
- zlib and parts of the game were built unoptimised (no `.pdata`), which is what tripped the analyzer.
- 66 exception-flagged functions; `__C_specific_handler` scope tables need mid-function resume targets.

## Questions for the owner
1. OK to start Phase 1 (headless boot)?
2. OK to fetch the pinned SDKs with `tools/fetch_sdks.py` when Phase 2 needs them?
