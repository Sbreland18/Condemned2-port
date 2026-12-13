# Phase 4: PC modernization and QoL

All work on the dev PC (RTX 5090, driver 621.24; Windows 10.0.26300; clang 23.1.5, RelWithDebInfo). Test runs
use scratch config and save folders under `build\` and are muted (§12.4).

## Milestone 1: unlocked frame rate
**What:** `graphics.ini` `UnlockFrameRate = on` lets the game draw as fast as the PC allows, and
`FrameRateLimit = N` caps it. `VSync` (host swap chain) is separate.

**How (`patches/frame_rate.cpp`; its header quotes the instructions):**
- Condemned 2 has no frame limiter of its own. `autoexec.cfg` sets no `MaxFPS`. The `MaxFPS` console
  variable exists but is only set by a console command (`sub_823886F8`), and there is no Sleep loop. The
  game runs at 60 fps because each Present asks the D3D library to flip at the next vertical blank
  (presentation interval 1), and the GPU waits for that flip before it starts the next frame.
- The flip queue: `sub_8265EC70(r3 = frontbuffer | interval << 8 | tear threshold)`, called through a
  function pointer from each swap's command-processor interrupt (interrupt callback `sub_826650C8`,
  source 1).
  - The target vblank is the last target plus the interval. A target that has already come flips at once.
  - The vblank handler `sub_8265EB70` (source 0) counts vblanks and releases flips whose target has come.
  - A released flip clears the word the GPU's `WAIT_REG_MEM` waits on.
- Unlocked, the hook clears the interval, so every flip is immediate. `FrameRateLimit` paces the flips
  on the host clock: the GPU thread waits, as it waited for the vblank, with no catch-up after a stall.
- The game's clock: `sub_822D12E8` returns an object's frame time from the engine timer, which counts
  in whole milliseconds. The player's look update asks for it once a frame (return address
  `0x8230B074`). The hook logs it against the host clock every 10 s ("Frame rate: game clock …").
- Physics runs at a fixed rate, independent of the frame rate. `sub_823447A0` sets the console
  variables `PhysicsClientUpdateRate` / `PhysicsServerUpdateRate` from the game database
  (`SP`/`MPPhysics…UpdateRate`), with 45 Hz as the code default.

**Verified** (RTX 5090, D3D12, VSync off, the same scripted path into Rock Bottom:
`build\p18` unlocked, `build\p19` original; replay `walk.txt` dismisses the tutorial, walks forward
4 s, then turns with the right stick for 1 s):

| | Original (interval 1) | Unlocked |
|---|---|---|
| Menus / intros | 60 fps | about 315 fps |
| Rock Bottom | 60.0 fps | 92–115 fps (CPU-bound; milestone 9) |
| Game clock / real time, 10 s windows of play | ×1.0016–1.0019 | ×1.0007–1.0010 |
| Frame time | 14–19 ms | 8–14 ms |
| Screens at 60, 150, 200, 230 s | intros, level select, tutorial | the same |
| After the 4 s walk and the 1 s turn | position A | the same position; view within about a frame's turn |

- The log names the request: "Frame rate: the game asks for presentation interval 1 (unlocked: flipped
  at once)".
- `FrameRateLimit = 144`: 144.0 fps; `FrameRateLimit = 45`: 45.0 fps (`build\p20_*`, the intro screens).
- Builds: 0 warnings; ctest passes on both builds.

**Limits:**
- **On by default, the owner's decision** ("Just go ahead and turn the unlocked frame rate on by default").
  The melee combo windows (One-Two, Parry Counter, block timing) and TV-antenna tuning speed were **not
  checked by hand** uncapped. Both run on the game clock, which keeps real time uncapped. `FrameRateLimit`
  stays 0 (no cap); `VSync = on` (default) still holds presentation to the display's refresh.
- The swap-numbered ctests (`title_screen_renders` at swap 7400, `level_renders` / `level_renders_vulkan`
  at swap 11500) assume 60 Hz pacing, so their scratch config folders set `UnlockFrameRate = off`.
- The engine timer counts whole milliseconds. Above about 500 fps a frame's time becomes 1–2 ms steps
  (0 ms past 1000 fps), so a cap such as 240 is advised. In the level the game draws about 95–115 fps anyway.
- No physics substep count was measured: physics runs at its fixed database rate, not per frame.

## Milestone 2: widescreen (Hor+ above 16:9, Vert+ at 16:10)

**What it does.** `graphics.ini AspectRatio` (auto, 16:9, 16:10, 21:9, 32:9 or W:H; default auto)
sets the game's back buffer: 720 lines and wider above 16:9 (21:9 = 1696x720), 1280x800 at 16:10.
The 3D scene fills the whole picture. Above 16:9 the view widens to the sides (Hor+); at 16:10 it
keeps the 16:9 width of view and shows more above and below (Vert+). Menus (Scaleform) stay in the
centred 16:9 stage, pillarboxed.

**How** (`patches/widescreen.cpp`; every address read from Condemned 2's own code):
- Display mode: `sub_8212A258` (device start-up: `li r9,1280 / li r8,720 / stw r9,132(r30) /
  stw r8,136(r30)` then `bl 0x8212a180`), `sub_8212A180` (present parameters at device+316:
  `stw r29,316(r31) / stw r28,320(r31)`) and the mode records filled by `sub_82122D00` /
  `sub_82129998` take the configured size.
- Scene target: `sub_8212FAB8(width r4, height r5, flags r6, out r7)` is the one path to the
  render-target creator `sub_8212E4A0`; its only 1280x720 request (flags 0xFC8, from
  `sub_82123778` at 821237A8) takes the back buffer's size.
- 3D viewport: `sub_8241E6C8(rect*)` reads the screen size (`sub_82421280` / `sub_824212C0`) and,
  with the game's `UseWideScreen` setting (string 0x82028D14), boxes the rect to 16:9 and centres
  it (pillarbox at 21:9, letterbox 0,40–1280,760 at 16:10). After it returns, a centred rect is
  widened to the whole screen.
- Field of view: `sub_8233D480(out, camera, f1 fovY, f2 scale)` derives fovX =
  2·atan(tan(fovY/2)·aspect)·scale from the camera rect, so Hor+ above 16:9 needs nothing more.
  Below 16:9 the hook raises fovY for the screen camera so that fovX equals the 16:9 one:
  tan(fovY'/2) = tan(fovY/2)·(16/9)/aspect (capped at the engine's 3.10669, 0x8201AC14).
- GPU (`runtime/gpu/command_processor_draw.cpp`):
  - The 21:9 post chain resolves quarter-size targets with a padded pitch (424 wide in a 448
    pitch) and fetches 424 texels. The host now samples such a fetch through a copy of the fetched
    rectangle (refreshed when the target is resolved again), which removed a smear at the right edge.
  - At 1696 wide the predicated tiles are 608 wide at x 0 / 544 / 1088. The engine clears each
    tile's eDRAM with window offset 0, which reached only logical x 0–608 and left stale HUD depth
    at x 1088–1119 (a 32-pixel strip). Such tile clears (prim 8, no blend, depth Always or off,
    window offset 0, window scissor ≥ 0x2000, a surface of the logical frame) are drawn again at
    every tile's logical x.
- Menus and HUD: `sub_822355C0(movie, const viewport*)` is the Scaleform movie's SetViewport
  (`addi r3,r31,48 / li r5,52 / ... / bl 0x8255d270`: copies the 52-byte record buffer w/h,
  left, top, w, h, scissor left/top/w/h, scale, aspect, flags into movie+48; the constructor
  `sub_82238198` sets w = h = 1 and scale 1.0). The game passes the whole back buffer and the
  1280x720 stage is shown centred, so above 16:9 the HUD's off-stage items (two "00" counters
  right of the stage in Rock Bottom) showed at the sides. A full-buffer viewport gets the centred
  16:9 stage as its scissor (flag 4).
- Removed the Condemned-1 constant fixes for its XUI text (VS 2590AC1DDF317525) and bloom shaders
  (5260FB3AEDA898C7 / 098CE098D0C98C0A): none of these hashes occurs in Condemned 2.

**Verified** (RTX 5090, D3D12; the scripted path into Rock Bottom; scratch folders `build\p22` 16:9,
`build\p21` 21:9, `build\p23` 16:10; captures at 60, 196 and 212 s):
- 21:9: "Widescreen: back buffer 1696 x 720 (sub_8212A180)", "Widescreen: 3D viewport
  208,0-1488,720 widened to 0,0-1696,720 (sub_8241E6C8)". The level fills 1696x720 and shows more
  on both sides than 16:9 with the same height; no smear at the right edge, no strip at x 1088–1119
  (pixels on row 600 from x 1070 to 1130 match the scene around them). The intro screens and the
  tutorial pop-up are centred in the 16:9 area.
- 16:10: "Widescreen: back buffer 1280 x 800", "3D viewport 0,40-1280,760 widened to
  0,0-1280,800", "Widescreen: Vert+ at 1.6000 (camera 1280 x 800): vertical FOV 1.2217 -> 1.3224 rad
  (sub_8233D480)". The level fills 1280x800 with the same left and right edges as 16:9 and more
  above and below.
- 21:9 menus and HUD: "Widescreen: Scaleform movie 418A8154 clipped to its stage 208,0 1280 x 720
  (sub_822355C0)"; the "00" counters are gone; the legal screen, Video Options, main menu and level
  select (125–150 s) and the tutorial pop-up are drawn as before, centred.
- 16:9: unchanged picture; the only new log lines are the tile-clear and resolve-copy notes (the
  16:9 post chain also fetches 80 of a 96 pitch, now sampled correctly).
- Builds: 0 warnings on main and host; ctest passes on both.

**Limits:**
- **Default `AspectRatio = auto`, the owner's decision** ("Match my monitor (auto)"): the desktop display's
  ratio. A `graphics.ini` written before keeps the value it holds. The render ctests pin `AspectRatio = 16:9`
  in their scratch config folders so their thresholds hold.
- The menus and HUD are clipped to the centred 16:9 stage above 16:9: a full-screen Scaleform
  overlay (if the game has one, e.g. a damage tint) would cover only that area.
- Only Rock Bottom's opening, the intros and the front end were checked at 21:9 and 16:10; 32:9 was
  not run.

## Milestone 3: shader pre-compilation from the game's shader library

**What it does.** At every start the game's shaders are compiled to DXIL on background threads
before they are drawn; `Condemned2.exe --prebuild-shaders` does the same with progress lines
("Shader prebuild progress: N of M") and exits (the launcher's shader step). DXIL goes to
`shader_cache\shaders` next to the executable; later starts only check it.

**How** (`runtime/gpu/shader_prebuild.cpp`):
- The library is `shaderlibraries\yeti.shaderlib` in `Layer01.Arch02` (5,776,168 bytes, LZX type
  9; a loose file at that path in the mods folder replaces it). Its 1,162 containers use the D3D
  library's own layout (flags 0x102A1100 pixel, 0x102A1101 vertex: virtual size +4, physical size
  +8, shader description at +0x18 → microcode offset in the physical part, size, interpolator
  info +0x14), not Condemned's 0x102A0E0x layout; all 1,162 parse. 250 distinct pixel shaders
  and 149 vertex shaders.
- Pixel shaders are built for every interpolator count from 1 to the declared one (position
  register 255, as every run-time pixel shader is); vertex shaders once each, as the command
  processor builds them (no interpolators, no position register): 1,389 variants.
- XenosRecomp fork (`condemned2`): 1D texture fetches named an undeclared
  `sN_Texture1DDescriptorIndex`, so 152 variants (and the draws using them) failed to compile.
  The runtime binds a 1D texture as a Texture2D of height 1 (as Xenia), so a 1D fetch is now
  translated as a 2D fetch at v = 0.5 (offsets on u only; texel coordinates scaled by the width).

**Verified** (RTX 5090, D3D12, scratch `build\p30`):
- Cold cache: "Shader prebuild: 250 pixel and 149 vertex shaders from 1 shader library, 1389
  variants: 1389 compiled now, 0 already cached, 0 failed; 1522 ms on 16 threads". Warm: 0 compiled,
  1389 cached.
- Then a run into Rock Bottom (215 s): every pixel shader drawn came from the prebuilt DXIL (no new
  pixel DXIL in the cache); 28 shaders were still compiled in game (vertex shaders not in the
  library as drawn, and host shaders), against 46 with pixel shaders only. Shader time in the
  whole run: 106 ms over 114 shaders; pipeline creation (196 ms over 83 pipelines on a cold
  pipeline library) is now the larger first-run cost, and the pipeline library removes it on later runs.
- Builds: 0 warnings; ctest passes on both builds.

**Limits:**
- Vertex shaders the D3D library patches for a vertex declaration (or that do not come from the
  library) are still compiled when first drawn; about 25 by Rock Bottom, each well under a frame.
- Pipelines are not prebuilt: a pipeline needs the draw's render state, so they come from the
  pipeline library that the first run fills.

## Milestone 4: effect toggles

**Survey.** The xex names these effects (strings, cvar registrations and database fields read
in a boot-to-Rock-Bottom run): motion blur (`MotionBlur_Enable`, `_Scale`, `_AfterImage`,
`_PassCount`), HDR bloom / glow (`HDR_Enable`, `HDR_Glow`, `HDR_Blur`, tone map), depth of field
(`DOFStrength`, `DOFRadius`, `DOFBlur`, database `DepthOfField`), letterbox (`LetterBox`,
`LetterBoxDisabled`, fade times), head bob (database `UseHeadBob`, `PlayerHeadBobGroup`
records), the camera kick when the player is hurt (`CamDamage`, `CamDamage*` angles) and melee
hits (`CameraMeleeDamage*`), and lens flare (`LensFlare`, no reads seen). No film grain or
chromatic aberration. Condemned's `DamageBlur` key has no Condemned 2 counterpart: it is
accepted and ignored in old `graphics.ini` files.

**What it does.** `graphics.ini` `HeadBob`, `CameraShake`, `MotionBlur`, `Bloom`, `DepthOfField`,
`Letterbox` (all `on` by default = the game's own look), applied at the next start.

**How** (`patches/post_fx.cpp`):
- `sub_82175B90(handle, console, name r5, string r6, default f1)` registers a console variable,
  creating it with the default when it does not exist (console vtable +300 find, +316 create).
  Off-toggles change the default: `LetterBoxDisabled` 1, `CamDamage` 0, `DOFStrength` 0.
- `sub_821833D0(console, name r4, float* r5)` reads a console variable by name (console object
  0x828E2EA4, vtable +496). The post-processing setup reads `MotionBlur_Enable` (lr 822D9354),
  `HDR_Glow` (lr 8212D4DC) and `MotionBlur_Scale` (lr 8212D620) through it; off-toggles write 0
  to `HDR_Glow` and `MotionBlur_Scale` after the read.
- `sub_82112410(database, record, name r5, index, default)` reads a database bool by name
  (database object at 0x82966BA8, vtable +236). The player's head bob reads `UseHeadBob`
  through it (`sub_823E2750` / `sub_823E3650` / `sub_823E42A0`); HeadBob off returns false.

**Verified** (RTX 5090, D3D12, 16:9; one Rock Bottom frame traced with `--trace-draws 1@11000`):
- All off (`build\p32`): "Effects: Letterbox off (LetterBoxDisabled = 1…)", "CameraShake off
  (CamDamage = 0…)", "DepthOfField off (DOFStrength = 0…)", "HeadBob off (UseHeadBob read as
  false…)" at start, "MotionBlur off…" and "Bloom off…" when the level's post-processing is built.
- `Bloom = off` alone (`build\p33`): the frame loses two pixel shaders (9E7BD2234A2A3B6B,
  FE0676FB98502008), the glow passes; the picture is a little darker (mean 25.6 → 25.0).
- `MotionBlur = off` alone (`build\p34`): the frame loses the two after-image passes
  (9E7BD2234A2A3B6B, FE0676FB98502008); the composite that reads the velocity buffer
  (588AB6418675A652) still runs, and the picture is not darker (mean 22.0 / 23.6 on / off on
  slightly different views). (Correction: the right-stick input at 192–194 s came before the
  player has control, so those frames were still; the blur itself was not compared on screen.)
- A first version set `MotionBlur_Enable` to 0: that also leaves out the composite and three
  more passes (128B620693DC07F3, 588AB6418675A652, A4FF4CF49A3FD68F). The blur strength
  (`MotionBlur_Scale`) is zeroed instead, so the rest of the chain stays as the game has it.
- Builds: 0 warnings; ctest passes on both builds.

**Limits:**
- `Bloom = off` also leaves out the two after-image passes (the glow feeds the motion trail), so
  fast turns smear a little less with it.
- HeadBob, CameraShake, DepthOfField and Letterbox were checked through the values the game
  reads, not on screen: Rock Bottom's opening has no hit, no scripted letterbox scene and no
  depth-of-field shot reachable by the scripted input. The melee-hit camera kick
  (`CameraMeleeDamage*`) is left as the game has it.
- Applied at the next start (the variables are created once); the PC Settings menu (milestone 8)
  will say so.

## Milestone 5: achievements

**What it does.** The title's 38 achievements (1000 G) come from its own XDBF; unlocks are kept per
profile in `<save dir>\profile\534507EF\achievements.json`, shown with the Xbox 360-style pop-up,
and listed in the case-file overlay (F4, or Back + L3). The 14 multiplayer-only achievements
(375 G) say **MULTIPLAYER ONLY** while locked, and the totals show what offline play can earn
(625 G).

**How.**
- The XDBF is the xex resource `534507EF` (language 1, English); the parser, store, pop-up and
  list were carried over from the Condemned port (host code).
- The game unlocks through `sub_82651860(count r3, entries r4, overlapped r5)`: it stores r3 / r4
  at r1+80 / r1+84 and calls `XMsgStartIORequest(251, 0xB0008, r1+80, 8)` (`lis r4,11`,
  `ori r4,r4,8`, `li r7,8`). Its one caller, `sub_82433B28` (a virtual of the achievement
  manager), passes count 1 and the entry at its object +40: the user index (`lwz r11,80(r31)`)
  and the id from `sub_8240F7B8` (the game's own key mapped through the table at [0x8293526C]).
  The XGI 0xB0008 handler (`kernel_xam_misc.cpp`) reads that layout.
- The earned state is read back through `XamUserCreateAchievementEnumerator` (wrapper
  `sub_82651AE8`, caller `sub_82433C70`): 38 items from offset 0, 50 per call, all details.
- Multiplayer-only, by each achievement's own text in the XDBF: 10 Brick Wall, 15 Collector,
  17 Defender, 26 Just The Facts, 29 Magellan, 30 A La Mode, 31 MP Overachiever, 33 Punch Drunk,
  34 Restraint... Not, 35 Rush Champ, 36 Serial Killer, 37 SKX, 39 Survivor King, 42 Sidekick
  (`achievements_xex.cpp`). Online play is not implemented (Phase 3).
- New runner option `--show-achievements S` opens the list at S seconds, for captures.

**Verified** (RTX 5090, D3D12, `build\p35`, scratch save):
- Log: "Achievements: 38 in the title's XDBF (1000 Gamerscore, 38 with icons; 625 G reachable
  offline); 0 earned on this profile", then "XamUserCreateAchievementEnumerator: 38
  achievements from 0, 50 per call, detail flags FFFFFFFF" at boot and again at the main menu.
- `--test-achievement 40@3,10@4 --show-achievements 9 --capture-output …@12`: "Achievement
  unlocked: 40 "Trooper" (30 G)", "… 10 "Brick Wall" (10 G)"; the capture shows the pop-up with
  the game's icon and the list with "2 / 38 EARNED 40 / 1000 G (625 G OFFLINE)", the earned row
  stamped with its time, the locked rows greyed.
- `achievements` ctest (synthetic XDBF) gains the offline-total check. Builds: 0 warnings;
  ctest passes on both builds.

**Limits:**
- No achievement can be earned by the scripted input in Rock Bottom's opening, so the game's own
  call (`sub_82433B28` → XGI 0xB0008) was checked from its code, not seen firing; the handler is
  the one the store and pop-up use.
- The pause-menu Achievements button belongs to the Scaleform menu work (milestone 8).

## Milestone 6a: scene camera (inputs for upscalers, frame generation and ray tracing)

**What it does.** Hands the renderer the player's camera of each frame (world-to-clip,
view-to-clip, eye), from which the scene buffers export linear depth, normals and motion vectors
(`runtime/gpu/scene_buffers.h`, carried over from the Condemned port) for DLSS / FSR / XeSS,
frame generation and Phase 5.

**How** (`patches/scene_camera.cpp`).
- The shader-parameter names Condemned used are in Condemned 2's `.rdata` with a `k_` prefix
  (`k_mObjectToClip` at 0x82092D54, `k_mObjectToClip_Previous`, `k_mObjectToWorld`,
  `k_fScene_NearZ`, `k_vObjectSpaceEyePos`). Their live records (dumped at run time:
  name pointer +4, value +28) are `k_mObjectToClip` 0x82926140, `k_mObjectToClip_Previous`
  0x8292619C, `k_mObjectToWorld` 0x829261F8.
- The code that writes both `k_mObjectToClip` and `k_mObjectToWorld` is `sub_8213F3C8(r3, mode
  r4, object transform r5, r6, render context r7)`, the counterpart of Condemned's
  `sub_822AB060`: mode 0 `mObjectToClip = sub_8212BE98(context+520, r5)`, mode 1
  `mObjectToClip = context+520` (`addi r4,r31,520 / ... / bl 0x8255d270`), mode 2
  `context+456`; the eye at context+324 (`addi r4,r31,324 / bl 0x8213fcd0`).
- The hook keeps, per frame, the world-to-clip matrix that drew the most objects (modes 0 and
  1) and hands it to `Video::SetSceneCamera`. Each frame draws the first-person arms first, with
  their own camera (near plane 0.01, the same rotation, the eye away from the level), then the
  player's view.

**Verified** (RTX 5090, D3D12, Rock Bottom, `build\p37*`, scratch saves):
- "Scene camera: frame 9831, 24 objects (context 4010F200), eye (555.05, 592.64, 8410.81),
  near plane 2.200", view-to-clip `0.5951 0 0 0 | 0 1.4281 0 0 | 0 0 1 -2.2 | 0 0 1 0`;
  "Scene buffers: first export in frame 9828 ... near plane 2.200".
- `--scene-view depth`: linear depth matches the scene (alley walls 1.5 m, far end 12 m read
  back from the view's log scale).
- `--scene-view reprojection` while walking forward (window time 211.5 s): near black apart from
  falling snow (it moves on its own), so the camera motion vectors match the picture.
- While turning (213.6 s) the frame is mostly dark too. The right edge is bright where the turn
  shows the level for the first time: that area has no earlier frame to compare with.
- A trace of every camera, every 30 frames, showed one camera leading each frame while walking.
  The rotation changed only during the right-stick turn.

**Limits:**
- Per-object motion (`object_motion_shader`) is the Condemned port's: it reprojects each
  object's vertices with the previous frame's constants. Moving characters were not checked
  yet; Rock Bottom's opening has none in reach.
- Capture times (`--capture-output`) count from the window opening, about 3 s after the replay
  clock (`--replay-input`, from process start). Earlier milestone notes that put the two side
  by side are corrected above.

## Milestone 6b: upscalers (DLSS, FSR, XeSS) on Condemned 2's frame

**What it does.** `Upscaler = dlss | fsr | xess` with any `UpscalerMode` now renders the scene at
the mode's resolution and upscales it to the window. The upscalers and their glue are the
Condemned port's. Before this milestone, a frame upscaled in Rock Bottom showed a white right
third, or an image that was blurred and washed out. Condemned 2 draws its frame differently from
Condemned, in four ways, and each one is handled below.

**How** (`runtime/gpu/command_processor_draw.cpp`).
- **Where the scene ends.** Each predicated tile (16:9: x 0-640 and 608-1280; 21:9: three
  tiles 544 apart) draws its scene and resolves it without a clear (copy control `00100040`).
  The tile then runs its own glow and motion-blur post-processing on it:
  - glow sprites, pixel shader `55D3..`;
  - the composite `588A..`, which also reads the last frame's composite as the after-image.

  The tile ends with that composite resolved twice: to a second texture, then back over the
  scene texture with colour and depth cleared (`00100340`). The scene now counts as complete
  once those clearing resolves cover the width (`NoteSceneColourResolve`). Before, the first
  full-width resolve ended it: tile 2's post-processing then ran at full size on a half-drawn
  render-size picture, which gave the white third. Resolves of the scene texture before that
  point are stretched to full size at once, because the tiles' post passes sample them.
- **Only the scene's surface is scene.** Before the scene, Condemned 2 draws its objects a second
  time at quarter size with the scene camera:
  - 16:9: surface `05000140`, pitch 320, scissor (0,0)-(320,184);
  - the pass is resolved to the 320x180 texture that the composite reads;
  - the surface is first cleared with the window scissor wide open.

  That clear made the quarter surface the frame's "scene surface", so the quarter pass was drawn
  at two thirds of its size into a texture resolved at full size. `NoteSceneSurface` now records
  the row widths of the surfaces that depth-tested, full-height draws use. Scene-camera draws
  (jitter, scaling, element masks) must be on one of them.
- **Clears through the 4xMSAA view at the render size.** `SurfaceViewScale` now applies to
  scaled draws as well. Unmapped, each tile's clear through the 4xMSAA view covered only half
  the tile at the render size: render pixels 213-427 kept the last frame's colour and depth.
- **Tile-clear shifts at the render size.** The copies of a tile clear drawn at the other tiles'
  x now scale the shift. At 21:9 the second tile's clear started at render pixel 544 instead of
  363, and a strip of the quarter-size pass stayed in the picture.
- **The scene's alpha.** Condemned 2 keeps its glow in the scene colour's alpha: the per-tile
  glow passes write it, and the bloom downsample (`F119..`) reads it from the scene texture.
  FSR and XeSS write alpha = 1, so the whole picture bloomed into a white haze. DLSS showed no
  haze. After the upscale, the scene's alpha is now stretched from the render-size input
  (`Stretch(..., alpha_only)`, colour write mask A).
- **Screen-space passes are not jittered.** Draws without a depth test (the composite) are no
  longer jittered. They sample the already jittered scene. Moved as well, they shifted the
  after-image they read from the last frame.

**Verified** (RTX 5090, driver 0x9B460000; Rock Bottom; `walk2.txt` replay; captures at window
time 175 s and 211.5 s; scratch saves under `build\p41\*`):
- **D3D12 at 16:9, Quality, all three upscalers.**
  - DLSS 310.9.16 renders 853x480. FSR 3.1.6 renders 853x480 with 19 jitter phases. XeSS 2.0.2
    renders 753x424 with 24 phases.
  - Each matches the native capture's brightness and detail: bricks, graffiti, vent slats
    (`build\p41\all\sh.png`, crop `build\p41\crop.png`).
- **Vulkan at 16:9: the same three.** Same result (`build\p41\vk\sh.png`): "FSR: AMD FSR 3.1.6
  (Vulkan), render 853x480", "XeSS: Intel XeSS 2.0.2 (Vulkan), render 753x424".
- **Other aspects and modes.**
  - 21:9 DLSS Quality: "the scene at 1131x480, upscaled to 1696x720 (18 jitter phases)".
  - 21:9 FSR Performance: 848x360 to 1696x720, 32 phases.
  - 16:10 XeSS Balanced: 640x400 to 1280x800.
  - All clean, with no strip or haze (`build\p41\d\sh.png`).
- **Isolation runs.** FSR with `MotionBlur = off` and `Bloom = off` was already correct before
  the alpha fix. Turning only the glow back on brought the haze back. The haze stayed with the
  upscaler's history reset every frame (a temporary build), so it came from the input, not from
  accumulation.
- **Native rendering is unchanged** (`build\p41\cnat`).

**Limits:**
- The tiles' glow and motion-blur post-processing runs at the render resolution, before the
  upscaler. That is the game's order: each tile post-processes before the next tile draws. So
  the motion blur and after-image are upscaled with the scene. The upscalers see them as part of
  the picture, and DLSS showed no ghosting from it in these runs.
- The second texture each tile's composite goes to (01A6A000 in the trace, the last frame's
  composite for the after-image) is stretched from the render size, not upscaled.
- The quarter-size pass is drawn at its own size (320x180 at 16:9), not scaled with the render
  resolution.
- Parallel runs of the same replay drift apart by a few frames, so the upscaled captures and the
  native capture show nearby rather than identical views.

## Milestone 6c: dynamic resolution, low latency, frame generation

**What it does.** These settings were carried over from the Condemned port: `DynamicResolution`
(a target fps), `LowLatency = off | on | boost` (Reflex, Anti-Lag 2 or XeLL), and
`FrameGeneration = dlss | fsr | xess` with `_2x`, `_3x`, `_4x` or `_6x`. This milestone checked
them on Condemned 2's frame, now that the scene camera (6a) and the upscaled scene (6b) are in
place. No code changed; the 6b fixes were enough.

**Verified** (RTX 5090, D3D12, `UnlockFrameRate = on`, `VSync = off`, `walk2.txt` replay,
scratch folders under `build\p42\*`):
- **Dynamic resolution.**
  - With FSR Quality, `DynamicResolution = 500` and the ray-traced effects on as GPU load, the
    log shows: "Dynamic resolution: 853x480 -> 597x336 (GPU 3.62 ms, budget 1.80 ms for 500 fps;
    change 1)", then 469x264, then 427x240 (the smallest FSR takes). The picture at 427x240 is
    whole and only softer (`build\p42\drs\sh.png`).
  - With the raster frame alone, the GPU needs about 0.9 ms, so the size stays at the mode's.
  - XeSS logs "takes only 753x424 in this mode; the size stays".
- **Low latency.** "Reflex: On + Boost" on D3D12 and "Reflex: On" on Vulkan. The Reflex report
  in gameplay reads "simulation start to GPU end 9.3 ms, GPU frame 3.2 ms".
- **Frame generation in gameplay** (Rock Bottom, the alley walk):

  | Setting | Rendered fps | Displayed fps |
  |---|---|---|
  | `dlss_4x` | 88.7 | 354.8 |
  | `dlss_6x` | 88.8 | 532.9 |
  | `fsr_2x` | 83.2 | 166.3 |
  | `xess_2x` (with XeLL) | 77.2 | 154.4 |

  These close the Condemned port's open item: DLSS FG and Multi Frame Generation had never run
  there.
- **Frame generation is paused without the 3D scene.** On the menus and loading screens before
  gameplay, displayed fps equals rendered fps for all three (e.g. "303.8 rendered fps, 303.7
  displayed fps" at dlss_6x). The first frame with inputs is the first upscaled frame ("DLSS Frame
  Generation: first frame with inputs (VdSwap #46417)", "Upscaler: first upscaled frame (VdSwap
  #46418)").

**Limits:**
- DLSS frame generation generated nothing (displayed = rendered) while three game windows ran
  side by side on one desktop. FSR and XeSS frame generation still worked in that run. Run alone,
  DLSS generated every time. Test it with one game window open.
- `--capture-output` saves rendered frames only, so generated frames have not been inspected
  image by image. The HUD is given to DLSS-G as UI colour and alpha ("UI colour and alpha given").
- Anti-Lag 2, its frame types with FSR FG, and XeLL without frame generation need AMD / Intel
  GPUs (open items).
- Frame generation is D3D12 only, as in the Condemned port.

## Milestone 7: HDR10, borderless and VRR, pause on focus loss, background frame cap

**What it does.**
- `HDR = on` sends HDR10 when Windows HDR is on for the game's display. `PaperWhite`,
  `PeakBrightness` and `BlackLevel` set the levels. It stays off by default, so a display
  without HDR is never affected.
- `Borderless` (and Alt+Enter / F11) switches to borderless fullscreen. With `VSync = off`, frames
  are presented with tearing allowed, which a VRR display (G-Sync / FreeSync) needs.
- `PauseOnFocusLoss = on` (default) pauses the game while its window is unfocused or minimised.
  With it off, the game keeps running, capped at `BackgroundFrameRate` (default 30).

**How.**
- HDR, borderless, tearing and the presenter's settings came from the Condemned port and needed no
  change.
- The focus pause did not: the Condemned port held its main loop in its `Sleep(1)` frame limiter,
  and Condemned 2 has no such limiter. Focus events were recorded (`Port::SetWindowFocused`) but
  nothing read them.
  - `Port::SetWindowFocused` now calls `Kernel::SetGamePaused`.
  - The flip hook `sub_8265EC70` (`patches/frame_rate.cpp`, milestone 1) runs on the
    command-processor thread at every swap. It now waits there while the game is paused. The
    title's main thread then waits on the GPU, as it waits for a late vblank.
  - The audio driver stops asking for frames (`kernel_audio.cpp`).
  - The millisecond tick the engine timer counts (`KeTimeStampBundle+16`,
    `Kernel::GuestMilliseconds`) stands still, so the paused time never reaches the game.
  - The background cap paces the flips in the same hook, as `FrameRateLimit` does.
- New runner option for scripted checks: `--unfocus A,B` acts as if the window lost focus A
  seconds after it opened and got it back at B.

**Verified** (RTX 5090, 3440x1440 display in Windows HDR mode, 400 nits peak; `walk2.txt`
replay; scratch folders under `build\p43\*`):
- **Pause on focus loss** (`--unfocus 185,200`, in Rock Bottom), from the log:
  "Game clocks stopped (window not focused)", "Game clocks restarted after 15.0 s stopped",
  "Focus pause: frames held 15.0 s".
  - The 10 s window around the pause reads "game clock 9.924 s in 24.916 s … frame time
    9.00-21.00 ms": no frame saw the 15 s.
  - The next window reads "x1.0025, 90.4 fps".
  - Captures inside the pause show the same frozen scene.
- **Background cap** (`PauseOnFocusLoss = off`, `BackgroundFrameRate = 30`): unfocused, the log
  shows "game clock 10.034 s in 10.000 s (x1.0034), 301 frames (30.1 fps)". The game keeps real
  time, and the frame rate returns to 89 fps on focus.
- **HDR10, D3D12** (16:9):
  - Log: "HDR10 output: colour space G2084/P2020 …, paper white 240 nits, peak 400 nits".
    Paper white auto = Windows' SDR content brightness; peak = the display's.
  - Measured with `tools/bbuf.py` against the same frames in SDR, scaled to the same 240-nit
    white:

    | Frame | HDR10 mean / max (nits) | SDR mean / max (nits) |
    |---|---|---|
    | Intro (60 s) | 87.3 / 401.5 | 53.4 / 240 |
    | Rock Bottom (175 s) | 1.2 / 34.9 | 1.6 / 37.0 |
    | Rock Bottom (211.5 s) | 2.9 / 127.4 | 3.2 / 91.7 |

  - Shadows and mid-tones match SDR. Highlights expand to the display's peak, with nothing past it
    ("above peak+2% 0.000%") and 0 pixels outside Rec.709.
- **HDR10, Vulkan, borderless:**
  - Log: "Vulkan: HDR10 output: colour space HDR10_ST2084 … metadata set
    (VK_EXT_hdr_metadata)".
  - "Borderless fullscreen on". The swap chain is remade at 3440x1440 with present mode
    "immediate" (VSync off).
  - The capture is 3440x1440, HDR10, peak 401.5 nits.
- **Tearing:** "D3D12: tearing presents supported" (DXGI_FEATURE_PRESENT_ALLOW_TEARING). On
  Vulkan with VSync off, the present mode is IMMEDIATE.

**Limits:**
- VRR itself was not observed: that needs someone watching a G-Sync / FreeSync display. The port
  provides what VRR needs: tearing presents with VSync off, and VSync on otherwise.
- The HDR calibration page (paper white, peak, black point with test marks) belongs to the
  in-game PC Settings menu (milestone 8). Until then the levels are set in `graphics.ini`.
- While paused the window shows the last frame; the picture is not redrawn.

## Milestone 8a: Achievements in the pause menu

**What it does.** This was the owner's request. With `AchievementsInPauseMenu = on` (the
default), the pause menu's Game Paused page has an **Achievements** row below Quit to Main Menu.
- Its tooltip is the game's own "View achievement information".
- A on the row opens the achievement list, restyled in the pause menu's blood red.
- F4, Escape, B, right click or the mouse's back button close the list. The pause menu is then
  still open, with the cursor on Achievements.
- `off` gives the menu as on the Xbox 360.

The main menu needs no new entry: the game's own **Extras > Achievements** screen reads the
port's achievement store through `XamUserCreateAchievementEnumerator` (milestone 5). With two
test unlocks it shows "40/1000 Gamerscore".

**How** (`patches/pause_menu.cpp`; its header quotes the code). No game file is changed on disk.
- The pause menu (AS2 class `CPauseMenu`) was built for four platforms
  (`Player.SetUIPlatform`: 0 Linux, 1 PC, 2 Xbox 360, 3 PS3). On a PC it has one more row,
  `exit_txf` ("#IDS_EXIT"), which calls the native `Global.Exit`. Its layout, Up / Down, A and
  tooltips all follow `pauseMenuMode` (`SP_ALIVE_PC` …), so the PC row is complete in the game's
  own code.
- **Edit 1, the rows.** In `CPauseMenu.Init`, the four platform tests (`Push 1` before
  `Equals2`) compare with 2 instead, so the Xbox 360 build takes the PC rows. The edits keep the
  code's size and are made only when the 1,016-byte stretch hashes to the owner's copy.
- **Edit 2, the text.** The three `exit_txf` fields' text `<b>#IDS_EXIT</b>` becomes
  `#IDS_ACHV`, and the tooltip key "#IDS_EXIT_TOOLTIP" in CPauseMenu's constant pool becomes
  "#IDS_ACHV_TOOLTIP". Both are matched by their full text, which no other field has. The
  movie-text translator (`sub_821C3C58`) answers these keys with the game's own
  "#IDS_ACHIEVEMENTS" and "#IDS_ACHIEVEMENTS_TOOLTIP", so the row is in the player's language.
