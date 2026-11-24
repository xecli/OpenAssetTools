#include "Game/IW5Xenon/Fx/LoaderImpactFxIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <string>

using namespace IW5Xenon;

namespace
{
    FxEffectDef* GivenEffect(Zone& zone, const std::string& name)
    {
        auto* effect = zone.Memory().Alloc<FxEffectDef>();
        effect->name = zone.Memory().Dup(name.c_str());
        zone.m_pools.AddAsset<AssetFx>(std::make_unique<XAssetInfo<FxEffectDef>>(ASSET_TYPE_FX, name, effect));
        return effect;
    }
} // namespace

TEST_CASE("LoaderImpactFxIW5Xenon: Creates an impact table from impact type, surface and flesh names", "[iw5xenon][fx][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    auto* concrete = GivenEffect(zone, "impacts/small_concrete");
    auto* flesh = GivenEffect(zone, "impacts/flesh_hit");

    MockSearchPath searchPath;
    searchPath.AddFileData("impactfx/default.json", R"({
        "_type": "impactfx", "_version": 1,
        "table": {
            "bullet_small": {"nonflesh": {"concrete": "impacts/small_concrete", "slush": "impacts/small_concrete"}, "flesh": {"head_fatal": "impacts/flesh_hit"}},
            "14": {"nonflesh": {"default": "impacts/small_concrete"}}
        }
    })");
    searchPath.AddFileData("impactfx/empty.json", R"({"_type": "impactfx", "_version": 1})");
    searchPath.AddFileData("impactfx/bad.json",
                           R"({"_type": "impactfx", "_version": 1, "table": {"bullet_small": {"nonflesh": {"lava": "impacts/small_concrete"}}}})");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = impact_fx::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    REQUIRE(loader->CreateAsset("default", context).HasBeenSuccessful());
    const auto* table = static_cast<const FxImpactTable*>(zone.m_pools.GetAsset(ASSET_TYPE_IMPACT_FX, "default")->m_ptr);
    REQUIRE(table->table);
    CHECK(table->table[1].nonflesh[IW5::SURF_TYPE_CONCRETE] == concrete);
    CHECK(table->table[1].nonflesh[IW5::SURF_TYPE_SLUSH] == concrete);
    CHECK(table->table[1].nonflesh[IW5::SURF_TYPE_DEFAULT] == nullptr);
    CHECK(table->table[1].flesh[IW5::FX_FLESHTYPE_HEAD_FATAL] == flesh);
    CHECK(table->table[14].nonflesh[IW5::SURF_TYPE_DEFAULT] == concrete);
    CHECK(table->table[0].nonflesh[IW5::SURF_TYPE_CONCRETE] == nullptr);

    REQUIRE(loader->CreateAsset("empty", context).HasBeenSuccessful());
    CHECK(static_cast<const FxImpactTable*>(zone.m_pools.GetAsset(ASSET_TYPE_IMPACT_FX, "empty")->m_ptr)->table == nullptr);

    CHECK(loader->CreateAsset("bad", context).HasFailed());
}
