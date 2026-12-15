# Phase 5: Ray Tracing, Path Tracing & Neural Rendering

Every feature here is off by default and has its own `graphics.ini` key. A raster-only run logs no
BLAS, TLAS, NRD or NRC work. All runs: RTX 5090, D3D12, 16:9, muted, scratch folders `build\p47\*`.

## Milestone 1: Light capture

**What it does.** Records the lights the game lights each frame with, so the RT passes can use them
(`Video::AddSceneLight`). `--rt-view lights` shows them.

**How** (`patches/scene_lights.cpp`; its header quotes the code). Condemned 2's engine works like
Condemned's: it draws each lit object once per light. Each light type has a callback that the object
drawer calls for every object. The callback copies the light's parameter block into the engine's
shader-parameter records, which I found by their names (`k_vObjectSpaceLightPos` and the rest; each
record is at its name pointer minus 4). One difference: the block is in r8, where Condemned had r7.

| Callback | Pass function | Light | Block layout |
|---|---|---|---|
| `sub_8214A5C0` | `sub_8214A6A0` | point | +4 colour, +16 position, +28 inverse radius |
| `sub_8214D818` | `sub_8214AD58`, `sub_8214D990` | spot projector | as point, plus a 4 x 4 light transform at +32 |
| `sub_8214B3D8` | `sub_8214B5C8` | cube projector | as point, plus a 3 x 4 light transform at +32 (Condemned: 4 x 4) |
| `sub_8214BEC8` | `sub_8214C188` | directional | +4 direction, +16 far plane, +68 colour |
| `sub_8214CBC0` | `sub_8214CCC0` | directional projector (new) | +4 a 3 x 4 object-to-texture transform, +52 colour |
| `sub_8214D280` | `sub_8214D480` | three fill lights (new) | +4 + 12i colour, +40 + 12i position, +76 + 4i inverse radius |

- Each light is recorded once per frame (deduplicated by a hash of its block).
- The directional projector is counted but not traced, because its direction is inside a texture
  matrix. Rock Bottom draws one, which is probably the window and moonlight projection; open item.
- A summary line is logged for the first frames that have lights, then every 600th frame.

**Shadow technique.** I traced one Rock Bottom frame (`--trace-draws 1@29805`, 958 draws):
- Scene: two predicated tiles of 672 and 672 columns, 361 draws each.
- Post: a 320x180 bloom chain and small 80x45 / 20x11 / 16x16 reductions.
- **No shadow-map pass:** no square depth-only targets and no depth resolve to a texture.
- **No stencil shadow volumes:** with `RtShadows = on`, the carried-over detector (colour-less
  ALWAYS/REPLACE quad, then two-sided stencil volumes) found no group in the whole walk.

So in Rock Bottom, Condemned 2 draws no dynamic shadows. The world's shadows are baked into its
lighting, and the dynamic lights project light-map textures (`tCubeProjector_LightMap`,
`tSpotProjector_LightMap`). The `k_vShadowVolumeDebug` and `tDepthMap` parameters exist, so later
levels may still use one of the two techniques; this will be checked as levels are reached. For RT
shadows this means the traced pass must add shadows the game never had. Condemned's replacement of
stencil volumes does not apply.

**Verified:**
- Rock Bottom walk (`walk2`, `build\p47\lights`):
  - up to 3 cube projectors (lamps over the alley: radius 600 and 1200, warm and white);
  - from 206 s, a spot projector of radius 2200, which moves with the man in the alley and is probably his flashlight;
  - at times one point light, plus one directional projector.
- The lights view lights the lamp corner and the flashlight cone where the raster frame shows them
  (captures at 185 / 208 s, compared with the same times in `build\p47\shad`).
- Fight area (copy of the owner's checkpoint from milestone 10, `build\p47\fightl`):
  - 1 point, 1 spot and 1 cube light every frame;
  - "Ray tracing: frame 30693, BLAS of 40955 triangles from 139 draws, TLAS of 1 instance, 3 lights";
  - the lights view lights the wall and floor in front of the player.
- Builds: 0 warnings; ctest passes on both.

**Limits:**
- The directional projector is not traced.
- No directional or fill light has been seen yet, so their layouts are known from the code only.

## Milestone 2: Photo Mode camera

**What it does.** Photo Mode works in Condemned 2. F9, or Back plus a right-stick click on a pad,
enters it. Entering freezes the world, pauses audio, and gives the view to a free camera with
field-of-view zoom, depth of field and a HUD toggle (H). The host side (input, freeze, audio hold,
depth of field) is carried over from Condemned. What is new are the hooks into Condemned 2.
`graphics.ini PhotoMode` is on, and its PC Settings row (Effects) is back.

**How:**
- **Camera** (`patches/photo_mode.cpp`, which quotes the code):
  - `sub_8212BAB0` sets a camera: the eye at +20, the rotation quaternion at +32, the tangents of
    the half field of view at +48/52, the viewport at +4..+16, the near plane at +64.
  - It then calls `sub_8212B010`, which builds the matrices: world to view at +72, view to clip
    at +120, world to clip at +184.
  - The hook on `sub_8212B010` swaps in the free camera's eye, rotation and scaled tangents for
    the main view's build, then puts them back. Only the matrices carry the free view.
  - The main view is a perspective camera as wide as the render target, with a near plane beyond 1.
- **Arms:** the first-person arms use the same camera object, rebuilt with a near plane of 0.01.
  While Photo Mode is on, that build is turned half a turn about the camera's up axis, so the arms
  fall behind the near plane.
- **HUD:** the HUD's draws are found by the element-mask rule (after the scene's resolve, a draw
  that reads no resolved texture) and are skipped on the GPU thread while the HUD is hidden.
- **Where it can be entered:** only in a level, where a scene camera was seen in the last frame.
  Condemned's menu flag is never set in Condemned 2.

**Verified** (`build\p48\photo`, walk into Rock Bottom, `--host-key F9@60,F9@195,H@202`):
- At the main menu: "Photo Mode: not in a level (no scene camera)".
- In the level:
  - "Photo Mode: on (world frozen)" and "render-driver client 0 holds".
  - "free camera from the player's view … (rebuilt rotation matches to 1.000000)" and "view 1
    built along the free camera's forward axis (-0.939, -0.046, 0.341): agreement 1.00000".
  - "first-person arms hidden (their camera 82925958, near 0.01, turned away)".
  - "HUD shown" after H.
- The captures before and after entering show the same view, the world stopped. The steam
  particles keep moving, so the particle systems run on another clock.
- Builds: 0 warnings; ctest passes on both.

**Limits:**
- Moving and turning the free camera, and zooming, need held keys, a pad or the mouse, which
  scripted input cannot give. The conversions are Condemned's, checked by the agreement line.
  Left for the owner to try.
- Steam particles still animate while the world is frozen.

## Milestone 3: Mouse pointing in PC Settings and the achievement list (owner request)

**What it does.** In the PC Settings page and the achievement list, the mouse now points:
- hovering selects the row under the cursor;
- in PC Settings, a click on a page tab shows that page;
- a click on a value's left or right third steps it back or forward;
- a click elsewhere on a row changes its value;
- a click on a binding's input slot waits for a new key.

Opening either panel lets the mouse go (the cursor shows). Closing it takes the mouse back if the
window has focus. Keys, the wheel and the pad work as before.

**How.**
- **Recording targets:** as each panel is drawn (GPU thread, `runtime/gpu/achievement_popup.cpp`),
  it records the rectangles that can be pointed at: tabs, rows, binding slots, value thirds and list
  rows. They go into `Port::MenuPointer` (`runtime/kernel/menu_pointer.*`), in display pixels.
- **Looking up the cursor:** the main thread (`HostInput::PointAt`) converts the cursor to fractions
  of the window and looks it up there. It then calls `PcSettings::Point` / `ShowPage` / `Navigate`
  or `AchievementList::SetSelected`.
- **Test input:** `--host-key Mouse:FX:FY@S` and `Click:FX:FY@S` move and click the cursor for
  scripted tests.

**Verified** (`build\p48\point`, `build\p48\pointach`, 1280x720 window):
- PC Settings:
  - hovering at (384, 302) moved the selection from Aspect ratio to Frame rate limit;
  - a click on the Graphics tab showed Graphics;
  - a click on the right third of Low latency gave "PC Settings: LowLatency = boost (saved)".
- Achievement list: hovering at (640, 446) selected Brick Wall.
- Builds: 0 warnings; ctest passes on both.

**Limits.** At a real desk, where the mouse is captured for play, the release on opening and the
retake on closing are for the owner to try. Scripted runs start with the mouse free.

## Milestone 4: Geometry (BLAS from the frame's draws, static cache)

**What it does.** This milestone reuses the Condemned port's geometry code unchanged:
- one BLAS of the frame's draws, captured through stream output of the translated vertex shaders;
- the static cache of still geometry.

What had to be checked is that Condemned 2's draws reach it whole.

**Verified** (Rock Bottom, `walk2.txt` script, RTX 5090, 1280x720):
- `--rt-view normals`, `depth` and `draws` (`build\p49`): the traced scene matches the raster frame
  draw for draw. That covers the alley walls, the fire escape, the bins, the TVs, the man and the
  rat.
- Log: "BLAS of 28434 triangles from 91 draws, TLAS of 1 instance, 2 lights".
- Log: "Static cache: 220 draws kept in 113 chunks, 5.4 MB".
- Vulkan (`build\p49\vk`, `Backend = vulkan`): the same `draws` view, and a BLAS of 28434
  triangles from 91 draws.
- A raster-only run (`build\p48\point`) logs no BLAS, TLAS, NRD or NRC line.

## Milestone 5: Hybrid ray tracing (shadows, AO, GI, reflections)

**How Condemned 2 lights a frame** (`--trace-draws`, `build\p49\trace`):
- No shadow volumes and no shadow maps in Rock Bottom.
- Each tile starts with an opaque base pass: the baked light maps, depth written.
- Then each dynamic light adds its light in a run of additive draws: ONE + ONE, depth tested and
  not written, no stencil.
- In world geometry's draws, the light's world position sits in vertex constant 212
  (`k_vObjectSpaceLightPos`), bit for bit equal to the captured light (milestone 1).
- One traced frame had 753 draws:
  - 384 additive;
  - 210 holding a captured light's position;
  - 315 opaque;
  - 36 alpha-blended;
  - 18 of another blend.

**Shadows (`RtShadows`).**
- **Grouping:** the first additive draw carrying a known light starts a soft-shadow group over
  its tile (`CommandProcessor::RtLightPassDraw`). That light's following additive draws, including
  objects' draws, which carry the light in their own space, join the group.
- **Compositing:** when the group ends, the frame is written back as
  lerp(before, after, traced visibility).
- **Only the dynamic light is shadowed.** The base pass's baked light is left alone, as the
  coordinator asked: nothing darkens twice.
- **Soft or hard:** soft shadows (SIGMA) follow `RtSoftShadows`; hard shadows otherwise.

