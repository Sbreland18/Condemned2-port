# Phase 3: Playable

All work on the dev PC (RTX 5090, driver 621.24, Vulkan 1.4.357; Windows 10.0.26300.10075; clang 23.1.5,
RelWithDebInfo). Test runs use scratch config and save folders under `build\` (§12.4).

## Kick-off survey (no code)
D3D12, menu path to Rock Bottom and about 5 minutes of scripted play (`build\p7\survey.log`, sheet
`build\p7\survey_sheet.png`): no crash, 0 stubs hit, saves redirected with backups (`Profile.ltp`,
`Checkpoint.sav` content packages), pad input reaches user 0, pause menu opens and resumes. Found:
- **No XMA audio decoded.** The title imports only `XMACreateContext` / `XMAReleaseContext` and drives the
  decoder through its registers (milestone 1).
- The main-menu cursor seemed not to move with scripted D-pad or stick input: a timing error in the
  probe, see milestone 2.
- Mouse look had no hook: milestone 3 adds it.
- Movies are Bink (`BIKi` in `d:\Game\interface\menu\movies\*.vid`), decoded by the title's own code.
- Archive member lookup (candidate for the `/mods/` hook): `sub_82200498(archive, path)`, a case-insensitive
  binary search of 40-byte entries per directory, used by `sub_82200790` (open), `sub_822007E8` (exists) and
  `sub_82200818` (size).

## Milestone 1: XMA decoder register interface (APU)
**What:** the title's XMA audio (music, speech, effects) is decoded and played.

**How:**
- Condemned 2 (XAudio2-era XDK) drives the XMA decoder through its registers at `0x7FEA0000 + 4 × index`
  (Xenia `xma_decoder.cc`, `xma_register_table.inc`): `0x600` context array physical address, `0x650–0x659`
  kick, `0x690–0x699` lock, `0x6A0–0x6A9` clear, bit *b* of group *n* = context `32n + b`, all accessed
  byte-reversed (`lwbrx` / `stwbrx`).
- Every access is in six guest functions (`lis rX,32746` and `lis rX,8186` occur nowhere else); the four
  that matter are wrapped in `patches/xma_apu.cpp`, whose header quotes the instructions:
  `sub_828450A0` (reads `0x600` into the global `0x829703F0`; the register is filled first),
  `sub_82845110` (clear after `XMACreateContext`), `sub_82845390` (lock), `sub_82845CE0` (kick). After each
  writer returns, the words it wrote are taken, zeroed and passed to `Kernel::XmaRegisterWrite`
  (`kernel_xma.cpp`), which enables / disables / clears the contexts as Xenia's `XmaContext` does. A mutex
  serialises the writers so no bits of one write are lost to the next.
  Recompiled code accesses guest memory with plain host loads and stores, so a guard-page MMIO handler
  would have to decode x86 instructions; with every access found in the code, wrapping the functions is
  exact and cheaper.
- The existing decoder (FFmpeg WMA Pro, one packet per XMA frame, all 512 samples kept) runs unchanged on
  the kicked contexts. `XMA_CONTEXT_DATA` is checked as 64 bytes; `loop_subframe_end` corrected to bits
  14–16 of dword 1 (Xenia; it was read from bits 12–13, `loop_subframe_start`).
- `--check-audio START:SECONDS[:WAV]` (`kernel_audio.cpp`) measures the render-driver output over a window
  of process time (RMS, peak, share of frames with sound above −60 dBFS), can write it as a 6-channel
  48 kHz float WAV, and exits 0 (heard) or 7 (silent).

**Verified:**
- First context dump (`build\p8\a1.log`): context 0 at `A3110000` (physical `03110000`, in register
  `0x600`), ib0 `03BFD800` ×1 packet valid, read offset 32, out `041D6080` ×31 blocks, 44,100 Hz mono,
  8 subframes; "XMA context 0: first frame decoded (44100 Hz, mono)" at 4.3 s. In the level 15 contexts
  decode (44.1 kHz mono and stereo, 24 kHz stereo).
- Level audio, `--check-audio 175:30` (muted run): 30.0 s, RMS −38.2 dBFS, peak 0.298, sound in 100 % of
  frames; per-channel levels vary over time (FL/FR −28 to −50 dBFS, centre channel comes and goes, LFE
  low), about 1,600 zero crossings / s on FL (natural sound, not noise). WAV kept at `build\p8\level.wav`.
- **Listening check:** an audible 8-minute run (intros, menus, Rock Bottom with scripted walking) on the dev
  PC; the owner listened and reported "The audio sounded great".
- 8-minute D3D12 run (`build\p8\play.log`): no crash, 0 stubs, no audio warnings, 60 fps in the level.
- Vulkan with `--gpu-validation --no-streamline` (`build\p8\vk.log`): `--check-audio 175:30` RMS −38.2 dBFS,
  peak 0.294, sound in 100 % of frames; 15 contexts decode; 0 validation messages; 115 shaders, 0 failed.
- `ctest level_audio_plays` (`--check-audio 175:20 --mute`): fails on silence.

**Limits:**
- `CurrentContextIndex` (`0x7FEA1818`) stays 0, so the title never sees a context as busy (Xenia returns a
  rotating index for the same reason); `0x7FEA1804` writes are ignored, as in Xenia.
- XMA sample rates and channel counts are decoded per context; output is the 5.1 render driver at 48 kHz,
  downmixed by XAudio2 to the device.

## Milestone 2: main-menu navigation and the Multiplayer entry
**What:** the main menu is navigated with the D-pad and the left stick, and the Multiplayer entry fails
gracefully offline.

**How (no code change):** the survey's failed presses were a timing error in the probe. `--capture-output`
times count from the window opening (about 3 s after process start) while `--press` times count from
process start, and the legal screen wants A, not START. Every DOWN press fell before the main menu was up.
The input path is as Xenia expects: the title polls `XamInputGetState` only (no keystroke imports) through
`sub_82201AB8`; `sub_82215450` keeps the current and previous state per pad when the packet number changes;
the menu turns a navigation axis into key codes 130–133 (`sub_82367070`: up/down/left/right when the axis
crosses a threshold, with auto-repeat in `sub_82367FD8`), which `sub_82366A30` maps to Scaleform arrow keys
(38/40/37/39).

**Verified** (`build\p9\nav_sheet.png`, `mp_sheet.png`, `mp2_sheet.png`; presses after the menu is up:
`START@127 A@134 A@139`, then from 150 s):
- D-pad DOWN moves one entry per press; a 0.5 s left-stick push moves two (auto-repeat); left stick UP
  moves back.
- **Multiplayer** opens the Multiplayer Menu (Xbox LIVE, System Link).
  - Xbox LIVE: a dialog "This gamer profile is not signed in to Xbox LIVE" with OK; A closes it.
  - System Link: a dialog "No network connection found." with OK; A closes it.
  - B returns to the main menu. No hang, no stub hit (0 STUB lines), no new warnings.

**Limits:** the Multiplayer Menu shows a small noisy rectangle at the top left of its panel (a render
artefact, logged in `open-items.md`).

## Milestone 3: mouse aim and keyboard/mouse bindings
**What:** the mouse turns the view directly (a fixed angle per count, no dead zone, no acceleration), and the
default keyboard/mouse bindings follow the game's Xbox 360 manual (the list Spencer sent).

**How:** `patches/mouse_aim.cpp` (its header quotes the instructions). The right stick's reads were traced at run
time to the bind manager's command getter (`sub_821B6310`, CLTInput vtable +84, through `sub_8234C4E0`): the
player look update `sub_8230F048` sums the PC mouse path (`sub_82307620`, commands 12/11, never reached on this
build), the right stick (`sub_8230AC70`, commands 23 yaw / 22 pitch) and other turns, scales the sum by the
game's state (zoom, injury) and hands it to the camera (`sub_82310158` -> `sub_8233E9A8`, a quaternion at camera
+312) unless `sub_82305CD8` reports the view locked. The hook adds the mouse turn (radians) to the stick's output,
so the game's slowdowns, axis locks and pitch limits apply. Motion gathered while the look update is not running
(menus, pause, cutscenes, over 0.25 s) is dropped. While the view is locked or the look update stops, the host
input sends the mouse to the right stick instead (`Kernel::DirectLookLive`), for prompts that read the stick
(TV antennas, knobs).

Debug aids added: `--press` names `LT` and `RT`; `--mouse DX,DY@s[:over]` (mouse counts at sensitivity 1);
`--record-input FILE` / `--replay-input FILE` (user 0's pad per change and the look turns, as text).

Default bindings (`bindings.ini`; one line per control): WASD move, mouse look, Left Ctrl walk; left / right mouse
= LT / RT (left / right fist, gun aim / fire); both mouse buttons or Space = both triggers (block, grab);
E or Enter = A; F = B (flashlight); R = X (forensic tool); H = Y; Left Shift = LB (sprint); G = RB (throw);
V = left stick click (hook); Q or middle mouse = right stick click (kick); Tab = Back; Escape = Start;
1-4 and the arrows = D-pad.

**Verified** (RTX 5090, D3D12, Rock Bottom):
- `--mouse 500,0@190`: "Mouse aim: first direct turn (yaw 33.000 ...)"; the camera quaternion turned 32.96°
  (500 x 0.066° = 33°); the same 500 counts spread over 2 s turned 33.0° (frame-rate independent); mouse right
  turns the same way as the right stick; 3000 counts up stopped at the game's 70° pitch limit, 1500 down then
  moved 99° to −29°; motion during a tutorial pop-up was dropped.
- Captures: RT throws the right fist, LT the left.
- Spencer's 8-minute recorded session (controller, build\play): answer with A, fights, LT+RT blocks
  (0.5–1.2 s holds), RT/LT strings, the One-Two and Parry Counter combos, the 2x4 pickup, three TV-antenna
  scenes ("Adjust: right stick, Release: RT"); 0 stubs, no new warnings.
- Builds: 0 warnings (main and host-only); ctest main and host pass.

**Limits (open items):** not verified with a mouse: the right-stick fallback in the antenna prompts, chain
attacks (double pull), the forensic-tool wheel, and block by both mouse buttons; replays of a recording are
open-loop (they drift after load-time differences).

## Milestone 4: /mods/ loose-file override
**What:** a file at `<mods>\<archive path>` (for example `mods\interface\menu\movies\esrb.vid` or
`mods\fx\world.fxp`) replaces that file, whether the game finds it in the `.Arch02` archives or in the disc's
loose `Game` folder. The mods folder is `--mods-dir`, or `mods\` next to the executable. Each replaced path is
logged once.

**How:** the file manager opens a game file through its search list, read from `default.archcfg`
(`d:\Game`, `d:\Layer02.Arch02`, `d:\Layer01.Arch02`). The walker is `sub_821B3CF0` (r4 = path, r5 = one
archive or 0). It uses `sub_82200790` for an archive entry (type 0; the lookup is `sub_82200498` and the open
`sub_821FFA78`) and `sub_821FF3C0` for a loose directory (type 1: `"%s%s"` at 0x82091AD0, then
`sub_82214378`). `patches/mods_archive.cpp` hooks the walker: when `Vfs::HasModFile(path)`, it opens the path
through the game's own loose-directory opener with the directory `game:`, and the VFS serves that from the mods
folder. The engine opens loose movies itself as `d:\Game\<path>`, so the VFS also maps `d:\Game\<path>` to
`<mods>\<path>` (`vfs.cpp`).

**Verified** (RTX 5090, D3D12):
- `--mods-dir build\p9\mods` with `interface\menu\movies\esrb.vid` = a copy of the disc's
  `monolithbumper.vid`, and an empty `fx\tracertest.fxp`.
  - Log: "VFS: d:\Game\interface\menu\movies\esrb.vid replaced by mod file …", and
    "Mods: fx\tracertest.fxp served from the mods folder instead of the archives".
  - The captures at 4–6 s show the Monolith logo where the ESRB screen was. The game went on to the intros.
- `vfs_mods` ctest: a made-up disc and mods folder, no game data.
- Builds: 0 warnings; ctest passes on both builds.

**Limits:**
- Directory listings still show only the disc.
- Files the game reads from inside a `.bndl` bundle are replaced only as a whole bundle.
- No mod was built from archive content, because there is no `.Arch02` extractor yet.

## Milestone 5: .Arch02 unpacker (clean-room LZX decoder)
**What:**
- `runtime/kernel/lzx_decoder.*` decodes the archives' type-9 members (XMemCompress LZX). It was written from
  the published LZX format description, with no new dependency and no code from other decoders.
- `GameArchive` (`game_archive.*`) now reads `.Arch02` members, so host tools can open the game's files.
- `ArchExtract` (`runtime/tools/arch_extract.cpp`) runs `list`, `extract OUT_DIR` and `verify`, each with an
  optional filter. It only reads; extract into `build\` and never commit the output.

**How (the title's own code):**
- The archives are `RATL` version 3, the same layout as *Condemned*'s. 2,344 of 2,346 members are type 9 and 2
  are stored.
- `sub_82214A00` creates the decompression context through `XMemCreateDecompressionContext` (`sub_82650C70`)
  with NULL parameters. `sub_82654308` then sets the window to 0x20000 (`lis r11,2`, 128 KB) and the partition
  to 0x80000.
- `sub_82214CD8` reads a member as chunks.
  - Each chunk starts with a big-endian u32 word, and its bytes are padded with 'X' to a multiple of 4.
  - A word up to 0x10000 is one `XMemDecompress` call (`sub_82650BF8`) with 64 KB of output.
  - A word of `0xF…` marks a stored chunk.
- Inside one call, each LZX frame has the header `FF, BE16 output, BE16 compressed`, or just `BE16 compressed`
  for a full 32 KB frame.
- Measured on the game's data, where the published description leaves room:
  - Every call is its own LZX stream (E8 bit, window, offsets and tree lengths start over).
  - An uncompressed block is aligned with 1 to 16 bits, counted from where that frame's or block's words
    start.
  - No pad byte follows an odd-sized uncompressed block.

**Verified** (RTX 5090 PC, the owner's dump):
- `ArchExtract <archive> verify` decodes all 1,255 + 91 members of `Layer01/02.Arch02` (7.5 GB, about 40 s).
- Byte for byte against the game's own decompressor: a temporary hook on `sub_82214CD8` (not committed)
  dumped every chunk the game decompressed from boot to Rock Bottom. All 109 streams, 309 MB, are identical
  to `ArchExtract`'s output.
- `lzx_decoder` ctest, which needs no game data.
  - The test writes its own streams with a minimal encoder: a verbatim block with trees sent through the
    pretree, literals, an extra-bit match and a repeated offset, plus uncompressed blocks.
  - It wraps them as archive members (chunk words, 'X' padding, a stored chunk) in a made-up `RATL` archive,
    checks that bad input fails, and reads them back through `GameArchive`.
- Builds: 0 warnings; ctest passes on both builds.

**Limits:**
- Aligned-offset blocks are covered only by the game-data checks, not by the ctest.
- Members are held whole in memory (limit 1 GB; the largest is 297 MB).

## Milestone 6: stub audit (§7.3)
**What:** every import the title reaches from boot through the first levels and the Multiplayer menu is
real, and every remaining stub either fails in its own API's terms or carries a verified 0.

**How:**
- Reached imports: across every run since milestone 2 (boot, legal screens, main menu, Multiplayer → Xbox LIVE /
  System Link dialogs, Rock Bottom), no `STUB` line appears. The only stub lines in any log come from Phase 1–2
  runs, for imports implemented since.
- The other stubs' call sites were read in the recompiled code. The stubs that returned 0 (success) are fixed
  as follows:
  - `XamVoiceCreate` (`kernel_xam_misc.cpp`): it returned success without writing the voice handle, so its
    caller `sub_82869A40` would go on with the old contents of its +8 slot. It now writes 0 and returns
    0x80070005, the HRESULT form of Xenia's ACCESS_DENIED; the caller tests the sign.
  - `XexGetModuleHandle` (`kernel_rtl.cpp`): same fault, for `"xam.xex"` from `sub_82686D50` and
    `sub_82686F90`. It now writes 0 and returns STATUS_DLL_NOT_FOUND.
  - `RtlRaiseException`, `RtlUnwind`, `RtlCaptureContext`, `__C_specific_handler` (`kernel_exceptions.cpp`):
    recompiled code cannot be unwound. A C++ throw (`_CxxThrowException`, `sub_8256FD78`) or a CRT
    floating-point exception (`sub_8256DDD8`) now ends the program with a report (exit 5) instead of running on
    past the throw. The thread-naming exception 0x406D1388 logs the name and returns.
  - `ObCreateSymbolicLink` / `ObDeleteSymbolicLink` / `NtReadFileScatter`: STATUS_NOT_IMPLEMENTED. The creator
    `sub_82670460` tests `bge` and logs.
  - Verified 0s, Xenia's values with nothing left unwritten:
    - `RtlImageXexHeaderField`: the only key asked for, 0x00020401, is not in this xex.
    - `XamVoiceClose` / `XamVoiceHeadsetPresent` / `XamVoiceSubmitPacket`: never reached without a voice
      object.
    - `DbgBreakPoint`.
- `XMsgInProcessCall` now dispatches to the same app handlers as `XMsgStartIORequest`, as Xenia does. Its one
  sender, `sub_82864260`, asks XMP 0x7001B (get playback controller) with length 0, which Xenia's handler
  accepts. The "not handled" warning at boot and at each level start is gone.
- `update:` (no title update installed) stays unmapped, as on a console without one.

**Verified:** build\main and build\host build with 0 warnings. A run into Rock Bottom (`build\p10\lvl.log`, presses
`START@127 A@134 … A@167`) has 0 `STUB` lines and no `ERROR` before the watchdog.

**Limits:** guest exceptions are not dispatched. If the title ever throws in play, it stops with the
report and does not run its `catch` blocks.

## Milestone 7: System Link without a network (SystemLinkOffline)
**What:** with `graphics.ini SystemLinkOffline = on` (the default, the owner's choice), System Link works on a
virtual LAN inside the program, so a match can be hosted alone. Off restores the console without a network:
System Link shows "No network connection found.". Xbox LIVE is never available. There are no bots: the game has none (no bot or AI-player
entries in `Yeti.gamedb` or the code).

**How (`runtime/kernel/kernel_net.cpp`):**
- `XNetGetEthernetLinkStatus` reports a link: 0x0B (active, 100 Mbit, full duplex). Its caller `sub_82698560`
  tests bit 0 to choose between the System Link menu and the "No network" dialog.
- `XNetGetTitleXnAddr` gives 192.168.77.2 and a locally administered MAC, flags ETHERNET | STATIC.
- Winsock datagram sockets (UDP, and VDP, protocol 254) are virtual; no host socket is ever opened.
  - A datagram sent to this machine (192.168.77.2, 127.x, 0) or to a broadcast address is queued on every
    virtual socket bound to the destination port.
  - Any other destination is dropped, so nothing leaves the PC.
  - Non-blocking reads, `select`, FIONBIO / FIONREAD, SO_BROADCAST / SO_REUSEADDR, ephemeral ports and
    `getsockname` behave as Winsock's do.
- TCP is not offered. Its only users, `sub_825814C8`..`sub_82581730`, are not reached.
- `XNetXnAddrToInAddr` (the XNADDR's address), `XNetRegisterKey`, `XNetInAddrToString`, `XNetGetConnectStatus`,
  `XNetQosListen` and `XNetQosRelease` succeed when on and fail as before when off.
- `XNetQosLookup` (the joining side, `sub_826870D8`) still fails.
- The Winsock calls go through wrappers that insert `caller = 1` (`sub_82686E10`..`sub_82686F50`), except
  `WSAGetLastError`, `WSASetLastError` and `__WSAFDIsSet`, which take no caller.
- When a match is created, the title makes its game socket (`sub_821D1280`: UDP, bound to port 1000,
  non-blocking, option 4), a UDP socket on port 30000 (`sub_8269FAA8`) and a VDP socket on port 1002
  (`sub_826A0388`).
- `XamVoiceHeadsetPresent`, which the match polls every frame (`sub_82868D28`), `XamVoiceClose` and
  `XamVoiceSubmitPacket` are now real "no headset" functions.

**Verified** (RTX 5090 PC, the owner's dump, scratch config with `SystemLinkOffline = on`, `build\p13`):
- Presses: `START@127 A@134 A@139 DOWN@150:0.3 A@154 DOWN@165:0.3 A@169 DOWN@178:0.3 A@182`, then A every 15 s from
  200 s.
- The path: Multiplayer → System Link → Create Match → Deathmatch Settings (Burnback Alley, Max Players 8,
  10 min, 1 round) → lobby (one player, host) → Launch → "Spectating" → "Prepare for battle…" → spawned.
  The round clock was 9:06 at the last capture; there were no errors before the watchdog.
- Log: three virtual sockets (UDP 1000, UDP 30000, VDP 1002); distinct stubs hit: 0.
- Off (`build\p14`): System Link shows "No network connection found."; no socket calls.
- Default on with a fresh config folder (`build\p15`): the written `graphics.ini` says `SystemLinkOffline = on`.
  Xbox LIVE still shows "This gamer profile is not signed in to Xbox LIVE" and A closes it; System Link opens
  Join / Create Match; 0 stubs.
- No real socket can be opened: `Condemned2.exe` does not import `ws2_32.dll` (`llvm-objdump -p`).
- Builds: 0 warnings; ctest passes on both builds.

**Limits:**
- Tested with one player only. Joining (a second instance) needs `XNetQosLookup` and is untested.
- Other modes and maps have not been tried.
- The noisy rectangle at the top left of the menus (open item) shows on the System Link screens too.

## Milestone 8: Multiplayer Menu without Xbox LIVE
**What:** at the owner's request, with `SystemLinkOffline = on` (the default) the Multiplayer Menu has one entry,
in its first row: **System Link (offline)**, which opens System Link. Xbox LIVE is gone, so nobody can pick it.
Off restores the original two-entry menu.

**How (`patches/multiplayer_menu.cpp`; its header quotes the code):** no game file is changed on disk.
- The menu is a Scaleform (Flash) movie inside `interface\common.bndl`: ActionScript 2 class `CMultiMenu`,
  built on the shared `Control.CMenu`. CMenu moves `m_nFocusIndex` over `m_FrameLabels.length` (wrapping) and
  shows `m_FrameLabels[index]`. On Xbox, `CMultiMenu.Init` sets `m_FrameLabels = new Array("systemlink",
  "xboxlive")`. Row 1 is `Host_txt` (`#IDS_XBOX_LIVE`), row 2 `Join_txt` (`#IDS_SYSTEM_LINK`).
