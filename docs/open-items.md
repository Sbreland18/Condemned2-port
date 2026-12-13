# Open items

| Item | Opened | State | Closed by |
|---|---|---|---|
| Owner Title Update `.xexp` (if any) — base xex targeted until then | Phase 0 | open | |
| Distinct Condemned 2 icon badge (`tools/icon/` still carries the Condemned badge) | Phase 0 | closed: crimson "2" inside the case-file ring (owner approved) | Phase 2 icon commit |
| Launcher hashes / title ID / manifest still Condemned's | Phase 0 | open, fixed after phase0.md is filled | |
| `runtime/CMakeLists.txt` PC Settings package step still looks for Condemned's `extracted/Layer0.Arch00` (skips cleanly). Condemned 2 has `Layer01/02.Arch02` and links no XUI library: re-derive in Phase 4 | Phase 0 | open | |
| Carried-over kernel shim comments cite *Condemned* call sites (`kernel_xam_misc.cpp` XGetLanguage / XamGetSystemVersion / XamGetExecutionId / XGetVideoMode done; still `kernel_video_info.cpp`, `kernel_objects.cpp` ExCreateThread). Re-verify each against Condemned 2 during the §7.3 stub audit | Phase 1 | open | |
| An indirect call to guest address 0 reads the function table outside guest memory and crashes (exit 2) instead of the clean exit-3 report | Phase 1 | closed: `recomp/indirect_call.h` range-checks every indirect call | Phase 1 indirect-call commit |
| `XamNotifyCreateListener` returned 0 (Condemned stub), so Condemned 2's online service failed init and its "OnlineService" thread called through a null object (boot 2/3 crash). Now a real listener after Xenia | Phase 1 | closed | Phase 1 listener commit |
| Guest page 0 is mapped and holds data (0x4019ACF0 at +4), so null pointer chains in guest code read on instead of faulting. Writer was thread 1's static TLS through PCR + 0 = 0 (sub_82575828). PCR + 0 now points at a per-thread TLS block; still consider leaving page 0 unmapped | Phase 1 | writer fixed; unmapping open | Phase 1 TLS commit |
| Condemned-only constant hooks still in `command_processor_draw.cpp`: XUI text VS 2590AC1DDF317525 and bloom VS 5260FB3AEDA898C7 / 098CE098D0C98C0A (Hor+ rescales). Condemned 2 never loads these shaders, so they are inert; re-derive the widescreen fixes for Condemned 2 in Phase 4 and remove these | Phase 2 | open | |
| Logical target ignores the window offset: tile 1's own frame-start clears (draws 527/528, offset 0) land on logical 0–672 instead of 608–1280, and tile 1 shares tile 0's overlap contents. No visible effect today (the scene covers it); a per-tile eDRAM model would fix it | Phase 2 | open | |
| Draws (not clears) through another MSAA view of the same eDRAM row (surfaces 028200A0, 070201B8; colour-off point draws, VS 61722C) are drawn unscaled, logged once | Phase 2 | open | |
| Depth resolves write the stencil byte as 0 | Phase 2 | open | |
| Type-9 (LZX, XMemDecompress) archive decoder for host tools (shader prebuild, button prompts, `xui_mod.py`): clean-room decoder or libmspack (LGPL, owner approval) | Phase 2 | closed (clean-room, owner's choice) | `runtime/kernel/lzx_decoder.*`, `ArchExtract` (phase3-playable.md, milestone 5) |
| `XMsgInProcessCall(0xFA, 0x0007001B)` unhandled and `update:` device unmapped (non-fatal) | Phase 1 | closed: dispatched to the XMP handler as Xenia; `update:` stays unmapped (no title update) | Phase 3 stub audit (phase3-playable.md, milestone 6) |
| Default `graphics.ini` still writes child RT keys (`RtStaticCache` etc.) as on; parents are off, so no RT work runs. Tidy to off | Phase 2 | open | |
| Multiplayer Menu panel shows a small noisy rectangle at its top left (render artefact; `build\p9\mp_sheet.png`) | Phase 3 | open | |
| System Link joining (a second instance): needs `XNetQosLookup` and a virtual LAN shared between processes; untested | Phase 3 | open | |
| Guest exceptions (C++ throw, CRT FP exceptions) stop the program with a report instead of running `catch` blocks | Phase 3 | open (none seen) | |
| Mouse look: `MouseAim = direct` feeds `Kernel::TakeLookDelta`, which no hook reads yet (re-derive the aim hook) | Phase 3 | closed | `patches/mouse_aim.cpp` (phase3-playable.md, milestone 3) |
| Keyboard/mouse checks not yet made: mouse as right stick in the TV-antenna / knob prompts, chain attack by double click, forensic-tool wheel with R, block with both mouse buttons | Phase 3 | open | |
| **Owner request:** an in-game Controls page, reached from the main menu's Options and from the pause (Start) menu, that rebinds every keyboard/mouse action in `bindings.ini` and sets MouseSensitivity, InvertY and MouseAim; built into the game's own UI. Condemned 2's menus are Scaleform (the menu key handler `sub_82366A30` maps pad keys to Scaleform arrow keys), not XUI as in Condemned, so §8's `xui_mod.py` route must be re-derived, and it needs the type-9 (LZX) archive decoder | Phase 3 | planned, Phase 4 with the native PC Settings menu (§8) | |
| 21:9: the Scaleform HUD movie draws two small "00" counters just right of its 1280x720 stage (x ≈ 1500–1590 in Rock Bottom). Clip the HUD movie to its stage (its viewport record has a scissor, GFx flag 4; find the code that fills it) | Phase 4 | closed: the movie's SetViewport (`sub_822355C0`) gets the stage as its scissor | `patches/widescreen.cpp` (phase4-modernization.md, milestone 2) |
