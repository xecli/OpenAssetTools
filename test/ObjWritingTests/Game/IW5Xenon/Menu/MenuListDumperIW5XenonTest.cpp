#include "Game/IW5Xenon/Menu/MenuListDumperIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"

#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace
{
    void GivenMenuList(Zone& zone, const char* name)
    {
        auto* menuList = zone.Memory().Alloc<IW5::MenuList>();
        menuList->name = name;
        zone.m_pools.AddAsset<AssetMenuList>(std::make_unique<XAssetInfo<IW5::MenuList>>(ASSET_TYPE_MENULIST, name, menuList));
    }

    std::vector<std::string> NamingOrder(const Zone& zone)
    {
        std::vector<std::string> names;
        for (const auto* menuList : menu::MenuListsInNamingOrder(zone))
            names.emplace_back(menuList->name);
        return names;
    }
} // namespace

TEST_CASE("MenuListDumperIW5Xenon: Menu lists name menu files in the same order whatever the order of the zone", "[iw5xenon][menu][dumper]")
{
    // A zone linked again from its dump lists each menu list before its menus, so its menu lists are in another order.
    Zone stockZone("StockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenMenuList(stockZone, "ui_mp/ingame.txt");
    GivenMenuList(stockZone, "ui_mp/scriptmenus/splash.menu");
    GivenMenuList(stockZone, "ui_mp/hud.txt");

    Zone relinkedZone("RelinkedZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenMenuList(relinkedZone, "ui_mp/hud.txt");
    GivenMenuList(relinkedZone, "ui_mp/scriptmenus/splash.menu");
    GivenMenuList(relinkedZone, "ui_mp/ingame.txt");

    // A menu file that is a menu list itself comes first, then the lists by name.
    const std::vector<std::string> expected{"ui_mp/scriptmenus/splash.menu", "ui_mp/hud.txt", "ui_mp/ingame.txt"};
    CHECK(NamingOrder(stockZone) == expected);
    CHECK(NamingOrder(relinkedZone) == expected);
}
