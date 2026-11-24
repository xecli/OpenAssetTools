#include "Game/IW5Xenon/Fx/LoaderSurfaceFxIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <string>

using namespace IW5Xenon;

TEST_CASE("LoaderSurfaceFxIW5Xenon: Creates a surface effect table, the unnamed one included", "[iw5xenon][fx][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    auto* effect = zone.Memory().Alloc<FxEffectDef>();
    effect->name = "impacts/footstep_dust";
    zone.m_pools.AddAsset<AssetFx>(std::make_unique<XAssetInfo<FxEffectDef>>(ASSET_TYPE_FX, effect->name, effect));

    MockSearchPath searchPath;
    searchPath.AddFileData("surfacefx/.json", R"({"_type": "surfacefx", "_version": 1,
        "table": [{"dirt": "impacts/footstep_dust"}, {}, {}, {}, {}, {"slush": "impacts/footstep_dust"}]})");
    searchPath.AddFileData("surfacefx/short.json", R"({"_type": "surfacefx", "_version": 1, "table": [{}]})");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = surface_fx::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    REQUIRE(loader->CreateAsset("", context).HasBeenSuccessful());
    const auto* table = static_cast<const SurfaceFxTable*>(zone.m_pools.GetAsset(ASSET_TYPE_SURFACE_FX, "")->m_ptr);
    REQUIRE(table->table);
    CHECK(table->table[0].surfaceEffect[IW5::SURF_TYPE_DIRT] == effect);
    CHECK(table->table[0].surfaceEffect[IW5::SURF_TYPE_DEFAULT] == nullptr);
    CHECK(table->table[5].surfaceEffect[IW5::SURF_TYPE_SLUSH] == effect);

    CHECK(loader->CreateAsset("short", context).HasFailed());
}