**AO and GI (`RtAo`, `RtGi`).** The Condemned port's code applies them at the first blended draw
after a tile's base pass, which in Condemned 2 is just before its lights.
- AO: contact darkening under the bins, the TVs and the man's feet.
- GI (ReSTIR, NRD ReBLUR): sampling finds the frame's 2–3 lights.

**Reflections (`RtReflections`).**
- 30 of the level's 71 pixel shaders sample a cube map, but most of them draw additively, in the
  light passes.
- There, the lookup is along the light's direction: it is the light's own cube.
- Traced as reflections, they turned the lamp-lit bricks yellow.
- The fix: additive draws are not traced. The opaque reflective materials, which do
  reflect(view) → tfetchCube, still are.

**Verified** (RTX 5090, 1280x720, `walk2.txt`; frame times over the level walk, `--frame-log`):

| Run | fps | 1% low | GPU ms |
|---|---|---|---|
| `RtShadows` (`build\p50\shad`) | 163.6 | 121.9 | 2.00 |
| `RtAo` | 166.7 | 123.4 | 3.26 |
| `RtGi` | 161.3 | 120.7 | 2.09 |
| `RtReflections` | 166.8 | 128.1 | 1.40 |
| All four, D3D12 (`build\p50\all_d3d12`) | 159.9 | 119.4 | 4.62 |
| All four, Vulkan (`build\p50\all_vulkan`) | 119.9 | 77.4 | 4.98 |

- Log: "Ray-traced shadows: 21001 light passes traced (soft, projector)".
- The man, the bin and the rat now cast shadows from the lamp; the game had none
  (`out\rt_shadows_rock_bottom.png`, not committed).
- D3D12 and Vulkan draw the same frame.
- The 55 ERROR lines in each log are the `--timeout` thread dump, the same in every run.

**Limits.**
- An object's light draws that come before any world draw of the same light are not shadowed
  (78,123 such draws over the D3D12 run).
- Vulkan is about 40 fps slower than D3D12 at the same GPU time, so the cost is on the CPU; it is
  left for the profiling item.
- Later levels may use shadow maps or volumes (open item).

## Milestone 6: ReSTIR GI and path tracing

**What it does.** This milestone reuses the Condemned port's ReSTIR GI and path tracer unchanged:
- `RtGi` uses ReSTIR GI by default (`RtRestir`), denoised by NRD ReBLUR;
- `RtPathTracing` uses 3 bounces with specular lobes, ReSTIR GI, and ReBLUR on diffuse and
  specular.

ReSTIR DI is not added: Rock Bottom has 2–3 dynamic lights per frame, too few to resample.

**Fix: the materials' colour texture.**
- Each traced draw's colour came from fetch constant 0, as in Condemned.
- In Condemned 2's opaque shaders, slot 0 can be the normal map:
  - DXN, format 49;
  - read as `.xy`, with z rebuilt in the shader;
  - an example is the reflective concrete, PS 46EC5B7D289137CA: tf0 DXN, tf1 DXT1, tf2 8:8:8:8,
    tf3 cube, tf4 DXT5, tf5 DXN.
- Its (x, y, 0) bounced olive-yellow light onto the footing and the rat.
- The capture now takes the first bound 2D texture that is not DXN and not a resolved frame.
- Formats seen in the opaque draws of one traced frame (`build\p51\trace`):
  - 18, 19, 20: DXT1/3/5, colour;
  - 6: 8:8:8:8, the light maps;
  - 49: DXN, normals.

**Verified** (RTX 5090, 1280x720, `walk2.txt`, `build\p51\pt2`):
- Log: "Path tracing on (graphics.ini RtPathTracing): 3 bounces, specular lobes, ReSTIR GI".
- ReSTIR queries find 2 lights.
- Speed: 159.4 fps, 1% low 120.9, GPU 2.61 ms.
- Added light, before and after the fix: `out\rt_path_tracing_rock_bottom.png` (not committed). The
  footing's yellow glow is gone; the bounce takes the concrete's colour.

**Limits.**
- Path tracing replaces GI only: the baked light maps stay the base lighting, and the bounces
  carry only the dynamic lights.
- So in Rock Bottom the change is small: mean luminance 25.0 → 25.7.

## Milestone 7: Denoisers (NRD, DLSS Ray Reconstruction, FSR Ray Regeneration)

**What it does.** This milestone reuses the Condemned port's denoiser code:
- NRD ReBLUR denoises GI and path tracing (diffuse and specular);
- SIGMA denoises soft shadows;
- DLSS Ray Reconstruction replaces them when `Upscaler = dlss` and `RtRayReconstruction = on`,
  fed albedo, normal/roughness and hit-distance guides with no blur before it;
- FSR Ray Regeneration serves `Upscaler = fsr` on RX 9000.

**Fix: white haze with an upscaler at native resolution.**
- Condemned 2 keeps its glow mask in the scene colour's alpha. The upscalers write their own
  alpha, so after copying the upscaled colour back, `UpscaleScene` restores the alpha from its
  input.
- At native resolution (DLAA, FSR or XeSS native AA), the input *is* the scene texture. The copy
  had already overwritten the alpha with the upscaler's, and the whole picture bloomed white
  (seen with DLSS RR at native).
- The scene is now copied before it is overwritten, and the alpha is restored from that copy.
- This path is the same with ray tracing off, so plain native AA was probably affected since the
  Phase 4 alpha fix.

**Verified** (RTX 5090, 1280x720, `walk2.txt`, path tracing plus shadows):

| Run | fps | 1% low | GPU ms |
|---|---|---|---|
| NRD, native (`build\p52\rr_off`) | 158.4 | 121.9 | 3.40 |
| DLSS RR, Quality: 853x480 → 1280x720 (`build\p52\rr`) | 148.9 | 112.4 | 2.73 |
| DLSS RR, DLAA after the fix (`build\p52\dlaa3`) | 150.3 | 105.0 | 3.64 |

- RR's DLAA frames at 170, 176, 182 and 185 s have the raster frame's look, with no haze.
- DLSS, FSR 3.1.6 and XeSS at native without ray tracing (`build\p52\nat_*`) all draw the
  normal frame.
- The first level frame is not upscaled under RR, because there are no GI guides yet; this is
  logged once.

**Limits.**
- RR at Quality is visibly softer than native: brick detail is lost from 480 rows. The edge
  energy of one crop is 16.4 for NRD native, 10.2 for RR DLAA and 5.2 for RR Quality.
- FSR Ray Regeneration needs an RX 9000 and is untested here (open item).

## Milestone 8: DXR 1.2 (opacity micromaps, SER), measured on the RTX 5090

**What it does.** This milestone reuses the Condemned port's code:
- `OpacityMicromaps` bakes the alpha-tested geometry's opacity into micromaps;
- `RtSer` runs ReSTIR's sample pass as a ray-generation shader with Shader Execution
  Reordering.

Both are off by default, and no preset turns them on.

**The device** (log): "DXR ray tracing tier 1.2 available", shader model 6.9, "Shader Execution
Reordering yes (reorders)", "Opacity Micromaps yes".

**Measured** (RTX 5090, 1280x720, `walk2.txt`, path tracing plus traced shadows, two runs each,
`build\p53`; whole-frame GPU time over the level walk, from `--frame-log`):

| Run | GPU ms (run 1, run 2) | fps (run 1, run 2) |
|---|---|---|
| Path tracing (baseline) | 3.34, 3.37 | 144.8*, 156.1 |
| + `RtSer = on` | 3.67, 3.64 | 157.7, 156.7 |
| + `OpacityMicromaps = on` | 3.44, 3.38 | 159.6, 158.7 |

\* The first baseline run had a slow start (1% low 82 fps); the GPU time is the same as run 2's.

- **SER costs time here.** It added about 0.3 ms, roughly 9% of the frame's GPU time, in both
  runs.
  - Rock Bottom's paths are few: 720p, 2–3 lights, mostly one material kind per tile.
  - Reordering has little divergence to remove, and its overhead remains.
  - It stays off. Its worth should be measured again in a heavier scene (open item).
- **OMM has nothing to bake in Rock Bottom.** A traced frame (`build\p53\trace`) has 865 draws
  and none alpha-tested (`--trace-draws` now logs the alpha-test state).
  - The alpha list stays empty, so no micromaps are built and the time is unchanged.
  - Only 3 of the level's 71 pixel shaders discard, and they compare against a constant (a fade),
    not a texture's alpha.
- **Limits:** whole-frame GPU time only (no per-pass timer). Later levels with fences or foliage
  are where micromaps would show (open item).

## Milestone 9: Neural rendering (NRC, LinAlg, NTC)

### Neural Radiance Cache (`RtNrc`)

**What it does:** with path tracing on, each pixel's first bounce asks NVIDIA's Neural Radiance
Cache for the light beyond the hit. A few training paths per tile teach the cache every frame.

**The bug: 1 fps.** With `RtNrc = on`, Rock Bottom ran at 1 fps. The log showed "D3D12: no present
slot after 1 s", and under `--gpu-validation` the device was removed as hung after about 170 s.

**How it was found** (bisects in `build\p54`, each a 185 s level walk):

| Cut | fps |
|---|---|
| None (`RtNrc = on`) | 1 |
| Return before the SDK's BeginFrame | 159.1 |
| BeginFrame and path clears, then no training and no NRC sample shader | 157.1 |
| Everything but the sample shader's NRC query variant (the plain one runs) | 155.6 |

- The NRC SDK calls took 0.00–0.05 ms of CPU each (timed), so the GPU queue was the stall.
- The last line pins it on the queries the sample pass writes.

**The cause:** the frame queried the same pixels many times.
- The cache's query buffer holds one record per pixel per frame. The SDK counts queries with an
  atomic and does not bound the index (`Nrc.hlsli`, `NrcIncrementCounter`).
- Condemned 2 draws each frame as two overlapping tiles (0–672 and 608–1280).
- It also goes back to opaque draws after a tile's lights, a second round of objects. Each return
  started another AO / GI / path-tracing pass: about 3 a tile, 6 a frame (`--trace-draws`, `build\p53\trace`).
- The query count passed the buffer's size every frame.

**The fix:**
- `RtAoDraw` (`command_processor_draw.cpp`) runs the ray-traced passes once per tile rectangle per
  frame. A rectangle at least half covered by one already done this frame is skipped.
  - This also stops AO and GI being applied up to 3 times over the same pixels without NRC.
  - With `RtAo` alone the picture changed little (mean luminance 24.9 → 25.1), and GPU time
    fell from 3.26 to 1.45 ms.
- The tiles' overlap is queried and trained once (`g_NrcSkip`, `rt_scene.cpp` / `rt_nrc.cpp`).
- The SDK's frame is closed right after the frame's command list is submitted, as `NrcD3d12.h`
  asks, instead of at the next BeginFrame (`RadianceCacheBackend::EndFrame`).
