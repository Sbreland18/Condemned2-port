// PC Settings in the game's Options menu (docs/phase4-modernization.md, milestone 8b): with
// graphics.ini PcSettingsInOptions = on (the default), the Options menu's "Device" row, which
// on an Xbox 360 chooses the storage device, reads "PC Settings" and opens the port's settings
// page (runtime/kernel/pc_settings.h). Off: the original row. No game file is changed.
//
// 1. The row. The Options menu (Scaleform movie in interface\common.bndl; its root options
//    class Init) builds `m_menuFrameLabels = new Array("device", "controls", "video", "audio")`
//    on every platform but the PS3. Its HandleKeyDown, A on the "device" row:
//        Push 0.0, r1, "m_RootObject"; GetMember; Push "objMonolithMulti"; GetMember;
//        Push "IsConnectedOnline"; CallMethod; Push True; Equals2; Not; If -> ...;
//        Push 0.0, r1, "StartDeviceSelectionMenu"; CallMethod
//    and StartDeviceSelectionMenu calls `m_RootObject.objMonolithGlobal.PromptDeviceSelection()`,
//    the native "Global.PromptDeviceSelection". sub_822F3CB0 registers it in the Global table
//    (12-byte entries: name, handler, argument count):
//        822F3E84  lis r31,-32255 / addi r31,r31,21624      ; 0x82015478 "Global.PromptDeviceSelection"
//        822F3EB8  lis r29,-32209                             ; 0x822F0000
//        822F3FF0  addi r11,r29,13640 / stw r31,288(r3) / stw r11,292(r3)   ; handler 0x822F3548
//    sub_822F3548 asks the game's profile object for the signed-in user and calls the device
//    selector (bl 0x82357070 with that user and 1):
//        822F3558  lis r31,-32109 / lwz r11,17332(r31) / addi r3,r11,604 / bl 0x822dda88
//        822F3580  lis r11,-32108 / lbz r4,313(r3) / li r5,1 / lwz r3,-28696(r11) / bl 0x82357070
//    No other ActionScript calls it: in common.bndl the name appears only in the options class's
//    constant pool, which three movies carry, so the hook opens PC Settings instead.
//    In game the row is hidden: Init takes the PS3's three rows when `m_Platform == 3` or
//    `player != undefined` (a level is loaded):
//        Push r1, "m_Platform"; GetMember; Push 3; Equals2; PushDuplicate; If -> A;
//        Pop; Push r2, "player"; GetMember; Push undefined; Equals2; Not;
//     A: Not; If -> four_rows
//        (three rows: mainOptionsMenuPS3_MC, "controls", "video", "audio")
//    The edit turns `A: Not; If` (12 9D 02 00 35 00) into `A: Pop; Jump` (17 99 02 00 35 00):
//    same size, the test's value dropped on both paths, and the four rows (mainOptionsMenu_MC,
//    "device", "controls", "video", "audio") always taken. It is made where the archive reader
//    hands out a decompressed chunk (sub_82214CD8, patches/multiplayer_menu.cpp), only where the
//    whole 43-byte test (kRowTest) is found as in the owner's copy: three places in
//    interface\common.bndl, the options class in the options, pause and main-menu movies.
// 2. The label. The row's two text fields (normal and highlighted) hold "#IDS_Device" and its
//    tooltip is "#IDS_Device_TOOLTIP"; no other movie uses either key. The movie text
//    translator (sub_821C3C58, patches/multiplayer_menu.cpp) answers them with "PC Settings" and
//    a tooltip, in English (the game's string table has no such text).

#include "log.h"
#include "menu_patches.h"
#include "pc_settings.h"
#include "port_config.h"

#include <ppc_recomp_shared.h>

#include <atomic>
#include <cstring>

extern "C" void __imp__sub_822F3548(PPCContext& ctx, uint8_t* base);

namespace
{
    bool Enabled()
    {
        static const bool on = Port::Config::Get().pc_settings_in_options;
        return on;
    }
}

namespace
{
    // Init's platform test, from `Push r1, "m_Platform"` to the If (see the header); kEditAt is
    // the second Not.
    constexpr uint8_t kRowTest[43] = {0x96, 0x05, 0x00, 0x07, 0x03, 0x00, 0x00, 0x00, 0x49, 0x4C, 0x9D, 0x02, 0x00, 0x0F, 0x00,
                                      0x17, 0x96, 0x04, 0x00, 0x04, 0x02, 0x08, 0x16, 0x4E, 0x96, 0x01, 0x00, 0x03, 0x49, 0x12,
                                      0x12, 0x9D, 0x02, 0x00, 0x35, 0x00, 0x96, 0x08, 0x00, 0x04, 0x01, 0x08, 0x1C};
    constexpr size_t kEditAt = 30;
    std::atomic<int> g_rows_edited{0};
}

namespace MenuPatches
{
    void PcSettingsChunk(uint8_t* data, uint32_t length)
    {
        if (!Enabled() || length < sizeof(kRowTest))
            return;
        for (uint32_t i = 0; i + sizeof(kRowTest) <= length; i++)
        {
            if (data[i] != kRowTest[0] || std::memcmp(data + i, kRowTest, sizeof(kRowTest)) != 0)
                continue;
            data[i + kEditAt] = 0x17;     // Pop
            data[i + kEditAt + 1] = 0x99; // Jump
            const int n = ++g_rows_edited;
            if (n <= 3)
                LOG_PATCH(INFO, "PC Settings: the Options menu keeps its PC Settings row in game (%d place(s) so far)", n);
        }
    }

    const char* PcSettingsText(const uint8_t* key)
    {
        if (!Enabled())
            return nullptr;
        const char* k = reinterpret_cast<const char*>(key);
        const char* text = nullptr;
        if (std::strcmp(k, "#IDS_Device") == 0)
            text = "PC Settings";
        else if (std::strcmp(k, "#IDS_Device_TOOLTIP") == 0)
            text = "Display, graphics, effects, audio, controls and achievements.";
        if (text != nullptr)
        {
            static std::atomic<bool> logged{false};
            if (!logged.exchange(true))
                LOG_PATCH(INFO, "PC Settings: the Options menu's Device row reads \"PC Settings\"");
        }
        return text;
    }
}

// Global.PromptDeviceSelection (see the header).
PPC_FUNC(sub_822F3548)
{
    if (!Enabled())
    {
        __imp__sub_822F3548(ctx, base);
        return;
    }
    static std::atomic<int> logged{0};
    if (logged.fetch_add(1) < 4)
        LOG_PATCH(INFO, "PC Settings: chosen in the Options menu; opening the page");
    Port::PcSettings::RequestOpen();
}
