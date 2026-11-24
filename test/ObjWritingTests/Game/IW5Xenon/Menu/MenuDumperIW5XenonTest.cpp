#include "Game/IW5Xenon/Menu/MenuDumperIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <memory>
#include <string>

using namespace IW5Xenon;

namespace
{
    IW5::menuDef_t* GivenMenu(Zone& zone, const char* name)
    {
        auto* menu = zone.Memory().Alloc<IW5::menuDef_t>();
        menu->window.name = name;
        menu->data = zone.Memory().Alloc<IW5::menuData_t>();
        menu->itemCount = 2;
        menu->items = zone.Memory().Alloc<IW5::itemDef_s*>(2u);
        for (auto i = 0u; i < 2u; i++)
        {
            menu->items[i] = zone.Memory().Alloc<IW5::itemDef_s>();
            menu->items[i]->window.name = "item";
        }
        zone.m_pools.AddAsset(ASSET_TYPE_MENU, name, menu, {}, {}, {});
        return menu;
    }
} // namespace

TEST_CASE("MenuDumperIW5Xenon: Names the parent words of the items of a menu that holds one", "[iw5xenon][menu][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

    auto* popup = GivenMenu(zone, "test_popup");
    menu_item_parent::SetStoredWord(*popup->items[1], 0x509C0D63u);
    GivenMenu(zone, "test_plain");

    menu::MenuDumperIW5Xenon dumper;
    dumper.Dump(context);

    const auto* file = mockOutput.GetMockedFile("ui_mp/item_parents/test_popup.json");
    REQUIRE(file);
    CHECK(file->AsString().find(R"("words": [)") != std::string::npos);
    CHECK(file->AsString().find(R"("00000000",)") != std::string::npos);
    CHECK(file->AsString().find(R"("509c0d63")") != std::string::npos);

    CHECK(!mockOutput.GetMockedFile("ui_mp/item_parents/test_plain.json"));
}
