# Phase 4 wrap-up: PC Modernization & QoL (2026-12-13)

| Spec item (§8, §17.4) | State | Where |
|---|---|---|
| Unlocked frame rate (`UnlockFrameRate`, `FrameRateLimit`, `VSync`), fixed-tick audit | Done, on by default at the owner's request. The game clock tracks real time within 0.1% unlocked | `patches/frame_rate.cpp`, milestone 1 |
| Widescreen: Hor+ above 16:9, Vert+ at 16:10, UI centred, HUD anchors | Done. The default matches the monitor (2.389:1 on the owner's display). The stray HUD counters are clipped | `patches/widescreen.cpp`, milestone 2 |
| Ultrawide full-screen overlays (blood, damage) | Checked in the owner's fight: they reach the edges with no seam at 16:9 | milestone 10 |
| Shader / PSO pre-compilation, `--prebuild-shaders` | Done: all 1,389 variants from the game's shader library, 0 failed | milestone 3 |
| Effect toggles for effects the game has | Done: head bob, camera shake, motion blur, bloom, depth of field, letterbox. The game has no damage blur, film grain or chromatic aberration | milestone 4 |
| Achievements: XDBF, unlock hook, `achievements.json`, pop-up, list, pause-menu entry | Done: 38 with icons. Unlocked in play ("The Final Word", owner's session). The list opens from the pause menu | milestones 5, 8a |
| Scene buffers, camera jitter, `--scene-view` | Done: depth, normals, camera and per-object motion from the game's own matrices | milestone 6a |
| Upscalers (DLSS SR / DLAA, FSR, XeSS), DRS | Done on D3D12 and Vulkan | milestones 6b, 6c |
| Low latency (Reflex) and frame generation (DLSS 2x–6x, FSR, XeSS) | Done on the RTX 5090. DLSS FG / MFG ran here for the first time (CLAUDE.md §16) | milestone 6c |
| HDR10 with calibration, borderless, VRR / tearing, background cap, pause on focus loss | Done | milestone 7 |
| Native PC Settings menu in the game's own UI, with a Controls page | Done: Options > PC Settings (Scaleform, not XUI). Pages: Display, Graphics, Effects, Audio, Controls (26 bindings, two slots each), Achievements | milestone 8b |
| Accessibility: colour filters, button prompts | Done: the colour filter (presenter pass) and Xbox / PlayStation prompts | milestone 8b |
| Accessibility: subtitle size, hold-vs-toggle | **Not done**. Subtitle size has no Condemned 2 hook (row removed). Hold-vs-toggle was not examined; it needs a real controller check per action (§12.4) | open items |
| Performance overlay, draw-translation cost, frame pacing | Profiled. The command processor now wakes when the title writes the ring: Rock Bottom 88 → 157 fps (16:9), 69 → 114 fps (21:9) | `patches/gpu_kick.cpp`, milestone 9 |
| DirectStorage | Not measured for level loads. As in Condemned, it stays for `/mods/` texture packs (Phase 5) | open items |

## Verified
- RTX 5090, Windows 11 26300, clang 23.1.5 RelWithDebInfo. build\main and build\host build with
  0 warnings. ctest: main 19/19, host 11/11.
- Each milestone's commands, log lines, numbers and captures are in `docs/phase4-modernization.md`.
- The owner's own sessions:
  - the PC Settings and Achievements menus;
  - a 262 s fight session from a copy of the tutorial save: 0 stubs, no errors, an achievement
    unlocked, two checkpoints saved, aspect ratio changed live.

## Not done (and why)
- **Fight-scene look of camera shake, motion blur, depth of field and letterbox on/off, and moving
  characters' motion vectors.** A play session gives no before/after pair, and replaying the
  owner's recording was ruled out. Verified only where the game's variables and matrices are set.
- **Frame rate in the bigger fight areas at 2.39:1: about 50–80 fps.** Draw translation on the CPU
  limits it (the command-processor thread is 99% busy at ~200,000 draws a second). Profiling it
  needs WPA. Deferred to Phase 5 by the owner.
- **Photo Mode:** the host side carries over, but the Condemned 2 free-camera hook is Phase 5
  (§9). F9 now does nothing and logs why, instead of freezing the game.
- **Subtitle size:** no hook yet. **Hold-vs-toggle:** not examined.
- **Mouse pointing** in PC Settings and the achievement list: owner request, planned for early
  Phase 5.
- **AMD / Intel-only items** (Anti-Lag 2, FSR 4, XeSS on XMX, XeLL): no hardware.
- **Older open rows:**
  - the XUI package step in `runtime/CMakeLists.txt`, which looks for Condemned's archive and
    skips cleanly;
  - inert Condemned-only shader hooks in `command_processor_draw.cpp`.

  Both are harmless. They will be removed in a clean-up commit.

## Questions for the owner
- **Phase 5:** go ahead with ray tracing, path tracing and neural rendering? It would start with the
  light capture (`--rt-view lights`), then hook Photo Mode's camera. Mouse pointing would come early
  in the phase.
- **Fight effects:** while you play, could you flip Camera shake and Motion blur in PC Settings >
  Effects once each and say whether the difference looks right?
