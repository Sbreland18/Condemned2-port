// The mouse in the game's own menus (owner request after Phase 7, docs/phase5-rt.md milestone
// 13): the main menu and every screen after it (Single Player and its difficulty list, Options
// and its pages, Extras, multiplayer), pause and its pages. The row under the
// cursor takes the focus; a left click is A on it; right click is B and the wheel Up / Down
// (runtime/input/host_input.cpp, as the controller's buttons). With bindings.ini
// MenuMouse = off nothing here runs.
//
// 1. The menus' code. tools/menu_mouse.py builds menu_mouse.inc and explains it: one routine,
//    shared by every class derived from Control.CMenu, in each of the two code movies of
//    interface\common.bndl (front end, in-game player). It wraps Control.CMenu's UpdateFocus,
//    which the screens on show call every frame, so each frame marks the menus on show and their
//    clips; a Mouse listener finds the row under the cursor (Scaleform's Mouse.getTopMostEntity,
//    climbing to a marked clip, then the row's name against the menu's frame labels or, for an
//    unnamed row, its place among its siblings) and moves the focus there with the menu's own
//    HandleKeyDown(38 / 40); a click on a row is A (see 3). Screens whose A goes elsewhere are
//    set up first: an Options page row is entered while the tabs hold the keys (and a tab takes
//    them back from a page), a click on a pause tab switches to it with the menu's Left / Right,
//    and the list boxes (Control.CListBoxStack: Unlockables, Achievements) are marked through
//    their FillFields. The routine sits where
//    the tags' trace(...) statements were: each edited tag is rebuilt (RebuildSpan) from copy /
//    literal operations over the player's own bytes, checked by hashes of the tag before and
//    after, and keeps its length (a tag that spans chunks: only its part in its last chunk,
//    from the chunk's start). Tags are found by their first 32 bytes in each decompressed
//    chunk (sub_82214CD8, patches/multiplayer_menu.cpp); a tag that differs is left alone, logged.
// 2. The cursor. Scaleform movies get input from the game's movie object (Scaleform 1.2.40,
//    the wrapper with vtable 0x8200B5C8; this+4 the GFxMovieView, this+12 / +16 the viewport's
//    left / top). Its methods build a GFxEvent and call the view's HandleEvent (vtable +148):
//      sub_8221ABD0(this, x r4, y r5)            mouse move (event type 1)
//          li r10,1 / stw r10,80(r1) / lwz r10,12(r11) / subf r11,r10,r4 / ... / lwz r11,148(r11)
//      sub_8221AAD0(this, button r4, x r5, y r6) mouse down (type 2); button through the byte
//          table at 0x8200B5BC (00 00 01 02 03 04: 1 is the left button, Scaleform's 0)
//      sub_8221AB50(this, button r4, x r5, y r6) mouse up (type 3)
//    The 360 game never calls them, and never turns on the view's mouse support: the view's
//    advance (sub_8223E698, the view's vtable +128) looks at the mouse only while the byte at
//    view +232 is set,
//          8223E908  lbz r11,232(r31) / cmplwi cr6,r11,0 / beq cr6,0x8223eee4
//    which sub_8222BB20 (the view's vtable +160, EnableMouseSupport) sets:
//          mr r11,r3 / lbz r3,232(r11) / stb r4,232(r11) / blr
//    The view's HandleEvent (sub_8222CA18, vtable +148) only records the state: a move at
//    view +200 / +204 (and +212 = moved), the buttons at +208, the wheel at +216.
//    sub_8221A808(this, dt f1) advances the movie (the view's
//    vtable +128), once a frame per movie on the game's UI thread:
//          lwz r3,4(r3) / li r5,0 / lwz r11,0(r3) / lwz r11,128(r11) / mtctr r11 / bctr
//    The hook below gives the movie the cursor's moves and the button there, before it advances.
//    Coordinates are back-buffer pixels (the game's viewport is the whole buffer,
//    patches/widescreen.cpp sub_822355C0).
// 3. "A menu is up": the routine calls trace("#PORT_MENU_MOUSE") each frame (in the front end
//    always, in game while the menu with the keys is visible); the player's trace output
//    (sub_8225DD68, patches/scaleform_log.cpp) answers it here instead of logging it, and the
//    host frees the cursor while it keeps coming. While the cursor is on a row the report is
//    "#PORT_MENU_CLICK": the first report after a left press was handed to a movie (Take)
//    decides the click, and the host presses A for a moment: the menus act on A through the
//    game's own key path (their HandleKeyDown(13) alone does not open a page in every menu).

#include "log.h"
#include "menu_mouse.h"
#include "menu_patches.h"

#include <ppc_recomp_shared.h>

#include <atomic>
#include <cstring>
#include <iterator>
#include <vector>

