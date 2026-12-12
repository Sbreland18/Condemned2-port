# Phase 2 wrap-up: First Frame (2026-12-12)

| Spec item (§7.2, §17.2) | State | Where |
|---|---|---|
| Windowed runner, swap packet, RHI with D3D12 and Vulkan | Done (carried over, re-verified) | `runtime/condemned2_main.cpp`, `runtime/gpu/` |
| Predicated tiling, resolves, depth resolves as D24S8 | Done; depth resolves also sampleable as `k_24_8` | `command_processor_draw.cpp` |
| Shader translation (container format re-verified: native 0x102A1100/1101 plus bare microcode via IM_LOAD) | Done: 0 failed shaders in title and level | XenosRecomp fork b8b3838, `xenos_shader.cpp` |
| Formats / draws the title hits | `k_24_8` sampling, `k_10_11_11`, `k_11_11_10`, eDRAM clears through other MSAA views | `command_processor_draw.cpp` |
| Title screen on D3D12 and Vulkan | **Done**, 0 Vulkan validation messages | `docs/phase2-first-frame.md` |
| First level on D3D12 and Vulkan | **Done**: Rock Bottom matches on both, 0 validation messages | `docs/phase2-first-frame.md` |
| `windowed_presents_swaps`, `title_screen_renders` | Pass | `runtime/CMakeLists.txt` |
| Render ctest for the level | **New**: `level_renders`, `level_renders_vulkan`, 3/3 each | `runtime/CMakeLists.txt` |
| Debug options (`--trace-draws`, `--show-resolve`, `--show-draw`, `--shader-dump`, `--check-frame`) | Carried over; `--check-min-colours`, `--check-min-lit` added | `condemned2_main.cpp` |

## Verified
- RTX 5090, driver 621.24, Windows 10.0.26300; main and host builds 0 errors, 0 warnings.
- ctest main 16/16, host 9/9. Numbers and commands in `docs/phase2-first-frame.md`.

## Not done (and why)
- Per-tile eDRAM model (window offset): no visible effect yet; open item.
- Non-clear draws through other MSAA views drawn unscaled; depth-resolve stencil byte 0: open items.
- Type-9 LZX archive decoder for host tools: needed for shader prebuild, button prompts and the PC
  Settings package (Phases 3–4). Needs a choice: write a clean-room decoder, or use libmspack (LGPL, a
  new dependency).
- `XMsgInProcessCall 0007001B`, the `update:` device: Phase 3 stub audit.

## Questions for the owner
- Go ahead with Phase 3 (playable: input including dual-fist melee, forensic tools and antenna tuning,
  XMA audio, saves, `/mods/`, stub audit, offline-safe multiplayer menus)?
- For the archive decoder: clean-room LZX decoder in the repo (no new dependency), or libmspack (LGPL)?
