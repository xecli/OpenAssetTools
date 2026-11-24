/*
This makes sure that a menu list without menus keeps its array of menus, as the game's linker writes it.

- The menu list `ui/empty_menus.txt` has no menus and no array
- After the zone is loaded again, the list has an array of menus
*/

#include "Game/IW5Xenon/IW5Xenon.h"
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
    TEST_CASE("IW5 Xenon writes the array of a menu list without menus", "[iw5][xbox][system]")
    {
        const std::string name = "MenuListEmptyIW5Xenon";
        const auto zonePath = (oat::paths::GetTempDirectory(name) / (name + ".ff")).string();
        {
            Zone zone(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            auto* list = zone.Memory().Alloc<IW5::MenuList>();
            list->name = "ui/empty_menus.txt";
            list->menuCount = 0;
            list->menus = nullptr;
            zone.m_pools.AddAsset<AssetMenuList>(std::make_unique<XAssetInfo<IW5::MenuList>>(ASSET_TYPE_MENULIST, list->name, list));

            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }

        const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        const auto* info = (*loaded)->m_pools.GetAsset<AssetMenuList>("ui/empty_menus.txt");
        REQUIRE(info);
        CHECK(info->Asset()->menuCount == 0);
        CHECK(info->Asset()->menus != nullptr);
    }
} // namespace