- **Edit 3, the action.** `Global.Exit` (`sub_822F2F40`, registered as "Global.Exit" by
  `sub_822F3CB0`) opens the list instead of ending the game, but only once edit 1 is in.
- The edits are made where the archive reader hands out a decompressed chunk (`sub_82214CD8`).
  That hook and the translator hook are shared with the multiplayer menu patch
  (`patches/menu_patches.h`).
- New runner option for scripted checks: `--host-key NAME@S` hands the host input a key press
  (for example Escape) as the keyboard would. `--press` and `--replay-input` drive the title's
  pads instead, which the open list hides from the title.

**Verified** (RTX 5090, D3D12, 16:9, scratch folders `build\p44\ach*`; replay `walk2` into Rock
Bottom, then B (dismiss the tip), Start, Down ×5, A, then `--host-key Escape`, then Up):
- Log: "Pause menu: CPauseMenu.Init takes the PC rows (4 platform tests)" and "Achievements row
  text in 3 field(s), tooltip in 1 place(s)".
- The menu shows Resume Game, Restart from Last Save Point, Restart Mission, Options, Quit to Main
  Menu, Achievements. Down moves through all six. On Achievements the tooltip reads "View
  achievement information".
- A: "Pause menu: Achievements chosen; opening the achievement list", then "Achievement list:
  open (world frozen)". The list shows "2 / 38 EARNED 40 / 1000 G (625 G OFFLINE)".
