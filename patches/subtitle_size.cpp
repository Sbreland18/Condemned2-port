// Subtitle size (graphics.ini SubtitleSize, PC Settings > Effects): the HUD's subtitle clip
// scaled up (docs/phase5-rt.md, milestone 15).
//
// Condemned 2 draws subtitles in its Scaleform HUD, not in XUI (Condemned's SubtitleTextBox
// scene does not exist). The player_hud class of the in-game movie in interface\common.bndl
// sets m_SyncRoot = _root.player.c_PlayerSyncHUD in initBars; ShowSubtitle(sSubtitle,
// nDuration) hands the text to m_Root.subtitlesScroller, a Global.TextScroller over the clip
// m_SyncRoot.subScroller.subtitles, and SubtitleStrength sets subScroller._alpha. The engine
// calls ShowSubtitle through sub_82361680(r3 = HUD object, r4 = its GFxMovie, r5.. = the
// arguments):
//     mr r6,r4                     ; the movie
//     addi r4,r11,16               ; the HUD's path, "_root.player.objPlayerEvents" (this + 16)
//     lis r10,-32254 / addi r5,r10,-10744   ; "ShowSubtitle" (0x8201D608)
//     bl 0x8235fa10                ; builds "<path>.ShowSubtitle" and calls the movie's
//                                  ; Invoke (vtable +60)
// Before each subtitle this hook scales _root.player.c_PlayerSyncHUD.subScroller through the
// same movie's GetVariable / SetVariable, the calls the engine makes for its own options:
//     sub_824259E8: lwz r11,44(r10) / bctrl   ; GetVariable(movie, path, &value)
//     sub_824259A0: lwz r11,40(r10) / bctrl   ; SetVariable(movie, path, &value[, set type])
// The value is a 16-byte GFxValue: the type at +0 (2 Boolean, 3 Number; a Get asks for a
// conversion with 0x10 added, as the engine's 18 = convert to Boolean does), the value at +8.
// (Paths through the AS object's members, "<HUD path>.m_SyncRoot...", do not resolve; the
// clip's own path does.) The clip's origin is the middle of the text's top line (640, 575 on
// the 1280x720 stage), so it grows about the centre and downwards; it is raised a little
// (kRaise) so a three-line subtitle still ends above the bottom of the screen.
// The scale is applied at every subtitle, so a change in PC Settings shows from the next line.

#include "log.h"
#include "port_config.h"

#include <ppc_recomp_shared.h>

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>

extern "C" void __imp__sub_82361680(PPCContext& ctx, uint8_t* base);

namespace
{
    constexpr const char* kClip = "_root.player.c_PlayerSyncHUD.subScroller";
    constexpr uint32_t kGetVariableSlot = 44, kSetVariableSlot = 40;
    constexpr uint32_t kTypeNumber = 3, kConvert = 0x10;
    // Stage pixels the clip is raised by per 100% of added scale, so the third line of a
    // three-line subtitle stays on screen (at 150% it ended 12 px below the stage otherwise).
    constexpr double kRaise = 50.0;

