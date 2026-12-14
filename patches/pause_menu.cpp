// Achievements in the pause menu (docs/phase4-modernization.md, milestone 8): with graphics.ini
// AchievementsInPauseMenu = on (the default) the pause menu's Game Paused page has an
// Achievements row below Quit to Main Menu; A on it opens the achievement list
// (runtime/kernel/achievement_list.h), and closing the list returns to the menu with the
// cursor still on the row. Off leaves the menu as on the Xbox 360. No game file is changed on
// disk: the menu is edited in memory as the game loads it (multiplayer_menu.cpp's archive hook).
//
// The pause menu (Scaleform, AS2 class CPauseMenu in interface\common.bndl) was built for four
// platforms: Player.GetUIPlatform() is 0 Linux, 1 PC ("Setting PC UI mode. Defaulting to Xbox
// 360 visuals."), 2 Xbox 360, 3 PS3 (Player.SetUIPlatform). On a PC it has one more row,
// exit_txf ("#IDS_EXIT"), which calls Global.Exit to leave the game. CPauseMenu.Init picks the
// rows by platform, for example (not dead, not in a Fight Club challenge):
//     Push 0.0, r2, 'player' / GetMember / Push 'GetUIPlatform' / CallMethod / Push 1 /
//     Equals2 / Not / If -> console
//     PC:      m_FrameLabels = ['upgrades','forensics','exit','quit','options','restart',
//              'checkpoint','resume','advanced','combos'], pauseMenuMode = SP_ALIVE_PC
//     console: the same without 'exit', pauseMenuMode = SP_ALIVE_CONSOLE
// and every other method (layout, Up / Down, A, the tooltips) follows pauseMenuMode, so the PC
// rows work as the game's own. The edits:
// 1. Init's four platform tests (`Push 1` before `Equals2`, alive / dead, in and out of the
//    Fight Club) compare with 2 instead, so the Xbox 360 build takes the PC rows. Same size:
//    96 05 00 07 01 00 00 00 -> 96 05 00 07 02 00 00 00. Only in a 1,016-byte stretch of
//    Init that hashes (FNV-1a 64) to the owner's copy.
// 2. The row's text, `<b>#IDS_EXIT</b>` in the three exit_txf fields of the menu art
//    (DefineEditText, size 27, colours #cccccc / #ffffff; no other field in the game has this
//    exact text), becomes `#IDS_ACHV`, and its tooltip key in CPauseMenu's constant pool,
//    "#IDS_EXIT_TOOLTIP" (followed there by "#IDS_FIGHTCLUB_MENU_TOOLTIP"), becomes
//    "#IDS_ACHV_TOOLTIP". The translator hook answers those two keys with the game's own
//    "#IDS_ACHIEVEMENTS" and "#IDS_ACHIEVEMENTS_TOOLTIP" (Extras > Achievements), in every
//    language.
// 3. Global.Exit (sub_822F2F40, the native the row calls; registered by sub_822F3CB0 with the
//    name "Global.Exit" at 0x8201558C):
//        lis r11,-32109 / lwz r11,10260(r11) / lwz r11,36(r11) / mtctr r11 / bctr
//    opens the achievement list instead of ending the game, once the edits are in.

