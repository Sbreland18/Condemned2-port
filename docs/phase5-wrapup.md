# Phase 5 wrap-up: Ray Tracing, Path Tracing & Neural Rendering (2026-12-13)

Every feature below is off by default and has its own `graphics.ini` key (presets turn some on).
A raster-only run logs no BLAS, TLAS, NRD or NRC line. All numbers: RTX 5090, 1280x720 at 16:9,
Rock Bottom, `walk2.txt`. Details, commands and log lines: `docs/phase5-rt.md`.

| Spec item (§9, §16, §17.5) | State | Where |
|---|---|---|
| Light capture, `--rt-view lights` | Done: six light types hooked (point, spot projector, cube projector, directional, directional projector, three fill lights). Rock Bottom has no shadow maps or volumes | `patches/scene_lights.cpp`, milestone 1 |
| Photo Mode: free camera, frozen world, FOV, DOF, HUD toggle, audio paused | Done: camera, arms and HUD hooks | `patches/photo_mode.cpp`, milestone 2 |
| Owner request: pointing with the mouse in PC Settings and the achievement list | Done | milestone 3 |
| Geometry: per-frame BLAS, static cache, instance masks | Done on D3D12 and Vulkan: the views match the raster frame (28,434 triangles from 91 draws) | milestone 4 |
| Hybrid RT: `RtShadows` (hard / soft, SIGMA), `RtAo`, `RtReflections`, `RtGi` | Done on D3D12 and Vulkan. Shadows are traced for the game's additive light passes (21,001 traced). All four on: 159.9 fps on D3D12, 119.9 on Vulkan | milestone 5 |
| ReSTIR GI, path tracing (`RtRestir`, `RtPathTracing`, `RtBounces`) | Done: 159.4 fps. Bounces take the draw's colour texture, not its normal map | milestone 6 |
| ReSTIR DI | Not added. Rock Bottom lights each tile with 2–3 lights, too few to resample (§9: "only if the scenes carry enough lights") | — |
| Denoisers: NRD ReBLUR / SIGMA, DLSS Ray Reconstruction (guides, no blur before RR) | Done. A white haze with every native-resolution upscaler was found and fixed | milestone 7 |
| FSR Ray Regeneration (RX 9000) | In place, untested: needs AMD hardware | milestone 7, open items |
| DXR 1.2: SER (`RtSer`), opacity micromaps (`OpacityMicromaps`) | Measured (§16): SER costs 0.3 ms (+9%) here. Rock Bottom has no alpha-tested geometry, so there are no micromaps to bake. Both stay off | milestone 8 |
| NRC (`RtNrc`) | Done. Fixed from 1 fps to 160.4 fps; the frame matches path tracing without it | milestone 9 |
| SM 6.10 LinAlg self-test | Compiles (cs_6_10). Not run: the driver reports shader model 6.9 and no LinAlg tier | milestone 9, question 1 |
| NTC `.ntc` overrides, BC7 re-encode (`NeuralTextures`, `NeuralTexturesBc7`) | Done on D3D12: 46.1 dB against the original; seen in the game | milestone 9 |
| DLSS 5 own-files slot | The slot is in place (carried over). Still no public Streamline interface, so nothing is wired (§9: never guess an API) | — |
| DLSS FG UI alpha (§16) | In code: the UI's colour and alpha are tagged for DLSS-G (`d3d12_streamline.cpp`). Not checked separately this phase | — |
| Capability tiers, presets, `--simulate-gpu` | Checked on 7 GPUs (real and simulated). Ultra on the 5090: 153.9 fps, 1% low 115.8 | milestone 10 |
| PIX / debug-utils markers on every build, trace, denoiser and upscaler | Done. A new check logs any GPU work outside a marker; the BLAS/TLAS builds it found are now marked; 0 left | milestone 10 |
| Material overrides from `/mods/`, DirectStorage for packs | Carried over; NTC overrides load through it | milestone 9 |

## Verified
- RTX 5090, Windows 11 26300, clang 23.1.5 RelWithDebInfo.
- build\main and build\host build with 0 warnings. ctest: main 19/19, host 11/11, on every
  milestone's commit.
- Every guest address added in this phase (lights, Photo Mode) was found in Condemned 2's own code.
  Each hook's header quotes it.

## Not done (and why)
- **LinAlg self-test run:** needs a driver with SM 6.10 (NVIDIA's developer driver). Installing
  one is your call.
- **AMD and Intel paths:** FSR 4 / Ray Regeneration, Anti-Lag 2, XeSS on XMX, XeLL, and NTC on
  non-NVIDIA GPUs. No hardware here.
- **NTC on Vulkan:** the Vulkan backend reports neural textures unavailable.
- **ReSTIR DI:** not worth it with 2–3 lights per tile. Revisit if a later level carries many.
- **Later levels:** shadow technique, alpha-tested geometry (micromaps) and SER in a heavier scene
  were only measured in Rock Bottom.
- **Directional projector light** is counted but not traced (its direction is inside a texture
  matrix).
- **Draw-translation CPU profile (WPA):** still deferred. Ray tracing costs little frame rate
  here (raster 157–174 fps, Ultra 154 fps), so it has not become the limit.

## Questions for the owner
1. **SM 6.10 driver:** should I install NVIDIA's developer driver with SM 6.10 to run the LinAlg
   self-test? It is a system-wide driver change, and the current driver would have to be
   reinstalled to go back.
2. **NRC in the Ultra preset:** NRC now works at full speed, but in Rock Bottom it changes the
   picture very little, because the lighting is mostly baked. Keep it out of the presets (my
   suggestion), or turn it on in Ultra?
3. **Phase 6 (Linux & Steam Deck):** go ahead? It needs a Linux machine or a Steam Deck for the
   game runs. Do you have one I can use, or should I start with the cross-platform XEX unpacker
   and a Linux build in WSL?
