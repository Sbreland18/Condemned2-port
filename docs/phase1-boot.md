# Phase 1 — Headless boot (notes)

Target: `default_unpacked.xex` (base v0.0.0.1, title 534507EF). Runner: `Condemned2Headless.exe`.
Hardware: dev PC, RTX 5090. Every guest address below is from Condemned 2's own image or logs.

## Milestones so far

| Boot | Commit | Result | Blocker found |
|---|---|---|---|
| 1 | f822fdf | exit 2 after 0.5 s | stubs: semaphores, mutants, timers, multi-object waits, `KeResumeThread`, `NtDuplicateObject`, xam system info (18 imports implemented in c5e27bf) |
| 2/3 | b32d4ad, bb52bff | exit 2, 0 stubs hit, 1 VdSwap | `XamNotifyCreateListener` returned 0 (below) |
| 4 | 692e5cc | exit 2 after 8.7 s, 4 swaps headless (42 windowed) | heap corruption, two crash sites |
| 5 | ee2f38a | exit 3 (range-checked indirect call, third crash site) | same corruption |
| 6 | 48ba528 | exit 2 / 3 after 7.5–8.3 s (exit 4 when slowed by `--trace`) | heap corruption by the tile-fixup worker (below) |
| 7 | f7511b3 | same crashes | page 0 shared as every thread's TLS |
| 8 | 8511a8d | no crash; hang at 60 s (fixup worker loops on a zeroed table) | predication packets skipped |
| 9 | 3e554ce | **runs**: intro movies, credit cinematic, title screen, attract video at 140 s; stable 240 s; 300 swaps in 18 s | — |

## XAM notification listeners (692e5cc)
- *What:* `XamNotifyCreateListener` returns a listener handle (a manual-reset kernel event) and
  `XNotifyGetNext` dequeues, as Xenia (`xam_notify.cc`, `xnotifylistener.cc`, startup notifications
  from `KernelState::RegisterNotifyListener`).
- *Why:* the online service's init sub_82866D78 (`0x82866EB0 li r4,3; li r3,5; bl
  XamNotifyCreateListener; cmplwi r3,0; stw r3,1312(r31); beq 0x82866ea4`) failed with E_FAIL on a
  0 handle; sub_82697128 ignores Initialize's result (sub_82698B20) and starts the "OnlineService"
  worker sub_82696F58, which called through the null object at +204 (sub_8269B950, 0x8269BA08).
- *Verified:* boot 4 logs `XamNotifyCreateListener(mask 0000000000000005, version 3) -> F9000098, 8
  queued (lr=82866EBC)`; the worker (thread 13) stays alive.

## Range-checked indirect calls (ee2f38a)
- `recomp/indirect_call.h` (in Condemned2Recomp's PCH) sends a target outside the code range or not
  4-aligned to the runtime's unmapped handler: exit 3 with ctr / lr instead of a host fault.
- *Verified:* boot 5 `Indirect call to unmapped guest address ctr=80000000 (lr=82697010)`, exit 3.

## Re-adopting re-initialised dispatcher objects (48ba528)
- Adopted guest events / semaphores are stamped in the wait-list words (serial, 'XEN\0') as Xenia
  does; re-initialised memory is adopted again. Boot 6 showed no re-adoptions, so it was not the
  cause of the corruption; kept because it matches Xenia and removes a stale-state hazard.

## The heap corruption after loading: PM4_COND_WRITE
- *Writer:* D3D's tile-fixup worker (threads 6 and 7, routine 0x82671908; sub_826711A0 interprets
  records; sub_82670AB8 walks `{end, entries{dest, rect}…, next}` tables until 0xC0000000 and stores
  `0x80000000 | bin_mask` at dest+8). Its 446th call got a table at physical 0x00061700 that was all
  zeros; the walk followed next = 0 into guest page 0 (+4 holds 0x4019ACF0), then through heap
  objects, storing into thousands of words: the bad vtable slots of crashes B (audio work list,
  0xC036FD34) and C (0x82964370), and the fault at dest 0xFFFFFFF6 (crash A).
- *Producer:* the D3D GPU interrupt callback sub_82671A80 (thread 4) queues the record and sets the
  worker event; the events were verified correct (no early wakes).
- *First lead (wrong):* the null GPU skipped every `PM4_COND_WRITE` (0x45). Its target 0x1922 is
  `DC_LUT_RW_INDEX` (Xenia `register_table.inc`): the gamma-ramp upload, not GPU progress, and the CPU
  never reads it. COND_WRITE, REG_RMW (0x21) and REG_TO_MEM (0x3E) are executed now anyway (f7511b3).
- *Stale entry:* the worker reads stream entry C005D624 of a command buffer recorded once at boot
  (record A005D500, fixup table A0061700, IBs A00905A0 / A0096700) and replayed 13 times with gaps
  growing ×1.5; at 8.8 s the CPU's command writer (dev+48, sub_82668690) reuses that memory, and the
  next replay hands the worker the overwritten table. No value from the runtime steers the worker's
  cursor (gate at 0x82671490 / +356 / +360 comes from the stream itself).
- *Next lead:* the null GPU also skipped `SET_BIN_MASK_LO/HI` and `SET_BIN_SELECT_LO/HI` (0x60-0x63:
  predication state for tile passes), `EVENT_WRITE` (0x46) and `EVENT_WRITE_EXT` (0x5A: the screen
  extents D3D's predicated tiling reads back). All are executed as Xenia now (3e554ce). **Verified:**
  boot 9, 3 of 3 runs, no hang; thread 6 idles in its wait (lr=8267199C) and the title reaches
  the attract video.

## Per-thread TLS (PCR + 0)
- *What:* every guest thread gets a TLS block as in Xenia's `XThread::Create`: the xex's static TLS
  (64 slots, 16 bytes static data, template 0x82972800) followed by the dynamic slots used by KeTls*;
  PCR + 0 and KTHREAD + 0x68 point at it.
- *Why:* PCR + 0 was 0, so all threads used guest page 0 as their TLS: sub_82575828 (`lwz r30,0(r13)`
  … `stwx r29,r31,r30`, r31 = 4) on thread 1 stored 0x4019ACF0 at address 4, which every thread then
  shared, and which the fixup walk followed from its null chain. D3D keeps per-thread state in TLS, so
  this was a cross-thread hazard in itself. **Verified:** boot 8 log `XEX TLS: 64 slots, static data 16
  bytes (template 0x82972800, 16 bytes)`; guest 0x0–0xF stays zero; the crashes stop (the hang that
  remained was the predication packets).
- Also found: the fixup table at A0061700 lives inside the command ring and is overwritten by the
  CPU's own constant copy (sub_82668690) about 9 s later, while the worker is still pointed at it.

## Front-end tests re-derived
- `boot_reaches_front_end`: `--exit-on-open attractvideo.vid --timeout 200` (opens at 140.3 s).
- `title_screen_renders`: `--check-frame 7400` (windowed presents 60 swaps/s; title screen from
  swap ~6650 to ~8300), CheckFrame thresholds 1000 colours / 1.5% lit (title: 1383 / 2.9%; black:
  110 / 0.0%). The old swap 1000 landed on the WB Games logo.

## Limits / open
- Guest page 0 is mapped (all 4 GB is committed), so null chains read data instead of faulting;
  see `open-items.md`.
- Existing build trees reuse a stale PCH after ee2f38a (`project-notes.md`).
