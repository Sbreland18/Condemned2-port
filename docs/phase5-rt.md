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
