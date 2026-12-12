# Phase 3 wrap-up: Playable (2026-12-12)

| Spec item (§7.3, §17.3) | State | Where |
|---|---|---|
| SDL3 input, keyboard + mouse merged into user 0, `bindings.ini` | Done. Defaults follow the game's manual (the owner's list) | `runtime/input/`, milestone 3 |
| Bind manager re-derived; mouse aim | Done: direct mouse turn added to the right stick's output, so the game's zoom, injury and pitch limits apply | `patches/mouse_aim.cpp`, milestone 3 |
| Dual-trigger melee, combos, block | Done with a controller (the owner's 8-minute session: One-Two, Parry Counter, LT+RT blocks); mouse buttons map to LT / RT | milestone 3 |
| Forensic tool, TV antenna tuning | Antennas done with a controller; with the mouse they fall back to the right stick, which is **not yet checked**. The forensic-tool wheel is not yet checked with keyboard / mouse | milestone 3, `open-items.md` |
| Main-menu navigation | Done (the survey's failure was a probe timing error) | milestone 2 |
| XMA audio | **Done**: the decoder is driven through its registers (APU MMIO), 15 contexts in the level; the owner listened: "The audio sounded great" | `patches/xma_apu.cpp`, `kernel_xma.cpp`, milestone 1 |
| Spatial output, dynamic range, mute on focus loss | Carried over from Condemned; `audio_dynamic_range` ctest passes | `runtime/audio/` |
| Movies | Bink (`.vid`), decoded by the title's own code; nothing to port | kick-off survey |
| Saves to a portable folder with rolling backups | Done (carried over; `Profile.ltp` and `Checkpoint.sav` content packages) | `vfs.*`, kick-off survey |
| `/mods/` loose-file layer | Done: archives and the disc's loose `Game` folder; `vfs_mods` ctest | `patches/mods_archive.cpp`, milestone 4 |
| Archive format re-verified | `.Arch02` with type-9 LZX members; clean-room decoder (the owner's choice), `ArchExtract` tool, `lzx_decoder` ctest | `runtime/kernel/lzx_decoder.*`, milestone 5 |
| Stub audit | **Done**: 0 stubs reached from boot through Rock Bottom, the menus and a hosted match; every success-returning stub writes its outputs or fails as in Xenia | milestone 6 |
| Multiplayer menus fail gracefully offline | Done, and beyond the spec, at the owner's request: System Link works on a virtual LAN inside the PC (`SystemLinkOffline`, on by default); a Deathmatch can be hosted alone; nothing leaves the PC (no `ws2_32` import) | `runtime/kernel/kernel_net.cpp`, milestone 7 |
| Xbox LIVE removed from the Multiplayer Menu | Done at the owner's request: one entry, "System Link (offline)", in the first row; off restores the original menu | `patches/multiplayer_menu.cpp`, milestone 8 |
| Stable through the first levels | Done: Rock Bottom runs (8-minute and scripted runs) with no crash, 0 stubs and no new warnings | milestones 1, 3, 6 |

## Verified
- RTX 5090, driver 621.24, Windows 10.0.26300; clang 23.1.5 RelWithDebInfo. build\main and build\host build
  with 0 errors and 0 warnings.
- ctest: main 19/19, host 11/11. Commands, logs and screenshots for each milestone are in
  `docs/phase3-playable.md`.
- Commits on main: XMA APU, menu notes, mouse aim and bindings, `/mods/`, `.Arch02` unpacker, stub audit and
  System Link (333598b), Multiplayer Menu (this milestone).

## Not done (and why)
- **Joining a System Link match** (a second instance on the same PC): it needs `XNetQosLookup`, which still
  fails, and two processes would need a shared virtual LAN. Only hosting alone was asked for and tested.
- **Other modes and maps** (Bum Rush, Team Deathmatch and the other modes on the settings screen; the other 8 maps): not tried, only Deathmatch
  on Burnback Alley.
- **Bots:** the game has none. Adding AI players would be a large separate project (see the questions).
- **TCP sockets:** not offered; their only users (`sub_825814C8`..`sub_82581730`) are not reached.
- **Guest exceptions are not dispatched:** a C++ throw or a CRT floating-point exception stops the program
  with a report (exit 5) instead of running the title's `catch` blocks. None has happened in any run.
- **Noisy rectangle** at the top left of the multiplayer panels: a render artefact, open item.
- **Keyboard / mouse checks not yet made:** the mouse in the TV-antenna and knob prompts, chain attacks by
  double click, the forensic-tool wheel on R, and block with both mouse buttons. They need someone at the PC
  with a mouse; scripted input cannot judge the feel.
- **Carried-over shim comments** that still cite Condemned call sites (`kernel_video_info.cpp`, the
  `ExCreateThread` notes in `kernel_objects.cpp`): open item.
- **In-game Controls page:** planned for Phase 4 with the native PC Settings menu. The menus are Scaleform,
  not XUI, so the route must be re-derived; milestone 8 shows that in-memory edits to the menu movies work.
- **The "(offline)" suffix** is English in every language.

## Questions for the owner
- **AI bots:** the game has no bots, so multiplayer alone means an empty map. Do you want bots scoped as
  their own project? It would mean writing AI players that the game's network code treats as remote
  players: a large job, separate from the port's phases.
- **Phase 4:** go ahead with PC modernization and QoL (unlocked frame rate after timing checks, widescreen,
  HDR, the native PC Settings and Controls menus, upscalers and frame generation, effect toggles,
  achievements)?
- Could you try the keyboard / mouse items above in one short session (antenna prompt, forensic-tool wheel,
  double-click chain attack, both-button block) and say what feels wrong?
