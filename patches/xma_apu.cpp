// XMA decoder registers (APU MMIO). Condemned 2's audio engine (XAudio2-era XDK) imports only
// XMACreateContext / XMAReleaseContext and drives the XMA decoder through its registers at
// 0x7FEA0000 + 4 * index (Xenia xma_decoder.cc / xma_register_table.inc; kernel_xma.cpp does
// the decoding).
//
// How the accesses are caught. Recompiled code reaches guest memory with plain host loads and
// stores, so an MMIO page would need a fault handler that decodes x86 instructions. Instead,
// every access of the title to these registers was found in its code, and there are few:
// the register addresses are formed only by `lis rX,32746` (0x7FEA0000) in three functions
// and by `lis rX,8186` (0x1FFA0000, a word index, shifted left 2) in three more:
//
//   sub_828450A0  reads ContextArrayAddress (0x7FEA1800) into the global 0x829703F0:
//                   lis r11,32746 / lis r10,-32105 / ori r11,r11,6144 / lwbrx r11,0,r11 /
//                   stw r11,1008(r10) / blr
//   sub_82845110  after XMACreateContext, index = (MmGetPhysicalAddress(context) - that global)
//                 >> 6, kept at +80 of the voice's entry, then writes the clear bit:
//                   lwz r11,1008(r28) / subf r11,r11,r3 / srawi r11,r11,6 / ... /
//                   lis r11,8186 / ori r29,r11,34464  (0x1FFA86A0: register 0x6A0, clear) /
//                   rlwinm r10,r10,27,5,31 / add r10,r10,r29 / rlwinm r10,r10,2,0,29 /
//                   slw r11,r27,r11 / stwbrx r11,0,r10 / eieio
//   sub_82845390  lock (disable) bits: lis r11,8186 / ori r7,r11,34448 (register 0x690) /
//                   lhz r11,80(r11) / ... / stwbrx r5,0,r11 / eieio
//   sub_82845CE0  copies 48 bytes of each voice's context image into the context, then kick
//                 (enable) bits: lis r11,8186 / ori r8,r11,34384 (register 0x650) / lhz r11,80(r11)
//                   / ... / stwbrx r5,0,r11 / eieio
//   sub_82845B90  reads CurrentContextIndex (0x7FEA1818): ori r11,r11,6168 / lwbrx r11,0,r11 /
//                   xori r7,r11,512 ; a voice whose context index equals it is busy. The word
//                   stays 0 here (no context is ever reported busy; Xenia returns a rotating
//                   index for the same reason, so that no context looks stuck).
//   sub_82846010  writes 0 and 0x03000000 to 0x7FEA1804 around a wait; Xenia leaves that
//                   register unhandled too.
//
// So the four functions that matter are wrapped: the ContextArrayAddress register is filled
// before sub_828450A0 reads it, and after each writer returns, the words it wrote to the kick,
// lock and clear groups are taken (and zeroed) and handed to Kernel::XmaRegisterWrite. A
// mutex serialises the writers, since a later write to the same register word would replace
// an earlier one's bits before they were taken.

#include "log.h"
#include "xma_apu.h"

#include <ppc_recomp_shared.h>

#include <mutex>

extern "C" void __imp__sub_828450A0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82845110(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82845390(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82845CE0(PPCContext& ctx, uint8_t* base);

namespace
{
    constexpr uint32_t kRegContext0Kick = 0x650, kRegContext0Lock = 0x690, kRegContext0Clear = 0x6A0;
    constexpr uint32_t kGroupCount = 10; // 320 contexts, 32 per register

    std::mutex g_write_mutex;

    // Takes the words written to one register group and acts on them (the title writes with
    // stwbrx, so a guest word holds its value in host order).
    void TakeGroup(uint8_t* base, uint32_t first_reg)
    {
        for (uint32_t i = 0; i < kGroupCount; ++i)
        {
            auto* word = reinterpret_cast<uint32_t*>(base + Kernel::XmaRegisterAddress(first_reg + i));
            const uint32_t mask = *word;
            if (mask == 0)
                continue;
            *word = 0;
            Kernel::XmaRegisterWrite(first_reg + i, mask);
        }
    }

    void LogOnce(const char* what)
    {
        LOG_PATCH(INFO, "XMA decoder registers: first %s", what);
    }
}

PPC_FUNC(sub_828450A0)
{
    static const bool logged = (LogOnce("read of the context array address"), true);
    (void)logged;
    Kernel::XmaContextArrayPhysical(); // fills register 0x600 before the title reads it
    __imp__sub_828450A0(ctx, base);
}

PPC_FUNC(sub_82845110)
{
    static const bool logged = (LogOnce("context clear"), true);
    (void)logged;
    std::lock_guard lock(g_write_mutex);
    __imp__sub_82845110(ctx, base);
    TakeGroup(base, kRegContext0Clear);
}

PPC_FUNC(sub_82845390)
{
    static const bool logged = (LogOnce("context lock"), true);
    (void)logged;
    std::lock_guard lock(g_write_mutex);
    __imp__sub_82845390(ctx, base);
    TakeGroup(base, kRegContext0Lock);
}

PPC_FUNC(sub_82845CE0)
{
    static const bool logged = (LogOnce("context kick"), true);
    (void)logged;
    std::lock_guard lock(g_write_mutex);
    __imp__sub_82845CE0(ctx, base);
    TakeGroup(base, kRegContext0Kick);
}
