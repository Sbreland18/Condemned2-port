# Condemned 2: Bloodshot — Native PC Port v1.0.0

The first full release of the native PC port of *Condemned 2: Bloodshot*. The launcher builds the game
on your PC from **your own Xbox 360 copy**. Download it, point it at your copy, and press one button.

> **Bring your own copy. No game files are included.** This release contains only the launcher.
> The launcher checks your Games on Demand package (`534507EF`), `.iso` or extracted folder against
> SHA-256 hashes of all 85 game files, then recompiles the game locally.

## Downloads

| File | For |
|---|---|
| `Condemned2Launcher.exe` | Windows 10 / 11 (x64) |
| `Condemned2Launcher-x86_64.AppImage` | Linux / Steam Deck (Vulkan; needs `libxkbcommon-x11`) |
| `SHA256SUMS` | Checksums for both files |

Check your download:
* Windows (PowerShell): `Get-FileHash .\Condemned2Launcher.exe -Algorithm SHA256`
* Linux: `sha256sum -c SHA256SUMS`

The launcher is not code-signed. If SmartScreen warns you, check the hash, then choose
**More info → Run anyway**. It needs no administrator rights.

**The build needs:**
* about 12 GB of free space;
* Python 3, CMake and Ninja;
* on Windows, Visual Studio C++ Build Tools and LLVM;
* on Linux, clang 18+.

---

## Highlights

### Graphics
* **DirectX 12 and Vulkan**, switchable in game.
* **HDR10** with paper-white, peak-brightness and black-level calibration.
* **Unlocked frame rate**, on by default. It includes a frame-rate limit, VSync, VRR / tearing
  support and a background frame-rate cap. The game's clock tracks real time within 0.1% unlocked.
* **Any aspect ratio.** It matches your monitor by default: Hor+ ultrawide (21:9, 32:9) and Vert+
  16:10. The HUD is centred and clipped to its stage.
* **Upscaling:** NVIDIA DLSS (SR / DLAA), AMD FSR, Intel XeSS, and dynamic resolution with a target
  frame rate.
* **Frame generation:** DLSS 2x / 3x / 4x / 6x, FSR and XeSS. It pauses on menus.
* **Low latency:** NVIDIA Reflex, with Reflex + Boost.
* **Shaders prebuilt** before you play: all 1,389 variants, 0 failures, so there is no compile stutter.

### Ray tracing, path tracing and neural rendering
Everything here is off by default, switches live, and lives on its own **Ray Tracing** page in PC
Settings.
* **Hybrid ray tracing:**
  * shadows (hard or soft, SIGMA-denoised);
  * ambient occlusion;
  * reflections;
  * global illumination.
* **ReSTIR GI and multi-bounce path tracing**, denoised by NRD or **DLSS Ray Reconstruction**. FSR Ray
  Regeneration is included for RX 9000.
* **DXR 1.2:** Shader Execution Reordering and opacity micromaps.
* **NVIDIA Neural Radiance Cache** (DirectX 12).
* **Neural texture compression** for `.ntc` mods, on DirectX 12 and Vulkan, with a BC7 re-encode.
* **Lights captured from the game:** point, spot, projector, directional and fill lights, including
  the moonlight over Rock Bottom's flooded street.
* **Presets** Auto / Ultra / High / Medium / Low / Steam Deck / Custom, with capability tiers for your
  GPU. Ultra on an RTX 5090 runs at about 150 fps in Rock Bottom.

### A native PC Settings menu, inside the game
Open **Options → PC Settings** from the main menu or the pause menu. Its pages are Display,
Graphics, Ray Tracing, Effects, Audio, Controls and Achievements.
* **Input:** it works with the mouse, the keyboard and a controller.
* **Greyed-out rows:** a setting your GPU or graphics API can't run is greyed out, with the reason.
* **Effect toggles:** head bob, camera shake, motion blur, bloom, depth of field and letterbox.
* **Accessibility:**
  * colour filters (Protanopia, Deuteranopia, Tritanopia);
  * subtitle size (Normal, Large, Extra large);
  * Xbox or PlayStation button prompts.
* **Language:** English, French, Italian or Spanish, from your own copy's text.

### Keyboard, mouse and controllers
* **Default layout:** keyboard and mouse defaults follow the game manual's controls:
  * fists on the mouse buttons, with both buttons (or Space) to block;
  * R for the forensic tool;
  * Left Shift to sprint.
* **Rebinding:** rebind every action, with two inputs each, on the in-game Controls page.
* **Raw mouse aim** with no acceleration. The mouse also works the TV-antenna and knob prompts.
* **Toggle sprint** option.
* **Mouse in the game's own menus:**
  * hover to select and click to pick;
  * right click to go back;
  * the wheel to scroll.