- After the SDK records into our command list, the cached graphics pipeline is forgotten as well
  as the root state (`ForgetListState`).

**Verified** (RTX 5090, 1280x720, `walk2.txt`):
- Path tracing with `RtNrc = on` (`build\p54\nrc6`): 160.4 fps, 1% low 122.6, GPU 2.24 ms, no
  "no present slot" line, "Neural Radiance Cache: frame N queried and trained" every 600 frames.
- Path tracing without NRC: 159.4 fps, GPU 2.61 ms (`build\p51\pt2`).
- The picture matches path tracing without the cache at t = 185 s: mean luminance 25.2 against
  25.5.
- With traced shadows added (`build\p54\nrc5`): 154.0 fps, GPU 3.00 ms.

**Limits:**
- NVIDIA only (CUDA in the SDK).
- The cache adds little in Rock Bottom: its light is mostly baked and direct.

### Neural Texture Compression (`NeuralTextures`, `NeuralTexturesBc7`)

**What it does:** a material override can be an NTC file (`<mods>\materials\<identity>.ntc`, made
with `ntc_pack`). It is decoded on the GPU when the texture is first used, and with
`NeuralTexturesBc7` it is kept as BC7.

**Verified** (RTX 5090, scratch mods folder `build\p55`, nothing in the repo):
- `--dump-textures` on the level walk wrote 567 textures: 227 DXT1, 150 DXT5, 133 DXN, 20 DXT3,
  37 uncompressed.
- The rough sleeper's coat (`C26B2AAB460AC31E`, 1024x1024 DXT1) was saved as 32-bit and packed by
  `ntc_pack --verify`:
  - 3.75 bits per texel, 510640 bytes;
  - 46.11 dB with LibNTC on CUDA and 46.12 dB with the game's D3D12 decoder, at most 5 of 255 apart;
  - BC7 51.45 dB against the decode, 1024 KB of video memory against 4096 KB.
- In the game, with a red-tinted copy so the replacement shows (`build\p55\ntc`):
  - "texture C26B2AAB460AC31E replaced by C26B2AAB460AC31E.ntc (neural, 1024x1024, 500 KB file
    for 1024 KB of texels, decoded in 100.5 ms)";
  - "encoded to BC7 on the GPU (51.3 dB against the decode)";
  - the coat is red in the t = 185 s capture;
  - 174.2 fps.
- The decoder and encoder are made at start (2226 ms, off the game thread), ahead of the first file.

**Limits:**
- D3D12 only at first; the Vulkan backend has them since milestone 24.
- A texture takes about 100 ms to decode the first time it is used. No frame of that run took over 50 ms.
- Not tested on AMD or Intel GPUs (DP4a path; open item from *Condemned*).

### SM 6.10 LinAlg

The self-test compiles (`cs_6_10`, 2872 bytes of DXIL), but the driver reports "shader model 6.9,
LinAlg tier 0x0". LinAlg features stay off, and NRC does not need it (its SDK runs on CUDA).
Running the self-test needs a driver with SM 6.10 (NVIDIA's developer driver). Installing one
needs the owner's approval.

## Milestone 10: Debug markers, capability tiers and presets

### Debug markers

**What it does:** the D3D12 device counts the debug markers open in its command list. Any compute
dispatch, ray dispatch or acceleration-structure build recorded outside a marker is logged once
by name: "GPU work outside a debug marker: …" (`CheckMarked`, `d3d12_device.cpp`). This makes
CLAUDE.md §14's rule checkable.

**Found and fixed:** the scene BLAS, the TLAS and the static cache's BLAS builds had no marker.
- They now sit in "RT: scene BLAS (opaque / alpha-tested)", "RT: scene TLAS", "RT: static cache
  BLAS" and "RT: static cache BLAS (rebuilt)".
- The opacity-micromap bake sits in "RT: opacity micromaps".

**Verified:** two level walks with every RT feature on (`build\p55\mk_pt`, `build\p55\mk_nrd`):
- path tracing, NRC, SER, OMM, DLSS RR and NTC in one;
- GI, ReSTIR, soft shadows, NRD, FSR and FSR frame generation in the other.

Both log 0 "outside a debug marker" lines. The Ultra run (`build\p55\ultra`) logs 0 too.

**Limits:** the check runs on D3D12 only. The Vulkan backend's markers (debug utils labels) sit
at the same RHI call sites.

### Capability tiers and presets

`Preset = auto` with `--simulate-gpu` (`build\p55\caps`):

| GPU | Preset | Upscaler | Ray tracing |
|---|---|---|---|
| RTX 5090 (real) | Ultra | DLSS Quality | all, path tracing, NRD, RR |
| RTX 5090 (simulated) | Ultra | DLSS Quality | as above |
| RTX 3080 Ti | High | DLSS Quality | all but path tracing, RR |
| RX 9070 | High | FSR Quality | all but path tracing |
| Arc B580 | High | XeSS Quality | all but path tracing |
| GTX 1060 | Medium | FSR Balanced, DRS 60 | off |
| Steam Deck | Steam Deck | (Vulkan preset) | off |

- The real 5090 logs "tier 1 (full: RTX 50 path tracing + DLSS)".
- **Ultra in the level** (`build\p55\ultra`, `walk2.txt`): 153.9 fps, 1% low 115.8, GPU 2.53 ms.
- No preset turns on `RtNrc`, `RtSer` or `OpacityMicromaps`, which follows what milestones 8
  and 9 measured.

## Milestone 11: In-game controls (PC Settings: Ray Tracing page, Preset row)

**What it does.** This was the owner's request: every Phase 5 feature a player would set is now in
the game, in PC Settings.
- **Graphics page, top row: Preset** (Auto / Ultra / High / Medium / Low / Steam Deck / Custom).
  Picking one writes its settings. Changing any of them by hand makes it Custom (port_config's
  `kPresetSettings`, as with graphics.ini).
- **A new Ray Tracing page** after Graphics, in the same row style, with help text, mouse pointing
  and the controller:

  | Section | Rows (graphics.ini key) | Applies |
  |---|---|---|
  | — | Rendering tier (`RenderTier`) | next start |
  | Ray-traced lighting | Shadows (`RtShadows`), Soft shadows (`RtSoftShadows`), Ambient occlusion (`RtAo`), Reflections (`RtReflections`), Global illumination (`RtGi`), ReSTIR (`RtRestir`), Path tracing (`RtPathTracing`), Bounces 1–8 (`RtBounces`) | live |
  | Denoising | NVIDIA NRD (`RtNrd`), DLSS Ray Reconstruction (`RtRayReconstruction`), FSR Ray Regeneration (`RtRayRegeneration`) | live |
  | DXR 1.2 | Shader Execution Reordering (`RtSer`), Opacity micromaps (`OpacityMicromaps`) | next start |
  | Neural | Neural Radiance Cache (`RtNrc`) live; Neural textures (`NeuralTextures`), as BC7 (`NeuralTexturesBc7`), DLSS 5 (`Dlss5`) next start; DLSS 5 slot (read-only: no files / files present / loaded) | |
  | Mods | Material overrides (`MaterialOverrides`), DirectStorage (`DirectStorage`) | next start |

- **Greyed rows.** A row the GPU or backend can't run is shown greyed, tagged UNAVAILABLE, and the
  foot says why; it can't be changed:
  - no DXR 1.1 / Vulkan ray queries: every ray-tracing row;
  - SER, opacity micromaps: no DXR 1.2, or Vulkan;
  - NRC: not an NVIDIA GPU, or Vulkan;
  - neural textures, DirectStorage: Vulkan;
  - DLSS Ray Reconstruction: no DLSS RR; FSR Ray Regeneration: not AMD, or Vulkan;
  - DLSS 5: not an RTX 50, or Vulkan.

  A child of an off parent is greyed with its reason the same way: Soft shadows (Shadows off), ReSTIR
  (GI off; always on with path tracing), Bounces and NRC (path tracing off), NRD (nothing to denoise),
  RR (Upscaler not DLSS, or no GI / path tracing), Ray Regeneration (Upscaler not FSR), neural
  textures as BC7 (neural textures off).
- Everything stays **off by default**; graphics.ini is still written whole.

**How.**
- `runtime/kernel/pc_settings.cpp`: the rows; `Unavailable()` gives the reason. The renderer passes the
  device's reasons in once it has a device (`PcSettings::SetCapsReason`, `runtime/gpu/presenter.cpp`,
  from `Rhi::RenderCaps`). Greyed rows are drawn by `achievement_popup.cpp`.
