#pragma once

// The menus of an IW5 Xbox 360 zone share one expression supporting data: the static dvars and the strings of their
// statements, in the order the game's menu compiler met them. Compiling the dumped menu source meets them in another
// order for a few menu lists (the end-of-game menus of so_deltacamp), so the dump names both lists in a file of the zone,
// and the menu list loader registers them in that order before it compiles a menu. The file also gives the number of
// function slots (optional): stock menu lists can end with empty slots, which no dumped function names.
namespace IW5Xenon::menu_supporting_data
{
    inline constexpr auto FILE_NAME = "ui_mp/supporting_data.json";
} // namespace IW5Xenon::menu_supporting_data