//
// Photo Mode row (docs/phase5-rt.md, milestone 12): with PhotoMode = on as well, a "Photo Mode"
// row follows Achievements; A on it starts Photo Mode (runtime/kernel/photo_mode.h), and leaving
// Photo Mode (F9, Esc, Back + right stick) shows the paused menu again with the cursor on the row.
// tools/pause_photo_row.py builds the edits (pause_photo_row.inc) and explains each one; in short:
// 4. The menu sprite in the art movie (RebuildArt): the row's blood splat (menuFX10), its text
//    field (photo_txf, a copy of the Achievements row's one row lower), a script that sets its
//    text, and a new frame 'photo' with the row selected, made from bytes the sprite wastes on
//    long tag headers. The rebuilt sprite must hash to the generator's.
// 5. Constant pool entries 48, 51 and 245 (only ever traced) become createEmptyMovieClip, the
//    tooltip key and the row text.
// 6. Init, PC alive branch: m_FrameLabels[10] = 'photo', LabelsArray[10] = the tooltip key, and
//    an empty clip whose onEnterFrame runs ShowHideMenuOptions (the blood splats) and the hover
//    sound on arrival at the row, as the other row frames' scripts do, and keeps the row's text.
//    The code sits in four console branches the PC rows leave dead and in a trace. The bullseye
//    follows by itself (it goes to m_mcMenu[label + '_txf']).
// 7. BloodSplatAnimate's loop runs to menuFX10 (`Push r2, 8` -> 11). HandleKeyDown: Up from
//    Resume and Down from Achievements go to the row (focus 10), Up and Down from it to
//    Achievements and Resume; A on it calls Global.PlaySound(tooltip key), which the hook below
//    answers by starting Photo Mode (Global.Exit, the Achievements row's call, passes no
//    arguments through its ActionScript wrapper, so it cannot tell the rows apart).
// Each piece is found by its first 32 bytes and edited only when it hashes to the owner's copy;
// a piece is edited only after the ones before it, so a partial match never makes the row
// reachable without its code.

#include "menu_patches.h"

#include "achievement_list.h"
#include "log.h"
#include "photo_mode.h"
#include "port_config.h"

#include <ppc_recomp_shared.h>

#include <atomic>
#include <cstring>
#include <iterator>
#include <vector>

