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

#include "menu_patches.h"

#include "achievement_list.h"
#include "log.h"
#include "port_config.h"

#include <ppc_recomp_shared.h>

#include <atomic>
#include <cstring>

extern "C" void __imp__sub_822F2F40(PPCContext& ctx, uint8_t* base);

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

    std::atomic<bool> g_init_done{false};
    std::atomic<uint32_t> g_rows_done{0}, g_tooltips_done{0};

    uint64_t Fnv1a(const uint8_t* data, size_t length)
    {
        uint64_t h = 0xCBF29CE484222325ull;
        for (size_t i = 0; i < length; i++)
            h = (h ^ data[i]) * 0x100000001B3ull;
        return h;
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
