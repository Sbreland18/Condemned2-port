#pragma once
// In-memory edits to the game's Scaleform menus, shared by the hooks in multiplayer_menu.cpp
// (the archive reader sub_82214CD8 and the movie text translator sub_821C3C58, which can each
// be hooked once): every menu patch gets each decompressed chunk and each text key.

#include <cstdint>

namespace MenuPatches
{
    // Pause menu (patches/pause_menu.cpp): edit a decompressed archive chunk in place.
    void PauseMenuChunk(uint8_t* data, uint32_t length);
    // Pause menu: the game's text key to translate instead of `key` (a guest string), or nullptr.
    const char* PauseMenuKey(const uint8_t* key);
    // The translator's text for the pause menu's own keys (the Photo Mode row's tooltip), or null.
    const char* PauseMenuText(const uint8_t* key);
    // patches/pc_settings_menu.cpp: the text for a movie text key the PC Settings row replaces
    // ("#IDS_Device", "#IDS_Device_TOOLTIP"), or nullptr.
    const char* PcSettingsText(const uint8_t* key);
    // patches/pc_settings_menu.cpp: keep the Options menu's PC Settings row in game.
    void PcSettingsChunk(uint8_t* data, uint32_t length);
    // patches/menu_mouse.cpp: add the mouse routine to the menus' code movies.
    void MenuMouseChunk(uint8_t* data, uint32_t length);
    // patches/menu_mouse.cpp: a Global.PlaySound argument (a guest string) that is the menus'
    // routine reporting a menu (then not a sound): true when it was.
    bool MenuMouseMarker(uint32_t text, uint8_t* base);
    // patches/mods_archive.cpp: the game opened its string table database_string\<folder>\
    // Yeti.strdb (folder "English", "French", "Italian" or "Spanish"; "" for the table without a
    // language folder). The multiplayer menu's " (offline)" label follows that language.
    void SetStringLanguage(const char* folder);
}
