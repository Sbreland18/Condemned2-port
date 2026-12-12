# Phase 2: First Frame (D3D12 and Vulkan)

All work on the dev PC (RTX 5090, driver 621.24, Vulkan 1.4.357; Windows 10.0.26300.10075; clang 23.1.5,
RelWithDebInfo). Debugged on D3D12 first, then Vulkan parity checked per milestone (§7.2).

## Milestone 1: title screen, menus and movies
**What:** the carried-over windowed runner, PM4 sink and RHI draw Condemned 2's intro movies, logos, legal
screen, title, main menu, Single Player menu and mission select on both backends.

**How:**
- Defaults for a new install are raster-only and conservative (`port_config.cpp`: Preset custom,
  UnlockFrameRate off, AspectRatio 16:9, HDR off), so no RT work runs unless asked (§2).
- XenonRecomp fork 27e7a30: a `switch` on the 64-bit register after `rlwinm` crashed the first menu; the
  fork now switches on `.u32` (commit f8b397d).
- `XamUserGetSigninInfo` implemented after Xenia (a3aeabf).
- Window title, renderer names and icon are Condemned 2's own (fd9000c, 032a992).

**Verified:** `ctest title_screen_renders` (`--timeout 180 --check-frame 7400`): 1,383 colours, 2.9 % lit,
15 shaders compiled / 0 failed, on D3D12 and on Vulkan with `--gpu-validation --no-streamline`
(0 Vulkan validation messages; D3D12 debug layer only ID 989 ×5 at start-up).

## Milestone 2: first level (Rock Bottom)
**What:** the menu path reaches the first level with scripted input
(`--press START@127 --press A@134 … A@167`), and the level draws in full.

**How:**
- **Depth sampled as a texture** (ec134d1): format 22 (`k_24_8`) fetches of a depth resolve bind an
  R32_FLOAT copy written alongside the packed D24S8 word (`PackDepth`, MRT). Vertex formats 16
  (`k_10_11_11`) and 17 (`k_11_11_10`) added. Before this the world was black (draws skipped).
- **Fetches with no fetched lane** (XenosRecomp fork b8b3838, commit ce2cf87): fetches whose destination
  swizzle writes only 0/1 emitted `rN. = …;`; they now write constants only. The snow now draws.
- **Vertex programs with no EXEC** (30d21ce): two `IM_LOAD_IMMEDIATE` vertex programs
  (AE1A56E9594A32A2, B429F5F857FD39C6: 72 dwords, dwords 0–8 zero, four vfetches at 9–20) have no
  control-flow EXEC. Detected with Xenia's CF unpacking (`ucode.h` UnpackControlFlowInstructions;
  `shader_translator.cc` bounds CF by the first EXEC address) and their draws skipped as
  `VERIFIED_NOOP`: they export nothing, so Xenia clips every primitive. The Vulkan run also flags
  7094192480058880.
- **White bar left of centre** (1ce50ad): the frame-start clears (draws 124–127, VS 760AACF6,
  `PA_CL_VTE_CNTL` 00000300 so positions are surface pixels) clear the 672-wide tile through two views of
  the same eDRAM rows: x 640–672 on surface 0E010370 (pitch 880, 2xMSAA) and x 0–320 on 070201B8
  (pitch 440, 4xMSAA, 4x pixel x = 2x pixel 2x; both 11 tiles of 80×16 samples per row, as Xenia's
  render target cache addresses them). The sink drew the 4x clear unscaled, so 72.5 % of the frame kept
  the previous frame's colour and depth, and a patch at x 608–640, y 575–682 held depth nearer than the
  scene forever. Rect-list clears through another MSAA view of the same row width are now scaled into
  target pixels (`SurfaceViewScale`).

**Verified:**
- `ctest level_renders` and `level_renders_vulkan` (d6b35de), 3 runs each:
  D3D12 19,219 / 19,630 / 19,066 colours, 69.0 / 67.3 / 68.7 % lit;
  Vulkan 18,701 / 18,936 / 18,883 colours, 69.2 / 67.8 / 69.1 % lit (thresholds 8,000 and 40 %; the title
  screen measures 1,383 and 2.9 %, so a menu or black frame fails).
- Level with validation: 106 shaders compiled / 0 failed on both backends; Vulkan 0 validation
  messages; D3D12 ID 989 ×5 at start-up only.
- Magenta test (colour filled at frame start, frame after draw 128): unreached area 72.5 % → 47.5 %
  (tile 0 fully cleared; the rest is tile 1, see Limits). Seam column x 612–636 at 200 s: no 255s.
- ctest main 16/16, host 9/9; both builds 0 warnings.

## Limits
- The logical target ignores the window offset: tile 1's frame-start clears land on tile 0's area, and the
  tiles share their overlap. No visible effect now.
- Non-clear draws through other MSAA views are drawn unscaled (logged once).
- Depth resolves write the stencil byte as 0.
- Render-target pitches 0/40/80/160/320/440/880 are drawn into the 1280x720 logical target (logged once).
- Condemned-only widescreen constant hooks are still in the draw path (inert here; Phase 4).
