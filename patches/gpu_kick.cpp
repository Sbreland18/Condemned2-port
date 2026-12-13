// Ring-buffer kick-off (docs/phase4-modernization.md, milestone 9): wake the command-processor
// thread as soon as the title hands the GPU new commands, instead of letting it find them at its
// next 1 ms poll. Always on: it changes when the commands run, not what they do.
//
// sub_82665588 is the title's D3D kick-off: it writes the commands' end into the ring, then the
// new write pointer to CP_RB_WPTR (register 0x1C5 at 0x7FC80714) and the device's copy:
//     8266570C  stw r29,10952(r26)          ; device's write pointer
//     82665710  sync
//     82665714  lis r11,32712               ; 0x7FC80000, the GPU register block
//     82665718  stw r29,1812(r11)           ; CP_RB_WPTR
//     8266571C  eieio / sync
// It is the only store to CP_RB_WPTR in the code (the other `stw ...,1812(...)` are to
// structures; every `lis rX,32712` is in sub_8265EB70, sub_8265EC70, sub_826650C8, this
// function and sub_8266A478, and only this one writes offset 1812). The thread still polls every
// millisecond, so a writer missed here only waits as long as before.
//
// Measured on the Rock Bottom walk (RTX 5090, 16:9): the level ran at 87.6 fps (1% low 60.7)
// with the 1 ms poll, which costs about 1.3 ms a wait on Windows; with the thread woken at once,
// see the milestone 9 notes.

#include "kernel_video.h"
#include "log.h"

#include <ppc_recomp_shared.h>

#include <atomic>

extern "C" void __imp__sub_82665588(PPCContext& ctx, uint8_t* base);

PPC_FUNC(sub_82665588)
{
    __imp__sub_82665588(ctx, base);
    Video::NotifyRingWritten();
    static std::atomic<bool> logged{false};
    if (!logged.exchange(true))
        LOG_PATCH(INFO, "GPU kick-off: the command processor is woken on each ring write (sub_82665588)");
}
