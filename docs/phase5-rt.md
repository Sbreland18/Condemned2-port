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