- Escape: "Achievement list: closed". The pause menu is back with the cursor on Achievements, and
  Up then moves it to Quit to Main Menu.
- Off (`build\p44\achoff`): the Xbox 360 menu (five rows) and no "Pause menu" lines.
- Main menu: Extras > Achievements lists the game's 38 entries with "40/1000 Gamerscore".
- Builds: 0 warnings. ctest passes on both builds.

**Limits:**
- The row text comes from the game's string table. The list itself is the port's overlay, in
  English: it is the same list F4 opens, restyled to match the menu.
- On the game's own Extras > Achievements screen, the noisy rectangle from the open item in
  Phase 3 covers the top of the list.
- The Fight Club pause menu also gets the row, through the same Init tests; it was not opened in
  a Fight Club.

## Milestone 8b: PC Settings in the Options menu, with a Controls page

**What it does.** With `PcSettingsInOptions = on` (the default), the game's Options menu has a
**PC Settings** row, both in the main menu and in game. It sits in the row the Xbox 360 used to
choose a storage device. It opens the port's settings page, styled like the achievement list.
The page has six tabs:

| Tab | Settings |
|---|---|
| Display | Aspect ratio, borderless, VSync, unlocked frame rate, frame rate limit, pause when unfocused, background frame rate, performance overlay; HDR10, paper white, peak brightness, black level |
| Graphics | Graphics API, upscaler, upscaler mode, dynamic resolution, low latency, frame generation |
| Effects | Head bob, camera shake, motion blur, bloom, depth of field, letterbox; colour filter, subtitle size, Photo Mode |
| Audio | Volume, dynamic range, mute when unfocused |
| Controls | Mouse aim, mouse sensitivity, invert look, gyro aim and sensitivity, adaptive triggers, button prompts; and every keyboard and mouse binding |
| Achievements | Pop-ups, pop-up position, unlock sound, the pause-menu entry, this entry |