- **Live apply.** `Port::ConfigGeneration()` counts setting changes. At the end of each frame, on the GPU
  thread, the command processor calls the applier given by `condemned2_main.cpp`
  (`CommandProcessor::SetSettingsApplier`). That applier re-runs the start-up ray-tracing set-up
  (`apply_rt`) when a ray-tracing key or the upscaler changed. Turning effects on attaches the RT scene
  (BLAS / TLAS / trace work from the next frame). Turning them all off detaches it ("Ray tracing: all
  effects off; raster only"), and no RT work runs after that.
- **Vulkan fix found by this test.** Turning path tracing on with DLSS switches DLSS to Ray Reconstruction
  mid-game. The Vulkan upscaler was freed while the frame being recorded still used it, and the device was
  lost. D3D12's wrapper already waited for the GPU. Vulkan now frees a replaced upscaler only after that
  frame is submitted and the GPU is idle (`RetireUpscaler`).
- **Test input.** `--host-key Pad:BUTTON@S` holds a controller button on user 0 for 150 ms. The panels'
  controller paths can now be scripted, as `Mouse:` / `Click:` script the mouse.

**Verified** (RTX 5090, 1728x720 window, scratch folders `build\p80\*`, replay into Rock Bottom, then
Start > Options > PC Settings):
- D3D12, keyboard (`kb`, `kb2`):
  - E, E to Ray Tracing, then Shadows on: "Ray tracing: settings changed in PC Settings, applied from the
    next frame", "Ray tracing: frame 35793, BLAS of 43197 triangles from 171 draws, TLAS of 1
    instance", "Ray-traced shadows: 1 light passes traced".
  - Path tracing on: "Path tracing on: 3 bounces", and the upscaler becomes "NVIDIA DLSS Ray
    Reconstruction 310.9.16".
  - NRC on: "NRC v0.16 … Network is successfully initialized".
  - Path tracing, then Shadows off: "Ray tracing: all effects off; raster only". After that, no RT
    lines in the remaining 19 s of the log.
- Vulkan, controller and mouse (`vk3`):
  - RB, RB, Down, A: Shadows on, with a BLAS of 50849 triangles.
  - A click on the right third of Path tracing turned it on; RR then ran with "ReSTIR GI: query 1 … 3
    lights" and ReSTIR GI was still running 47 s later. Before the fix, `vk` lost the device there.
  - Down ×7, A on NRC: the row is greyed: "Unavailable: Needs an NVIDIA GPU on DirectX 12." It did not
    change.
- Preset row, D3D12 (`pre`, empty graphics.ini): Right, Right on Graphics' first row gave "Preset =
  auto", then "Preset = ultra"; the upscaler became DLSS Ray Reconstruction (Quality) and graphics.ini
  got Ultra's keys. Then Shadows off on the Ray Tracing page: "Settings preset: RtShadows changed by
  hand, the preset is now custom", and the file reads `Preset = custom`.
- Cross-checks: Vulkan with path tracing from the start, with and without RR and with shadows (`vkpt`,
  `vkrr`, `vksp`), and live path tracing without RR (`vk2`): no device loss.
- Captures (local only): `build\p80\kb2\cap\s-250.5.png` (the page), `s-264.png` (all on);
  `build\p80\vk3\cap\s-262.png` (Vulkan, greyed rows).

### In-game controls: every Phase 5 feature

| Feature (phase 5 wrap-up) | graphics.ini key | In the game |
|---|---|---|
| Light capture, `--rt-view` views | (command line) | none: debugging views, not player settings |
| Photo Mode | `PhotoMode` | Effects page. FOV, depth of field and the HUD are controls inside Photo Mode, not settings |
| Geometry static cache | `RtStaticCache` | ini only: a performance / debugging switch, on by default |
| Hybrid RT | `RtShadows`, `RtSoftShadows`, `RtAo`, `RtReflections`, `RtGi` | Ray Tracing page |
| Soft shadow light size | `RtLightRadius` | ini only: tuning (0.5–64 units) |
| ReSTIR GI, path tracing | `RtRestir`, `RtPathTracing`, `RtBounces` | Ray Tracing page |
| Denoisers | `RtNrd`, `RtRayReconstruction`, `RtRayRegeneration` | Ray Tracing page, Denoising |
| DXR 1.2 | `RtSer`, `OpacityMicromaps` | Ray Tracing page, DXR 1.2 (next start) |
| NRC | `RtNrc` | Ray Tracing page, Neural. `RtNrcRadiance` and `RtNrcFeatureSize` stay ini only: tuning |
| SM 6.10 LinAlg self-test | none | automatic at start; the result is in the log |
| NTC, BC7 re-encode | `NeuralTextures`, `NeuralTexturesBc7` | Ray Tracing page, Neural (next start) |
| DLSS 5 own-files slot | `Dlss5` | Ray Tracing page: the switch, and a read-only "DLSS 5 slot" row |
| DLSS FG UI alpha | none | automatic with DLSS frame generation; there is no switch |
| Capability tiers, presets | `RenderTier`, `Preset` | Rendering tier on Ray Tracing (next start); Preset at the top of Graphics |
| PIX / debug markers | none | developer only |
| Material overrides, DirectStorage | `MaterialOverrides`, `DirectStorage` | Ray Tracing page, Mods (next start) |
| Element masks, Agility SDK | `MaskBuffers`, `AgilitySdk` | ini only: developer switches |

**Limits.**
- The controller path was scripted (`Pad:`); a real pad is for the owner to try.
- Rendering tier, SER, opacity micromaps, neural textures, DLSS 5 and the mod packs apply at the next
  start; the rows say so.
- FSR Ray Regeneration and the AMD-only greying are untested here (no AMD GPU).

## Milestone 12: Photo Mode row in the pause menu

**What it does.** This was the owner's request: "I would like photo mode to be an option available in
the games pause menu to initiate". With `PhotoMode = on` (and `AchievementsInPauseMenu = on`, whose
edit it builds on), the single-player pause menu has a **Photo Mode** row under Achievements, in the
game's own row style: grey text, white with the bullseye and a blood splat when selected, and its own
tooltip ("Look around the paused scene with a free camera."). Up / Down pass through it (Up from Resume
wraps to it, Down from it wraps to Resume). A on it, or Enter, starts Photo Mode. Leaving Photo Mode
(F9, Esc, Back + right stick) shows the menu again with the cursor still on the row. With
`PhotoMode = off` the menu is as before.

**How** (`patches/pause_menu.cpp`, tables from `tools/pause_photo_row.py` in
`patches/pause_photo_row.inc`; the tool's header explains each edit). No game file changes on disk;
each piece is edited in memory when the archive reader hands out its chunk, only if it hashes to the
owner's copy, and only after the pieces before it.
- This Scaleform build has no `createTextField` or `TextFormat` (the xex has neither name), so the row
  is made as the menu makes its own: by the menu sprite's timeline, one frame per selected row.
  - **Art movie, menu sprite 424** (`RebuildArt`): 57 of its tags use the 6-byte tag header for a body
    under 63 bytes. Written with the 2-byte header, they free the bytes for the port's tags: the
    row's splat `menuFX10` in frame 1 (placed as menuFX2-7 are, alpha x0, reset in frame 4), the
    row's field `photo_txf` in frame 4 (a copy of the Achievements field, 70 units lower), a
    frame script that sets its text, a new frame `photo` after `exit` (photo_txf white, exit_txf
    grey), and their removal in frame 10, where the sprite removes the rows. The sprite counts 13
    frames. The game's own tags are moved at run time, not stored; the result must hash to the
    generator's.
  - **Code movie, CPauseMenu**: Init's PC alive branch sets `m_FrameLabels[10] = 'photo'` and the
    tooltip, and makes an empty clip whose `onEnterFrame` runs `ShowHideMenuOptions` (which animates
    the blood splats) and the hover sound when the focus arrives at the row, as the other row
    frames' scripts do. BloodSplatAnimate's loop runs to menuFX10. HandleKeyDown's Up / Down go
    through focus 10. The bullseye follows by itself: the menu moves it to `m_mcMenu[label + '_txf']`.
  - **A on the row** calls `Global.PlaySound` with the tooltip key. The hook on its native
    (`sub_822F3AB0`) starts Photo Mode for that key. The Achievements row's `Global.Exit` could
    not be reused: its ActionScript wrapper passes no arguments (r6 = 0), so the rows can't be told
    apart there.
- Two debugging aids came out of it:
  - `CONDEMNED2_AS_LOG=1` logs the movies' ActionScript traces and errors to the port log
    (`patches/scaleform_log.cpp`; hooks on the GFx log calls `sub_8225DCF0`, `sub_82292ED0`,
    `sub_8225DD68`), at most 2,000 lines.
  - `--host-key Pad:` now reaches the game with no controller connected (user 0 always takes the
    scripted pad buttons, `runtime/input/host_input.cpp`).

**Verified** (RTX 5090, D3D12, 1728x720 window, scratch folders `build\p81\*`, replay into Rock Bottom,
Start at 226 s):
- The title's pad (`pr17`, `--replay-input`): Down x6 from Resume reaches Achievements, then the row
  (white, bullseye, splat; the tooltip changes). Up goes back to Achievements, Down to the row again;
  A logs "Pause menu: Photo Mode chosen", "Photo Mode: on (world frozen)". Every row keeps its own
  splat (`s-223.5` … `s-236.5`).
- Host controller (`pad1`, `--host-key Pad:`): Up from Resume to the row, Up to Achievements, Down to
  the row, A: Photo Mode on at 230.56 s. Esc at 232.55 s: "Photo Mode: off", and the menu is back
  with the cursor on the row. Down to Resume; RB shows the Combos tab without the row, LB brings the
  menu back with it.
- `PhotoMode = off` (`off1`): six rows as before; A on Achievements still opens the achievement list.
- No ActionScript errors with `CONDEMNED2_AS_LOG=1` (`pr10`–`pr14`).
- Builds: 0 warnings on `build\main` and `build\host`; ctest passes on both.

**Limits.**
- The row is in the single-player pause menu (the PC alive branch). The death and Fight Club
  challenge pause menus are unchanged.
- The keyboard reaches the game as the same pad buttons (Up / Down / Return are D-pad Up / Down and
  A), but scripted runs can't hold real keys (`--host-key` keys are events, the bindings read the key
  state), so the keyboard path is for the owner to try, as is a real controller.
- The edits are bound to the owner's copy of `interface\common.bndl`; another copy skips the row with
  a warning ("the … piece differs from the known copy").

## Milestone 13: the mouse in the game's own menus

**What it does.** The owner chose "Yes, after Photo Mode" for the mouse in the game's own Scaleform
menus. With `bindings.ini` `MenuMouse = on` (the default), while one of the game's menus is up, the
cursor is free and visible:
- **Hover:** the row under the cursor is selected, with the menu's own highlight and sound.
- **Left click:** picks that row. It is a press of A, sent only when the cursor is on a row.
- **Right click or the mouse's back button:** B.
- **Wheel:** Up / Down.

When the menu goes away (Resume, a level starting, Photo Mode, PC Settings, the achievement list),
the mouse is captured again for aiming. This works in the main menu, the pause menu (all seven rows,
including Achievements and Photo Mode) and the other list menus built on `Control.CMenu`. With
`MenuMouse = off`, nothing changes and no movie is edited.

**How** (`patches/menu_mouse.cpp`, `runtime/kernel/menu_mouse.*`, `runtime/input/host_input.cpp`;
tables from `tools/menu_mouse.py` in `patches/menu_mouse.inc`, ActionScript assembler and re-encoder
in `tools/avm1.py`).
- **Scaleform's mouse is off in this build.** The movie object's methods `sub_8221ABD0` (move),
  `sub_8221AAD0` (down) and `sub_8221AB50` (up) feed the view's HandleEvent (`sub_8222CA18`), which
  only records the state. The view's advance (`sub_8223E698`) reads that state only while the byte at
  view +232 is set (`8223E908 lbz r11,232(r31) / beq`). That byte is set by `sub_8222BB20`, the view's
  vtable +160 (EnableMouseSupport), which the 360 game never calls.
  - The hook on the movie's advance (`sub_8221A808`, once a frame per movie on the UI thread) turns
    the byte on when the cursor first arrives. It then hands over the cursor's moves and the left
    button in back-buffer pixels. The view's own matrix subtracts the Hor+ stage offset (224 at 1728
    wide).
  - Each batch ends at a button change, so that a press always lasts one advance.
- **The menus' code.** The 360 menus have no mouse handlers. Each of the two code movies (front end,
  in-game player) gets a routine of about 1.3 KB. It is placed where the trace statements of a few
  class tags were: `remove_traces` deletes `trace(...)` statements that only read values, and
  `encode` rebuilds the tag with branch, function and With sizes fixed and the same length. The tags
  are edited in memory from copy / literal operations over the owner's bytes, gated by hashes, as for
  milestone 12.
  - (As first shipped; milestone 13b replaced this.) The routine put a setter for `m_mcMenu` on
    `Control.CMenu.prototype`, so every menu clip got a ticker clip. The menu whose focus moved last
    "had the keys". While its clip was visible, it called `Global.PlaySound("#PORT_MENU_MOUSE")`
    each frame, and the PlaySound hook answered that instead of playing it. The host frees the
    cursor while these reports keep coming (a quarter second).
  - `_global` is a Mouse listener. Its `onMouseMove` asks `Mouse.getTopMostEntity()`, with
    `gfxExtensions` on, for what is under the cursor. It passes through anything that is not a menu
    row's text, by setting `hitTestDisable` for the time of the search: a screen dimmer, hidden clips,
    a row's highlight splat (which reaches over the row above), and menus that don't have the keys.
    It then climbs to the menu clip and matches the names on the way against the menu's frame labels
    (`Main_Options_MC` ↔ `options`, `photo_txf` ↔ `photo`). It moves the focus there with the menu's
    own `HandleKeyDown(38 / 40)`.
  - `onMouseDown` did the same, then flagged a click. The next report said `#PORT_MENU_CLICK`, and
    the host pressed A for 120 ms. The menus act on A through the game's own key path:
    `HandleKeyDown(13)` alone does not open pages in the main menu.
