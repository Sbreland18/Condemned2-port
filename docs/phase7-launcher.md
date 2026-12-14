# Phase 7: Launcher, local builder and installer

The launcher (`launcher/`, Rust 1.100.1 + Slint 1.19.1) came over from the *Condemned* port in
Phase 0 with only its binary names changed. Its game facts were still *Condemned*'s:
- title 534507D2 and a 27-file manifest;
- the unpacked-xex hash, the `extracted` data folder and the `Condemned` executable name;
- `CONDEMNED_*` CMake settings, XexTool for the xex, and the update remote `Condemned-port`.

So step 2 refused the owner's real copy, and step 3 could not have built the port.

## Milestone 1: retargeted to Condemned 2; xex_unpack.py; Linux toolchain

**Game facts** (all from the owner's dump; `docs/phase0.md`):
- `manifest.rs`: the 85 files of the game partition the port reads, with sizes and SHA-256,
  7,272,079,850 bytes. The `$systemupdate` folder is left out.
- Title ID **534507EF** for the GOD search.
- `UNPACKED_XEX_SHA256` = E56BC008…DADEDAA.
- The step 2 messages count the manifest instead of a fixed 27.
- The search lists only `.iso` files big enough to hold the game's files. Before, the first
  game's 3.4 GB image was listed beside this one.
- `BUILD_SPACE` is 12 GB: a build measured 8.7 GB, plus room for caches.

**Build pipeline** (`pipeline.rs`):
- Data goes to `data/game` with `CONDEMNED2_DATA_DIR` / `CONDEMNED2_RECOMP_DIR`, as the port's
  CMake expects.
- The game executable is `Condemned2`.
- Step 3 runs `python -I tools/xex_unpack.py default.xex default_unpacked.xex` (Phase 6) on every
  OS, so XexTool is no longer needed. Python 3 is now required, where before it was a warning.
- On Linux, pre-flight looks for clang / clang++, CMake, Ninja and python3 on PATH, and the
  XenonRecomp and port configures get `clang` / `clang++`. Before, the Linux launcher refused to
  build at all.
- Manifest paths are joined per component, not with `\`.

**Names and copy:** "Condemned 2" in the window title, header, step copy, About, shortcuts, the
`.desktop` entry, the log zip (`Condemned2-logs-*.zip`), Steam's shortcut name, the update remote
(`Sbreland18/Condemned2-port`) and the download page.
- The download page also gained the Linux / Steam Deck AppImage card and each OS's build needs.

**Verified** (Windows 11, RTX 5090, 2026-12-14):
- `cargo build --release`: 0 warnings. `cargo test --release`: 23 passed, 3 ignored (by-hand tests).
- `CONDEMNED2_DUMP_DIR=source cargo test --release owners_copies_verify`: the GOD package (3.2 s),
  `condemned2.iso` (3.0 s) and the extracted folder (3.0 s) all match the manifest.
- One-click build:
  - command: `Condemned2Launcher.exe --build-headless source/god/534507EF/00007000/1628CD263F62D5DFA186 --local-appdata build/p70/la`;
  - result: exit 0 in 115 s, all 8 steps, 0 compiler warnings in the log;
  - xex_unpack wrote SHA-256 E56BC008…;
  - shader prep: "1389 variants: 1389 compiled now … 0 failed".
- The launcher-built `Condemned2.exe` booted from the launcher's data folder: "Milestone reached:
  VdSwap count 300; exiting with code 0", with 38 achievements read from the XDBF.
- Snapshots of steps 1–3 (`--snapshot`): step 2 shows "all 85 files match, 3.1 s, read in place".

**Limits:**
- The Linux one-click build is untested, because there is no Linux machine with the game. Its
  configure and compile are the same commands the cloud Linux build runs (Phase 6).
