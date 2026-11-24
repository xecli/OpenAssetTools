#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Menu/MenuListDumperIW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <string>

using namespace IW5Xenon;

TEST_CASE("MenuListDumperIW5Xenon: Names the static dvars and strings of the supporting data in their order", "[iw5xenon][menu][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

    auto* data = zone.Memory().Alloc<IW5::ExpressionSupportingData>();
    data->staticDvarList.numStaticDvars = 2;
    data->staticDvarList.staticDvars = zone.Memory().Alloc<IW5::StaticDvar*>(2u);
    for (auto i = 0u; i < 2u; i++)
        data->staticDvarList.staticDvars[i] = zone.Memory().Alloc<IW5::StaticDvar>();
    data->staticDvarList.staticDvars[0]->dvarName = zone.Memory().Dup("so_survival");
    data->staticDvarList.staticDvars[1]->dvarName = zone.Memory().Dup("mapname");
    data->uiStrings.totalStrings = 1;
    data->uiStrings.strings = zone.Memory().Alloc<const char*>(1u);
    data->uiStrings.strings[0] = "@MENU_YES";

    auto* menu = zone.Memory().Alloc<IW5::menuDef_t>();
    menu->window.name = "summary";
    menu->data = zone.Memory().Alloc<IW5::menuData_t>();
    menu->data->expressionData = data;
    zone.m_pools.AddAsset(ASSET_TYPE_MENU, "summary", menu, {}, {}, {});

    menu::MenuListDumperIW5Xenon dumper;
    dumper.Dump(context);

    const auto* file = mockOutput.GetMockedFile("ui_mp/supporting_data.json");
    REQUIRE(file);
    const auto text = file->AsString();
    const auto survival = text.find("\"so_survival\"");
    const auto mapName = text.find("\"mapname\"");
    REQUIRE(survival != std::string::npos);
    REQUIRE(mapName != std::string::npos);
    CHECK(survival < mapName);
    CHECK(text.find("\"@MENU_YES\"") != std::string::npos);
}