    // Calls slot `slot` of the movie's vtable with (movie, "<kClip>.<property>", &value) on the
    // guest stack below the caller's frame. Returns the call's result; a Get fills `value`.
    bool CallVariable(PPCContext& ctx, uint8_t* base, uint32_t movie, uint32_t slot, const char* property, double& value)
    {
        const uint32_t vtable = PPC_LOAD_U32(movie);
        const uint32_t fn = vtable != 0 ? PPC_LOAD_U32(vtable + slot) : 0;
        if (fn == 0)
            return false;
        PPCContext c = ctx;
        const uint32_t frame = (uint32_t(ctx.r1.u32) - 512) & ~15u;
        const uint32_t text = frame + 256, gfx_value = frame + 224;
        char path[128];
        std::snprintf(path, sizeof path, "%s.%s", kClip, property);
        std::memcpy(base + text, path, std::strlen(path) + 1);
        uint64_t bits = 0;
        if (slot == kSetVariableSlot)
            std::memcpy(&bits, &value, 8);
        PPC_STORE_U32(gfx_value, slot == kSetVariableSlot ? kTypeNumber : kTypeNumber | kConvert);
        PPC_STORE_U32(gfx_value + 4, 0);
        PPC_STORE_U64(gfx_value + 8, bits);
        c.r1.u64 = frame - 128;
        c.r3.u64 = movie;
        c.r4.u64 = text;
        c.r5.u64 = gfx_value;
        c.r6.u64 = 1; // SetVariable: sticky
        (PPC_LOOKUP_FUNC(base, fn))(c, base);
        if ((c.r3.u32 & 0xFF) == 0)
            return false;
        if (slot == kGetVariableSlot)
        {
            if (PPC_LOAD_U32(gfx_value) != kTypeNumber)
                return false;
            bits = PPC_LOAD_U64(gfx_value + 8);
            std::memcpy(&value, &bits, 8);
        }
        return true;
    }

    double PercentOf(Port::Config::SubtitleSize size)
    {
        switch (size)
        {
        case Port::Config::SubtitleSize::Large:
            return 125.0;
        case Port::Config::SubtitleSize::ExtraLarge:
            return 150.0;
        default:
            return 100.0;
        }
    }

    // The clip as the game laid it out, for one movie (the HUD movie is made again on level
    // loads), and the scale this hook gave it last.
    struct Layout
    {
        uint32_t movie = 0;
        double x = 0, y = 0, scale = 100, applied = -1;
    };
    std::mutex g_mutex;
    Layout g_layout;
}

PPC_FUNC(sub_82361680)
{
    const uint32_t movie = ctx.r4.u32;
    const double percent = PercentOf(Port::Config::Get().subtitle_size);
    if (movie != 0)
    {
        std::lock_guard lock(g_mutex);
        double xscale = 0;
        const bool readable = CallVariable(ctx, base, movie, kGetVariableSlot, "_xscale", xscale);
        // A new movie, or a clip the game laid out again (its scale is not the one given last):
        // read its layout before changing anything.
        if (readable && (g_layout.movie != movie || std::fabs(xscale - g_layout.applied) > 0.01))
        {
            Layout l;
            l.movie = movie;
            l.scale = xscale;
            const bool ok = CallVariable(ctx, base, movie, kGetVariableSlot, "_x", l.x) &&
                            CallVariable(ctx, base, movie, kGetVariableSlot, "_y", l.y);
            l.applied = xscale;
            g_layout = ok ? l : Layout{};
            static std::atomic<bool> logged{false};
            if (ok && !logged.exchange(true))
                LOG_PATCH(INFO, "Subtitle size: %s at (%.1f, %.1f), scale %.0f%% (sub_82361680)", kClip, l.x, l.y,
                          l.scale);
        }
        if (readable && g_layout.movie == movie)
        {
            const double k = percent / 100.0;
            double scale = g_layout.scale * k;
            double x = g_layout.x, y = g_layout.y - (k - 1.0) * kRaise;
            if (std::fabs(scale - g_layout.applied) > 0.01)
            {
                const bool ok = CallVariable(ctx, base, movie, kSetVariableSlot, "_xscale", scale) &&
                                CallVariable(ctx, base, movie, kSetVariableSlot, "_yscale", scale) &&
                                CallVariable(ctx, base, movie, kSetVariableSlot, "_x", x) &&
                                CallVariable(ctx, base, movie, kSetVariableSlot, "_y", y);
                g_layout.applied = ok ? scale : -1;
                static std::atomic<bool> logged{false};
                if (ok && percent != 100.0 && !logged.exchange(true))
                    LOG_PATCH(INFO, "Subtitle size: subtitles at %.0f%% (graphics.ini SubtitleSize)", percent);
            }
        }
    }
    __imp__sub_82361680(ctx, base);
}
