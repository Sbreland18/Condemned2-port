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
