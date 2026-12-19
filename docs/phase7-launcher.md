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

## Milestone 2: install, uninstall and the rest of §11

**Install and uninstall** (scratch folders, so the owner's `%LOCALAPPDATA%` and Start Menu were not
touched):
- `--local-appdata build/p70/inst/la --shortcut-dir build/p70/inst/sc --no-relaunch --choose install`
  copied the launcher to `Condemned2Launcher\` and made `Condemned 2 Launcher.lnk`. It created the
  builds, logs, mods and profiles folders and `launcher.ini`.
- `--uninstall 2500` (keep profiles): removed the builds and logs and kept profiles, mods and
  settings.
- `--uninstall 2500 --remove-profiles` (with `--shortcut-dir`): removed the shortcut and every
  folder, and the launcher removed itself. Nothing was left.

**Carried over unchanged:**
- covered by `cargo test`:
  - the Mods tab (`library_order_and_assembly`);
  - the opt-in upscaler modules (`modules_come_and_go`);
  - Add to Steam (`shortcuts_round_trip_and_add`: read, add or replace, read back);
  - Save All Logs (`bundle_has_logs_and_settings_but_no_saves`);
  - Stable / Nightly updates (`channels_changelog_and_apply`);
- code only, not exercised this phase:
  - profiles;
  - the DLSS 5 own-files slot;
  - the "Steam is running" refusal and its `shortcuts.vdf` backup;
  - synthesised UI sounds;
  - the hardware diagnostic's Vulkan branch (Linux).

**Not applicable:** the Title Update slot. Phase 0 targets the base xex, and no TU exists in the
owner's dump.

## Milestone 3: Linux launcher

Cloud Linux run at `21570dd` (Ubuntu 24.04.5, clang 18.1.3; the coordinator's container):
- `cargo build --release` with Rust 1.100.1 from `rust-toolchain.toml`: 0 warnings, 3m12s. The
  binary is 28.5 MB; Slint loads X11 / Wayland / GL at run time.
- `cargo test --release`: 24 passed, 0 failed, 3 ignored (by hand), 0 warnings.
- `make-appimage.sh`: appimagetool is not in the container and was not downloaded. The script
  stops with "appimagetool not found: put it on PATH or set APPIMAGETOOL", as intended.
  - It now also finds the binary under `$CARGO_TARGET_DIR`.
- The same run checked the port's C++ build with NRD, both with CMake 3.28 (NRD left out with
  its message) and with CMake 4.4.4 (31 SPIR-V shaders, `libNRD.a`, 691 targets). Both had
  0 warnings, and ctest gave 12 passed and 1 skipped.

**Limits:**
- No AppImage was made: appimagetool is a new download, the owner's call (CLAUDE.md §2).
- The Linux launcher's window was not opened: the cloud container has no display.

## Release v1.0.0 (2026-12-15)

The owner asked for the 1.0.0 files for a GitHub release.
- **Commit:** `cc9b6a1` "Release v1.0.0: launcher version" (launcher 1.0.0 in `Cargo.toml` and
  `Cargo.lock`), a clean tree equal to origin/main, with no game data in `git ls-files`. Checks:
  both C++ trees with 0 warnings, ctest 22/22 and 14/14.
- **No tag was created here.** The owner can create `v1.0.0` on `cc9b6a1` from GitHub's release
  page. Publishing, uploads and signing are the owner's.
- **Windows:** `cargo build --release --locked` with 0 warnings; tests 23 passed and 3 ignored.
  `Condemned2Launcher.exe` is 17,705,984 bytes, sha256
  `730db10ade0766ce62cdf17992e516026a7cc4749e0ea850d68216c32648ad27`.
- **Linux** (coordinator, from `cc9b6a1`): 0 warnings; tests 24 passed and 3 ignored.
  appimagetool 1.9.1 made `Condemned2Launcher-x86_64.AppImage`, 11,717,112 bytes, sha256
  `f1aa0c887583ba985daec6506b5b47c52ed1bb9b8f7fa0605df3476341a9aeba`. Under Xvfb the window shows
  "native PC port v1.0.0".
- **`SHA256SUMS`** (both files, `sha256sum -c` format) is in `launcher/dist/v1.0.0/`
  (git-ignored). The `.exe` line was checked with `sha256sum -c`.
- **Release text:** `docs/release-notes-v1.0.0.md`.

## Download page on GitHub Pages (2026-12-18)

The owner asked for a github.io page like The Royalty Box's.
- **Source:** `launcher/web/`. It gained the badge, three feature cards, the version, a link to
  `SHA256SUMS` and a Linux section. A channel without a published `SHA256SUMS` now turns its
  download links off.
- **Site:** branch `gh-pages` holds only `index.html`, `favicon.svg`, `.nojekyll` and
  `stable/SHA256SUMS` (v1.0.0). For a new release, update the version in the page and copy both the
  page and the new `SHA256SUMS` to that branch.
- **Verified** on a local server (`build/site`), at 1200 px and 375 px: the stable hashes load,
  Nightly says nothing is published and its links are off, and there is no sideways scrolling.
- **Owner's steps:** make the repository public (its Releases links need that, and so does Pages on
  a free plan), then Settings > Pages > Deploy from a branch > `gh-pages`, `/ (root)`.

## Release v0.1.0 (2026-12-14)

The owner approved the tag v0.1.0 and the appimagetool download.
- **Tag:** annotated tag `v0.1.0` on `cf19ffe` (a clean tree, equal to origin/main, with no game
  data in `git ls-files`), pushed. No GitHub Release was made; publishing, hosting and signing are
  the owner's.
- **Windows:** `cargo build --release --locked` with 0 warnings; tests 23 passed and 3 ignored; a
  smoke-test snapshot. `Condemned2Launcher.exe` is 17,705,984 bytes, sha256 `d8a4b35a…8d8e3777`.
- **Linux** (coordinator, Ubuntu 24.04.5, from the tag): 0 warnings; tests 24 passed and 3 ignored.
  appimagetool 1.9.1 made `Condemned2Launcher-x86_64.AppImage`, 11,717,112 bytes, sha256
  `37190c90…199167c7`.
  - Smoke test under Xvfb: the window and the install dialog open, and the diagnostic reports no
    Vulkan GPU (the container has none).
  - Run-time requirement found there: `libxkbcommon-x11` (Debian/Ubuntu `libxkbcommon-x11-0`),
    now named in the script header and on the download page.
- **`SHA256SUMS`** (both files, `sha256sum -c` format) is in `launcher/dist/v0.1.0/`
  (git-ignored), beside the `.exe`.
