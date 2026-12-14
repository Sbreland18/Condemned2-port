# CLAUDE.md — <GAME TITLE>, Xbox 360 Native PC Port (Static Recompilation + Path Tracing)

> **How to use this file.** This is the master spec for the next port. It is distilled from two finished
> projects:
> - ***Condemned*** (`Sbreland18/Condemned-port`);
> - ***Condemned 2: Bloodshot*** (`Sbreland18/Condemned2-port`, 2026-12-11 → 2026-12-14, released as v0.1.0).
>
> Replace every `<…>` placeholder at project start. Keep every section, including the owner's standing
> requests in §3 and the working protocol in §19: they were asked for in the earlier projects and apply
> again unless the owner says otherwise.
>
> **Lineage rule.** Host-side code carries over from the previous port. **Guest-side facts never do.**
> Addresses, struct layouts, hashes, archive formats, shader containers, light lists and UI scenes from an
> earlier game are evidence of *where to look*, never values to reuse. Sections marked **⚠ RE-VERIFY** list
> what usually changes between titles.

---

## 1. Project Overview & Target Architecture

* **Goal:** a native x86-64 PC port of the Xbox 360 title **<GAME TITLE>**, built by static recompilation
  (zero run-time CPU emulation). It ships the full feature set the Condemned ports shipped:
  - D3D12 and Vulkan backends behind one RHI; HDR10; unlocked frame rate; ultrawide and true 16:10;
  - DLSS / FSR / XeSS upscaling and frame generation (2x–6x); Reflex / Anti-Lag 2 / XeLL;
  - hybrid ray tracing, ReSTIR GI and path tracing; DXR 1.2 (SER, OMM);
  - neural rendering (NRC, NTC, SM 6.10 LinAlg);
  - Photo Mode; achievements with pop-ups and in-game lists; a native PC Settings menu with a Controls page;
  - offline-safe multiplayer;
  - Linux / Steam Deck support;
  - a themed Rust + Slint launcher / local builder (Windows `.exe` and Linux AppImage).

* **Source artifacts:** the owner's own Xbox 360 dump: a GOD container, an `.iso`, or the extracted
  `default.xex` plus game data, with an optional Title Update `.xexp`.
  - Condemned 2's dump came as a GOD package in the owner's Google Drive. Download it into git-ignored
    `source/`, and check every file's size and SHA-256 (`source/god/SHA256SUMS.txt`).
  - **Title ID, media ID, GOD folder name, file list, sizes and SHA-256 are TBD in Phase 0.** Read them from
    the XEX header and the dump, record them in `docs/phase0.md`, and generate the launcher's manifest from
    the extracted files in the same phase (§11; Condemned 2 forgot this until Phase 7).
  - Decide in Phase 0 whether the target is the base xex or the one with the final Title Update applied,
    and pin it: every address depends on it.

* **Core toolchain** (versions pinned in Condemned 2; check for newer at project start and record the choice
  in `docs/third-party-licenses.md`):
  - **Build:** CMake 4.4.4 (3.20+ minimum; **3.30+ where NVIDIA NRD is built**), Ninja 1.13.2, Clang 23.1.5
    (18+ works: `clang-cl` + `lld-link` on Windows, `clang++` on Linux), C++20/23, MSVC headers/libs and
    Windows SDK 10.0.26100 from VS 2022 Build Tools (`vcvars64.bat`). **Never MSVC `cl.exe` for `/recomp/`.**
  - **CPU translation:** `XenonRecomp` / `XenonAnalyse`, fork `Sbreland18/XenonRecomp`. Create a
    `<game>` branch from the newest port's branch (`condemned2`), which carries every generic fix (§13.1).
  - **Shader translation:** `XenosRecomp`, fork `Sbreland18/XenosRecomp`, the same way (legacy containers,
    bare microcode, run-time loop constants, depth exports, the native 0x102A1100/1101 reader).
  - **Graphics:** D3D12 (Agility SDK 1.621.0, DXC 1.10.2611 for SM 6.9/6.10, DXR 1.2) and Vulkan from day
    one (Vulkan-Headers 1.4.363, volk 1.4.350, VMA 3.5.0).
  - **Platform:** SDL3 3.4.22 (static submodule), XAudio2 on Windows and SDL audio elsewhere, FFmpeg n9.1
    (libavcodec WMA Pro / XMA only, LGPL), zlib 1.4, Dear ImGui 1.93.1.
  - **SDKs**, all fetched by `tools/fetch_sdks.py` into git-ignored folders and pinned by version and SHA-256:
    - Streamline 2.14.16, FidelityFX SDK v2.4.0, XeSS SDK 3.0.2, Anti-Lag 2 SDK 2.0.0a;
    - NRD 4.18.0 (+ ShaderMake, MathLib), NRC SDK 0.16.0.0 (+ CUDA 13.3.1 redist pieces), LibNTC 0.10.1;
    - DirectStorage 1.4.0.
  - **Launcher:** Rust 1.100.1 (`launcher/rust-toolchain.toml`, per-user rustup, no admin); Slint 1.19.1
    under the Royalty-free Desktop License 2.0 (`AboutSlint` on the About screen); `Cargo.lock` committed.
  - **Packaging:** appimagetool 1.9.1 from its GitHub release, **not "continuous"** (sha256
    ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0, MIT).

* **Reference implementations:**
  - *UnleashedRecomp*: kernel shims, PPC context, RHI.
  - **Xenia**: the ground truth for xboxkrnl/xam behaviour, GPU registers, XMA, PM4 and the APU. Match its
    values and return codes.
  - The two Condemned ports: everything §4 marks reusable.
  - The **Longshot Launcher** model for the launcher.

* **Dev hardware:** RTX 5090, Windows 11 26300, NVIDIA driver 621.24. There is no Linux PC and no Steam
  Deck: use a cloud Linux container for Linux builds (§10). There is no AMD or Intel GPU.

---

## 2. Prime Directives (Non-Negotiable)

* **Never manually edit `/recomp/`.** Everything there is generated. Fixes go in `/patches/` hooks,
  `tools/config.toml`, `tools/switch_tables.toml`, or the recompiler fork.
* **Never hallucinate memory addresses, struct layouts or kernel ordinals.** Verify each against
  disassembly, `ppc_func_mapping.cpp` or run-time logs. A previous game's address is not evidence. When a
  hook is ported, re-find the function by its code pattern or call sites, and quote this game's
  instructions above the hook.