- The test harness gained `--host-key Right:FX:FY@S` (right click) and `Wheel:N@S`.

**Verified** (RTX 5090, D3D12, 1728x720 window, scratch folders `build\mm*`, `CONDEMNED2_AS_LOG=1`):
- **Main menu** (`mm10`, `mm12`): moving to each row's text selects Multiplayer, Instant Action,
  Fight Club and Single Player in turn. A click on Options logs "a row clicked (A pressed)",
  "HandleKeyDown(13) in menu2", "StartOptionsMenu()". Pad B returns to the main menu.
- **Options covering the main menu** (`mm18`): hovering and clicking where the main menu's rows lie
  does nothing (no focus sounds, no click). Back on the main menu, hover selects Fight Club, then
  Extras.
- **Pause** (`mm19`, `mm20`):
  - Hover selects Restart from Last Save Point, Achievements, then Photo Mode.
  - Wheel down, down, up moves Restart Mission → Options → Restart Mission.
  - A click on Achievements opens the list, and a right click closes it.
  - A click on Photo Mode starts it ("Pause menu: Photo Mode chosen", "Photo Mode: on").
  - A click on Resume returns to the game.
- **Multiplayer** (`mm21`): clicking Multiplayer opens it. Wheel down moves its focus
  ("HandleKeyDown(40) in menu5"), and a right click goes back ("HandleKeyDown(27)"). Main menu hover
  works again after.
- The scripted pad (`--replay-input`, `Pad:`) drives every menu as before.
- Builds: 0 warnings on `build\main` and `build\host`; ctest passes on both.

**Limits** (as first shipped; see milestone 13b for what changed).
- **Every screen after the first one** (the owner found it by hand: Single Player, Options and the
  rest) didn't answer hover or clicks. Those screens' clips are rebuilt by their timelines, which
  dropped the marks the setter put on them. Milestone 13b fixes this.
- Scripted runs can't hold real keys or test a real mouse's feel, so the owner should try it by
  hand. The edits are bound to the owner's copy of `interface\common.bndl`; another copy logs "differs
  from the known copy" and keeps the keys only.

## Milestone 13b: every screen after the first one (owner's report)

**What it does.** The owner tried milestone 13 by hand: hover and click worked on the main menu,
but once the next screen opened (Single Player, Options) nothing under the cursor reacted. Now
every screen reached from the main menu and the pause menu answers the mouse: Single Player (the
mission list and its difficulty list), Options (its four tabs and the Audio, Video and Controls
pages; the Device tab opens PC Settings), Extras (Achievements, Unlockables), Multiplayer (System
Link), and the pause menu with its Options page and the achievement list.

**Why the screens after the first failed.** The routine marked each menu's clip once, when the menu
stored it (`m_mcMenu`). The screens after the main menu are drawn by timelines that rebuild their
clips, so the marked clip was gone by the time the cursor reached the new one. The Options and
multiplayer screens were not unhittable, as milestone 13 assumed: their new clips simply had no mark.

**How** (`tools/menu_mouse.py` explains each piece; `patches/menu_mouse.cpp`,
`patches/scaleform_log.cpp`, `runtime/kernel/menu_mouse.*`).
- **Menus mark themselves every frame.** The routine wraps `Control.CMenu.prototype.UpdateFocus`,
  which every menu calls when its focus moves, and which the screens on show call every frame (the
  main menu, Single Player, Extras, the Options tabs and page, pause; checked with a trace of each
  caller). Each call stamps the menu with the time (`getTimer`), marks its clip and the Single Player
  screen's difficulty list with the menu, and makes it the menu with the keys. A clip the timeline
  rebuilds is marked on the next frame.
- **What is under the cursor** is passed through (with `hitTestDisable`) until it is inside a clip
  marked by a menu stamped in the last 200 ms. A covered screen (the main menu under Options) has
  stopped calling `UpdateFocus`, so its rows are passed through.