- Each change is saved at once to graphics.ini, bindings.ini or audio.ini, through the same
  checks as at start-up. The foot of the page says where it was saved.
- Settings the game reads only at start are marked "NEXT START".
- Each binding has two input slots. Enter, A or a click waits for the new key or mouse button
  (Escape or B cancels). Backspace or X unbinds. Left and Right pick the slot.
- Controls on the page:
  - Keyboard: arrows, Enter, Q / E or Tab for tabs, Escape to close.
  - Gamepad: d-pad or stick, A, X, LB / RB, B.
  - Mouse: wheel, left click to change, right click to close.
- While the page is open, the world is frozen and the game sees idle pads, as with the
  achievement list. Closing it returns to the Options menu with the cursor still on PC Settings.
- The ray-tracing settings and presets are left out until Phase 5 re-derives the light capture
  (they stay off by default, CLAUDE.md §2).

**How:**
- `runtime/kernel/pc_settings.*` holds the rows and the state.
- `runtime/gpu/achievement_popup.cpp` draws the page (`PcSettingsPanel`).
- `runtime/input/host_input.cpp` handles its input.
- `Port::GetConfigValue` gives each graphics.ini setting as its accepted line wrote it.
- HostInput's settings now include the bindings (`ControlName`, `BindingText` in bindings.h) and
  MouseAim.
