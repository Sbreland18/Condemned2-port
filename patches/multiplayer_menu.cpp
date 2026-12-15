// Multiplayer Menu without Xbox LIVE (docs/phase3-playable.md, milestone 8): with
// graphics.ini SystemLinkOffline = on (the default), the Multiplayer Menu has one entry, in its
// first row, "System Link (offline)", which opens System Link. Off restores the original menu.
// No game file is changed on disk: the menu's own ActionScript is edited in memory as the game
// loads it, and the label comes from the game's string translator.
//
// 1. The menu (Scaleform movie in interface\common.bndl, class CMultiMenu, a DoInitAction
//    tag). Its entries are the frame labels of m_mcMenu; the base Control.CMenu moves
//    m_nFocusIndex over m_FrameLabels.length (wrapping) and plays m_FrameLabels[index].
//    CMultiMenu.Init: `m_FrameLabels = new Array("systemlink", "xboxlive")` on Xbox. Row 1 is
//    Host_txt / Host_txt2 (text #IDS_XBOX_LIVE), row 2 Join_txt / Join_txt2 (#IDS_SYSTEM_LINK).
//    RespondToInput, focus 0: Xbox LIVE tooltip, Host_txt alpha 100, Join_txt 70, Host_txt2
//    100, Join_txt2 30, bullseye at Host_txt. HandleKeyDown, A: focus 0 queries Xbox LIVE,
//    focus 1 calls StartSystemLinkMenu (or shows the "no network" box). Same-size edits turn
//    row 1 into System Link and hide row 2:
//    - Init, `Push r1, "m_FrameLabels", "systemlink", "xboxlive", 2, "Array"; NewObject;
//      SetMember` becomes `Push r1, "m_FrameLabels", "xboxlive", 1, "Array"`: one entry, the
//      row-1 frame. The two constants are pushed as 16-bit references (type 9) instead of 8-bit
//      ones, which keeps the action's size and the stack balanced.
//    - RespondToInput, focus 0: `Push "#IDS_XBOX_LIVE_TOOLTIP"` (constant 30) becomes
//      "#IDS_SYSTEM_LINK_TOOLTIP" (constant 41); `Join_txt._alpha = 70` and
//      `Join_txt2._alpha = 30` become 0.
//    - HandleKeyDown, A: `Push r1, "m_nFocusIndex"; GetMember; StoreRegister r0; Push 0.0;
//      StrictEquals; If -> 0x083207` (Xbox LIVE). The If is pointed at the System Link action
//      (0x0832D0, after `Push r0, 1; StrictEquals; If`), so A on the one entry opens System
//      Link. (Changing the compared constants does not work: StrictEquals tells the integer 0
//      from the number 0.0.)
//    The movie is recognised by its code, not by where it comes from: the edits are made where
//    the archive reader hands out a decompressed chunk (sub_82214CD8; the stream's output
//    buffer at +56 and length at +60 after it returns), only in a stretch that starts with
//    CMultiMenu's constant pool (the class name is its constant 1) and runs to the end of the
//    edited code (2585 bytes), and only when that stretch hashes to the owner's copy. Anything
//    else (another build, a modded package) is left alone, logged once.
// 2. The labels. sub_821C3C58 is the movie text translator: for a key "#ID" of 2 or more
//    characters it calls the string lookup ([0x8292C65C]+40, context +44) with "ID", copies the
//    text into (r4, size r5) with sub_82115938 (truncating, always terminated) and returns its
//    length:
//        lbz r11,0(r6) / cmplwi cr6,r11,35 / bne / lwz r4,44(r10) / addi r3,r6,1 / mtctr r9 /
//        bctrl / mr r4,r3 / mr r5,r30 / mr r3,r31 / bl 0x82115938
//    "#IDS_XBOX_LIVE" (row 1) and "#IDS_SYSTEM_LINK" are both answered with the game's own
//    System Link text plus " (offline)" in the language of the string table the game opened
//    (patches/mods_archive.cpp: database_string\<language>\Yeti.strdb; French " (hors ligne)",
//    Spanish " (sin conexión)", Italian and English " (offline)", UTF-8 as the table is). "#IDS_SYSTEM_LINK" is also the
//    lobby's and the match settings' network label, which then read the same; the Xbox LIVE
//    texts elsewhere use other keys.

#include "log.h"
#include "menu_patches.h"
#include "port_config.h"

#include <ppc_recomp_shared.h>

#include <atomic>
#include <cstring>