* **Controllers:**
  * a controller works alongside the keyboard and mouse;
  * gyro aim on DualSense, DualShock 4, Switch Pro and Steam Deck;
  * DualSense adaptive triggers.

### Photo Mode
Start it from the **pause menu**, with F9, or with Back + right stick. It gives you:
* a free camera in a frozen world;
* FOV and depth-of-field controls;
* a HUD toggle;
* paused audio.

### Achievements
* All **38 achievements** are included, with their original icons, names, descriptions and
  gamerscore.
* Unlocks show an Xbox 360-style pop-up.
* The list opens from the pause menu's **Achievements** row, or from Extras → Achievements.

### Offline multiplayer
* **System Link (offline):** Xbox LIVE is gone, so the menu shows this one entry instead. You can host
  a match on a virtual network inside your PC.
* **Privacy:** nothing leaves your machine.

### Audio
* **XMA audio** is decoded natively.
* **Spatial output** with dynamic-range presets (Home Theater, Headphones, Night).
* **Mute when the window loses focus.**

### Saves and mods
* **Saves** go to a portable folder with rolling backups.
* **A `mods` folder** overrides any file from the game's archives by path. Material packs and `.ntc`
  textures load from there too. Manage the load order in the launcher.

### The launcher
* **Steps:** a three-step setup (Hardware Diagnostic → Locate Evidence → Reconstruct & Launch). A
  one-click build from your GOD package takes about 2 minutes on a fast PC.
* **Install or portable:** install per user, with shortcuts and no admin, or run portable.
* **Profiles:** separate profiles for each player.
* **Modules:** optional DLSS / FSR / XeSS modules.
* **Add to Steam.**
* **Save All Logs.**
* **Stable / Nightly** update channels.
* **Steam Deck:** the Deck preset is chosen automatically (Vulkan, 16:10, 60 fps).

---

## New since v0.1.0

v0.1.0 was the first launcher build. This release adds:

* **PC Settings:**
  * a **Ray Tracing page** for every ray-tracing, path-tracing, denoiser, DXR 1.2 and neural feature,
    with greyed-out rows and live switching;
  * a **Preset row** at the top of Graphics;
  * a **Language** setting (English / French / Italian / Spanish);
  * a **Subtitle size** setting;
  * **Toggle sprint**.
* **Menus:**
  * **Photo Mode** in the pause menu;
  * **mouse support in the game's own menus:** main menu, pause, Options, Extras, Unlockables,
    Achievements, multiplayer and the pause-menu tabs.
* **Fixes:**
  * the noisy rectangle on the Extras, Unlockables, Achievements and Multiplayer panels;
  * a Vulkan crash when switching to Ray Reconstruction during play;
  * the "(offline)" label now follows the game's language.
* **Rendering:**
  * neural textures on Vulkan;
  * the moonlight (directional projector) light is ray traced;
  * depth copies carry the real stencil value.
* **Linux:**
  * the build has 0 warnings with the Vulkan backend and the NRD denoiser;
  * `fetch_sdks.py` works on Linux and can fall back to git.

---

## Known issues and limits

* **Linux / Steam Deck:** the launcher and the build are tested on Linux, but the full game has not
  been played on Linux or a Deck yet. Upscalers and frame generation are Windows-only, because the
  vendor SDKs ship Windows binaries only. HDR on Linux is untested.
* **Multiplayer:**
  * you can host System Link alone;
  * joining from a second copy is not supported yet;
  * there are no AI bots.
* **Untested on hardware:** AMD-only and Intel-only features (FSR 4, FSR Ray Regeneration, Anti-Lag 2,
  XeSS on XMX, XeLL, neural textures on those GPUs). They are in place but haven't been tested on those
  GPUs.
* **Not yet run:** the SM 6.10 LinAlg self-test. It needs NVIDIA's developer driver.
* **English-only screens:** the port's own screens (PC Settings, the achievement pop-up and list, and
  the performance overlay).
* **Please report how these feel:** the forensic tool wheel and TV antenna prompts with the mouse,
  Photo Mode's free camera, and Toggle sprint on a controller.
* **Not supported:** macOS.

The full list is in `docs/open-items.md`. To report a bug, use **Save All Logs** in the launcher and
attach the `.zip`.

---

*Condemned 2: Bloodshot* is a trademark of its owners. This fan project is not affiliated with or
endorsed by them. Third-party licences are listed in `docs/third-party-licenses.md`.