- **Which row.** The first name on the way up that contains one of the menu's frame labels, as
  before. Rows without such a name (the Options tabs are `instance465`…, the Extras rows are
  `Host_txt` / `Join_txt`, the difficulty list's Normal row is `medium_Txt` for the label `normal`)
  are found by their place: how many rows are above among the entity's visible siblings with text,
  each text counted once, because the Options tabs draw every row twice (a shadow under it). The
  Single Player screen's difficulty choice is not a menu of its own: while `m_bChoosingDifficulty`
  is set, its focus is `m_CurDiffSelected` over `m_DifficultyFrames`, which the screen's own
  `HandleKeyDown(38 / 40)` moves.
- **The report** is now `trace("#PORT_MENU_MOUSE")`, answered by the hook on the player's trace
  output (`sub_8225DD68`, format `%s`), not `Global.PlaySound`: it is shorter and needs no object.
  In the front end it is sent every frame (there is no gameplay there, and screens that are not
  menus, such as the Unlockables list, keep the cursor free); in game only while the clip of the
  menu with the keys is visible, so play keeps the mouse for aiming. Checked: "Menu mouse: no menu
  up (the cursor is the game's)" when the level loads, "a menu is up" when pause opens, "no menu up"
  on Resume and while the achievement list (drawn by the port) is open.
- **The click** is decided on the host: `onMouseDown` runs the hover (a screen may have changed under
  a still cursor). While the cursor is on a row the report is `#PORT_MENU_CLICK`; the first report
  after a left press was handed to a movie (`Take`) presses A. This replaced the routine's own click
  flag and `onMouseDown` piece, saving room.
- **Room.** The pieces (now five functions and the install) are packed by a backtracking search over
  the tags that have room; the front end uses 1,658 of 1,858 freed bytes, the in-game movie 1,754
  of 2,038. Each piece's string literals are counted on their own (they were counted for all
  pieces, which wasted pool entries).

**Verified** (RTX 5090, D3D12, 1728x720 window, scratch folders `build\mm*`, `CONDEMNED2_AS_LOG=1`,
traces of the routine in the debug runs, the release routine in `mm42`):
- **Single Player** (`mm32`, `mm33`): click Single Player, then click the mission's Start Mission row
  ("HandleKeyDown(13) in menu25"); hover over the difficulty list selects Hard (row 2), Normal
  (row 1) and FPS (row 3); right click twice returns to the main menu.
- **Options** (`mm34`–`mm38`): the tabs Audio, Video, Controls, Device select rows 0–3 by hover; a
  click on Video opens it ("StartVideoOptionsMenu()"), on Device opens PC Settings ("PC Settings:
  chosen in the Options menu"); hover on the Audio and Controls pages selects their rows (Invert
  Look, Vibration, ...); right click backs out to the main menu.
- **Extras** (`mm38`): hover selects Achievements and Unlockables; clicks open each
  ("StartAchievementsMenu()", "StartUnlockablesMenu()"); pad B leaves the Unlockables list.
- **Multiplayer** (`mm35`): click Multiplayer, then click System Link (offline): "StartSystemLinkMenu()".
- **Pause** (`mm41`): hover over Restart Mission, Options, Quit to Main Menu, Achievements; a click on
  Achievements opens the list, right click closes it; a click on Options opens its Audio page, where
  hover selects rows; right click returns; a click on Resume Game resumes ("ResumeSPPauseHUD()").
- **Controller and wheel** (`mm42`, release routine): wheel down moves the difficulty focus
  ("HandleKeyDown(40) in menu25"); pad Down, A and B drive Options ("StartControlOptionsMenu()") and
  back to the main menu; the mouse still clicks through Multiplayer afterwards.
- **Keyboard:** scripted runs can't press real keys (the port reads the keyboard's state, which
  `--host-key` events don't change, and only while the window has focus). The keys reach the menus
  as the controller's buttons, the path checked above, and this change does not touch it.
- Regenerating `menu_mouse.inc` gives an identical file. Builds: 0 warnings on `build\main` and
  `build\host`; ctest passes on both.

**Limits** (as first shipped; the first three are closed by milestone 13c).
- The pause menu's top tabs (Game Paused, Combos, Strategies and Tips, Forensics, Upgrades) are not
  a menu (LB / RB move them); the mouse leaves them to the shoulder buttons.
- Lists that are not `Control.CMenu` menus (the Unlockables list) keep the cursor free and take the
  wheel and right click, but don't select by hover.
- On a page with its own list next to the tabs (Options), hover moves the page's focus even while
  the tabs have the keys; a click then presses A on the tabs, which opens that page, and a second
  click picks the row.
- The owner should try it by hand: scripted runs can't test a real mouse's feel or the keyboard.

## Milestone 13c: pause tabs, the Unlockables list, one click on an Options row

**What it does.** Closes the three limits milestone 13b left. A click on a pause-menu tab (Game
Paused, Combos, Strategies and Tips, Forensics, Upgrades) switches to it; the game draws no hover
highlight on these tabs (only the current one is marked), so hover does nothing there. Hover over
the Unlockables list moves its selection, and a click is A on that row (it opens the picture when
the item is unlocked; a locked one stays shut, as with the pad). On the Options screen, one click
on a page row picks that row: the first click no longer goes to the tab.

**How** (`tools/menu_mouse.py` explains each piece; `patches/menu_mouse.cpp`).
- **Options** (`_global.options`, the screen clip `c_Options`): `generalFocus` says who has the keys,
  the tabs (`MAIN_MENU`) or a page (`SETTINGS_MENUS`); A on the tabs starts the focused tab's page
  (`StartAudioOptionsMenu()` and the rest, which reset the page's focus to 0), and in a page every
  key goes to the page. The tabs' menu `g_Menu` is a `Control.CMenu` whose clip is the screen itself;
  each page's clip is the screen's child. A new piece, `__MX`, runs before the row is chosen: a page
  row under the cursor while the tabs have the keys enters the page with the screen's own A, and
  then the row's focus is set as before, so the click is A on that row. A tab under the cursor while
  a page has the keys gives them back with the page's own B ("ExitAudioOptionsMenu()"), so a click
  on a tab opens it.
- **Pause tabs** (`Monolith.CControl::CMenu::CPauseMenu`, excluded from edits because the Photo Mode
  row edits it): LB / RB reach the menu as Left / Right (37 / 39), which move `m_nFocusIndex`
  through the tabs; Combos is focus 0, Strategies 1, and Game Paused's rows and the last tabs use
  2–9 depending on the menu's mode. The tabs' hit areas are `menuTabs.instance311`–`315`; their
  names are text fields in the same strip, left to right. `__MX` sets the row to the strip and gives
  this pause menu, at run time, its own `HandleKeyDown` (`__MW`); A with the cursor on the strip
  counts the tab names left of the cursor (`__MK`), presses Left until Combos (at most eight), then
  Left once more for Game Paused or Right to the tab. Every other key, and A anywhere else, goes to
  the menu's own `HandleKeyDown`.
- **List boxes** (`Control.CListBoxStack`, front end: the Unlockables list `CUnlockablesMenu` and
  the Achievements list): they are not CMenu menus and define an empty `UpdateFocus`. Their
  `FillFields`, which every move and fill runs, is wrapped (`__MS`) to mark each field clip with
  the list and its place; hover (`__ML`) moves the list's index to the field's row with its own
  `HandleKeyDown(38 / 40)` (`m_nIndex`, `m_nFirstDisplayed`), except while the Unlockables picture
  is up (`CUnlockablesMenu.m_bIsFullscreen`: any key closes it).
- **Room.** The new pieces did not fit the freed space, so the generator now also edits class tags
  that span the archive's 64 KB chunks, in their last chunk only: the statements there lose their
  traces, the pieces go in before the End or before the target of the class's `if` guard, and the
  build checks the bytes before the chunk stay the same (a class whose guard is an `if` / `else`
  around that place is refused: the first try put code where it never ran). The front end uses
  2,600 of 2,913 freed bytes, the in-game movie 2,519 of 2,805.

**Verified** (RTX 5090, D3D12, 1728x720 window, scratch folders `build\mm*`, `CONDEMNED2_AS_LOG=1`,
release routine):
- **Pause tabs** (`mm51`, `mm54`): clicks on Combos, Forensics, Game Paused, Upgrades, Game Paused
  give "Now on frame : 3", 12, 5, 13, 5; with the focus on the Options row (frame 8), a click on
  Strategies and Tips gives frame 4; pad RB then moves to Forensics (12) and pad LB from Upgrades
  to Forensics; the contact sheets show each tab's page.
- **Options in game** (`mm51`, `mm54`): click Options in the pause menu; hover over an Audio row
  enters the page ("StartAudioOptionsMenu()") and selects the row; one click on Music volume is A
  in the page ("CAudioOptions::HandleKeyDown"); hover over the Video tab gives the tabs the keys
  ("ExitAudioOptionsMenu()"); a click on it opens it ("StartVideoOptionsMenu()"); the wheel and
  pad B work there.
- **Options in the front end** (`mm53`): the same, then a click on Controls ("ExitVideoOptionsMenu()",
  "StartControlOptionsMenu()") and on Device opens PC Settings; right click closes it; pad Down, A
  and B drive the tabs and the Audio page.
- **Unlockables** (`mm52`): hover at three heights selects rows 2, 6 and 10 ("CListBoxStack setIndex
  = …"); a click on the middle one moves back to row 6 and is A in the list ("HandleKeyDown(13) in
  menu30"); pad Down moves to row 7; right click twice returns to the main menu.
- **Regression** (`mm56`): main menu hover; Single Player, Start Mission, hover over Hard and Easy,
  wheel down; right click back; Extras, Achievements (opens; right click closes), Unlockables.
- **Keyboard:** as in 13b, scripted runs can't press real keys; they reach the menus as the pad's
  buttons, the path checked above.
- Regenerating `menu_mouse.inc` gives an identical file. Builds: 0 warnings on `build\main` and
  `build\host`; ctest passes on both (`build\host` 13 / 13, `build\main` 21 / 21).

**Limits** (as first shipped; the first three are closed by milestone 13d).
- A click on a pause tab plays the tab sound once per step on the way (through Combos); the pages
  show only the last one.
- With the cursor resting on the pause tabs, pad A also switches to the tab under the cursor.
- Unnamed rows are still found by their place among their siblings: on the Audio page the caption
  under the first slider counts the texts above it and selects Speech volume (the sliders
  themselves are exact).
- Hover over an Options page enters it (the select sound plays), and hover over a tab leaves the
  page (its settings are saved, as with B).
- The owner should try it by hand: scripted runs can't test a real mouse's feel or the keyboard.

## Milestone 13d: the three quirks milestone 13c left

**What it does.** Only a mouse click switches pause tabs: pad A with the cursor resting on the tab
strip is the pause menu's own A again. A click on a far tab plays the tab sound once. On the
Options Audio page, hovering a slider's caption selects that slider (it selected the row below).

**How** (`tools/menu_mouse.py`).
- **Click, not pad.** In game, `onMouseDown` is a new piece, `__MD`: it sets `_global.__md` and
  runs the hover. `__MW` (the pause menu's `HandleKeyDown` while the cursor is on the strip) acts
  on A only when `__md` is set, and every A clears it, so the pad's A goes to the menu.
- **One sound.** The pause menu's tab change plays `menu_right_left` through
  `_root.player.objMonolithGlobal.PlaySound` (`CPauseMenu.HandleKeyDown`, preloading `this` in r1
  and `_root` in r2: flags 0x69). `__MW` sets that `PlaySound` to undefined while it steps through
  the tabs, puts it back, and plays the sound once.
- **Captions.** The caption under a slider is an unnamed text (`instance418`, `#IDS_SOUND_FXVOL`);
  the slider's value above it is a named text (`soundfx_txt`). A new piece, `__MN`, finds the
  nearest named text above an unnamed one among its siblings, and `__MX` takes the row from that
  text. The Options tabs (`instance439`…, checked by a trace of their siblings) have no named
  siblings, so they keep finding their row by place.
- **Room.** The generator now also takes a class tag whose guard jumps to a Jump that only the
  guard reaches (`player_hud`: the `if` goes to a Jump to the end, which the statement before jumps
  over), and it no longer uses the tags of classes that both movies define (`PlayerEventsImpl`,
  `Global`, the Options pages, …): the movie loaded first defines them, and the other movie's copy
  checks `_global`, finds the class and skips its code. The first test put `__MU` into the in-game
  copy of `PlayerEventsImpl`, so the pause menu's `UpdateFocus` was undefined and the menu drew
  empty. Milestone 13c's front end used the front-end copy of `PlayerEventsImpl`, which only ran
  because the front end loads first. The front end now uses 2,886 of 3,052 freed bytes, the in-game
  movie 3,034 of 3,430.

**Verified** (RTX 5090, D3D12, 1728x720 window, scratch folders, release routine):
- **Pause tabs** (`mm60`): a click on Combos gives frame 3; with the cursor on Forensics, pad A
  logs "HandleKeyDown global" and the screen stays on Combos (contact sheet); clicks on Upgrades
  and Game Paused give frames 13 and 5.
- **Captions in game** (`mm60`): Options in the pause menu; hovering the caption under the first
  slider selects Sound effects volume, and the one under the second selects Music volume
  (contact sheet).
- **Front end** (`mm63`): Single Player, Start Mission, hover over the difficulty list and the
  wheel; Options, the Audio captions (rows 0 and 1), a click on Video; Extras, Unlockables hover.
- **After Quit to Main Menu** (`mm61`, `mm62`): pause, Quit to Main Menu, confirm; then Extras,
  Unlockables (hover moves the list: "CListBoxStack setIndex = 1 … 6"), back, Single Player
  (whose first row is now Continue game) by click.
- The sound itself can't be heard in a muted scripted run; the code path was checked in the
  disassembly. Builds: 0 warnings on `build\main` and `build\host`; ctest passes on both.

**Limits.**
- After a left click that pressed no A (on nothing), the next pad A with the cursor on the tab
  strip still counts as a click (every A clears the mark).
- Hover over an Options page enters it (the select sound plays), and hover over a tab leaves the
  page (its settings are saved, as with B), as in 13c.
- The owner should try it by hand: scripted runs can't test a real mouse's feel or the keyboard.

## Milestone 14: the noisy rectangle on the menu panels (open item from Phase 3)

**What it does.** The Extras, Achievements, Unlockables and Multiplayer panels showed a block of
grey-cyan noise near the top left of their screen. It is gone.

**Why.** The panels draw a grunge texture (512x256 DXT3, `B2A1494A363E937A` in a texture dump)
through Scaleform stencil masks: a stencil clear (a rectangle list with colour writes off, eDRAM
mode 5, `RB_DEPTHCONTROL` 0x8701: stencil ALWAYS / REPLACE with ref 0), the mask shapes (ref 1),
then the grunge with stencil EQUAL 1. The frame is drawn in predicated tiles; the menus clear the
stencil with window offset 0, in eDRAM coordinates, like the tile clears that Phase 2 already
repeats at each tile's logical x (`TileClearShifts`). That rule took only clears without blending,
and Scaleform leaves its blend state on (`RB_BLENDCONTROL` 0x01000706) while writing no colour, so
the second tile's stencil was never cleared: wherever the stale stencil was 1, the grunge showed
through. The same clear is drawn through the 4xMSAA view (surface `070201B8`), which was drawn
unscaled for the same reason.

**How** (`runtime/gpu/command_processor_draw.cpp`). A rectangle list that writes no colour counts
as a clear whatever its blend state, both in `TileClearShifts` and in `SurfaceViewScale`.
`--trace-draws` now also logs `RB_STENCILREFMASK` (`sref`).

**Found with** `--show-draw N` (the render target after draw N; draws 415 to 420 of an Extras frame,
`build\nr_*`), `--trace-draws 1@27500` and `--dump-textures`.

**Verified** (RTX 5090, D3D12, 1728x720, `build\nr5`): Extras, Unlockables and the Multiplayer
Menu have no noise; "Tile clears (window offset 0, eDRAM coordinates) are drawn at every tile's
logical x as well". Gameplay in Rock Bottom and the pause menu look as before (`build\nr6`).
Builds: 0 warnings on `build\main` and `build\host`; ctest passes on both.

**Limits.** Other draws made with window offset 0 between tiles are still placed by the
logical-target rule (open item: the per-tile window offset).

## Milestone 15: subtitle size (open item from Phase 4)

**What it does.** `SubtitleSize` (graphics.ini, PC Settings > Effects > Accessibility) works
again: Normal is the game's size, Large draws subtitles at 125% and Extra large at 150%. A change
shows from the next line.

**How** (`patches/subtitle_size.cpp`). Condemned 2 draws subtitles in its Scaleform HUD, not in
XUI. The in-game movie's `player_hud.ShowSubtitle(sSubtitle, nDuration)` hands the text to a
`Global.TextScroller` over the clip `_root.player.c_PlayerSyncHUD.subScroller.subtitles`
(`initBars` sets `m_SyncRoot = _root.player.c_PlayerSyncHUD`). The engine calls it through
`sub_82361680` (r3 the HUD object, r4 its GFxMovie), which builds
`"_root.player.objPlayerEvents.ShowSubtitle"` and calls the movie's Invoke (vtable +60). The
hook scales `subScroller` before each subtitle with the movie's own GetVariable (vtable +44) and
SetVariable (vtable +40), the calls `sub_824259E8` / `sub_824259A0` make for
`_global.g_bMonolithOptionsSubtitles`. The value is a 16-byte GFxValue: the type at +0 (3 a
number; a Get asks for a conversion with 0x10 added, as the engine's 18 asks for a Boolean), the
value at +8. The clip's origin is the middle of the first line (640, 575 on the 1280x720 stage),
so it grows about the centre; it is raised by 50 stage pixels per 100% added, so three lines at
150% stay on screen. Paths through the AS object's members (`objPlayerEvents.m_SyncRoot...`) do
not resolve; the clip's own path does. When the game lays the clip out again (a new HUD movie at
a level load, or a scale that is not the one given last), its position is read again first.

**Verified** (RTX 5090, D3D12, 1728x720, subtitles turned on in Options > Controls, New Game on
Normal): the log shows "Subtitle size: _root.player.c_PlayerSyncHUD.subScroller at (640.0,
575.1), scale 100%" and "subtitles at 150% (graphics.ini SubtitleSize)" (`build\sub3_extra_large`,
`build\sub3_large`). The intro's two- and three-line subtitles ("Right. Nevertheless, he
resigned...", 213 s) are centred and whole at 125% and 150%. With Normal the hook writes nothing. Builds: 0 warnings on `build\main` and
`build\host`; ctest passes on both.

**Limits.** The game wraps lines at its own width before scaling, so a long line is wider on
screen at 150% (it still fits the 16:9 frame: the clip is 545 stage pixels wide, 818 at
150%). A change made in PC Settings reaches the hook at once (`SetConfigValue`), but was checked
only through graphics.ini. Subtitles that scroll (more than three lines) scroll in the larger clip.

## Milestone 16: toggle sprint (open item from Phase 4: hold-vs-toggle)

**What it does.** `SprintMode = toggle` (bindings.ini, PC Settings > Controls > Sprint) makes
sprint a press instead of a hold: a press of LB (Left Shift) sprints until the player stops
moving for half a second, presses LB again, or a menu or prompt takes the camera. `hold`, the
default, is the game's own behaviour.

**Which actions are holds.** Measured with the scene camera's eye (`CONDEMNED2_EYE_LOG=1`, a
debug log every 30 frames in `patches/scene_camera.cpp`) in Rock Bottom's alley, from a
standstill, stick forward (`build\sp_*`): walking about 240 units a second; LB held 300 to 420;
LB tapped then walking about 240. So sprint is a hold. The other holds in the manual are not
made toggles: X (hold opens the forensic wheel, a tap uses the last tool, so a toggle would
lose the tap), and the triggers (each is also a fist, and both together block or grab, so a
latched trigger would keep punching).

**How** (`runtime/kernel/kernel_input.cpp`). The toggle is applied where the title reads user 0's
pad (after the keyboard, gamepads, `--press` and `--replay-input` are merged, and after
`--record-input`, so a recording keeps the raw pad and replays toggle the same). An LB press
while `Kernel::DirectLookLive()` (the free-camera look update ran in the last 0.25 s) latches
LB; the latch ends after 0.5 s with the left stick inside XInput's dead zone (7849), on the next
LB press (that press is not passed on until LB is released), or when the camera stops being
free. The input layer sets it from its bindings at start and on every change
(`Kernel::SetSprintToggle`).

**Verified** (RTX 5090, D3D12, scripted pad, `build\tg_*`): with `SprintMode = toggle` an LB tap
then stick forward moves at 380 to 410 (as LB held); a tap, 0.9 s with the stick centred, then
forward again walks (236 to 259). The log shows "Sprint: toggle (a press of LB keeps it while
moving)". Builds: 0 warnings on `build\main` and `build\host`; ctest passes on both.