* **No silent stubs, and no stubs that "succeed" without filling outputs.**
  - Unimplemented imports log their name, ordinal, r3–r8 and `ctx.lr`.
  - A success-returning stub writes every output the caller reads; otherwise it returns Xenia's failure.
  - Intentional no-ops carry `// VERIFIED_NOOP:` with the reason.
* **Preserve baseline rasterization.** RT, path tracing and neural rendering (`/runtime/rt/`) stay
  decoupled from `/runtime/gpu/`. Every RT feature is **off by default** behind its own `graphics.ini` key;
  presets may turn some on. A raster-only run logs no BLAS/TLAS/NRD/NRC work.
* **Respect the RHI boundary.** D3D12 calls only in `/runtime/gpu/d3d12/`, Vulkan calls only in
  `/runtime/gpu/vulkan/`. The RHI gains only what both backends implement or report as unavailable.
* **Never distribute copyrighted game assets.** Game data lives in git-ignored `source/`. Also ignored:
  - `*.xex`, `*.xexp`, `*.iso`, `Data####`, archives, movies;
  - `recomp/generated/`, edited UI packages, any mod built from game data;
  - SDK folders, `launcher/dist/`, `build*/`.

  Check `git status` and `git ls-files` before every push. Hashes and file lists of the game are facts and
  may be committed; the files may not.
* **Ask before new downloads, installs, or anything outside the repo.** This covers SDKs, toolchains,
  drivers, profilers, Steam `shortcuts.vdf` edits, releases, tags, code signing and hosting. They are the
  owner's call (§3 lists the standing approvals). Nothing installed may need admin rights unless the owner
  approves that one install.
* **Original assets only.** Icons, UI sounds and themes are made for the port (for example a badge drawn
  from geometry in `tools/icon/make_icon.py`, distinct per game). Nothing is lifted from the game's or
  publishers' artwork.
* **Never touch the owner's real profile, saves or Start Menu in tests.** Use scratch `--config-dir`,
  `--save-dir`, `--local-appdata` and `--shortcut-dir` under `build/`.

---

## 3. The Owner's Standing Requests (asked for in the Condemned projects; apply again)

These came from the owner during the projects, beyond the base spec. Build them in at the phases shown,
unless the owner says otherwise for this game.

| # | Request (owner's words where quoted) | Phase | How it was done in Condemned 2 |
|---|---|---|---|
| 1 | **Offline multiplayer:** "create an offline version of the multiplayer and allow the player to fill up the other players with AI bots if possible" | 3 | System Link runs on a virtual LAN inside the process (`SystemLinkOffline = on` by default; owner chose "On by default"). Hosting alone works. Nothing leaves the PC (no `ws2_32`). Bots: first check whether the game has any. Condemned 2 had none, so bots were offered as a separate project and not built. Ask the owner again |
| 2 | **"Remove the Xbox live option so no one clicks it… leave the system link to say System Link (offline)"** | 3 | `patches/multiplayer_menu.cpp`: in-memory bytecode edits to the Scaleform menu movie as the archive reader hands it out. One entry, "System Link (offline)", in the first row; `off` restores the original |
| 3 | **Keyboard / mouse defaults from the game's own manual.** "Build the controls off of the list", **not** by replaying the owner's play session ("Don't replay my session… this is taking way too long on mouse controls") | 3 | Defaults in `bindings.ini` follow the manual's controller list. Mouse aim is added to the right stick's output, so the game's own limits apply. Mouse buttons map to the triggers (dual-fist melee) |
| 4 | **"An options menu built into the UI and the start menu to customize keyboard controls"** | 4 | PC Settings row in the game's own Options menu (main menu and in game) → a Controls tab: every keyboard / mouse binding, two slots each, rebind by pressing the key, plus mouse aim, sensitivity, invert, gyro and button prompts |
| 5 | **"Turn the unlocked frame rate on by default"** | 4 | `UnlockFrameRate = on` by default, after the fixed-tick audit showed the game clock tracks real time within 0.1% |
| 6 | **Match the monitor's shape by default** (owner chose "Match my monitor (auto)") | 4 | `AspectRatio = auto`: Hor+ above 16:9 (ultrawide), Vert+ at 16:10, UI centred, HUD anchors fixed, full-screen overlays checked at the edges |
| 7 | **HDR, borderless / VRR and the background frame cap must not drop off the plan** | 4 | HDR10 with paper white / peak / black-level calibration; borderless (Alt+Enter / F11); tearing for VRR; background FPS cap; pause on focus loss |
| 8 | **"An in game UI/menu built into the game to access the achievements"** (as in the first port) | 4 | `AchievementsInPauseMenu = on`: an Achievements row in the pause menu opens the list, styled like the game's menus. The game's own Extras > Achievements reads the port's store through `XamUserCreateAchievementEnumerator`. Also: pop-ups, an Achievements tab in PC Settings, and a pop-up position and sound |
| 9 | **"Move through the rows with pointing"**: mouse pointing in the port's menus | 5 (do it in 4 next time) | Hover selects the row; click a tab to switch; click the left or right third of a value to step it; click a binding slot to rebind. The cursor is released while a panel is open |
| 10 | **A distinct icon for this game** (the owner noticed the window still said "Condemned" with the old icon) | 0 | Rename every window title, exe and target at scaffold time, and draw a new badge (Condemned 2: a crimson "2" inside the case-file ring) |
| 11 | **Check fights / feel with the owner's help instead of guessing.** The owner played a few combat scenes and an 8-minute session when scripted input could not reach a fight | 3–4 | Ask the owner for a short session when a check needs a real fight. Scripted input cannot judge feel; do not replay the owner's recorded input unless asked |
| 12 | **Push tested commits without asking** ("Yes, for all remaining phases") | 3+ | Clean builds (0 warnings), all ctests passing and no game files go to main. Tags, releases, downloads and installs still need the owner |
| 13 | **"When you are done with phase 6, proceed onto the next phase without any acknowledgement from me"** | 6 → 7 | Ask the owner at project start whether phases may chain without a go-ahead; record the answer in memory |
| 14 | **First release v0.1.0** after Phase 7: the tag is pushed by Claude; the GitHub Release, uploads, hosting and signing are the owner's | 7 | §11 "Release" |
| 15 | **Add to Steam** tested by the owner on the real Steam install (Steam closed, `shortcuts.vdf` backed up). It worked | 7 | §11 |
| 16 | **Every feature reachable from the in-game PC Settings**, including ray tracing, path tracing and neural rendering. The owner found that Phase 5 features were ini-only | 5 | A **Ray Tracing** page after Graphics, plus a **Preset** row at the top of Graphics. Rows the GPU / backend can't run, and children of an off parent, are greyed out with a reason. Rows apply live, or say "Applies after restart". RT stays off by default. Then **everything added in Phase 5** was reviewed for an in-game control; the table (feature → key → menu place, or why it stays ini-only) is in `docs/phase5-rt.md` "In-game controls". Build the page in Phase 5 next time, not after |
| 17 | **"I would like photo mode to be an option available in the games pause menu to initiate"** | 4–5 | Asked after Phase 7. In Condemned 2 the pause menu had no spare row (the PC-only Exit row already carries Achievements), so a second added row needs the pause movie to grow: a new text field and frame, plus every pause mode's Up / Down / A code. Done in Phase 5 milestone 12: the Scaleform build had no `createTextField`, so the row was made the way the menu makes its rows, by the menu sprite's timeline (a new frame, a copied text field and splat, placed in bytes freed by rewriting long tag headers as short ones), and A reached the port through a `PlaySound` call carrying a marker string, since `Global.Exit`'s wrapper passes no arguments. `CONDEMNED2_AS_LOG=1` (ActionScript traces in the port log) found every problem. Next time, plan both rows (Achievements, Photo Mode) together when the pause menu is first edited, and build the trace logger first |
| 18 | **The mouse in the game's own menus** (hover selects, click picks, right click / mouse back is B, the wheel scrolls, the cursor shows only in menus) | 3�4 | Asked after Phase 7. The 360 Scaleform build has the mouse compiled in but switched off: turn on the view's mouse support (EnableMouseSupport, a byte the advance checks), feed moves and buttons at the movie object's advance (one button change per frame), and add a hover routine to the menus' base class. In Condemned 2 the routine went where trace statements were (re-encoded tags, same lengths), with `Mouse.getTopMostEntity` + `hitTestDisable` to look through dimmers and highlight art, rows matched by name to frame labels, and clicks sent back as a marker through `Global.PlaySound` so the host presses A on the game's own key path. Screens drawn on 3D "kit" panels don't hit-test. Next time, plan it with the first menu edits in Phase 3 and look for the engine's own cursor code first |

