# Phase 1 wrap-up: Headless Boot (2026-12-12)

| Spec item (§7.1, §17.1) | State | Where |
|---|---|---|
| Headless runner, exit codes 2 / 3 / 4 / 5 | Done; exit 3 now also catches calls outside the code range | `runtime/kernel/runner.cpp`, `recomp/indirect_call.h` |
| Import table from Condemned 2's xex | Regenerated: 152 xam + 268 xboxkrnl records | `runtime/kernel/import_table.inc` |
| Kernel blockers | Semaphores, mutants, timers, multi-object waits, KeResumeThread, NtDuplicateObject, spin-count critical sections, xam system info, notification listeners, per-thread TLS | `kernel_objects.cpp`, `kernel_core.cpp`, `kernel_xam_misc.cpp` |
| Null GPU executes what the CPU can observe | Adds COND_WRITE, REG_RMW, REG_TO_MEM, EVENT_WRITE, EVENT_WRITE_EXT, bin mask / select halves | `runtime/kernel/kernel_video.cpp` |
| 0 stubs hit, boot to gameplay front end | **Done**: 0 stubs from boot through the title screen and attract mode | `docs/phase1-boot.md` |
| `boot_reaches_main_loop` | **Passes** (300 swaps, ~18 s) | `runtime/CMakeLists.txt` |
| `boot_reaches_front_end` | **Passes**, re-derived: `attractvideo.vid` at 140.3 s | `runtime/CMakeLists.txt` |
| Windowed runner tests (ahead of Phase 2) | `windowed_presents_swaps` and `title_screen_renders` pass; the title check re-derived (swap 7400) | `runtime/CMakeLists.txt`, `condemned2_main.cpp` |

## Verified
- Dev PC, RTX 5090, clang 23.1.5, RelWithDebInfo; main and host builds 0 errors, 0 warnings.
- `ctest --test-dir build\main --output-on-failure`: 13/13, twice (boot_reaches_main_loop 17.7 / 18.2 s,
  boot_reaches_front_end 140.28 s both, windowed_presents_swaps 6.2 / 6.1 s, title_screen_renders
  127.5 s both). `ctest --test-dir build\host`: 9/9.
- 240 s headless run: 4,200 swaps, 47 file opens, no crash.

## Not done (and why)
- Shim comments elsewhere still citing *Condemned* call sites (`kernel_video_info.cpp`, ExCreateThread
  in `kernel_objects.cpp`): to re-verify during the §7.3 stub audit (Phase 3). Tracked in `open-items.md`.
- Guest page 0 stays mapped (null chains read zeros instead of faulting): open item.
- Remaining log warnings, all non-fatal: 3 critical sections entered before init (static XDK
  initialisers, harmless), NtClose(0) ×2, `XMsgInProcessCall(0xFA, 0x0007001B)` unhandled (caller
  ignores it), `update:` device unmapped.
- Swaps-based title check depends on 60 Hz presentation; revisit in Phase 4 (frame-rate unlock).

## Questions for the owner
- Go ahead with Phase 2 (first frame on D3D12 and Vulkan)?