**Limits.** Not yet tried by hand with a real controller (CLAUDE.md asks for that before it is
relied on); it is off by default. Sprinting backwards or into a wall behaves as the game does.

## Milestone 17: the " (offline)" label in the game's languages

**What it does.** The Multiplayer menu's "System Link (offline)" label (Phase 3) is written in
the language of the game's text: " (hors ligne)" with the French string table, " (sin conexión)"
with the Spanish one, " (offline)" with the English and Italian ones (Italian uses the English
word) and any other.

**How.** The game opens one string table, `database_string\<language>\Yeti.strdb` (the four
paths are at 0x8206C78C..0x8206C814; the disc's Layer01.Arch02 holds English, French, Italian and
Spanish tables). The archive lookup hook (`patches/mods_archive.cpp`, `sub_821B3CF0`) notes the
language folder of a string table that opened (`MenuPatches::SetStringLanguage`), and the text
translator hook (`patches/multiplayer_menu.cpp`, `sub_821C3C58`) adds that language's suffix,
in UTF-8 as the table's own text is (`don’t` is stored as E2 80 99).

**Verified** (`build\spr1`): "Multiplayer menu: string table \"English\", System Link label \"
(offline)\"" and "System Link labelled with \" (offline)\" (English string table)". Builds: 0
warnings on `build\main` and `build\host`; ctest passes on both.

**Limits.** The port's `XGetLanguage` reports English (as Xenia does for this title), so the game
always opens the English table and only the English label shows; the other three are reached
only if the game is told another language. That would need a language setting (a question for
the owner).

## Milestone 18: clean-ups carried from Condemned

**What.** Four open items left over from the start of the port:
- The PC Settings package step in `runtime/CMakeLists.txt` looked for Condemned's
  `extracted/Layer0.Arch00` and its XUI tool. Condemned 2's menus are Scaleform; its PC Settings
  row is built in memory (`patches/pc_settings_menu.cpp`). The step, `tools/xui_mod.py` and
  `tools/xui_schema.json` are removed.
- The video and thread shims cited Condemned's call sites. They now cite Condemned 2's, found by
  scanning the generated code for calls to each import thunk:
  - VdQueryVideoMode: `sub_8266A728` (0x8266A7F0) stores width / height at +21540 / +21544 /
    +21548.
  - VdQueryVideoFlags: `sub_8266C580` (0x8266C63C).
  - VdGetCurrentDisplayInformation: `sub_8266AA60` (0x8266AAD8, copies +0x48 / +0x4A / +0x56).
  - VdGetCurrentDisplayGamma: `sub_82667758` (0x82667784).
  - VdGetSystemCommandBuffer and VdPersistDisplay: `sub_8265F2B0` (0x8265F4B4, 0x8265F774; it
    frees with MmFreePhysicalMemory only on a non-zero result).
  - VdInitializeScalerCommandBuffer: `sub_8266E098` (0x8266E238, copies `result` dwords).
  - ExCreateThread: the XAPI wrapper `sub_82652340` (0x82652384, startup 0x82654118) and
    `sub_82844C00` (0x82844E58: suspended, affinity, then ObReferenceObjectByHandle,
    KeSetBasePriorityThread 15, KeResumeThread). Flag 0x80 is never used.
  - VdGetGraphicsAsicID and VdInitializeEDRAM are not imported at all.
- The Condemned-only shader constant hooks were already gone (Phase 4 milestone 2); the last
  comment naming them is updated.
- The default graphics.ini's child RT keys stay on, by design: each does nothing until its
  parent is on, and the presets set them.

**Verified.** Builds: 0 warnings on `build\main` and `build\host` after a fresh configure;
ctest passes on both.

## Milestone 19: fetch_sdks.py git fallback

**What it does.** Where GitHub's archive downloads are blocked, `tools/fetch_sdks.py` takes a
source tree pinned to a commit with `git fetch --depth 1 <repo> <commit>` instead. This happens
when the download fails, or always with `--git`. The fetched `FETCH_HEAD` must be the pinned
commit; `git archive --prefix=<the archive's prefix>` of it is unpacked by the same code as the
GitHub zip. The stamp records `git <commit>`, because a git archive is not byte-identical to
GitHub's zip, and the in-place check accepts that stamp. Trees pinned by a tag (NRD, MathLib,
DirectX-Headers) have no commit pinned here and still need the archive.

**Verified.** `py -I tools/fetch_sdks.py --self-test` (ctest `fetch_sdks_git`, no network)
passes. It builds a local repository, fetches its commit into a scratch folder and checks the
files, the `LICENSE.<piece>` rename and the stamp. An unknown commit is refused.
`--check` still reports 29 of 29 SDKs and source trees in place. ctest passes on both trees.

## Milestone 20: Language setting

**What it does.** `graphics.ini Language = english | french | italian | spanish`. It also has a
PC Settings row (Effects > Accessibility), marked "Applies after restart". The setting picks the
string table the game reads its menus, prompts and subtitles from. The disc has those four
languages.

**How.**
- `sub_8283CEA8` reads ExGetXConfigSetting USER 9 (`li r3,3 / li r4,9`).
- `sub_826F9660` maps the value to an index:
  - 1 English → 0
  - 3 German → 2, the table at `database_string\Yeti.strdb`, with no language folder
  - 4 French → 1
  - 6 Italian → 3
  - 5 Spanish → 4
- `sub_826F9700` turns the index into the path it opens.
- The shim reports the setting as Xenia's XLanguage value: 1, 4, 5 or 6. XGetLanguage
  (`sub_82179010`, two strings per language) returns the same value.
- Achievements take their text from the XDBF string table of that language, with English as the
  fallback.
- The read happens once, at boot, so a change applies at the next start.
- The " (offline)" label follows the opened table (milestone 17).

**Verified.**
- Runs `build\lang3_<language>` used a profile with subtitles on and started New Game.
- French, Italian and Spanish each show:
  - main menu, Options and the mission panel in that language (e.g. "Un joueur" /
    "Tocando fondo" / "Il fondo");
  - button prompts "Sélectionner / Seleccionar / Seleziona";
  - the intro's subtitles in that language, accents included, at 125%.
- Log lines, one per language:
  - `string table "Spanish", System Link label " (sin conexión)"`;
  - `Achievements: 38 in the title's XDBF` (no English fallback logged, so the XDBF carries each
    language).
- Checkpoints are written as before (`NtWriteFile save:\checkpoint.sav`).
- ctest passes on both trees. Builds have 0 warnings.

**Limits.**
- The port's own pages (PC Settings, achievement pop-up and list, overlay) stay English.
- The voices were not checked: test runs are muted.

## Milestone 21: the directional projector light

**What it does.** Rock Bottom's directional projector light is now part of the ray-traced
scene. `RtGi` and `--rt-view lights` light it as light from above inside its box, and they
trace its shadows. Until now the light was only counted.

**How.**
- The light's callback is `sub_8214CBC0`. It copies 12 words from the block at r8 + 4 into its
  stack (`8214CBD8 addi r11,r31,4 / li r10,12`). For modes 0 and 2 it multiplies them by the
  object's matrix (`bl 0x8214BCC8`). Mode 1, world geometry, takes them unchanged.