extern "C" void __imp__sub_82214CD8(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_821C3C58(PPCContext& ctx, uint8_t* base);

namespace
{
    // The string table's language folder (MenuPatches::SetStringLanguage); English until known.
    std::atomic<const char*> g_suffix{" (offline)"};
    std::atomic<const char*> g_language{"English"};
    bool Enabled()
    {
        static const bool on = Port::Config::Get().system_link_offline;
        return on;
    }

    // The stretch of CMultiMenu's DoInitAction from its ConstantPool action to the end of
    // HandleKeyDown's System Link comparison, as in the owner's dump.
    constexpr uint32_t kRegionLength = 0xA19;
    constexpr uint64_t kRegionHash = 0x7F460D84183C4141ull; // FNV-1a 64
    constexpr uint32_t kAnchorOffset = 0x5AE;                 // Init's m_FrameLabels push
    // Init: Push r1, "m_FrameLabels", "systemlink", "xboxlive", 2, "Array"; NewObject;
    // SetMember; Push (next).
    constexpr uint8_t kAnchor[24] = {0x96, 0x0F, 0x00, 0x04, 0x01, 0x08, 0x11, 0x08, 0x15, 0x08, 0x16, 0x07,
                                     0x02, 0x00, 0x00, 0x00, 0x08, 0x14, 0x40, 0x4F, 0x96, 0x0D, 0x00, 0x06};

    struct Edit
    {
        uint32_t offset; // from the region start
        uint8_t length;
        uint8_t before[16];
        uint8_t after[16];
    };
    constexpr Edit kEdits[] = {
        // Init: Push r1, "m_FrameLabels", "xboxlive", 1, "Array" (the two constants as 16-bit
        // references, so the action keeps its size).
        {0x5AE, 16, {0x96, 0x0F, 0x00, 0x04, 0x01, 0x08, 0x11, 0x08, 0x15, 0x08, 0x16, 0x07, 0x02, 0x00, 0x00, 0x00},
         {0x96, 0x0F, 0x00, 0x04, 0x01, 0x09, 0x11, 0x00, 0x09, 0x16, 0x00, 0x07, 0x01, 0x00, 0x00, 0x00}},
        // RespondToInput, focus 0: the System Link tooltip; Join_txt / Join_txt2 alpha 0.
        {0x68B, 5, {0x96, 0x0D, 0x00, 0x08, 0x1E}, {0x96, 0x0D, 0x00, 0x08, 0x29}},
        {0x6CA, 10, {0x96, 0x07, 0x00, 0x08, 0x21, 0x07, 0x46, 0x00, 0x00, 0x00},
         {0x96, 0x07, 0x00, 0x08, 0x21, 0x07, 0x00, 0x00, 0x00, 0x00}},
        {0x6FC, 10, {0x96, 0x07, 0x00, 0x08, 0x21, 0x07, 0x1E, 0x00, 0x00, 0x00},
         {0x96, 0x07, 0x00, 0x08, 0x21, 0x07, 0x00, 0x00, 0x00, 0x00}},
        // HandleKeyDown, A at focus 0: `If -> 0x083207` (Xbox LIVE) jumps to the System Link
        // action at 0x0832D0 instead.
        {0xA0A, 5, {0x9D, 0x02, 0x00, 0x15, 0x00}, {0x9D, 0x02, 0x00, 0xDE, 0x00}},
    };

    uint64_t Fnv1a(const uint8_t* data, size_t length)
    {
        uint64_t h = 0xCBF29CE484222325ull;
        for (size_t i = 0; i < length; i++)
            h = (h ^ data[i]) * 0x100000001B3ull;
        return h;
    }

    bool Matches(const uint8_t* at, const Edit& e)
    {
        return std::memcmp(at, e.before, e.length) == 0;
    }

    void PatchChunk(uint8_t* data, uint32_t length)
    {
        static std::atomic<bool> done{false}, reported{false};
        if (done.load() || length < kRegionLength)
            return;
        for (uint32_t i = kAnchorOffset; i + kRegionLength - kAnchorOffset <= length; i++)
        {
            if (data[i] != kAnchor[0] || std::memcmp(data + i, kAnchor, sizeof(kAnchor)) != 0)
                continue;
            uint8_t* region = data + i - kAnchorOffset;
            if (Fnv1a(region, kRegionLength) != kRegionHash)
            {
                if (!reported.exchange(true))
                    LOG_PATCH(WARN, "Multiplayer menu: CMultiMenu found but its code differs from the known copy; "
                                    "Xbox LIVE stays in the menu");
                return;
            }
            for (const Edit& e : kEdits)
                if (!Matches(region + e.offset, e))
                {
                    LOG_PATCH(WARN, "Multiplayer menu: edit at +0x%X does not match; menu left as it is", e.offset);
                    return;
                }
            for (const Edit& e : kEdits)
                std::memcpy(region + e.offset, e.after, e.length);
            done = true;
            LOG_PATCH(INFO, "Multiplayer menu: one entry, System Link (offline) in the first row (CMultiMenu, %u edits)",
                      uint32_t(sizeof(kEdits) / sizeof(kEdits[0])));
            return;
        }
    }
}

// The archive reader: one chunk of a member, decompressed into the stream's output buffer.
PPC_FUNC(sub_82214CD8)
{
    const uint32_t stream = ctx.r3.u32;
    __imp__sub_82214CD8(ctx, base);
    if (stream == 0)
        return;
    const uint32_t out = PPC_LOAD_U32(stream + 56);
    const uint32_t length = PPC_LOAD_U32(stream + 60);
    if (out == 0 || length == 0 || length > 0x100000)
        return;
    MenuPatches::MenuMouseChunk(base + out, length); // patches/menu_mouse.cpp
    if (Enabled())
        PatchChunk(base + out, length);
    MenuPatches::PauseMenuChunk(base + out, length);  // patches/pause_menu.cpp
    MenuPatches::PcSettingsChunk(base + out, length); // patches/pc_settings_menu.cpp
}

// The movie text translator (see the header).
PPC_FUNC(sub_821C3C58)
{
    static const char kLive[] = "#IDS_XBOX_LIVE";
    static const char kLink[] = "#IDS_SYSTEM_LINK";
    const char* suffix = g_suffix.load();
    const uint32_t out = ctx.r4.u32, size = ctx.r5.u32, key = ctx.r6.u32;
    // The pause menu's Achievements row (patches/pause_menu.cpp): translate the game's own key
    // instead, written into the output buffer as below.
    if (key != 0 && out != 0)
        if (const char* other = MenuPatches::PauseMenuKey(base + key); other != nullptr && std::strlen(other) < size)
        {
            for (size_t i = 0; i <= std::strlen(other); i++)
                PPC_STORE_U8(out + uint32_t(i), uint8_t(other[i]));
            ctx.r6.u64 = out;
            __imp__sub_821C3C58(ctx, base);
            return;
        }
    // The Options menu's PC Settings row (patches/pc_settings_menu.cpp) and the pause menu's
    // Photo Mode tooltip (patches/pause_menu.cpp): the text itself.
    if (key != 0 && out != 0 && size != 0)
        if (const char* text = MenuPatches::PcSettingsText(base + key) != nullptr ? MenuPatches::PcSettingsText(base + key)
                                                                                 : MenuPatches::PauseMenuText(base + key);
            text != nullptr)
        {
            uint32_t n = 0;
            for (; text[n] != 0 && n + 1 < size; n++)
                PPC_STORE_U8(out + n, uint8_t(text[n]));
            PPC_STORE_U8(out + n, 0);
            ctx.r3.u64 = n;
            return;
        }
    auto is_key = [&](const char* text, uint32_t length) {
        for (uint32_t i = 0; i <= length; i++) // includes the terminator
            if (PPC_LOAD_U8(key + i) != uint8_t(text[i]))
                return false;
        return true;
    };
    if (!Enabled() || key == 0 || out == 0 || size <= sizeof(kLink))
    {
        __imp__sub_821C3C58(ctx, base);
        return;
    }
    const bool live = is_key(kLive, sizeof(kLive) - 1);
    if (!live && !is_key(kLink, sizeof(kLink) - 1))
    {
        __imp__sub_821C3C58(ctx, base);
        return;
    }
    // Translate "#IDS_SYSTEM_LINK" in both cases. For row 1 the key is written into the output
    // buffer itself: the translator reads the key before it copies the text there.
    if (live)
    {
        for (uint32_t i = 0; i < sizeof(kLink); i++)
            PPC_STORE_U8(out + i, uint8_t(kLink[i]));
        ctx.r6.u64 = out;
    }
    __imp__sub_821C3C58(ctx, base);
    uint32_t n = ctx.r3.u32;
    for (uint32_t i = 0; suffix[i] != 0 && n + 1 < size; i++)
        PPC_STORE_U8(out + n++, uint8_t(suffix[i]));
    PPC_STORE_U8(out + n, 0);
    static std::atomic<bool> logged{false};
    if (!logged.exchange(true))
        LOG_PATCH(INFO, "Multiplayer menu: System Link labelled with \"%s\" (%s string table)", suffix, g_language.load());
    ctx.r3.u64 = n;
}

void MenuPatches::SetStringLanguage(const char* folder)
{
    // The label in each language the game has a string table for; anything else is English.
    static constexpr struct
    {
        const char* folder;
        const char* suffix;
    } kLabels[] = {{"English", " (offline)"}, {"French", " (hors ligne)"}, {"Italian", " (offline)"},
                   {"Spanish", " (sin conexi\xC3\xB3n)"}};
    auto SameText = [](const char* a, const char* b) {
        for (; *a != 0 && *b != 0; a++, b++)
            if ((*a | 0x20) != (*b | 0x20))
                return false;
        return *a == *b;
    };
    const char* suffix = " (offline)";
    const char* language = "English";
    for (const auto& l : kLabels)
        if (SameText(folder, l.folder))
            suffix = l.suffix, language = l.folder;
    g_suffix = suffix;
    g_language = language;
    static std::atomic<bool> logged{false};
    if (!logged.exchange(true))
        LOG_PATCH(INFO, "Multiplayer menu: string table \"%s\", System Link label \"%s\"", folder, suffix);
}