- `patches/pc_settings_menu.cpp` (its header quotes the code) makes three changes:
  - **Action.** `Global.PromptDeviceSelection` (`sub_822F3548`; registered by `sub_822F3CB0`
    with the name at 0x82015478 and handler `0x822F0000 + 13640`) opens the page instead of the
    device selector. The options class calls it only from its Device row.
  - **Label.** The movie text translator answers "#IDS_Device" with "PC Settings" and
    "#IDS_Device_TOOLTIP" with a tooltip. Both are in English: the game's string table has no
    such text.
  - **In game.** The options class's Init takes the PS3's three rows when `player` is defined,
    that is, in a level. Its test `A: Not; If -> four_rows` becomes `A: Pop; Jump -> four_rows`
    (same size). The edit is made only where the whole 43-byte test matches the owner's copy,
    which is three places in common.bndl (the options, pause and main-menu movies' copies of the
    class).

**Verified** (RTX 5090, D3D12, 16:9, `build\p44\pcs`). Replay into Rock Bottom, Start, Down ×3,
A (Options), Down ×3, A; then `--host-key` Down, Down, Right, E ×4, Down ×7, Return, I, Escape:
- At load, "the Options menu keeps its PC Settings row in game (3 place(s))". The in-game Options
  menu lists Audio Options, Video Options, Controls and PC Settings.
