// Scaleform's ActionScript log (a debugging aid; set CONDEMNED2_AS_LOG=1 to turn it on).
//
// The game ships without a GFx log, so ActionScript's trace() and the player's script errors
// go nowhere. Each of these three functions takes (r3 environment, r4 format, r5... arguments),
// asks sub_8227BC98 for the log and, when there is one, calls its LogMessageVarg (vtable +4)
// with a message type:
//     sub_8225DCF0: bl 0x8227bc98 / ... / li r4,32 / lwz r11,4(r11) / mtctr r11 / bctrl  (script error)
//     sub_82292ED0: bl 0x8227bc98 / ... / li r4,33 / ...                                 (script message: trace)
//     sub_8225DD68: bl 0x8227bc98 / ... / li r4,34 / ...                                 (script warning)
// (sub_8225DCF0 is what Mouse.addListener, sub_82293530, calls with "Error: Mouse.addListener
// needs one argument (the listener object)".) With the variable set, the message is written to
// the port's log instead, with %s / %d / %u / %x arguments from r5 on.

#include "log.h"
#include "menu_patches.h"

#include <ppc_recomp_shared.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <string>

extern "C" void __imp__sub_8225DCF0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82292ED0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_8225DD68(PPCContext& ctx, uint8_t* base);

namespace
{
    bool Enabled()
    {
        static const bool on = [] {
#ifdef _WIN32
            char* v = nullptr;
            size_t n = 0;
            const bool set = _dupenv_s(&v, &n, "CONDEMNED2_AS_LOG") == 0 && v != nullptr && v[0] == '1';
            std::free(v);
            return set;
#else
            const char* v = std::getenv("CONDEMNED2_AS_LOG");
            return v != nullptr && v[0] == '1';
#endif
        }();
        return on;
    }

    std::string GuestString(uint8_t* base, uint32_t address)
    {
        std::string s;
        if (address < 0x10000 || address >= 0xF0000000)
            return "(?)";
        for (uint32_t i = 0; i < 400; i++)
        {
            const char c = char(PPC_LOAD_U8(address + i));
            if (c == 0)
                break;
            s += c;
        }
        return s;
    }

    void Log(const char* kind, PPCContext& ctx, uint8_t* base)
    {
        static std::atomic<uint32_t> count{0};
        if (count++ >= 2000)
            return;
        const std::string format = GuestString(base, ctx.r4.u32);
        const uint32_t args[] = {ctx.r5.u32, ctx.r6.u32, ctx.r7.u32, ctx.r8.u32, ctx.r9.u32, ctx.r10.u32};
        std::string out;
        size_t next = 0;
        for (size_t i = 0; i < format.size(); i++)
        {
            if (format[i] != '%' || i + 1 >= format.size())
            {
                if (format[i] != '\n')
                    out += format[i];
                continue;
            }
            size_t j = i + 1;
            while (j < format.size() && std::string("-+ #0123456789.l").find(format[j]) != std::string::npos)
                j++;
            const char conv = j < format.size() ? format[j] : 's';
            const uint32_t arg = next < std::size(args) ? args[next++] : 0;
            char buffer[32];
            if (conv == 's')
                out += GuestString(base, arg);
            else if (conv == 'd' || conv == 'i')
                out += (snprintf(buffer, sizeof(buffer), "%d", int32_t(arg)), buffer);
            else if (conv == 'x' || conv == 'X')
                out += (snprintf(buffer, sizeof(buffer), "%X", arg), buffer);
            else if (conv == '%')
                out += '%', next--;
            else
                out += (snprintf(buffer, sizeof(buffer), "%u", arg), buffer);
            i = j;
        }
        LOG_PATCH(INFO, "ActionScript %s: %s", kind, out.c_str());
    }
}

PPC_FUNC(sub_8225DCF0)
{
    if (Enabled())
        Log("error", ctx, base);
    __imp__sub_8225DCF0(ctx, base);
}

PPC_FUNC(sub_82292ED0)
{
    if (Enabled())
        Log("trace", ctx, base);
    __imp__sub_82292ED0(ctx, base);
}

PPC_FUNC(sub_8225DD68)
{
    // trace("#PORT_MENU_MOUSE") / trace("#PORT_MENU_CLICK") from the menus' mouse routine
    // (patches/menu_mouse.cpp, 3) arrive here as format "%s" with the text in r5: answered there,
    // not logged
    const uint32_t format = ctx.r4.u32;
    if (format >= 0x10000 && format < 0xF0000000 && PPC_LOAD_U8(format) == '%' && PPC_LOAD_U8(format + 1) == 's' &&
        (PPC_LOAD_U8(format + 2) == 0 || PPC_LOAD_U8(format + 2) == '\n') && MenuPatches::MenuMouseMarker(ctx.r5.u32, base))
        return;
    if (Enabled())
        Log("warning", ctx, base);
    __imp__sub_8225DD68(ctx, base);
}
