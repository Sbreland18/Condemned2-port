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
| 6 | 48ba528 | exit 2 / 3 after 7.5–8.3 s (exit 4 when slowed by `--trace`) | `PM4_COND_WRITE` skipped by the null GPU (below) |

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
- *Lead:* the null GPU skipped every `PM4_COND_WRITE` (0x45), 395 of 400 skipped packets, all
  `(7, reg 0x1925, ref, FFFFFFFF, reg 0x1922, n)` with n counting up: a GPU progress register that
  never advanced. Also skipped: `PM4_REG_RMW` (0x21, 5 packets). Both are now executed as Xenia's
  `command_processor.cc` does, plus `PM4_REG_TO_MEM` (0x3E). **Verification pending (boot 7).**

## Per-thread TLS (PCR + 0)
- *What:* every guest thread gets a TLS block as in Xenia's `XThread::Create`: the xex's static TLS
  (64 slots, 16 bytes static data, template 0x82972800) followed by the dynamic slots used by KeTls*;
  PCR + 0 and KTHREAD + 0x68 point at it.
- *Why:* PCR + 0 was 0, so all threads used guest page 0 as their TLS: sub_82575828 (`lwz r30,0(r13)`
  … `stwx r29,r31,r30`, r31 = 4) on thread 1 stored 0x4019ACF0 at address 4, which every thread then
  shared, and which the fixup walk followed from its null chain. D3D keeps per-thread state in TLS, so
  this is a likely cause of the ring / fixup mix-up. **Verification pending (boot 8).**
- Also found: the fixup table at A0061700 lives inside the command ring and is overwritten by the
  CPU's own constant copy (sub_82668690) about 9 s later, while the worker is still pointed at it.

## Limits / open
- Guest page 0 is mapped (all 4 GB is committed), so null chains read data instead of faulting;
  see `open-items.md`.
- Existing build trees reuse a stale PCH after ee2f38a (`project-notes.md`).