Decision-card answers from Condemned 2, as precedents to offer again as defaults:
- a new **private** repo per game;
- XexTool for Phase 0, with the cross-platform unpacker built in Phase 6. **Next time build
  `tools/xex_unpack.py` in Phase 0** and check it against XexTool from the start;
- fetch all pinned SDKs when Phase 2 needs them;
- a clean-room archive decoder rather than an LGPL dependency;
- the archive unpacker before the stub audit;
- offline AI bots after mouse look and mods;
- no profiler download (WPA "Not now");
- the SM 6.10 developer driver approved, then deferred while the owner was away. Its rollback is through
  Device Manager's saved copy, not a downloaded installer.

---

## 4. Starting Point: What Carries Over From the Previous Port

Begin the new repo by copying the newest port's tree (`Sbreland18/Condemned2-port`) **without** `patches/`,
`recomp/generated/`, `source/`, `docs/`, `tools/config.toml` and `tools/switch_tables.toml`. Then, **in the
same commit**, rename the targets, binaries, macros (`CONDEMNED2_*` → `<GAME>_*`), window titles and icon.

**Retarget the launcher in Phase 0, not Phase 7.** Condemned 2's launcher kept the first game's title ID,
manifest, xex hash, data folder, exe name, CMake variable names and update remote until Phase 7, so it would
have refused the owner's copy. Change these at scaffold time and finish them in Phase 0:
- `launcher/src/manifest.rs`, `evidence.rs` (`TITLE_ID`);
- `pipeline.rs` (`UNPACKED_XEX_SHA256`, `game_dir`, exe name, `-D<GAME>_DATA_DIR`);
- `updates.rs` (`DEFAULT_REMOTE`), `ui/app.slint`, `web/index.html`, `packaging/linux/make-appimage.sh`.

