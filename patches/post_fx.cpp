// Effect toggles (docs/phase4-modernization.md, milestone 4): graphics.ini HeadBob, CameraShake,
// MotionBlur, Bloom, DepthOfField and Letterbox. On (the default) keeps the game's own look.
// Each is applied at the next start.
//
// The effects are driven by the engine's console variables and its game database:
//
// - sub_82175B90(handle r3, console r4, name r5, string r6, float default f1) registers a console
//   variable: it looks the name up (console vtable +300) and, when it does not exist yet,
//   creates it with the default (vtable +316 for a float, +328 for a string r6):
//       lwz r11,300(r11) / mtctr r11 / bctrl / cmplwi cr6,r3,0 / stw r3,0(r30) / bne ...
//       lwz r11,316(r11) / fmr f1,f31 / mtctr r11 / bctrl
//   Registered this way (first registration, from boot logs): LetterBoxDisabled 0 (from
//   sub_82351190), CamDamage 1 (the camera kick when the player is hurt; return address
//   8231100C), DOFStrength 4 (return address 82311878).
// - sub_821833D0(console r3, name r4, float* value r5): the console's read by name (vtable +496
//   of the console object 0x828E2EA4, reached through 0x82970500). The post-processing setup
//   reads MotionBlur_Enable (lr 822D9354) and HDR_Glow (lr 8212D4DC) through it every time it
//   builds its passes, then MotionBlur_Scale (lr 8212D620), MotionBlur_AfterImage (8212D640) and
//   MotionBlur_AfterImageHDR (8212D660).
// - sub_82112410(database r3, record r4, name r5, index r6, default r7): the game database's
//   bool field read by name (vtable +236 of the database object at 0x82966BA8); it hashes the
//   name and calls sub_82112478. The player's head bob reads the field UseHeadBob through it
//   (sub_823E2750, sub_823E3650, sub_823E42A0: `addi r5,r11,14004` = 0x820236B4).

#include "log.h"
#include "port_config.h"

#include <ppc_recomp_shared.h>

#include <atomic>
#include <cstring>

namespace
{
    const char* GuestString(uint8_t* base, uint32_t address)
    {
        return address != 0 ? reinterpret_cast<const char*>(base + address) : "";
    }

    void LogOnce(std::atomic<bool>& once, const char* text)
    {
        if (!once.exchange(true))
            LOG_PATCH(INFO, "%s", text);
    }
}

// Console variable registration: off-toggles change the default the variable is created with.
extern "C" void __imp__sub_82175B90(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_82175B90)
{
    const Port::Config& c = Port::Config::Get();
    const char* name = GuestString(base, ctx.r5.u32);
    if (!c.letterbox && strcmp(name, "LetterBoxDisabled") == 0)
    {
        ctx.f1.f64 = 1.0;
        static std::atomic<bool> once{false};
        LogOnce(once, "Effects: Letterbox off (LetterBoxDisabled = 1, sub_82175B90)");
    }
    else if (!c.camera_shake && strcmp(name, "CamDamage") == 0)
    {
        ctx.f1.f64 = 0.0;
        static std::atomic<bool> once{false};
        LogOnce(once, "Effects: CameraShake off (CamDamage = 0, sub_82175B90)");
    }
    else if (!c.depth_of_field && strcmp(name, "DOFStrength") == 0)
    {
        ctx.f1.f64 = 0.0;
        static std::atomic<bool> once{false};
        LogOnce(once, "Effects: DepthOfField off (DOFStrength = 0, sub_82175B90)");
    }
    __imp__sub_82175B90(ctx, base);
}

// Console reads by name: the post-processing switches.
extern "C" void __imp__sub_821833D0(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_821833D0)
{
    const uint32_t name_address = ctx.r4.u32, out = ctx.r5.u32;
    __imp__sub_821833D0(ctx, base);
    if (out == 0)
        return;
    const Port::Config& c = Port::Config::Get();
    const char* name = GuestString(base, name_address);
    if (!c.motion_blur && strcmp(name, "MotionBlur_Scale") == 0)
    {
        // Not MotionBlur_Enable: with it 0 the game also leaves out the glow passes, built in
        // the same chain. The blur's strength reads as 0 instead.
        PPC_STORE_U32(out, 0); // 0.0f
        static std::atomic<bool> once{false};
        LogOnce(once, "Effects: MotionBlur off (MotionBlur_Scale read as 0, sub_821833D0)");
    }
    else if (!c.bloom && strcmp(name, "HDR_Glow") == 0)
    {
        PPC_STORE_U32(out, 0);
        static std::atomic<bool> once{false};
        LogOnce(once, "Effects: Bloom off (HDR_Glow read as 0, sub_821833D0)");
    }
}

// Database bool reads: the player's head bob.
extern "C" void __imp__sub_82112410(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_82112410)
{
    const uint32_t name_address = ctx.r5.u32;
    __imp__sub_82112410(ctx, base);
    if (!Port::Config::Get().head_bob && strcmp(GuestString(base, name_address), "UseHeadBob") == 0)
    {
        ctx.r3.u64 = 0;
        static std::atomic<bool> once{false};
        LogOnce(once, "Effects: HeadBob off (UseHeadBob read as false, sub_82112410)");
    }
}
