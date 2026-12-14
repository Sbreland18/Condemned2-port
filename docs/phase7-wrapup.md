# Phase 7 wrap-up: launcher, local builder and installer

Details, commands and results are in `docs/phase7-launcher.md`.

| CLAUDE.md §11 item | State | Where |
|---|---|---|
| Re-theme for Condemned 2 (SCU / forensic palette, fonts, grain, Reduced Motion / High Contrast, synthesised sounds) | Done. The theme carried over; names, copy, title ID and the download page are Condemned 2's | milestone 1 |
| 1. Hardware Diagnostic (D3D12 on Windows; Vulkan 1.3 + ray queries on Linux) | Carried over. Windows snapshot taken; the Linux branch builds but was not shown | milestones 1, 3 |
| 2. Locate Evidence (scan, GOD / ISO / folder, SHA-256 against phase0, disk space) | Done. The 85-file manifest, title 534507EF and a 12 GB space check (measured 8.7 GB). The owner's GOD, ISO and folder each verify in about 3 s | milestone 1 |
| Optional Title Update slot | Not applicable: base xex, no TU in the dump (Phase 0) | milestone 2 |
| 3. Reconstruct & Launch (pre-flight → files → unpack → XenonRecomp → recompile → configure → compile → shader prep) | Done on Windows. One click from the GOD package: exit 0 in 115 s, 0 warnings, 1389 shader variants with 0 failed, and the built game boots | milestone 1 |
| Unpack via the cross-platform unpacker | Done: `tools/xex_unpack.py` on every OS; XexTool is no longer needed | milestone 1 |
| Linux builder | Done in code (clang / clang++, CMake, Ninja, python3 on PATH). Not run with the game | milestone 1 |
| Install / Run Portable / shortcuts / uninstall | Done. Tested in scratch folders: install, keep-profiles uninstall, full uninstall with the launcher removing itself | milestone 2 |
| Profiles, Mods tab, upscaler modules, DLSS 5 slot, Save All Logs, Stable / Nightly updates | Carried over. Five have `cargo test` coverage (the list is in the notes); the update remote is now `Condemned2-port` | milestone 2 |
| Add to Steam | Code and the `shortcuts.vdf` round-trip test pass. The real Steam test is the owner's (below) | milestone 2 |
| Download page (`launcher/web/`) | Updated: Condemned 2, the Linux / Steam Deck AppImage card, build needs per OS. Not hosted | milestone 1 |
| AppImage | The script is ready and honours `CARGO_TARGET_DIR`. Not built: appimagetool is a new download | milestone 3 |
| Windows `.exe` | Built: `launcher/target/release/Condemned2Launcher.exe`, 0 warnings | milestone 1 |

**Verified:**
- Windows 11, RTX 5090: `cargo build --release` with 0 warnings; `cargo test --release` 23 passed,
  3 ignored.
- The port's C++ build has 0 warnings and ctest passes on both trees (13/13 and 21/21).
- Linux (cloud, Ubuntu 24.04): launcher with 0 warnings, 24 passed and 3 ignored.

**Not done, and why:**
- **Owner's steps** (CLAUDE.md §2, §16):
  - the first `v*` tag and GitHub Release uploads (`.exe`, AppImage, `SHA256SUMS`);
  - hosting the download page;
  - code signing;
  - a real Add to Steam test (Steam closed, `shortcuts.vdf` backed up);
  - downloading appimagetool to make the AppImage.
- **The Linux one-click build and the Linux launcher window:** no Linux machine with the game and a
  display.

**Questions for the owner:**
1. Do you want a first release? If so, tell me the tag name, for example `v0.1.0`. I would build
   the `.exe` and `SHA256SUMS`, and you would publish the release and host the page.
2. May I download appimagetool (from its GitHub releases) so the build can produce
   the AppImage? It would go into a git-ignored folder.
3. Would you run Add to Steam once on your PC with Steam closed? The launcher keeps a backup of
   `shortcuts.vdf`.

All phases in CLAUDE.md §17 are now through their first pass.
