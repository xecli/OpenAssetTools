/*
This makes sure that the parent word of menu items is kept, as a few stock zones store a stale value there.

- The menu `test_popup` has one item with the parent word 509c0d63 and one whose parent is the menu
- After the zone is loaded again, the first item keeps its word and the second one holds zero
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <memory>
#include <string>

using namespace IW5Xenon;

namespace
{
    TEST_CASE("IW5 Xenon keeps the parent word of menu items", "[iw5][xbox][system]")
    {
        const std::string name = "MenuItemParentWordIW5Xenon";
        const auto zonePath = (oat::paths::GetTempDirectory(name) / (name + ".ff")).string();
        {
            Zone zone(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            auto* menu = zone.Memory().Alloc<IW5::menuDef_t>();
            menu->window.name = "test_popup";
            menu->itemCount = 2;
            menu->items = zone.Memory().Alloc<IW5::itemDef_s*>(2u);
            menu->items[0] = zone.Memory().Alloc<IW5::itemDef_s>();
            menu_item_parent::SetStoredWord(*menu->items[0], 0x509C0D63u);
            menu->items[1] = zone.Memory().Alloc<IW5::itemDef_s>();
            menu->items[1]->parent = menu;
            zone.m_pools.AddAsset<AssetMenu>(std::make_unique<XAssetInfo<IW5::menuDef_t>>(ASSET_TYPE_MENU, menu->window.name, menu));

            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }

        const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        const auto* menu = (*loaded)->m_pools.GetAsset<AssetMenu>("test_popup");
        REQUIRE(menu);
        REQUIRE(menu->Asset()->itemCount == 2);
        REQUIRE(menu->Asset()->items[0]);
        REQUIRE(menu->Asset()->items[1]);
        CHECK(menu_item_parent::StoredWord(*menu->Asset()->items[0], *menu->Asset()) == 0x509C0D63u);
        CHECK(menu_item_parent::StoredWord(*menu->Asset()->items[1], *menu->Asset()) == 0u);
    }
} // namespace
