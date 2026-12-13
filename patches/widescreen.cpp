// Widescreen (docs/phase4-modernization.md, milestone 2): the game's back buffer takes the size
// graphics.ini AspectRatio gives (Port::ResolveRenderSize: 720 lines and wider for Hor+, or
// 1280 wide and taller for 16:10). The engine derives its horizontal field of view from the
// vertical one and the camera rectangle (sub_8233D480), so a wider buffer shows more to the
// sides.
//
// The engine fixes the display mode at 1280 x 720 in three places:
// - sub_8212A258, the render device's start-up: fills the mode record (r5) and the D3D present
//   parameters, then creates the device (sub_8265EA28):
//       li r9,1280 / li r8,720 / ... / li r5,720 / li r4,1280 / stw r9,132(r30) /
//       stw r8,136(r30) / ... / bl 0x8212a180
// - sub_8212A180(device, width r4, height r5): D3DPRESENT_PARAMETERS at device+316
//   (BackBufferWidth +0, BackBufferHeight +4):
//       stw r29,316(r31) / stw r28,320(r31)
// - sub_82122D00 / sub_82129998: other mode records with the same constants
//   (`li 1280 / li 720 / stw 132 / stw 136`).

#include "log.h"
#include "port_config.h"

#include <ppc_recomp_shared.h>

#include <algorithm>
#include <atomic>
#include <cmath>

