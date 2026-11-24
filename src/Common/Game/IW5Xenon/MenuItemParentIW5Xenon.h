#pragma once

#include "Game/IW5/IW5.h"

#include <cstdint>
#include <format>
#include <string>

// Menu items of IW5 Xbox 360 zones keep a 32-bit word in their parent field (item record +308): zero in most zones, a
// stale value of the game's linker in a few (the items of one menu of mp_park, for example). The IW5 structures the menus
// are kept in hold that word in the item's parent pointer while it is not the item's own menu; an item whose parent is its
// menu (as the menu compiler sets it) is written with a zero word. A dumped menu with such a word names the words of its
// items in a file of its own, which the menu list loader applies to the menu compiled from the menu source.
namespace IW5Xenon::menu_item_parent
{
    [[nodiscard]] inline std::string GetFileNameForMenu(const std::string& menuName)
    {
        return std::format("ui_mp/item_parents/{}.json", menuName);
    }

    [[nodiscard]] inline std::uint32_t StoredWord(const IW5::itemDef_s& item, const IW5::menuDef_t& menu)
    {
        if (item.parent == &menu)
            return 0u;

        return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(item.parent));
    }

    inline void SetStoredWord(IW5::itemDef_s& item, const std::uint32_t word)
    {
        item.parent = reinterpret_cast<IW5::menuDef_t*>(static_cast<std::uintptr_t>(word));
    }
} // namespace IW5Xenon::menu_item_parent