extern "C" void __imp__sub_8221A808(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_8221ABD0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_8221AAD0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_8221AB50(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_8222BB20(PPCContext& ctx, uint8_t* base);

namespace
{
    struct SpanOp
    {
        uint32_t kind, a, b; // 0: copy the original's [a, b); 1: the literals [a, b)
    };
    struct Span
    {
        const char* name;
        uint8_t anchor[32];
        uint32_t length;
        uint64_t hash, rebuilt;
        const SpanOp* ops;
        size_t op_count;
        const uint8_t* literals;
        size_t literal_count;
    };

#include "menu_mouse.inc"

    constexpr char kMarker[] = "#PORT_MENU_MOUSE", kClick[] = "#PORT_MENU_CLICK";
    static_assert(sizeof(kMarker) == sizeof(kClick));

    uint64_t Fnv1a(const uint8_t* data, size_t length)
    {
        uint64_t h = 0xCBF29CE484222325ull;
        for (size_t i = 0; i < length; i++)
            h = (h ^ data[i]) * 0x100000001B3ull;
        return h;
    }

    // The span at `at` rebuilt into `out`; false if the operations do not add up.
    bool RebuildSpan(const Span& span, const uint8_t* at, std::vector<uint8_t>& out)
    {
        out.clear();
        out.reserve(span.length);
        for (size_t i = 0; i < span.op_count; i++)
        {
            const SpanOp& op = span.ops[i];
            if (op.b < op.a || (op.kind == 0 && op.b > span.length) || (op.kind == 1 && op.b > span.literal_count))
                return false;
            const uint8_t* from = op.kind == 0 ? at + op.a : span.literals + op.a;
            out.insert(out.end(), from, from + (op.b - op.a));
        }
        return out.size() == span.length && Fnv1a(out.data(), out.size()) == span.rebuilt;
    }
}

namespace MenuPatches
{
    void MenuMouseChunk(uint8_t* data, uint32_t length)
    {
        if (!Port::MenuMouse::Enabled())
            return;
        static std::atomic<uint32_t> logged{0}, warned{0};
        std::vector<uint8_t> out;
        for (const Span* span : kSpans)
        {
            if (span->length > length)
                continue;
            for (uint32_t i = 0; i + span->length <= length; i++)
            {
                if (data[i] != span->anchor[0] || std::memcmp(data + i, span->anchor, sizeof(span->anchor)) != 0)
                    continue;
                if (Fnv1a(data + i, span->length) != span->hash)
                {
                    if (warned++ < 8)
                        LOG_PATCH(WARN, "Menu mouse: %s differs from the known copy; left as it is (the menus keep the keys only)",
                                  span->name);
                    break;
                }
                if (!RebuildSpan(*span, data + i, out))
                {
                    if (warned++ < 8)
                        LOG_PATCH(WARN, "Menu mouse: %s could not be rebuilt; left as it is", span->name);
                    break;
                }
                std::memcpy(data + i, out.data(), out.size());
                if (logged++ < 16)
                    LOG_PATCH(INFO, "Menu mouse: %s edited (%u bytes)", span->name, span->length);
                break;
            }
        }
    }

    bool MenuMouseMarker(uint32_t text, uint8_t* base)
    {
        if (text < 0x10000 || text >= 0xF0000000)
            return false;
        bool mouse = true, click = true;
        for (uint32_t i = 0; i < sizeof(kMarker); i++)
        {
            const uint8_t c = PPC_LOAD_U8(text + i);
            mouse = mouse && c == uint8_t(kMarker[i]);
            click = click && c == uint8_t(kClick[i]);
            if (!mouse && !click)
                return false;
        }
        static std::atomic<bool> logged{false};
        if (!logged.exchange(true))
            LOG_PATCH(INFO, "Menu mouse: the menus' routine runs (a menu reported itself)");
        Port::MenuMouse::Heartbeat();
        if (Port::MenuMouse::Report(click))
        {
            static std::atomic<uint32_t> clicks{0};
            if (clicks++ < 4)
                LOG_PATCH(INFO, "Menu mouse: a row clicked (A pressed)");
        }
        return true;
    }
}

// The movie's advance (see the header, 2): the cursor's moves and the left button first.
PPC_FUNC(sub_8221A808)
{
    if (Port::MenuMouse::Enabled())
    {
        Port::MenuMouse::Event events[16];
        const uint32_t wrapper = ctx.r3.u32;
        const uint32_t n = Port::MenuMouse::Take(wrapper, events, uint32_t(std::size(events)));
        if (n != 0)
        {
            static std::atomic<bool> logged{false};
            if (!logged.exchange(true))
                LOG_PATCH(INFO, "Menu mouse: the cursor reaches the Scaleform movies (movie object %08X)", wrapper);
            const PPCContext saved = ctx;
            // The view's mouse support, off unless the game turns it on (the 360 game never
            // does): on, once the cursor comes (see the header, 2).
            const uint32_t view = PPC_LOAD_U32(wrapper + 4);
            if (view != 0 && PPC_LOAD_U8(view + 232) == 0)
            {
                ctx.r3.u64 = view;
                ctx.r4.u64 = 1;
                __imp__sub_8222BB20(ctx, base);
                ctx.r1 = saved.r1;
            }
            for (uint32_t i = 0; i < n; i++)
            {
                const Port::MenuMouse::Event& e = events[i];
                ctx.r3.u64 = wrapper;
                if (e.kind == 0)
                {
                    ctx.r4.s64 = e.x;
                    ctx.r5.s64 = e.y;
                    __imp__sub_8221ABD0(ctx, base);
                }
                else
                {
                    ctx.r4.u64 = 1; // the left button (table 0x8200B5BC: Scaleform's button 0)
                    ctx.r5.s64 = e.x;
                    ctx.r6.s64 = e.y;
                    if (e.kind == 1)
                        __imp__sub_8221AAD0(ctx, base);
                    else
                        __imp__sub_8221AB50(ctx, base);
                }
                ctx.r1 = saved.r1;
            }
            ctx = saved;
        }
    }
    __imp__sub_8221A808(ctx, base);
}