- Five same-size bytecode edits, made in memory when the archive reader (`sub_82214CD8`) hands out the
  decompressed chunk that holds the class:
  - Init: `m_FrameLabels = new Array("xboxlive")`, one entry, the row-1 frame. The edit keeps the action's
    size by pushing the constants as 16-bit references, so the stack stays balanced.
  - RespondToInput, focus 0: the System Link tooltip instead of Xbox LIVE's, and row 2's texts at alpha 0.
  - HandleKeyDown, A at focus 0: the branch to the Xbox LIVE query jumps to the System Link action instead.
- The movie is recognised by its code, not by its file: the edits apply only to a stretch that starts with
  CMultiMenu's constant pool (the class name is its constant 1). The stretch must be 2,585 bytes long and
  hash (FNV-1a 64) to the owner's copy. Any other build, language package or mod is left alone, with one
  warning in the log.
- The label: `sub_821C3C58` is the movie text translator (a `#ID` key → the string database). For
  `#IDS_XBOX_LIVE` and `#IDS_SYSTEM_LINK`, the hook returns the game's own System Link text plus
  " (offline)". The System Link screens' titles, which use the same key, read the same.

**Verified** (RTX 5090 PC, the owner's dump, D3D12, default config, `build\p16\sheet.png`):
- Presses: `START@127 A@134 A@139 DOWN@150:0.3 A@154`, then `DOWN@165 UP@170 A@176 B@186 A@196 DOWN@205 A@209`.
- The Multiplayer Menu shows one row, "System Link (offline)", with the cursor on it and the tooltip "Connect
  to another Xbox 360 console". The label fits the row. DOWN and UP leave the cursor where it is.
- A opens System Link (titled "System Link (offline)"): Join Match / Create Match. B returns to the
  Multiplayer Menu. A, DOWN, A opens the Deathmatch settings (Burnback Alley, Max Players 8).
- Log: "Multiplayer menu: one entry, System Link (offline) in the first row (CMultiMenu, 5 edits)" at load and
  the label line once; 0 stubs.
- Off (`build\p17`, `SystemLinkOffline = off`): the original menu (Xbox LIVE, System Link), no patch lines.
- Builds: 0 warnings; ctest passes on both builds.

**Limits:**
- The label is the game's own System Link text plus the English " (offline)" in every language.
- A first try left one extra value on the ActionScript stack, and the menu then ignored every key; the
  balanced edit fixed it. Any later edit to these movies must keep the stack balanced.
