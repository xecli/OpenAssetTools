#include "Game/IW5Xenon/Fx/ImpactFxJsonDumperIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>
#include <string>

using namespace IW5Xenon;

TEST_CASE("ImpactFxJsonDumperIW5Xenon: Dumps the effects of an impact table by impact type, surface and flesh name", "[iw5xenon][fx][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    auto* concrete = zone.Memory().Alloc<FxEffectDef>();
    concrete->name = ",impacts/small_concrete";
    auto* table = zone.Memory().Alloc<FxImpactTable>();
    table->name = "default";
    table->table = zone.Memory().Alloc<FxImpactEntry>(15);
    table->table[2].nonflesh[IW5::SURF_TYPE_RIOT_SHIELD] = concrete;
    table->table[2].flesh[IW5::FX_FLESHTYPE_BODY_NONFATAL] = concrete;
    table->table[12].nonflesh[IW5::SURF_TYPE_BARK] = concrete;
    zone.m_pools.AddAsset<AssetImpactFx>(std::make_unique<XAssetInfo<FxImpactTable>>(ASSET_TYPE_IMPACT_FX, "default", table));

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);
    impact_fx::JsonDumperIW5Xenon dumper;
    dumper.Dump(context);

    const auto* file = mockOutput.GetMockedFile("impactfx/default.json");
    REQUIRE(file);
    const auto j = nlohmann::json::parse(file->AsString());
    CHECK(j["_type"] == "impactfx");
    CHECK(j["table"] == nlohmann::json::parse(R"({
        "bullet_large": {"nonflesh": {"riot_shield": "impacts/small_concrete"}, "flesh": {"body_nonfatal": "impacts/small_concrete"}},
        "12": {"nonflesh": {"bark": "impacts/small_concrete"}}
    })"));
}