- A on PC Settings: "chosen in the Options menu; opening the page", then "open (world frozen)".
- Right on VSync: "VSync = off (saved)", and graphics.ini has `VSync = off`. The foot reads
  "VSync: Off, saved to graphics.ini".
- On the Controls tab, Return on Move forward shows "PRESS A KEY". I then gives
  "MoveForward = I (saved)", and bindings.ini has `MoveForward = I`.
- Escape: "PC Settings: closed". The Options menu is back with the cursor on PC Settings.
- Off (`build\p44\pcsoff`): the in-game Options menu has its three Xbox 360 rows and no
  "PC Settings" lines in the log.
- Builds: 0 warnings on both trees. ctest passes on both builds.

**Limits:**
- The row's text and the page are in English.
- The mouse does not point at rows. The wheel moves the selection and a click changes the
  selected row.
- Binding conflicts are not flagged: two controls can share a key, as in bindings.ini.
- Frame generation offers every choice. A choice the GPU cannot do falls back, and the fallback
  is logged (milestone 6c).

## Milestone 9: Performance profiling

**What it does.** This milestone measured frame pacing and the cost of translating draws, and
removed the largest cost it found. The level now runs about 1.8x faster.

**How it was measured:**
- `--frame-log FILE` writes one CSV line per presented frame: seconds since the window opened,
  frame time and GPU time.