- It then stores the 4 x 4 at `k_mDirectional_ObjectToTex` (0x82926F74:
  `lis r11,-32110 / addi r30,r11,28532`). The colour comes from r8 + 52 (`8214CCA8`).
- So the block holds the world-to-texture rows. The log shows Rock Bottom's:
  - u = x / 12000 + 1.07
  - v = -z / 17000 + 0.74
  - w = -y / 8000 + 0.71
  - colour (0.18, 0.22, 0.24)
  This is a moonlight box over the street, falling down y. A second projector, colour 1 with
  u + 0.5, shows on the first frames.
- The light is recorded as type `DirectionalProjector`, with the rows as transform rows 0, 1
  and 3, the same places a spot projector's u, v and w use.
- The shaders' `BoxMask` lights points with u, v and w in [0, 1], soft over the last 5% of u
  and v. The light travels along w's row.
- The GI picks it like any other light. Its shadow ray goes 100000 units back along the light.

**Verified.**
- `build\proj_view2`: `--rt-view lights` at 170.2 s, when the frame has only the two
  projectors (`Scene lights, frame 28897: ... 2 directional projector`). The ground and the
  tops are lit, with shadows under the awning and the railing posts, fading toward the box's
  edge.
- RtGi on vs off at 172 / 190 / 208 s: mean luminance 18.6 / 24.9 / 27.0 vs 18.3 / 25.0 / 27.1.
  The indirect light stays subtle.
- Both builds have 0 warnings. ctest passes on both.

**Limits.**
- The projected texture (the engine's cookie) is not sampled. The light is the colour, even
  inside the box, as for spot projectors.
- Plain directional lights (`sub_8214BEC8`) are still not lit: none has been seen.

## Milestone 22: Photo Mode's particles (checked: they freeze)

**What.** Milestone 2 said Photo Mode's steam particles keep moving. Its evidence was a frame
before Photo Mode against a frame after, so the steam had moved before the freeze.

**Verified** (walk into Rock Bottom, `--host-key F9@195`, Photo Mode on at 198.5 s):
- `build\ph1`: captures at 201 and 205 s are pixel-identical (no pixel differs by more than 8
  of 255). That includes the steam plume, the falling snow and the rest of the frame.
- `build\ph4`: 202 and 202.5 s are identical. The only difference between 202 and 206 s is the
  flashlight's circle, toggled by the scripted pad's B at 205 s. Scripted replay pads go to the
  game directly, past Photo Mode's input block. Real pads and the keyboard are blocked.
- A probe on the engine's frame-time getter `sub_822D12E8` (temporary, not committed) found
  non-zero frame times only on the frame Photo Mode starts (4-8 ms). Every later frame gets 0
  from every engine timer.

## Milestone 23: keyboard and mouse checks

**What it does.** Scripted runs can now hold a key or a mouse button and move the mouse:
- `--host-key Hold:NAME:SECONDS@S` holds an SDL key name or `Mouse Left` / `Mouse Right` /
  `Mouse Middle`.
- `--host-key Move:DX:DY@S` moves the captured mouse by DX, DY counts.

Both go through `bindings.ini` the way the real devices do (`HostInput::ScriptHold` /
`ScriptMouseMotion`), and the window is treated as focused and captured. The checks below use
them.

**Verified** (`build\km1`: `walk168.txt` (the walk until 167 s, then host input), then host
keys; times in the window's clock, recording `--record-input`):
- **Block, both mouse buttons** (`Hold:Mouse Left:1.5`, `Hold:Mouse Right:1.5` @182): the title
  gets `LT 255 RT 255` together, and the 182.8 s capture shows both fists raised in guard.
- **Two quick clicks** (two 80 ms right clicks 0.2 s apart): two separate right-trigger presses
  (`191.5554 ... 255` / `191.6286 ... 0` / `191.7524 ... 255` / `191.8280 ... 0`). The capture
  shows a fist swing.
- **Mouse aim** (`Move:400:0` @195): a direct-aim turn of 26.4 degrees (`M 198.5510 26.4000`).
  The 196 s view is turned right.
- **Mouse as the right stick while the look is stopped**: `Move:300:0` at 176.5 s fell during
  the get-up scene. It reached the title as the right stick (`RX 32767`, then decaying), which
  is what the antenna and knob prompts read.

**Limits.**
- The forensic wheel can't be reached from the start of Rock Bottom. Holding R (X) for 4 s
  (`build\km2`) brings up no wheel, because the player has no tools yet; the mouse kept
  turning the view.
- The TV-antenna and knob prompts come later in the game.
- Both are left for the owner. The bindings comment no longer says the wheel follows the mouse:
  W A S D (the left stick) picks.

## Milestone 24: Neural textures on Vulkan

**What it does.** The Vulkan backend decodes `.ntc` material overrides on the GPU, as D3D12
does (`runtime/gpu/vulkan/vulkan_ntc.cpp`, a port of `d3d12_ntc.cpp`):
- The same passes: LibNTC's Int8 decoder (DP4a), then with `NeuralTexturesBc7` its BC7 encoder
  and image-difference pass. The shaders are LibNTC's own SPIR-V.
- The commands run through the device's one-off submit on the GPU thread, which owns the queue.
- The decoder writes RGBA32F, because DXC types the shader's `RWTexture2D<float4>` as
  `Rgba32f`. A blit then turns that into RGBA8, which is what D3D12 writes through its RGBA8
  view. The encoder, the difference pass and the readback all read the RGBA8 copy.
- The device turns on `shaderIntegerDotProduct` (Vulkan 1.3) where the GPU has it. Without it,
  or without A4R4G4B4 filtering for the latents, the decoder logs why and `.ntc` files are not
  used.
- LibNTC is now built with its Vulkan part (runtime/CMakeLists.txt). It uses the pinned
  Vulkan-Headers and builds from a copy of its sources in the build folder, with its one Slang
  shader left out (the CoopVec FP8 decoder, which the port never asks for). No download, and
  the fetched tree is unchanged.
- The LibNTC build folder is now `libntc-build`, because the CMake cache of the old `libntc`
  folder points at the fetched sources.

**Verified** (RTX 5090, `Backend = vulkan`, `--gpu-validation`, the red-tinted coat from
milestone 9, `build\p55\mods_tint`, `walkpause.txt`):
- `build\ntcvk2` (BC7):
  - "Neural textures: NVIDIA Neural Texture Compression 0.10.1 on Vulkan";
  - "decoder and BC7 encoder ready in 126 ms";
  - "1024x1024 encoded to BC7 on the GPU (51.3 dB against the decode)", the same figure as
    D3D12;
  - "decoded in 11.7 ms";
  - the coat is red in the 185 s capture.
- `build\ntcvk3` (RGBA8): "500 KB file for 4096 KB of texels, decoded in 12.1 ms".
- The validation layer logged nothing new. Its one message, "Vertex attribute at location 0
  not consumed", is in a Vulkan run without neural textures too (`build\ntcvk0`).

**Limits.**
- Not tested on AMD or Intel GPUs (DP4a, `shaderIntegerDotProduct`).
- Linux builds have no LibNTC yet: its build block needs MSVC, for nvcc. Building it there
  without CUDA (decode only) is open.

## Milestone 25: the stencil byte of depth resolves

**What it does.** A depth resolve writes the eDRAM depth-stencil word: 24-bit depth in bits
8-31, stencil in bits 0-7. Until now the stencil byte was always 0. Now it is the stencil:
- Before the packing pass, `Rhi::Device::CopyStencil` copies the logical depth target's
  stencil into an R8_UNORM texture of the same size. The pass reads it there.
- D3D12: one `CopyTextureRegion` from plane 1 (the stencil, R8_TYPELESS) into the R8_UNORM
  texture.
- Vulkan: through a buffer the device keeps, since a stencil aspect cannot be copied into a
  colour image without VK_KHR_maintenance8. The stencil aspect goes to the buffer, and the
  buffer goes to the image.
- The "Resolve target" log line now says "depth" for depth resolves.

**Verified** (RTX 5090, `walkpause.txt`, `--show-resolve 015BE000` (Rock Bottom's depth
resolve), capture at 185 s, `--gpu-validation`):
- With a temporary probe that cleared a scratch depth target's stencil to 0xA5 and copied that
  in (removed again), all 1244160 pixels of the shown resolve have red = 165 on D3D12
  (`build\st_probe_d3d12`) and on Vulkan (`build\st_probe_vulkan`).
- With the game's own stencil (`build\st_show_d3d12`, `build\st_show_vulkan`), red is 0
  everywhere on both: Rock Bottom draws no stencil volumes (open item 36). The two backends
  match pixel for pixel in that channel.
- Neither the D3D12 debug layer nor the Vulkan validation layer logged anything new.
- The title rebuilds depth from alpha, blue and green (PS 5709F0B62A87117C), so it never reads
  this byte in Rock Bottom.

**Limits.**
- Whether a later level reads the stencil from a depth copy is not known.

## Milestone 26: the last two eDRAM items

**What it does.**
- *Draws through another MSAA view.* The draws that `SurfaceViewScale` drew unscaled are 24
  single points per Rock Bottom frame, through surfaces 028200A0 / 070201B8 (038200F0 at the
  default aspect). They use VS 61722CF30BD5FA6F, which is 96 bytes of microcode: position
  (0,0,0,1), no fetches, no memory export. RB_COLOR_MASK and RB_DEPTHCONTROL are 0, stencil is
  off, scissor is 16x16, and no EVENT_WRITE comes before or after them. They write nothing, so
  there is nothing to map. Such draws are now named in the log ("writes no colour, depth or
  stencil: nothing to map") instead of "drawn unscaled".
- *Tile 1's frame-start clears.* The Phase 2 item said these land on logical 0-672. Phase 4's
  `TileClearShifts` has drawn every window-offset-0 clear again at each tile's logical x since
  then. A traced frame (`build\tile3`, `--trace-draws 600@28500`) shows draws 0-3 and 261-262
  "also at 1 tile x", and tile 1's scene draws are scissored to 608-1280. So the overlap is
  cleared before tile 1 draws. No code change was needed. The trace line now prints the window
  x and the number of extra tile positions.
- *A per-tile eDRAM model* (a render-target cache like Xenia's) is not done. Estimated at 3-5
  days, it would put at risk the upscalers, the scene buffers and the RT capture, which all
  read the one logical target. With both items above closed, no known artefact needs it.

**Verified** (RTX 5090, `walkpause.txt`, `--gpu-validation`, `build\tile4_d3d12` and
`build\tile4_vulkan`):
- Both backends log the new line for 070201B8 and 038200F0, and no other unscaled draw.
- Neither the D3D12 debug layer nor the Vulkan validation layer logged anything new (only
  the pre-existing "Vertex attribute at location 0 not consumed").

