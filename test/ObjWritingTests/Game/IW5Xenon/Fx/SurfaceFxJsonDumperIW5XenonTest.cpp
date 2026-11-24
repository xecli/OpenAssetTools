#include "Game/IW5Xenon/Fx/SurfaceFxJsonDumperIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>
#include <string>

using namespace IW5Xenon;

TEST_CASE("SurfaceFxJsonDumperIW5Xenon: Dumps the six entries of a surface table by surface name", "[iw5xenon][fx][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    auto* dust = zone.Memory().Alloc<FxEffectDef>();
    dust->name = ",impacts/footstep_dust";
    auto* table = zone.Memory().Alloc<SurfaceFxTable>();
    table->name = "";
    table->table = zone.Memory().Alloc<SurfaceFxEntry>(6);
    table->table[0].surfaceEffect[IW5::SURF_TYPE_DIRT] = dust;
    table->table[5].surfaceEffect[IW5::SURF_TYPE_SLUSH] = dust;
    zone.m_pools.AddAsset<AssetSurfaceFx>(std::make_unique<XAssetInfo<SurfaceFxTable>>(ASSET_TYPE_SURFACE_FX, "", table));

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);
    surface_fx::JsonDumperIW5Xenon dumper;
    dumper.Dump(context);

    const auto* file = mockOutput.GetMockedFile("surfacefx/.json");
    REQUIRE(file);
    const auto j = nlohmann::json::parse(file->AsString());
    CHECK(j["_type"] == "surfacefx");
    CHECK(j["table"] == nlohmann::json::parse(R"([{"dirt": "impacts/footstep_dust"}, {}, {}, {}, {}, {"slush": "impacts/footstep_dust"}])"));
}