- The same option turns on a profile line every 10 s from the command-processor thread
  (`Video::SetGpuThreadProfiling`). It shows the share of time spent executing packets, stalled
  in WAIT_REG_MEM, translating draws (count and µs each), on other renderer packets, and idle.
- Scratch script `fstat.py` splits the log into intro / front end / load / level and gives the
  average, the 1% and 0.1% lows, the maximum and frames over 50 ms.

**What it found:**
- The GPU itself is not the limit: 0.6 ms a frame at 16:9, 0.8 ms at 21:9.
- Before the fix, the command-processor thread was idle 46% of the time in the level. It made
  about 350 one-millisecond sleeps a second, and each sleep really took 1.3 ms.
- When the title's ring-buffer write pointer moved, the thread only found the new work at its
  next poll, and the title was waiting on it.

**The fix** (`patches/gpu_kick.cpp`; its header quotes the code):
- The title's D3D kick-off `sub_82665588` is the only code that stores to CP_RB_WPTR
  (`lis r11,32712 / stw r29,1812(r11)` at 0x82665714).
- A hook now calls `Video::NotifyRingWritten` after it.
- The command-processor thread waits on a condition variable instead of sleeping. The wait still
  times out after 1 ms for any other writer.
- It is always on: it changes when the commands run, not what they do. With the game idle (the
  menus, held to the 175 Hz display's VSync) no core spins.

**Verified** (RTX 5090, replay `walk2`: intro, front end, Rock Bottom load, then 50 s of the level
walk; scratch folders `build\p45\*`). Level-walk segment:

| Run | Before (1 ms poll) | After (woken on write) |
|---|---|---|
| D3D12 16:9 | 87.6 fps, 1% low 60.7, 0.1% low 52.5, max 20.2 ms | 157.1 fps, 1% low 92.9, 0.1% low 83.1, max 12.9 ms |
| D3D12 21:9 (3440x1440 display) | 68.7 fps, 1% low 48.3, 0.1% low 44.6 | 114.3 fps, 1% low 70.0, 0.1% low 64.4 |
| Vulkan 16:9 | (not measured before) | 151.5 fps, 1% low 84.8, 0.1% low 61.6, max 40.9 ms |

- Front end: 175 fps at VSync. The 1% low went from 119.6 to 144.2.
- Frames over 50 ms occur only in the first second and while the level loads (13 at 16:9, the
  same before and after).
- Profile line, level, after the fix: "executing 96.6% (WAIT_REG_MEM 0.1%, draws 66.0%: 1735207
  at 3.8 us, other renderer packets 10.5%), idle 3.4%".
