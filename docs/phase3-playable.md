# Phase 3: Playable

All work on the dev PC (RTX 5090, driver 621.24, Vulkan 1.4.357; Windows 10.0.26300.10075; clang 23.1.5,
RelWithDebInfo). Test runs use scratch config and save folders under `build\` (§12.4).

## Kick-off survey (no code)
D3D12, menu path to Rock Bottom and about 5 minutes of scripted play (`build\p7\survey.log`, sheet
`build\p7\survey_sheet.png`): no crash, 0 stubs hit, saves redirected with backups (`Profile.ltp`,
`Checkpoint.sav` content packages), pad input reaches user 0, pause menu opens and resumes. Found:
- **No XMA audio decoded.** The title imports only `XMACreateContext` / `XMAReleaseContext` and drives the
  decoder through its registers (milestone 1).
- **The main-menu cursor does not move** with scripted D-pad or stick input (milestone 2).
- **Mouse look has no hook** (`MouseAim = direct` feeds `Kernel::TakeLookDelta`, which nothing reads).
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
