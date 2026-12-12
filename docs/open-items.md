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