- Builds: 0 warnings. ctest passes on both builds.

**Next bottleneck (left open):** the command-processor thread is now busy 88-97% of the time in
the level:
- About 1,100 draws a frame at 3.5-3.8 µs each are 60-66% of its time.
- Other renderer packets take about 10%.
- Reading the ring takes the remaining 20%.
- Cutting the per-draw cost (state hashing, constant uploads, descriptor writes) needs a
  sampling profiler. Windows' own `wpr` records one, but reading it needs WPA (Windows
  Performance Toolkit), which is not installed. That is a download for the owner to approve. It
  is listed in docs/open-items.md.

**Limits:**
- The scripted walk has no fights. The fight-scene check (next) repeats the measurement there.

## Milestone 10: Check in a fight scene (the owner's session)

**What it is.** My scripted runs never got past Rock Bottom's opening area, so the owner played the
fights instead. The window ran with no script, sound on, default settings (AspectRatio auto: 2.389
on the 3440x1440 display) and a copy of the owner's tutorial save in a scratch folder. It recorded
input, `--frame-log`, and a capture every 20 s. Folder: `build\p46\fight`.

**Why the controller first seemed dead.** The window the owner first picked up was one of my
scripted runs: `--replay-input` overrides user 0 for the whole run. The pad was detected ("Xbox One
Elite 2 Controller connected as user 0"); the script was overriding it. Fix
(`runtime/kernel/kernel_input.cpp`): one second after the script's last state, the replay ends and
user 0 is the keyboard, mouse and pads again. The log says "Input replay finished at N s".

**Verified** (RTX 5090, D3D12, 262 s, `build\p46\fight\b.log`):
- **Fights:** chain-attack tutorial, an enemy knocked down and finished, a melee weapon thrown,
  the sonic-device effect. The achievement "The Final Word" (10 G) unlocked at 149 s. Two
  checkpoints saved (94 s, 170 s).
- **Ultrawide overlays.** I measured red against green in 12 column bands of the 3440x1369 captures.
  At 180 s (badly hurt), the red tint is even across every band, including those outside the
  centred 16:9 stage. At 120 s the damage vignette reaches the far left and right edges. No seam at
  the 16:9 edges in either.
- **PC Settings in game:** the owner cycled AspectRatio (16:9 → auto → 32:9 → 21:9 → auto, each
  saved, swap chain resized) and ButtonPrompts.
- **Errors:** 0 stubs, no errors. The only warnings are the known once-per-run render-target ones.
- **Frame rate (2.389:1):**
  - 160-168 fps in the first rooms.
  - 73-80 fps in the larger area from 160 s, and 47-53 fps after 220 s.
  - The command-processor thread was 98-99% busy there, with 190,000-217,000 draws per second.
  - Frames over 50 ms happen only at boot, around the aspect-ratio changes (swap chain remade),
    the checkpoint save at 94 s, and opening the Options menu at 238 s.

**Not judged from this session.** Each of these needs a before/after pair of the same moment, which a
play session cannot give, and the owner asked not to replay their recorded input:
- CameraShake and MotionBlur on/off.
- Moving characters' per-object motion vectors.
- DepthOfField and Letterbox: no cutscene played.

Milestone 4 verified that each toggle writes the game's own variable (traced draws in Rock Bottom).
Milestone 6a verified the per-object previous-frame matrices behind the motion vectors. The on-screen
look of shake and blur in a fight remains for the owner to judge in play (open item).

**Limits.** In the later fight areas at 2.39:1 the frame rate falls to about 50 fps, held by draw
translation on the CPU. Profiling it is deferred to Phase 5 by the owner's decision.
