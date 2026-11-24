#include "Game/IW5Xenon/Maps/AddonMapEntsLoaderIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <string>

using namespace IW5Xenon;

TEST_CASE("AddonMapEntsLoaderIW5Xenon: Creates addon map entities from their entity string", "[iw5xenon][mapents][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    MockSearchPath searchPath;
    searchPath.AddFileData("maps/so_test.mapents", "{\n\"classname\" \"worldspawn\"\n}\n");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = addon_map_ents::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    REQUIRE(loader->CreateAsset("maps/so_test.mapents", context).HasBeenSuccessful());
    const auto* ents = static_cast<const AddonMapEnts*>(zone.m_pools.GetAsset(ASSET_TYPE_ADDON_MAP_ENTS, "maps/so_test.mapents")->m_ptr);
    CHECK(std::string(ents->name) == "maps/so_test.mapents");
    CHECK(std::string(ents->entityString) == "{\n\"classname\" \"worldspawn\"\n}\n");
    CHECK(ents->numEntityChars == 30);
    CHECK(ents->trigger.count == 0u);
    CHECK(ents->numSubModels == 0u);
    CHECK(ents->cmodels == nullptr);

    // Entities without brushes have an empty ClipInfo with one empty leaf brush node
    REQUIRE(ents->info);
    CHECK(ents->info->leafbrushNodesCount == 1u);
    CHECK(StoredBytes(ents->info->source)[0x23] == 1u);
    REQUIRE(ents->info->leafbrushNodes);
    CHECK(ents->info->leafbrushNodes->leafBrushCount == 0);
    CHECK(ents->info->planeCount == 0);
    CHECK(ents->info->numBrushes == 0u);

    CHECK_FALSE(loader->CreateAsset("maps/missing.mapents", context).HasTakenAction());
}