extern "C" void __imp__sub_8212A180(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_8212A258(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82122D00(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82129998(PPCContext& ctx, uint8_t* base);

namespace
{
    bool Wide()
    {
        const Port::Config& c = Port::Config::Get();
        return c.render_width != 1280 || c.render_height != 720;
    }

    void FixModeRecord(uint8_t* base, uint32_t record, const char* who)
    {
        if (record == 0 || !Wide())
            return;
        if (PPC_LOAD_U32(record + 132) == 1280 && PPC_LOAD_U32(record + 136) == 720)
        {
            LOG_PATCH(INFO, "Widescreen: %s mode record %08X: 1280 x 720 -> %u x %u", who, record,
                      Port::Config::Get().render_width, Port::Config::Get().render_height);
            PPC_STORE_U32(record + 132, Port::Config::Get().render_width);
            PPC_STORE_U32(record + 136, Port::Config::Get().render_height);
        }
    }
}

PPC_FUNC(sub_8212A180)
{
    if (Wide() && ctx.r4.u32 == 1280 && ctx.r5.u32 == 720)
    {
        ctx.r4.u64 = Port::Config::Get().render_width;
        ctx.r5.u64 = Port::Config::Get().render_height;
        static std::atomic<bool> logged{false};
        if (!logged.exchange(true))
            LOG_PATCH(INFO, "Widescreen: back buffer %u x %u (sub_8212A180)", ctx.r4.u32, ctx.r5.u32);
    }
    // Called from sub_8212A258 with its mode record still in r30 (filled just before).
    if (Wide() && uint32_t(ctx.lr) == 0x8212A2B0)
        FixModeRecord(base, ctx.r30.u32, "sub_8212A258 (before the device)");
    __imp__sub_8212A180(ctx, base);
}

PPC_FUNC(sub_8212A258)
{
    const uint32_t record = ctx.r5.u32;
    // The mode record is filled before the present parameters; fix it once the call returns
    // as well, in case the device start-up read it.
    __imp__sub_8212A258(ctx, base);
    FixModeRecord(base, record, "sub_8212A258");
}

PPC_FUNC(sub_82122D00)
{
    __imp__sub_82122D00(ctx, base);
    FixModeRecord(base, ctx.r3.u32, "sub_82122D00");
}

PPC_FUNC(sub_82129998)
{
    const uint32_t record = ctx.r4.u32;
    __imp__sub_82129998(ctx, base);
    FixModeRecord(base, record, "sub_82129998");
}

// sub_8212FAB8(width r4, height r5, flags r6, out r7) is the one path to the render-target
// creator sub_8212E4A0. The scene target is its only 1280 x 720 request (flags 0xFC8, from
// sub_82123778 at 821237A8); it takes the back buffer's size so the 3D scene fills it.
extern "C" void __imp__sub_8212FAB8(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_8212FAB8)
{
    if (Wide() && ctx.r4.u32 == 1280 && ctx.r5.u32 == 720)
    {
        static std::atomic<bool> logged{false};
        if (!logged.exchange(true))
            LOG_PATCH(INFO, "Widescreen: scene render target 1280 x 720 (flags %08X) -> %u x %u (sub_8212FAB8)", ctx.r6.u32,
                      Port::Config::Get().render_width, Port::Config::Get().render_height);
        ctx.r4.u64 = Port::Config::Get().render_width;
        ctx.r5.u64 = Port::Config::Get().render_height;
    }
    __imp__sub_8212FAB8(ctx, base);
}

// sub_8241E6C8(rect*): the 3D viewport rect. It reads the screen size (sub_82421280 width,
// sub_824212C0 height) and, when the game setting UseWideScreen (string 0x82028D14) is true
// and the screen is wider than 16:9, narrows it to 16:9 and centres it:
//   8241E744  rlwinm r11,r28,3,0,28 / add r11,r28,r11 / rlwinm r30,r11,28,4,31   h' = w*9/16
//   8241E750  cmplw cr6,r30,r31 / ble cr6,0x8241e764                       h' <= h: keep w
//   8241E758  rlwinm r11,r31,4,0,27 / li r10,9 / mr r30,r31 / divwu r27,r11,r10   w' = h*16/9
//   8241E764  stw (w-w')/2,0(r29) / stw (h-h')/2,4(r29) / stw +w',8(r29) / stw +h',12(r29)
// At 21:9 that is a 1280-wide picture at x = 208. The rect is centred, so left + right and
// top + bottom are the full screen: widen it to that.
extern "C" void __imp__sub_8241E6C8(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_8241E6C8)
{
    const uint32_t rect = ctx.r3.u32;
    __imp__sub_8241E6C8(ctx, base);
    if (!Wide())
        return;
    const uint32_t left = PPC_LOAD_U32(rect + 0), top = PPC_LOAD_U32(rect + 4);
    const uint32_t right = PPC_LOAD_U32(rect + 8), bottom = PPC_LOAD_U32(rect + 12);
    if (left == 0 && top == 0)
        return;
    PPC_STORE_U32(rect + 0, 0);
    PPC_STORE_U32(rect + 4, 0);
    PPC_STORE_U32(rect + 8, left + right);
    PPC_STORE_U32(rect + 12, top + bottom);
    static std::atomic<bool> once{false};
    if (!once.exchange(true))
        LOG_PATCH(INFO, "Widescreen: 3D viewport %u,%u-%u,%u widened to 0,0-%u,%u (sub_8241E6C8)", left, top, right,
                  bottom, left + right, top + bottom);
}

// sub_8233D480(out, camera r4, f1 fovY, f2 FovAspectRatioScale): the engine's FOV pair. The
// camera rect's aspect (width = +204 - +220 - +196 + +212, height = +216 - +224 - +200 + +208;
// 1.7778 at 0x8201AC18 when empty) gives the horizontal angle from the vertical one (after
// loc_8233D518; f28 = aspect, f27 = scale, f29 = fovY clamped to [0, 3.10669 at 0x8201AC14]):
//   lfs f0,11592(r11) / fmuls f1,f29,f0 / bl 0x825615b0              tan(fovY * 0.5)
//   lfd f2,-15704(r11) / fmuls f1,f0,f28 / bl 0x825606d0             atan2(tan * aspect, 1.0)
//   stfs f29,4(r31) / fmuls f13,f0,f27 / lfs f0,-15724(r11) / fmuls  * scale * 2.0 -> out+0
// so a wider screen widens the view (Hor+, 21:9) and a narrower one (16:10) narrows it. Vert+
// for screens narrower than 16:9: the screen camera's fovY grows so that fovX is the 16:9 one,
// tan(fovY'/2) = tan(fovY/2) * (16/9) / aspect. Cameras of another aspect (render-to-texture
// views) are left alone.
extern "C" void __imp__sub_8233D480(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_8233D480)
{
    const auto& config = Port::Config::Get();
    const float screen = float(config.render_width) / float(config.render_height);
    constexpr float k169 = 16.0f / 9.0f, kMaxFov = 3.1066861f; // 0x8201AC14
    if (Wide() && screen < k169 - 0.001f)
    {
        const uint32_t cam = ctx.r4.u32;
        const int32_t w = int32_t(PPC_LOAD_U32(cam + 204) - PPC_LOAD_U32(cam + 220) - PPC_LOAD_U32(cam + 196) + PPC_LOAD_U32(cam + 212));
        const int32_t h = int32_t(PPC_LOAD_U32(cam + 216) - PPC_LOAD_U32(cam + 224) - PPC_LOAD_U32(cam + 200) + PPC_LOAD_U32(cam + 208));
        const float aspect = h > 0 ? float(w) / float(h) : k169;
        const double fov = ctx.f1.f64;
        if (std::fabs(aspect - screen) < 0.01f && fov > 0.0 && fov < kMaxFov)
        {
            const double vert = std::min(2.0 * std::atan(std::tan(fov * 0.5) * k169 / aspect), double(kMaxFov));
            ctx.f1.f64 = vert;
            static std::atomic<bool> once{false};
            if (!once.exchange(true))
                LOG_PATCH(INFO, "Widescreen: Vert+ at %.4f (camera %d x %d): vertical FOV %.4f -> %.4f rad (sub_8233D480)", aspect, w, h,
                          fov, vert);
        }
    }
    __imp__sub_8233D480(ctx, base);
}

// sub_822355C0(movie r3, const viewport* r4): the Scaleform movie's SetViewport. It copies the
// 52-byte viewport record into the movie (buffer w/h, left, top, w, h, scissor left/top/w/h,
// scale, aspect ratio, flags; the constructor sub_82238198 zeroes it, w = h = 1, scale = 1.0):
//   addi r3,r31,48 / li r5,52 / ... / bl 0x8255d270          memcpy(movie + 48, r4, 52)
// The game passes the whole back buffer; the movie's 1280x720 stage is shown centred
// ("showAll"), so above 16:9 a HUD item the game parks just off its stage shows at the sides.
// The scissor is narrowed to the centred 16:9 stage area (flag 4 = use the scissor).
extern "C" void __imp__sub_822355C0(PPCContext& ctx, uint8_t* base);
PPC_FUNC(sub_822355C0)
{
    const auto& config = Port::Config::Get();
    const uint32_t vp = ctx.r4.u32;
    const uint32_t width = config.render_width, height = config.render_height;
    if (Wide() && vp != 0 && width * 9 > height * 16 && PPC_LOAD_U32(vp + 0) == width && PPC_LOAD_U32(vp + 4) == height &&
        PPC_LOAD_U32(vp + 8) == 0 && PPC_LOAD_U32(vp + 12) == 0 && PPC_LOAD_U32(vp + 16) == width && PPC_LOAD_U32(vp + 20) == height)
    {
        const uint32_t stage_w = (height * 16 + 8) / 9, stage_x = (width - stage_w) / 2;
        PPC_STORE_U32(vp + 24, stage_x);
        PPC_STORE_U32(vp + 28, 0);
        PPC_STORE_U32(vp + 32, stage_w);
        PPC_STORE_U32(vp + 36, height);
        PPC_STORE_U32(vp + 48, PPC_LOAD_U32(vp + 48) | 4);
        static std::atomic<bool> logged{false};
        if (!logged.exchange(true))
            LOG_PATCH(INFO, "Widescreen: Scaleform movie %08X clipped to its stage %u,0 %u x %u (sub_822355C0)", ctx.r3.u32, stage_x,
                      stage_w, height);
    }
    __imp__sub_822355C0(ctx, base);
}
