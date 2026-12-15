# Condemned 2: Bloodshot — Native PC Port

A native x86-64 PC port of the Xbox 360 game *Condemned 2: Bloodshot*. It is built by static
recompilation, so the game's PowerPC code is translated to C++ ahead of time with no CPU emulation
at run time. On top of the original game it adds:

* **Rendering:**
  * DirectX 12 and Vulkan;
  * HDR10;
  * an unlocked frame rate;
  * ultrawide and 16:10 support.
* **Upscaling and latency:**
  * DLSS, FSR and XeSS;
  * frame generation;
  * NVIDIA Reflex.
* **Ray tracing and path tracing.**
* **In-game extras:**
  * a native PC Settings menu inside the game;
  * full keyboard and mouse support;
  * Photo Mode;
  * achievements.
* **Platforms:** a one-click launcher for Windows and Linux.

> **Bring your own copy. No game files are included.**
> This repository and its releases contain only the port's own code and the launcher. The launcher
> builds the port on your PC from your own legally obtained Xbox 360 copy of the game and checks
> every file by SHA-256 first. Nothing from the game is downloaded or distributed.

---

## Getting started

1. **Download the launcher** from [Releases](https://github.com/Sbreland18/Condemned2-port/releases):
   * Windows 10 / 11: `Condemned2Launcher.exe`
   * Linux / Steam Deck: `Condemned2Launcher-x86_64.AppImage` (needs `libxkbcommon-x11`, which
     desktop Linux and SteamOS normally have)

   Check the file against `SHA256SUMS` from the same release:
   * Windows (PowerShell): `Get-FileHash .\Condemned2Launcher.exe -Algorithm SHA256`
   * Linux: `sha256sum -c SHA256SUMS`

   The launcher is not code-signed. Windows SmartScreen may warn the first time: after checking the
   hash, choose **More info → Run anyway**. The launcher needs no administrator rights.
2. **Hardware Diagnostic.** The launcher checks your GPU, VRAM, RAM, DirectX 12 / Vulkan and
   ray-tracing support, and shows which features your card gets.
3. **Locate Evidence.** Point it at your copy. It accepts:
   * the Games on Demand package (title ID `534507EF`);
   * a disc image `.iso`;
   * an extracted folder.

   All 85 game files are checked against the known-good SHA-256 list.
4. **Reconstruct & Launch.** One click unpacks the game, recompiles it for your PC, builds it and
   prepares its shaders. Each step has a progress bar. Then press **Launch**.

### What the build needs

* About **12 GB** of free disk space.
* **Python 3, CMake and Ninja.**
* **On Windows:** Visual Studio's C++ Build Tools (Windows SDK) and LLVM / clang.
* **On Linux:** clang 18+ and the usual SDL / X11 / Wayland / ALSA / PipeWire development packages (see
  [docs/phase6-linux.md](docs/phase6-linux.md)). CMake 3.30+ is needed for the ray-tracing denoiser.

XexTool is not needed. The port has its own cross-platform XEX unpacker (`tools/xex_unpack.py`).

### Install or run portable

* **Install** puts the launcher in your user's `%LOCALAPPDATA%` (or `$XDG_DATA_HOME` on Linux),
  with Start Menu / Desktop shortcuts or a `.desktop` entry.
* **Run Portable** keeps everything beside the launcher.

The launcher also has:
* per-player profiles;
* a Mods tab with load order;
* optional DLSS / FSR / XeSS modules;
* **Add to Steam** (with Steam closed; Steam's shortcut file is backed up first);
* **Save All Logs** for bug reports;
* Stable / Nightly update channels.

---

## Features

### PC Settings (in the game's own menus)
Open **Options → PC Settings** from the main menu or the pause menu. Every page works with the
mouse, the keyboard and a controller.

| Page | Settings |
|---|---|
| **Display** | Aspect ratio (matches your monitor by default), borderless, VSync, unlocked frame rate (on by default), frame-rate limit, pause when unfocused, background frame rate, performance overlay, HDR10 (paper white, peak brightness, black level) |
| **Graphics** | Preset (Auto / Ultra / High / Medium / Low / Steam Deck / Custom), DirectX 12 or Vulkan, upscaler (DLSS / FSR / XeSS) and mode, dynamic resolution, low latency (Reflex), frame generation (DLSS 2x–6x, FSR, XeSS) |
| **Ray Tracing** | Rendering tier; ray-traced shadows (hard / soft), ambient occlusion, reflections, global illumination, ReSTIR, path tracing and bounces; NRD, DLSS Ray Reconstruction, FSR Ray Regeneration; DXR 1.2 (SER, opacity micromaps); Neural Radiance Cache, neural textures; material overrides, DirectStorage |
| **Effects** | Head bob, camera shake, motion blur, bloom, depth of field, letterbox, colour filters (Protanopia / Deuteranopia / Tritanopia), subtitle size, language (English / French / Italian / Spanish), Photo Mode |
| **Audio** | Volume, dynamic range (Home Theater / Headphones / Night), mute when unfocused |
| **Controls** | Rebind every keyboard / mouse action (two inputs each), mouse aim, sensitivity, invert, gyro aim, DualSense adaptive triggers, button prompts (Xbox / PlayStation), toggle sprint |
| **Achievements** | Pop-up position and sound |

**How the rows behave:**
* All ray-tracing features are **off by default** and switch on or off live.
* A row your GPU or graphics API can't run is greyed out, with the reason shown.

### Ray tracing, path tracing and neural rendering
* **Hybrid ray tracing:** shadows (with SIGMA denoising), ambient occlusion, reflections and global
  illumination.
* **ReSTIR GI and multi-bounce path tracing**, denoised by NRD or DLSS Ray Reconstruction.
* **DXR 1.2:** Shader Execution Reordering and opacity micromaps.
* **Neural rendering:** NVIDIA's Neural Radiance Cache (DirectX 12), and neural texture compression
  for `.ntc` mods (DirectX 12 and Vulkan).
* **Presets:** Ultra on an RTX 5090 runs at about 150 fps in Rock Bottom at 1280x720.

### Keyboard and mouse
The defaults follow the game manual's controller layout:

| Action | Default |
|---|---|
| Move | W A S D (Left Ctrl walks) |
| Look | Mouse (direct, no acceleration) |
| Left fist / zoom / aim | Left mouse button |
| Right fist / fire | Right mouse button |
| Block / grab | Both mouse buttons, or Space |
| Action / answer | E or Enter |
| Flashlight | F |
| Forensic tool | R (hold for the tool wheel) |
| Health / ammo / stun check | H |
| Sprint | Left Shift (hold, or toggle in PC Settings) |
| Throw | G |
| Kick | Q or middle mouse button |
| Hook | V |
| Stun gun / holster | 1 / 2 |
| Objectives | Tab |
| Pause | Escape |
| Photo Mode | F9 (or Back + right stick) |

* **Menus:** the mouse works in the game's own menus. Hover to select, click to pick, right click to
  go back, and the wheel to scroll.
* **Controllers:** they work at the same time. Gyro aim is supported on DualSense, DualShock 4,
  Switch Pro and Steam Deck controllers.
* **Rebinding:** use PC Settings → Controls, or edit `bindings.ini`.

### Photo Mode
Start it from the **pause menu** (Photo Mode row), with F9, or with Back + right stick. It gives you:
* a free camera;
* a frozen world, with the audio paused;
* FOV and depth-of-field controls;
* a HUD toggle.

### Achievements
All 38 achievements come with their original icons and text. They unlock with an Xbox 360-style
pop-up, and the list opens from the pause menu's **Achievements** row or from Extras → Achievements.

### Multiplayer (offline)
Xbox LIVE no longer exists, so the multiplayer menu has one entry: **System Link (offline)**. You
can host a match on a virtual network inside your PC, and nothing leaves your machine.

### Mods
Loose files in the `mods` folder replace files from the game's archives, keeping the same paths.
Material packs (roughness / metallic / emissive overrides) and `.ntc` neural textures load from
there too. Manage mods and their load order in the launcher's Mods tab.

### Steam Deck
On the Deck, the Steam Deck preset is picked automatically:
* Vulkan;
* true 16:10;
* 60 fps;
* no ray tracing.

---

## Building from source

Most players should use the launcher, which does all of this. To build by hand:

```bash
git clone --recursive https://github.com/Sbreland18/Condemned2-port.git
cd Condemned2-port
python tools/fetch_sdks.py          # pinned SDKs, each checked by SHA-256

# Put your own game files under source/ (git-ignored), then unpack and recompile:
python tools/xex_unpack.py source/default.xex source/default_unpacked.xex
./build/xenonrecomp/XenonRecomp/XenonRecomp tools/config.toml   # or: powershell tools/recomp.ps1

# Windows (a shell with vcvars64.bat loaded and LLVM first on PATH)
cmake -B build/main -G Ninja -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/main --parallel

# Linux
cmake -B build/main -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/main --parallel

# Tests (tests that need game data are skipped without it)
ctest --test-dir build/main --output-on-failure

# Host-only build, with no game data and no recompiled code (CI)
cmake -B build/host -G Ninja ... -DCONDEMNED2_HOST_ONLY=ON

# Launcher
cd launcher && cargo build --release --locked && cargo test --release --locked
```

The game data, the xex, archives, the generated code in `recomp/generated/` and anything built from
game data are all git-ignored. Please never commit or share them.

### Repository layout
| Folder | Contents |
|---|---|
| `tools/` | The XenonRecomp / XenosRecomp forks, `config.toml`, switch tables, the extraction and unpacking scripts, the analysis scripts, the SDK fetcher |
| `recomp/` | The build for the generated code (generated sources are git-ignored, never hand-edited) |
| `runtime/kernel/` | Xbox 360 kernel and system shims, guest memory, threads, file system, saves, XMA, the offline network, achievements |
| `runtime/gpu/` | The GPU command processor, eDRAM, the D3D12 and Vulkan backends, presenter, HDR, upscalers, frame generation, menus |
| `runtime/rt/` | Ray tracing, path tracing, denoisers, NRC, neural textures |
| `runtime/audio/`, `runtime/input/` | Audio output and decoding; SDL3 input, bindings, mouse aim, gyro |
| `patches/` | Game-specific hooks, one file per feature |
| `launcher/` | The Rust + Slint launcher, AppImage packaging, the download page |
| `docs/` | Phase notes and wrap-ups, open items, third-party licences |

---

## Known limits

* **Platforms:**
  * The Linux and Steam Deck builds compile and pass their tests, but the full game hasn't been run
    on Linux yet.
  * Upscalers and frame generation are Windows-only, because the vendor SDKs ship only Windows
    binaries.
  * macOS is not supported.
* **Multiplayer:** System Link supports hosting on your own PC. Joining from a second copy and AI
  bots are not available.
* **Untested hardware:** AMD-only and Intel-only features (FSR 4, Ray Regeneration, Anti-Lag 2, XeLL)
  haven't been tested on those GPUs.
* **Language:** the port's own screens (PC Settings, the achievement pop-up and the overlay) are in
  English.

The full list is in [docs/open-items.md](docs/open-items.md).

## Credits & licences

* **Recompilation tools:** built on XenonRecomp and XenosRecomp (UnleashedRecomp's tooling), with
  Xenia as the reference for Xbox 360 behaviour.
* **Third-party libraries:** SDL3, FFmpeg (LGPL, XMA / WMA Pro decoding only), zlib, Dear ImGui,
  Vulkan-Headers, volk, VMA, NVIDIA Streamline / NRD / NRC / RTX NTC, AMD FidelityFX / Anti-Lag 2,
  Intel XeSS, Microsoft DirectX Agility SDK / DXC / DirectStorage, and Slint (Royalty-free Desktop
  License 2.0). Versions, hashes and licences are listed in
  [docs/third-party-licenses.md](docs/third-party-licenses.md).
* **Original art:** the icon, UI sounds and launcher theme were made for this port.

*Condemned 2: Bloodshot* is a trademark of its owners. This is a fan project, not affiliated with or
endorsed by them.