extern "C" void __imp__sub_822F2F40(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_822F3AB0(PPCContext& ctx, uint8_t* base);

namespace
{
    bool Enabled()
    {
        static const bool on = Port::Config::Get().achievements_in_pause_menu;
        return on;
    }

    // 1. CPauseMenu.Init, from its DefineFunction2 to the end of the platform branches.
    constexpr uint32_t kInitLength = 0x3F8;
    constexpr uint64_t kInitHash = 0x6EF9F93A28A60205ull;
    constexpr uint8_t kInitAnchor[24] = {0x8E, 0x08, 0x00, 0x00, 0x00, 0x00, 0x04, 0x69, 0x00, 0x9F, 0x05, 0x96,
                                         0x01, 0x00, 0x03, 0x87, 0x01, 0x00, 0x03, 0x17, 0x96, 0x0D, 0x00, 0x06};
    constexpr uint32_t kPlatformTests[4] = {0x6E, 0x156, 0x256, 0x32C};
    constexpr uint8_t kPushOne[8] = {0x96, 0x05, 0x00, 0x07, 0x01, 0x00, 0x00, 0x00};

    // 2. The row text and the tooltip key.
    constexpr char kRowText[] = "kerning=\"1\"><b>#IDS_EXIT</b>";
    constexpr char kRowPrefix[] = "<p align=\"left\"><font face=\"MiramonteProBold\" size=\"27\" color=\"#";
    constexpr char kTooltip[] = "#IDS_EXIT_TOOLTIP\0#IDS_FIGHTCLUB_MENU_TOOLTIP";

    // 4-7. The Photo Mode row.
    struct Edit
    {
        uint32_t offset;
        const uint8_t* data;
        uint32_t length;
    };
    struct Piece
    {
        const char* name;
        uint8_t anchor[32];
        uint32_t length;
        uint64_t hash;
        const Edit* edits;
        uint32_t count;
    };
#include "pause_photo_row.inc"
    constexpr const Piece* kPhotoPieces[] = {&kArt, &kPool, &kInit, &kSplat, &kKeys};
    std::atomic<uint32_t> g_photo_done{0}; // pieces edited, in order

    bool PhotoRowEnabled()
    {
        static const bool on = Port::Config::Get().photo_mode;
        return on;
    }

    std::atomic<bool> g_init_done{false};
    std::atomic<uint32_t> g_rows_done{0}, g_tooltips_done{0};

    uint64_t Fnv1a(const uint8_t* data, size_t length)
    {
        uint64_t h = 0xCBF29CE484222325ull;
        for (size_t i = 0; i < length; i++)
            h = (h ^ data[i]) * 0x100000001B3ull;
        return h;
    }

    // The art piece, the menu sprite from its DefineSprite tag through its last frame (hashed
    // already). Tags written with the long header for a short body get the short one, and the
    // bytes that frees take the port's tags (tools/pause_photo_row.py, art_new_tags): the row's
    // splat after frame 1's exit_txf, its colour reset, the row's text field and a text script
    // after frame 4's exit_txf, a new frame 'photo' after
    // frame 9, and the removal of the field and splat after frame 10's removal of the bullseye.
    // The sprite counts one frame more; the piece keeps its length.
    bool RebuildArt(uint8_t* piece, uint32_t length)
    {
        constexpr uint8_t kSpriteHeader[10] = {0xFF, 0x09, 0xDD, 0x10, 0x00, 0x00, 0xA8, 0x01, 0x0C, 0x00};
        if (length < sizeof(kSpriteHeader) || std::memcmp(piece, kSpriteHeader, sizeof(kSpriteHeader)) != 0)
            return false;
        struct Tag
        {
            uint32_t frame, code, body, body_length, raw, raw_length;
        };
        std::vector<Tag> tags;
        uint32_t frame = 0;
        for (uint32_t p = sizeof(kSpriteHeader); p < length;)
        {
            if (length - p < 2)
                return false;
            const uint32_t h = piece[p] | (piece[p + 1] << 8);
            uint32_t code = h >> 6, body_length = h & 0x3F, q = p + 2;
            if (body_length == 0x3F)
            {
                if (length - q < 4)
                    return false;
                body_length = piece[q] | (piece[q + 1] << 8) | (piece[q + 2] << 16) | (uint32_t(piece[q + 3]) << 24);
                q += 4;
            }
            if (body_length > length - q)
                return false;
            tags.push_back({frame, code, q, body_length, p, q + body_length - p});
            frame += code == 1;
            p = q + body_length;
        }
        const Tag* exit1 = nullptr;
        const Tag* exit_tag = nullptr;
        const Tag* show9 = nullptr;
        const Tag* remove_tag = nullptr;
        for (const Tag& tag : tags)
        {
            const bool exit = tag.code == 26 && tag.body_length >= 9 &&
                              std::memcmp(piece + tag.body + tag.body_length - 9, "exit_txf", 9) == 0;
            if (exit && tag.frame == 1)
                exit1 = &tag;
            if (exit && tag.frame == 4)
                exit_tag = &tag;
            if (tag.frame == 9 && tag.code == 1)
                show9 = &tag;
            if (tag.frame == 10 && tag.code == 28 && tag.body_length == 2 && piece[tag.body] == 163 && piece[tag.body + 1] == 0)
                remove_tag = &tag;
        }
        if (frame != 12 || exit1 == nullptr || exit_tag == nullptr || show9 == nullptr || remove_tag == nullptr)
            return false;
        std::vector<uint8_t> out(piece, piece + sizeof(kSpriteHeader));
        out[8] = 13; // one frame more
        out.reserve(length);
        int32_t need = int32_t(sizeof(kArtFrame1Tags) + sizeof(kArtFrame4Tags) + sizeof(kArtPhotoFrame) + sizeof(kArtFrame10Tags));
        for (const Tag& tag : tags)
        {
            if (tag.raw_length == tag.body_length + 6 && tag.body_length < 0x3F && need > 0)
            {
                const uint16_t h = uint16_t((tag.code << 6) | tag.body_length);
                out.push_back(uint8_t(h));
                out.push_back(uint8_t(h >> 8));
                out.insert(out.end(), piece + tag.body, piece + tag.body + tag.body_length);
                need -= 4;
            }
            else
                out.insert(out.end(), piece + tag.raw, piece + tag.raw + tag.raw_length);
            if (&tag == exit1)
                out.insert(out.end(), std::begin(kArtFrame1Tags), std::end(kArtFrame1Tags));
            if (&tag == exit_tag)
                out.insert(out.end(), std::begin(kArtFrame4Tags), std::end(kArtFrame4Tags));
            if (&tag == show9)
                out.insert(out.end(), std::begin(kArtPhotoFrame), std::end(kArtPhotoFrame));
            if (&tag == remove_tag)
                out.insert(out.end(), std::begin(kArtFrame10Tags), std::end(kArtFrame10Tags));
        }
        if (need != 0 || out.size() != length || Fnv1a(out.data(), out.size()) != kArtRebuiltHash)
            return false;
        std::memcpy(piece, out.data(), length);
        return true;
    }

    // The next Photo Mode piece(s), if this chunk holds them (after PatchInit's edit).
    void PatchPhotoRow(uint8_t* data, uint32_t length)
    {
        while (g_photo_done < std::size(kPhotoPieces))
        {
            if (g_photo_done > 0 && !g_init_done.load())
                return; // the code pieces follow the Achievements row's Init edit
            const Piece& piece = *kPhotoPieces[g_photo_done];
            bool found = false;
            for (uint32_t i = 0; i + piece.length <= length; i++)
            {
                if (data[i] != piece.anchor[0] || std::memcmp(data + i, piece.anchor, sizeof(piece.anchor)) != 0)
                    continue;
                found = true;
                if (Fnv1a(data + i, piece.length) != piece.hash)
                {
                    LOG_PATCH(WARN, "Pause menu: the %s piece differs from the known copy; no Photo Mode row", piece.name);
                    g_photo_done = 100; // stop
                    return;
                }
                if (&piece == &kArt && !RebuildArt(data + i, piece.length))
                {
                    LOG_PATCH(WARN, "Pause menu: the art piece could not be rebuilt; no Photo Mode row");
                    g_photo_done = 100;
                    return;
                }
                for (uint32_t e = 0; e < piece.count; e++)
                    std::memcpy(data + i + piece.edits[e].offset, piece.edits[e].data, piece.edits[e].length);
                LOG_PATCH(INFO, "Pause menu: Photo Mode row, %s edited (%u change(s))", piece.name, piece.count);
                g_photo_done++;
                break;
            }
            if (!found)
                return;
        }
    }

    bool PatchInit(uint8_t* data, uint32_t length)
    {
        for (uint32_t i = 0; i + kInitLength <= length; i++)
        {
            if (data[i] != kInitAnchor[0] || std::memcmp(data + i, kInitAnchor, sizeof(kInitAnchor)) != 0)
                continue;
            uint8_t* init = data + i;
            if (Fnv1a(init, kInitLength) != kInitHash)
            {
                LOG_PATCH(WARN, "Pause menu: CPauseMenu.Init found but its code differs from the known copy; no Achievements row");
                return true;
            }
            for (uint32_t at : kPlatformTests)
                init[at + 4] = 2; // Push 1 -> Push 2 (the Xbox 360)
            LOG_PATCH(INFO, "Pause menu: CPauseMenu.Init takes the PC rows (4 platform tests)");
            return true;
        }
        return false;
    }

    void PatchRows(uint8_t* data, uint32_t length)
    {
        const uint32_t text = sizeof(kRowText) - 1, prefix = sizeof(kRowPrefix) - 1;
        for (uint32_t i = prefix; i + text <= length; i++)
        {
            if (data[i] != 'k' || std::memcmp(data + i, kRowText, text) != 0)
                continue;
            // The field's HTML from its start: the 27-point left-aligned row style.
            const uint8_t* p = data + i;
            const uint8_t* start = nullptr;
            for (uint32_t back = 0; back < 120 && p - back > data + prefix; back++)
                if (std::memcmp(p - back - prefix, kRowPrefix, prefix) == 0)
                {
                    start = p - back - prefix;
                    break;
                }
            if (start == nullptr)
                continue;
            std::memcpy(data + i + sizeof("kerning=\"1\"><b>") - 1, "#IDS_ACHV", 9); // "#IDS_EXIT" -> "#IDS_ACHV"
            g_rows_done++;
        }
        const uint32_t tip = sizeof(kTooltip) - 1;
        for (uint32_t i = 0; i + tip <= length; i++)
            if (data[i] == '#' && std::memcmp(data + i, kTooltip, tip) == 0)
            {
                std::memcpy(data + i, "#IDS_ACHV_TOOLTIP", 17);
                g_tooltips_done++;
            }
    }
}

namespace MenuPatches
{
    void PauseMenuChunk(uint8_t* data, uint32_t length)
    {
        if (!Enabled())
            return;
        const uint32_t rows = g_rows_done, tips = g_tooltips_done;
        if (!g_init_done.load() && PatchInit(data, length))
            g_init_done = true;
        if (PhotoRowEnabled())
            PatchPhotoRow(data, length); // after PatchInit: Init's piece is hashed with its edit made
        PatchRows(data, length);
        if (g_rows_done != rows || g_tooltips_done != tips)
            LOG_PATCH(INFO, "Pause menu: Achievements row text in %u field(s), tooltip in %u place(s) so far",
                      g_rows_done.load(), g_tooltips_done.load());
    }

    const char* PauseMenuKey(const uint8_t* key)
    {
        if (!Enabled() || !g_init_done.load())
            return nullptr;
        if (std::memcmp(key, "#IDS_ACHV", 10) == 0) // with the terminator
            return "#IDS_ACHIEVEMENTS";
        if (std::memcmp(key, "#IDS_ACHV_TOOLTIP", 18) == 0)
            return "#IDS_ACHIEVEMENTS_TOOLTIP";
        return nullptr;
    }

    const char* PauseMenuText(const uint8_t* key)
    {
        if (g_photo_done.load() != std::size(kPhotoPieces) || std::memcmp(key, kPhotoTooltipKey, sizeof(kPhotoTooltipKey)) != 0)
            return nullptr;
        return "Look around the paused scene with a free camera.";
    }
}

// Global.Exit: the PC row's action (see the header).
PPC_FUNC(sub_822F2F40)
{
    if (!Enabled() || !g_init_done.load())
    {
        __imp__sub_822F2F40(ctx, base);
        return;
    }
    static std::atomic<uint32_t> opened{0};
    if (opened++ < 4)
        LOG_PATCH(INFO, "Pause menu: Achievements chosen; opening the achievement list");
    if (!Port::AchievementList::IsOpen())
        Port::AchievementList::RequestToggle();
}

// Global.PlaySound (sub_822F3AB0, registered by sub_822F3CB0 with the name "Global.PlaySound"):
// r5 the arguments, r6 their count; a string argument is type 4 with its text at +8:
//     cmplwi cr6,r6,1 / blt / ... / lwz r11,0(r30) [r30 = r5] / cmpwi cr6,r11,4 / ... / lwz r4,8(r30)
// The Photo Mode row's A calls it with the row's tooltip key (see the header, 7): that starts
// Photo Mode instead of playing a sound.
PPC_FUNC(sub_822F3AB0)
{
    const uint32_t args = ctx.r5.u32;
    // The menus' mouse routine reports a menu with a marker (patches/menu_mouse.cpp).
    if (ctx.r6.u32 >= 1 && args != 0 && PPC_LOAD_U32(args) == 4 && MenuPatches::MenuMouseMarker(PPC_LOAD_U32(args + 8), base))
        return;
    if (ctx.r6.u32 >= 1 && args != 0 && g_photo_done.load() == std::size(kPhotoPieces) && PPC_LOAD_U32(args) == 4)
    {
        const uint32_t text = PPC_LOAD_U32(args + 8);
        bool mark = text != 0;
        for (uint32_t i = 0; mark && i < sizeof(kPhotoTooltipKey); i++)
            mark = PPC_LOAD_U8(text + i) == uint8_t(kPhotoTooltipKey[i]);
        if (mark)
        {
            static std::atomic<uint32_t> chosen{0};
            if (chosen++ < 4)
                LOG_PATCH(INFO, "Pause menu: Photo Mode chosen");
            if (!Port::Photo::Active())
                Port::Photo::RequestToggle();
            return;
        }
    }
    __imp__sub_822F3AB0(ctx, base);
}