| Area | Status for the new game |
|---|---|
| Guest memory, PPC context, runner, crash handler, logging, host OS layer (Windows + POSIX: pthreads, memfd + MAP_FIXED, sigaction), `host_compat.h` | **Reuse as-is** |
| xboxkrnl / xam shims, `imports.cpp` | **Reuse, re-audit.** Regenerate `import_table.inc` (`tools/gen_import_stubs.py`); re-run the stub audit |
| XMA: `kernel_xma.cpp` **and the APU register interface** (`patches/xma_apu.cpp`) | **Reuse, re-verify.** Condemned 2 imported only `XMACreateContext` / `XMAReleaseContext` and drove the decoder through its MMIO registers. Check which way the new title uses it |
| Virtual network (`kernel_net.cpp`: link status, XnAddr, virtual UDP/VDP sockets) | **Reuse**: the basis of offline System Link (§3 #1) |
| VFS (per-component join, case-insensitive lookup off Windows), saves with rolling backups, `/mods/` layer | **Reuse**; re-check device paths, the save container and the archive lookup hook |
| LZX decoder (`lzx_decoder.*`, clean-room), `ArchExtract` | **Reuse** if the new archives use type-9 LZX; **⚠ RE-VERIFY** the archive format |
| Null GPU / PM4 command processor, eDRAM, resolves, predicated tiling, texture / vertex caches, GPU kick on ring write (`patches/gpu_kick.cpp` approach) | **Reuse, re-verify** against the new render passes |
| RHI, D3D12 and Vulkan backends, present pass, HDR10, present-wait pacing, pipeline caches, shader prebuild from the game's shader library | **Reuse as-is** |
| Upscalers, frame generation, Reflex / Anti-Lag 2 / XeLL, DRS, presets (incl. Steam Deck), capability tiers, perf overlay | **Reuse as-is**; their *inputs* are game-specific |
| Scene buffers, element masks, camera capture | **Re-derive** the camera hook and the HUD rule |
| RT scene, lights, denoisers, NRC (with the once-per-pixel query fix), NTC, LinAlg test, debug-marker check | **Reuse code; re-derive** the light capture and how the engine shadows |
| Audio output, spatial, dynamic range, focus mute, synthesised UI sounds | **Reuse** |
| Input, bindings, glyphs (Xbox / PlayStation), mouse aim | **Reuse the input layer; re-derive** the mouse-aim hook and the bind layout |
| Achievements (XDBF parse, store, pop-up, list, pause-menu entry, enumerator) | **Reuse**; the data comes from the new xex |
| PC Settings page + Controls page + mouse pointing | **Reuse the host page; re-derive** where it hooks into the game's Options menu (§8) |
| Frame rate, widescreen, effect toggles, Photo Mode, focus pause, multiplayer menu edit | **Re-derive every hook**; reuse the approach |
| Analysis tools: `find_missed_tables.py`, `find_split_functions.py`, `switch_report.py`, `find_helpers.py`, `xref_addr.py`, `show_code.py`, `xex_info.py`, `god2iso.py`, `gdf_extract.py`, `bbuf.py`, **`xex_unpack.py`** | **Reuse as-is** |
| `tools/fetch_sdks.py` (normalises `\` names in zips, per-SDK errors, summary, skips Windows-only archives off Windows) | **Reuse as-is** |
| Launcher | **Reuse**; retarget at scaffold (above) |

---

## 5. Repository Structure

* `/tools/`: `XenonRecomp` / `XenosRecomp` submodules (branch `<game>`), `config.toml`,
  `switch_tables.toml`, `recomp.ps1`, `fetch_sdks.py`, extraction (`god2iso.py`, `gdf_extract.py`,
  `xex_unpack.py`), the analysis scripts, `gen_import_stubs.py`, `icon/`.
* `/recomp/`: the static library's `CMakeLists.txt`; `generated/` (git-ignored). **Read-only.**
* `/runtime/kernel/`: shims, guest memory, threads, VFS, saves, XMA, virtual network, audio driver,
  achievements, pause / clock stop, `port_config`, runners.
* `/runtime/gpu/`: RHI, command processor, eDRAM, shader glue, `d3d12/`, `vulkan/`, presenter, HDR,
  upscalers, FG, masks, scene buffers, overlay, presets, caps, `display_info_{win32,posix}.cpp`.
* `/runtime/rt/`: BLAS/TLAS, lights, RT passes, ReSTIR, PT, NRD / RR / Ray Regeneration, NRC, LinAlg,
  NTC, OMM, SER.
* `/runtime/audio/`, `/runtime/input/`, `/runtime/thirdparty/` (submodules + fetched SDKs, ignored).
* `/patches/`: game hooks, one file per feature, each headed by the guest functions and quoted
  instructions.
* `/mods/`: loose-file overrides, material packs, `.ntc` textures (ignored when built from game data).
* `/launcher/`: Rust + Slint launcher, `packaging/linux/make-appimage.sh`, `web/`, `dist/` (ignored).
* `/docs/`:
  - `phase0.md` (hashes, xex facts, manifest);
  - `phaseN-*.md` and `phaseN-wrapup.md` per phase;
  - `open-items.md`, `recomp-status.md`, `project-notes.md`, `third-party-licenses.md`.

---

## 6. Build & Verification Commands

```bash
python tools/fetch_sdks.py                     # pinned; ends with "N of M SDKs and source trees in place"
powershell tools/recomp.ps1                    # rebuild fork + regenerate + unsupported-instruction count

# Windows (vcvars64.bat loaded, LLVM first on PATH). From Claude's PowerShell tool:
#   cmd /c "call `"...\vcvars64.bat`" >nul 2>&1 && set `"PATH=C:\Program Files\LLVM\bin;%PATH%`" && cmake --build build\main --parallel"
#   (from bash, `cmd //c` silently does nothing)
cmake -B build/main -G Ninja -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake -B build/host -G Ninja ... -D<GAME>_HOST_ONLY=ON

# Linux
cmake -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=RelWithDebInfo

ctest --test-dir build/host; ctest --test-dir build/main     # game-data tests exit 77 = skipped without source/
cd launcher && cargo build --release --locked && cargo test --release --locked
sh launcher/packaging/linux/make-appimage.sh                 # honours $CARGO_TARGET_DIR and $APPIMAGETOOL
```

* XenonRecomp joins config paths to the config's folder **as text**: use relative paths in `config.toml`.
* Keep build folders short: the launcher refuses paths over 110 characters.
* `<GAME>_DATA_DIR` (holding `game/` + `default_unpacked.xex`) and `<GAME>_RECOMP_DIR` are cache settings,
  so the launcher can build from outside the repo.
* Run Python with `-I`. Run long ctests in the background (the main suite took about 15 min with boot and
  level tests).
* After a PCH header change, reconfigure into a fresh tree: CMake can keep a stale `cmake_pch.hxx`.

---

## 7. Phase 0: Extraction & Static Recompilation

* **Pipeline:**
  1. GOD → raw GDF image (`tools/god2iso.py`; check the sector-offset flag).
  2. Extract the files (`tools/gdf_extract.py`).
  3. Optionally apply a TU.
  4. Unpack the xex with **`tools/xex_unpack.py IN OUT`**: pure Python, no dependencies, byte-identical to
     `XexTool -e u -c u`. Check the result against XexTool once, and add the ctests `xex_unpack_aes` and
     `xex_unpack_matches_xextool` (exit 77 without data).
* **XEX2 facts** (verified on Condemned 2):
  - The security info follows the optional-header table: AES key at +0x150, header digest at +0x164,
    page-descriptor count at +0x180 (24-byte descriptors), image size at +4.
  - Session key = AES-ECB-decrypt(retail key `20B185A59D28FDC340583FBB0896BF91`, key); data is AES-128-CBC
    with a zero IV.
  - XexTool's layout:
    - it inserts 0x80 zero bytes after the header table (taken from the gap before ImportLibraries, which
      stays put);
    - it zeroes the RSA signature, sets encryption to 0 and keeps basic compression;
    - it recomputes the header digest as SHA-1 over [sec+0x17C, pe_off) + [0, sec+8).
* **Record in `docs/phase0.md`:**
  - sizes and SHA-256 of the dump, `default.xex`, any TU and the unpacked xex;
  - title ID, media ID, version, build timestamp, load address, entry point, image size, sections, TLS,
    default stack;
  - imports (records, versions), XDK static libraries, disc contents;
  - **the launcher manifest** (every extracted file the port reads, with size and SHA-256; total bytes).
* **⚠ RE-VERIFY:** the XDK version and libraries. They tell you a lot early:
  - Condemned 2 had XDK 2.0.6534.1 and no XUI libraries, so its UI was Scaleform;
  - it had Bink sections, so its movies were Bink;
  - it had XHV (voice), and no `MaxFPS` in `autoexec.cfg`.
* **XenonAnalyse → `switch_tables.toml`**, then run the analysis scripts until every count is zero:
  - unsupported instructions;
  - switch errors;
  - missed inline tables;
  - split functions / shared tails;
  - false-positive tables.

  Unoptimised parts of a game (no `.pdata`) trip the analyzer.
* **`config.toml`:** helper addresses from `tools/find_helpers.py`. Add `invalid_instructions` for zero runs
  in `.text` and for the 8-byte handler words before exception-flagged `.pdata` functions (Condemned 2 had
  66, with `__C_specific_handler` scope tables).
* **Done when:**
  - XenonRecomp exits 0 with 0 unsupported, 0 switch errors, 0 `// ERROR` and `sub_0 = 0`;
  - the library builds with 0 warnings;
  - the host-only build and its ctests run **from day one**;
  - the launcher's manifest matches the dump.

  Record the burn-down in `docs/recomp-status.md`.

---

## 8. Phases 1–4: Boot, First Frame, Playable, PC Modernization

### 8.1 Headless boot (Phase 1)
* `<Game>Headless.exe [xex] --log --timeout`. Exit codes: 2 crash, 3 unmapped indirect call (including
  calls outside the code range), 4 watchdog, 5 bugcheck.
* Expect the blockers Condemned 2 had:
  - semaphores, mutants, timers, multi-object waits, `KeResumeThread`, `NtDuplicateObject`;
  - spin-count critical sections, per-thread TLS, xam system info, notification listeners;
  - a null GPU that executes what the CPU can observe (COND_WRITE, REG_RMW, REG_TO_MEM, EVENT_WRITE(_EXT),
    bin mask/select).
* Traps to check first:
  - `VdSwap` must fill all the dwords the caller reserves;
  - predicated tiling runs only when `(bin_mask & bin_select) != 0`;
  - `VdIsHSIOTrainingSucceeded` returns 1;
  - `KeQueryPerformanceFrequency` is the host TSC rate.
* **Tests:** `boot_reaches_main_loop`, `boot_reaches_front_end` (re-derive the asset and time: Condemned 2
  took about 140 s to `attractvideo.vid`).

### 8.2 First frame (Phase 2)
* Windowed SDL3 runner, swap packet, one logical render target per frame, tiles scissored, D24S8 depth
  resolves.
* **Debug new passes on D3D12 first, then verify Vulkan parity per milestone with 0 validation messages.**
* **⚠ RE-VERIFY** the shader containers. Condemned 2 used the native 0x102A1100/1101 containers plus bare
  microcode through IM_LOAD.
* Register traps: `vtx_w0_fmt`, `VGT_INDX_OFFSET`, `tex_coord_denorm`, alpha blend factors, stencil from
  `RB_DEPTHCONTROL` / `RB_STENCILREFMASK`, run-time loop constants.
* Implement formats as draws hit them; log each unimplemented path once.
* **Tests:**
  - `windowed_presents_swaps`, `title_screen_renders`;
  - **`level_renders` and `level_renders_vulkan`** (`--check-frame`, `--check-min-colours`,
    `--check-min-lit`).

### 8.3 Playable (Phase 3)
* Start with a **kick-off survey** with no code: reach the first level scripted, and list what is missing
  (audio, mouse look, menu navigation, movie codec, the archive lookup function).
* **Input:**
  - SDL3 pads; keyboard + mouse merged into user 0; `bindings.ini` with **defaults from the game's manual**
    (§3 #3);
  - re-derive the bind manager;
  - check every game-specific control with a real controller and with the owner (melee, block, combos,
    minigames, tool wheels).
* **Audio:** find out whether XMA is driven through contexts or the APU registers. Wrap each XMA frame as
  its own WMA Pro packet; spatial output; dynamic range; focus mute. **Ask the owner to listen.**
* **Movies:** identify the codec. Bink decoded by the title's own code needs nothing.
* **Saves:** a portable folder with rolling backups. **`/mods/`:** hook the archive lookup so
  `<mods>\<path>` wins over the archives and loose folders.
* **Archive format:** write a clean-room decoder if needed, plus `ArchExtract` and a ctest.
* **Stub audit:** list every import reached from boot through gameplay and the menus, and implement / fail /
  no-op each per Xenia. **Done when** a run from boot through the first levels and a hosted match hits no
  stub.
* **Multiplayer:** do the owner's requests §3 #1 and #2. Xbox LIVE is never available; no network traffic
  leaves the PC.
* **Known limits to state up front:**
  - guest C++ exceptions are not dispatched (exit 5 with a report);
  - joining a match from a second instance needs `XNetQosLookup` and a shared virtual LAN.

### 8.4 PC modernization & QoL (Phase 4)
* **Unlocked frame rate**, on by default (§3 #5). Find the limiter and the GPU-interrupt swap interval,
  then audit the fixed ticks (physics, animation, AI, scripts, cutscenes, input repeat, combo windows,
  minigames) at 30 fps and uncapped.
* **Widescreen**, matching the monitor by default (§3 #6).
* **Shader / PSO pre-compilation** from the game's shader library: `--prebuild-shaders` with progress
  lines. Target 0 failed variants (Condemned 2: 1,389).
* **Effect toggles** only for effects the game has (Condemned 2: head bob, camera shake, motion blur, bloom,
  DOF, letterbox).
* **Achievements:**
  - XDBF parse, unlock hook, `achievements.json` (temp file + rename), pop-up, list;
  - **the pause-menu entry**, and the game's own achievement screen fed by the enumerator (§3 #8);
  - mark achievements unreachable offline (Condemned 2: 625 of 1000 G reachable).
* **Scene buffers, camera jitter, upscalers, DRS, low latency, frame generation 2x–6x** on D3D12 and Vulkan.
* **HDR10, borderless, VRR, background cap, focus pause** (§3 #7).
* **Native PC Settings** inside the game's own Options menu (§3 #4):
  - pages: Display, Graphics, Effects, Audio, **Controls**, Achievements;
  - each change saved at once; "NEXT START" marked;
  - **mouse pointing** (§3 #9).

  **⚠ RE-VERIFY** the UI tech: XUI in Condemned, Scaleform in Condemned 2, where in-memory bytecode edits of
  the menu movies worked.
* **Accessibility:** colour filters, Xbox / PlayStation prompts, subtitle size (only if a hook exists),
  hold-vs-toggle (only for actions that exist, checked with a real controller).
* **Performance:** profile draw translation and frame pacing.
  - Condemned 2's big win: the command processor wakes when the title writes the ring (88 → 157 fps).
  - Ask before downloading a profiler (WPA).
* **Fight-scene check with the owner's session** (§3 #11).

---

## 9. Phase 5: Ray Tracing, Path Tracing & Neural Rendering

Reuse `/runtime/rt/` wholesale. Re-derive **how this engine lights a frame**.

* **Light capture first** (`--rt-view lights`). Condemned 2 hooked six types: point, spot projector, cube
  projector, directional, directional projector, fill. Check the shadow technique: Rock Bottom had no
  shadow maps or volumes.
* **Photo Mode** (F9, or Back + right-stick click): free camera, frozen world, FOV, DOF, HUD toggle, audio
  paused. Re-derive the camera, arms and HUD hooks.
* **Geometry:** per-frame BLAS from the frame's draws + static cache + instance masks. Check that the
  views match the raster frame.
* **Hybrid RT** (shadows hard / soft with SIGMA, AO, reflections, GI), ReSTIR GI, path tracing. ReSTIR DI
  only if scenes carry enough lights.
* **Denoisers:** NRD, DLSS RR (no blur before RR; watch for a white haze with native-resolution
  upscalers), FSR Ray Regeneration.
* **DXR 1.2:** measure SER (Condemned 2: +9% cost, left off) and OMM (only if alpha-tested geometry exists).
* **NRC:** query each pixel once per frame across the tiles. Condemned 2 went from 1 fps to 160 fps with
  this fix; the bug was a query-buffer overflow. **NTC** `.ntc` overrides with BC7 re-encode. **LinAlg**
  self-test (needs a driver with SM 6.10).
* **Debug markers on all GPU work**, plus a check that logs any dispatch, trace or build outside a marker.
* **Capability tiers and presets** checked with `--simulate-gpu` (RTX 3080 Ti, RX 9070, Arc B580,
  GTX 1060, Steam Deck).

---

## 10. Phase 6: Linux & Steam Deck

* **Cross-platform unpacker:** already done in Phase 0 (§7). Ship it in the launcher on every OS.
* **No Linux hardware here:** Linux builds run in a cloud Linux container (Ubuntu 24.04, clang 18,
  cmake 3.28), driven by the project's coordinator. Its network may refuse `github.com/<owner>/<repo>/archive`
  and NVIDIA URLs, so it places pinned trees by `git fetch` + `git archive` (not hash-identical to GitHub's
  zips).
* **Linux fixes Condemned 2 needed:**
  - guest paths: split on `\` and `/` per component, refuse `..`, and look names up case-insensitively off
    Windows;
  - `fetch_sdks.py`: zip names with `\` (DXC's) need normalising;
  - CMake: say "not available on this OS" for the Windows-only FSR / XeSS / Streamline Vulkan binaries;
  - NRD: build SPIR-V only with XenosRecomp's `dxc-linux` through a generated `LD_LIBRARY_PATH` wrapper
    (its RPATH misses `lib/x64`). NRD needs **CMake ≥ 3.30**; leave it out with a message on older CMake;
  - remove dead names that `-Wall -Wextra` finds on Linux; mark members that only some builds use as
    `[[maybe_unused]]`.
* **Run the Linux host-only build in the cloud container at every phase** (from Phase 0), with build folders
  outside the repo. Report the distro, clang and cmake versions, the CMake STATUS lines and a
  `-Wall -Wextra` list of first-party warnings.
* **Never fake stamps:** a `git archive` is not byte-identical to GitHub's zip, so a tree placed that way is
  recorded as such, never given the zip's SHA-256.
* **Present-wait pacing** (`VK_KHR_present_id` / `present_wait`).
* **Steam Deck preset:** chosen automatically on the Deck APU (`AMD Custom GPU 0405/0932`) or with
  `SteamDeck=1`. Vulkan, borderless, 16:10 Vert+, VSync, 60 fps cap, RT off. **Off Windows: native
  1280x800, no upscaler**, because the pinned upscaler SDKs ship Windows binaries only.
* **HDR on Linux:** HDR10 when the compositor offers the surface an HDR10 format (KDE 6, gamescope).
* **Open gaps:** Linux upscalers, Vulkan frame generation, macOS (MoltenVK has no transform feedback), and a
  real Linux / Deck game run, which needs the owner's hardware.

---

## 11. Phase 7: Launcher, Local Builder, Installer & Release

Reuse `/launcher/` (Rust + Slint), already retargeted in Phase 0 (§4).

* **Theme:** SCU / forensic palette for Condemned. Choose a palette that suits the new game, keeping:
  - system fonts only;
  - film grain + scanlines with a Reduced Motion / High Contrast switch;
  - synthesised, muteable UI sounds.
* **Intake:**
  1. **Hardware Diagnostic**: D3D12 / DXR / tier on Windows; Vulkan 1.3 + ray queries elsewhere.
  2. **Locate Evidence**:
     - scan Downloads / Desktop / Documents (and OneDrive) for GOD / ISO / folder;
     - list only ISOs at least the size of the game's files;
     - SHA-256 against the manifest (all files, about 3 s for 7 GB here);
     - disk space from a measured build (Condemned 2: 8.7 GB measured, 12 GB required).
  3. **Reconstruct & Launch**: pre-flight → game files (read GOD / ISO in place) → unpack with
     `xex_unpack.py` → build XenonRecomp → recompile → configure → compile → shader prep. Each step has a
     bar, a note and a log; cancel and resume are supported.
     - Windows: VS Build Tools + LLVM + CMake + Ninja + Python 3.
     - Linux: clang / clang++ + CMake + Ninja + python3 on PATH.
* **Test with `--build-headless <GOD header> --local-appdata build/...`** (Condemned 2: exit 0 in 115 s;
  the built game booted to 300 swaps). Then snapshot each step (`--snapshot`) and test install / uninstall
  in scratch folders (`--choose install --shortcut-dir … --no-relaunch`; `--uninstall MS
  [--remove-profiles]`).
* **Features to keep:**
  - per-user install with Start Menu + Desktop shortcuts, or Run Portable; profiles;
  - opt-in DLSS / FSR / XeSS modules; the DLSS 5 own-files slot;
  - Mods tab (folder / zip, load order); Save All Logs (`.zip`);
  - Stable (`v*` tags) / Nightly updates from the new repo;
  - uninstall that keeps or removes profiles;
  - **Add to Steam** (Steam closed, `shortcuts.vdf` backed up; the owner tests it);
  - the download page `launcher/web/` (OS-aware buttons, AppImage card, `SHA256SUMS`, unsigned-binary
    guidance, "bring your own copy" notice).
* **Release** (owner approves the version):
  1. From a clean main: `cargo build --release --locked` with 0 warnings and passing tests, plus a
     smoke-test snapshot.
  2. Copy the `.exe` to `launcher/dist/vX.Y.Z/`.
  3. Write `SHA256SUMS` in `sha256sum -c` format.
  4. Push an annotated tag `vX.Y.Z`.
  5. The coordinator builds the AppImage in the Linux container from the **same tagged commit** as the
     `.exe`, with appimagetool **1.9.1 from its numbered release** (not "continuous"), and smoke-tests it
     under Xvfb. One `SHA256SUMS` lists both files.

  The **owner** publishes the GitHub Release, uploads, hosts the page and signs.
  - AppImage run-time requirement: `libxkbcommon-x11` (Debian/Ubuntu `libxkbcommon-x11-0`).

---

## 12. Engine-Upgrade Risk Register (⚠ RE-VERIFY before relying on earlier behaviour)

| Area | Condemned → Condemned 2 | Check in the new game |
|---|---|---|
| XDK / imports | 2.0.2099, 364 + 322 → 2.0.6534.1, 268 xboxkrnl + 152 xam | New imports, XAudio2, Live / session APIs, XHV |
| Shader containers | Old 0x102A0E0x → native 0x102A1100/1101 + bare microcode | The container format in the xex and archives |
| Render passes | 1280x720, 2xMSAA, 2-tile predicated tiling (Condemned 2: tiles 0–672 and 608–1280 overlapping; opaque draws resume after a tile's lights) | Resolution, MSAA, tiles, shadow technique, post chain, deferred / light prepass |
| UI | XUI → **Scaleform** (`.bndl` movies, ActionScript 2) | UI tech, scene / movie names, HUD layout, where to add rows |
| Archives | `LTAR` v3 zlib `.Arch00` → `.Arch02` with type-9 LZX + loose `game\` | Version, compression, lookup function |
| Movies | WMV9 → Bink `.vid` decoded by the title | Codec, clock source |
| Audio | XMA contexts → XMA via APU registers, 15 contexts | XMA vs XMA2, contexts vs registers, layouts |
| Frame limiter | `MaxFPS` in `autoexec.cfg` → none | Limiter location, fixed ticks |
| Multiplayer | None → System Link + Live | Offline System Link, menu edit (§3 #1, #2) |
| Achievements | XDBF in the xex (Condemned 2: 38, 1000 G) | Count, icons, Live-only ones |
| Lighting | A few point / spot / projector lights → six hooked types, 2–3 per tile | Light count; whether ReSTIR DI pays |

---

## 13. Lessons Learned (Both Ports)

### 13.1 Recompiler
* Fork fixes that every title needs (on the branch already):
  - skip zero-filled `.pdata` entries;
  - `bso/bns/bsolr/bnslr`; VMX integer ops; `stfsu`, `mulhd(u)`;
  - follow known jump tables when sizing functions;
  - treat `bdzlr` / `bdnzlr` as conditional returns.
* VMX registers are stored byte-reversed: element-wise ops are fine, packs and octet shifts are not.
* Generic fixes in the fork beat hand-written `functions` entries.

### 13.2 Kernel & runtime
* Success-returning stubs that leave outputs unwritten corrupt memory far away. Find who wrote a word with
  `--watch ADDR`.
* `RtlNtStatusToDosError` must be real. Match Xenia's return values.
* Exit with `TerminateProcess` and save caches in an exit hook. Flush the log after every line. Write
  settings files whole and JSON by temp file + rename.
* Guest page 0 stays mapped (null chains read zeros); note it.

### 13.3 GPU
* Most black or smeared geometry comes from register misreads. Check Xenia's `registers.h` first.
* Build `--trace-draws`, `--show-resolve`, `--show-draw`, `--shader-dump` and `--check-frame` first.
* D3D12 debug layer: match optimized clear values; use `CheckFeatureSupport1` under Agility.
* With Streamline loaded, FSR / XeSS FG need the native queue (`slGetNativeInterface`).
* A white haze with native-resolution upscalers was a denoiser / RR input bug, not the upscaler.
* NRC must not query a pixel more than once a frame across overlapping tiles.
* Settings that change mid-game: apply them between frames on the GPU thread, and on Vulkan free a replaced
  upscaler only after the frame that used it is submitted and the GPU is idle. Freeing DLSS mid-frame (the
  switch to Ray Reconstruction) lost the Vulkan device; D3D12 already waited.
* Test every PC Settings row on both backends with a scripted controller (`--host-key Pad:BUTTON@S`), the
  mouse (`Click:FX:FY@S`) and the keyboard.

### 13.4 Process
* **Scripted input runs need someone away from the PC.** Repeat any result that depends on scripted input.
  Hand control back to the real pad within 1 s of a script ending, and start no scripted windows while
  the owner is playing.
  When a check needs a real fight or feel, ask the owner for a short session (§3 #11).
* Arrow keys sent with `keybd_event` without `KEYEVENTF_EXTENDEDKEY` arrive as keypad keys.
* The level is reached only after about 160 s of scripted menu input: set timeouts accordingly.
* Stop only the programs you started (by task or process id). Keep test runs muted.
* Measure before building (DirectStorage, ReSTIR DI, SER, OMM: each was measured, and several stayed off).
* Never guess an unpublished API (DLSS 5) or a control the game does not have.
* Keep the launcher in step with the game from Phase 0 (§4). In Condemned 2 it silently stayed on the
  previous title until Phase 7.
* A VSync result can be skewed by a virtual display adapter: VSync did not cap in scripted runs here.
  Record such results honestly as open items.
* Drivers: record the rollback path (driver store `oemNNN.inf`, Device Manager Roll Back) before any
  change. Developer drivers need the owner's own NVIDIA Developer sign-in. Never enter credentials.

---

## 14. C++20/23 & Guest Memory Conventions

* **Endianness:** use `be<T>` or `PPC_LOAD_*` / `PPC_STORE_*`, never native pointers.
* **Pointers:** go through `GuestToHost<T>(addr)` and check for 0. Never store host pointers in guest
  memory; use a handle table.
* **Structs:** `#pragma pack(push, 1)` + `static_assert(sizeof(...) == N)` for guest-mirroring structs.
* **Resources:** RAII (`unique_ptr`, `ComPtr`, Vulkan wrappers). No raw `new` / `delete`.
* **Naming:** `PascalCase` types and functions, `snake_case` locals, `m_` members; shims use exact Xbox 360
  names.

---

## 15. Patching, Graphics & Debugging Standards

* **Hooks:** `PPC_HOOK(0x82XXXXXX, Name)` or a mid-function hook in `config.toml`. Quote the original
  instructions and the reason above it, and log the hook firing once under `LOG_PATCH`. Every optional
  enhancement has an ini key and, where it makes sense, a PC Settings row.
* **Debug markers** on every pass, build, inference, denoiser and upscaler dispatch, enforced by the
  unmarked-work check.
* **Never hand-edit translated shaders.** Fix them in the fork or in host shaders.
* **Every new pipeline is registered with the startup cache builder.**
* **Before tuning RT / neural data**, verify it with `--scene-view` (motion, depth, normals, masks) and
  `--rt-view` (normals, depth, draws, lights).
* **Logging:** `LOG_KERNEL/GPU/RT/AUDIO/PATCH` × `TRACE/INFO/WARN/ERROR`.
* **Crash protocol:**
  - capture the faulting guest address, `ctx.lr`, the PPC function and registers;
  - check the unimplemented imports just before the crash;
  - use lldb for host faults;
  - fix the root cause, never with a band-aid null check.
* **Runner options:**
  - inspection: `--dump`, `--watch`, `--trace-call`, `--trace-draws`, `--show-resolve`, `--show-draw`,
    `--shader-dump`, `--scene-view`, `--rt-view`, `--jitter`, `--gpu-validation`;
  - run control: `--exit-after-swaps`, `--exit-on-open`, `--press`, `--host-key`, `--replay-input`,
    `--timeout`, `--mute`, `--no-pause-unfocused`;
  - checks and capture: `--check-frame` (+ `--check-min-colours/lit`), `--frame-log`, `--capture-output`,
    `--fg-generated-only`, `--dump-textures`;
  - setup: `--simulate-gpu`, `--prebuild-shaders`, `--config-dir`, `--save-dir`, `--mods-dir`,
    `--game-dir`.

---

## 16. Carried-Over Open Items (try on this project)

* SM 6.10 LinAlg self-test run: NVIDIA's developer driver; owner's sign-in and approval.
* AMD-only: Anti-Lag 2, FSR 4 / Ray Regeneration. Intel-only: XeSS on XMX, XeLL. NTC on non-NVIDIA
  GPUs; NTC on Vulkan.
* Linux / Steam Deck game runs, Linux upscalers, Vulkan FG, macOS.
* Draw-translation CPU profile (WPA: ask first).
* `fetch_sdks.py` fallback to `git fetch` where GitHub archives are blocked.
* Joining System Link from a second instance; AI bots (a separate project if the owner wants it).
* DLSS 5: wait for NVIDIA's public interface.

---

## 17. Phased Roadmap

Work **one phase at a time**. Each ends with a wrap-up page and, unless the owner has allowed chaining
(§3 #13), the owner's go-ahead.

0. **Tooling & Extraction**: dump hashed, xex unpacked (`xex_unpack.py` == XexTool), fork branches,
   0 unsupported / switch errors / splits, library builds clean, host-only build + ctest, **renames, icon
   and launcher manifest done**.
1. **Headless Boot**: main loop and front end; boot ctests.
2. **First Frame**: title and first level on D3D12 **and** Vulkan; render ctests.
3. **Playable**: input (manual-based bindings, every game-specific control), XMA audio, saves, `/mods/`,
   archive decoder, stub audit, **offline System Link + menu without Xbox LIVE**.
4. **PC Modernization & QoL**: unlocked FPS on by default, monitor-matched aspect, HDR / borderless / VRR /
   background cap, prebuild, effects, achievements (with the in-game menu entry), upscalers / FG, **PC
   Settings with Controls page and mouse pointing**, performance.
5. **Ray Tracing, Path Tracing & Neural Rendering**, each feature with a PC Settings row (§3 #16).
6. **Linux & Steam Deck** (cloud Linux builds).
7. **Launcher & release**: headless one-click build test, install / uninstall test, tag `v0.1.0`,
   `.exe` + AppImage + `SHA256SUMS`; the owner publishes and tests Add to Steam.

---

## 18. Documentation

* `docs/phaseN-*.md`: per milestone, *what it does*, *how* (guest functions, quoted instructions),
  **Verified** (exact command, log lines, numbers, hardware) and **Limits**.
* `docs/phaseN-wrapup.md`:
  - a table of this file's items → state → where;
  - "Not done" with reasons;
  - questions for the owner.
* `docs/open-items.md`, `docs/third-party-licenses.md` (every SDK, crate, submodule and tool with
  version, commit, SHA-256 and licence), `docs/project-notes.md` (toolchain paths, forks, rollback notes).
* Commits are scoped to one phase / milestone, and their messages name both.

---

## 19. Working Protocol With the Owner

* The owner often works remotely (a project thread on the phone) and may be away from the PC.
  - Report **one message per finished request or milestone**, in a few lines, in the first person.
  - Keep a **live progress checklist** (✓ done / ✱ in progress / ○ not started; bold the line just done)
    for anything longer than a few minutes.
  - When asked "are you still progressing?", answer with where things stand.
* **Ask with decision cards** for real choices. Put the recommended option first, and keep the question
  self-contained. Record standing approvals in memory (for example "push tested commits without asking").
* **Owner-only actions:**
  - tags (unless the owner names the version), releases, uploads, hosting, code signing;
  - real Steam `shortcuts.vdf` edits; driver installs; downloads; anything needing admin or a sign-in.
* **Tell the owner what is running on the PC.** When a test window is open, say what it is and whether it
  is safe to touch. The owner noticed a window titled with the old game's name and a black screen, and
  asked about both.
* When the owner offers to play or walk through controls, accept it if a check needs a real player.
* Verify before claiming. "Done" means built with 0 warnings, tests passing, and a recorded result (a
  command, log lines, numbers, a capture).

---

## 20. Definition of Done (Before Completing Any Task)

1. Builds cleanly with Clang (`RelWithDebInfo`), **zero new warnings**, on the full and host-only builds; the
   launcher builds with no Cargo warnings.
2. All `ctest` tests pass, plus `cargo test` for launcher changes.
3. The change is scoped to one milestone / phase.
4. A concrete verification result is recorded: the command, log lines and test result. GPU work also needs a
   capture from a named scene on named hardware, with `--gpu-validation` showing no new messages.
5. Every guest address added was verified in this game's own disassembly or logs.
6. `git status` / `git ls-files` show no game data before any push.
