#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Maps/AddonMapEntsLoaderIW5Xenon.h"
#include "Game/IW5Xenon/World/LoaderClipMapIW5Xenon.h"
#include "Game/IW5Xenon/World/LoaderComWorldIW5Xenon.h"
#include "Game/IW5Xenon/World/LoaderFxWorldIW5Xenon.h"
#include "Game/IW5Xenon/World/LoaderGfxWorldIW5Xenon.h"
#include "Game/IW5Xenon/World/LoaderGlassWorldIW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <string>

using namespace IW5Xenon;

namespace
{
    std::uint32_t Be32(const std::uint8_t* p)
    {
        return static_cast<std::uint32_t>(p[0]) << 24u | static_cast<std::uint32_t>(p[1]) << 16u | static_cast<std::uint32_t>(p[2]) << 8u | p[3];
    }

    void PutBe32(std::string& data, const size_t offset, const std::uint32_t value)
    {
        data[offset] = static_cast<char>(value >> 24u);
        data[offset + 1u] = static_cast<char>(value >> 16u);
        data[offset + 2u] = static_cast<char>(value >> 8u);
        data[offset + 3u] = static_cast<char>(value);
    }

    struct Fixture
    {
        Zone zone{"MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX};
        MockSearchPath searchPath;
        AssetCreatorCollection creators{zone};
        IgnoredAssetLookup ignored;
        AssetCreationContext context{zone, &creators, &ignored};
    };
} // namespace

TEST_CASE("WorldLoaderIW5Xenon: Creates a ComWorld from its primary lights", "[iw5xenon][world][loading]")
{
    Fixture f;
    f.searchPath.AddFileData("comworld/maps/mp/test.d3dbsp.json", R"({"_type": "comworld", "_version": 1, "_game": "iw5xenon", "isInUse": 1,
        "primaryLights": [{"type": 1, "canUseShadowMap": 1, "color": [1.0, 0.5, 0.25], "radius": 512.0, "defName": "light_point_linear"},
                          {"type": 2, "cosHalfFovOuter": "0x7FC00000"}]})");
    const auto loader = com_world::CreateLoaderIW5Xenon(f.zone.Memory(), f.searchPath);
    REQUIRE(loader->CreateAsset("maps/mp/test.d3dbsp", f.context).HasBeenSuccessful());

    const auto* world = f.zone.m_pools.GetAsset<AssetComWorld>("maps/mp/test.d3dbsp")->Asset();
    CHECK(Be32(world->source + 4u) == 1u);
    REQUIRE(world->primaryLightCount == 2u);
    CHECK(Be32(world->source + 8u) == 2u);
    const auto* light = world->primaryLights[0].source;
    CHECK(light[0] == 1u);
    CHECK(light[1] == 1u);
    CHECK(Be32(light + 4u) == 0x3F800000u);
    CHECK(Be32(light + 8u) == 0x3F000000u);
    CHECK(Be32(light + 52u) == 0x44000000u);
    CHECK(std::string(world->primaryLights[0].definitionName) == "light_point_linear");
    // A value JSON cannot hold is given by its bits
    CHECK(Be32(world->primaryLights[1].source + 56u) == 0x7FC00000u);
    CHECK(world->primaryLights[1].definitionName == nullptr);

    CHECK_FALSE(loader->CreateAsset("maps/mp/missing.d3dbsp", f.context).HasTakenAction());
}

TEST_CASE("WorldLoaderIW5Xenon: Creates a GlassWorld with pieces and names", "[iw5xenon][world][loading]")
{
    Fixture f;
    f.searchPath.AddFileData("glassworld/maps/mp/test.d3dbsp.json", R"({"_type": "glassworld", "_version": 1, "glassData": {
        "damageToWeaken": 100, "damageToDestroy": 200,
        "pieces": [{"damageTaken": 3, "collapseTime": 4, "lastStateChangeTime": -1, "impactDir": 5, "impactPos": [6, 7]}],
        "names": [{"name": "glass_1", "scriptName": 0, "pieceIndices": [0]}, {"name": "glass_2", "pieceIndices": []}]}})");
    const auto loader = glass_world::CreateLoaderIW5Xenon(f.zone.Memory(), f.searchPath);
    REQUIRE(loader->CreateAsset("maps/mp/test.d3dbsp", f.context).HasBeenSuccessful());

    const auto* data = f.zone.m_pools.GetAsset<AssetGlassWorld>("maps/mp/test.d3dbsp")->Asset()->g_glassData;
    REQUIRE(data);
    CHECK(data->pieceCount == 1u);
    CHECK(Be32(StoredBytes(data->source) + 4u) == 1u);
    CHECK(StoredBytes(data->source)[8] == 0u);
    CHECK(StoredBytes(data->source)[9] == 100u);
    CHECK(Be32(StoredBytes(data->glassPieces[0].source) + 4u) == 0xFFFFFFFFu);
    CHECK(StoredBytes(data->glassPieces[0].source)[10] == 7u);
    REQUIRE(data->glassNameCount == 2u);
    CHECK(std::string(data->glassNames[0].nameStr) == "glass_1");
    CHECK(data->glassNames[0].pieceCount == 1u);
    // An array without elements is still present
    CHECK(data->glassNames[1].pieceIndices != nullptr);
    CHECK(data->glassNames[1].pieceCount == 0u);
}

TEST_CASE("WorldLoaderIW5Xenon: Creates an FxWorld with runtime buffers sized from its counts", "[iw5xenon][world][loading]")
{
    Fixture f;
    std::string blob(4u * 2u, '\x11');
    f.searchPath.AddFileData("fxworld/maps/mp/test.d3dbsp.bin", blob);
    f.searchPath.AddFileData("fxworld/maps/mp/test.d3dbsp.json", R"({"_type": "fxworld", "_version": 1, "pieceLimit": 5, "pieceWordCount": 1,
        "cellCount": 3, "initPieceCount": 4, "absentRuntime": ["linkOrg"], "lightingHandles": {"offset": 0, "size": 8}})");
    const auto loader = fx_world::CreateLoaderIW5Xenon(f.zone.Memory(), f.searchPath);
    REQUIRE(loader->CreateAsset("maps/mp/test.d3dbsp", f.context).HasBeenSuccessful());

    const auto* world = f.zone.m_pools.GetAsset<AssetFxWorld>("maps/mp/test.d3dbsp")->Asset();
    CHECK(Be32(StoredBytes(world->source) + 0x10u) == 5u);
    CHECK(world->runtime[0].size == 160u);
    CHECK(world->runtime[5].size == 12u);
    CHECK(world->runtime[6].size == 16u);
    CHECK(world->runtime[7].data == nullptr);
    CHECK(world->runtime[8].size == 32u);
    REQUIRE(world->initial[0].data);
    CHECK(world->initial[0].size == 8u);
    CHECK(world->initial[0].data[7] == 0x11u);
    CHECK(world->definitions == nullptr);
}

TEST_CASE("WorldLoaderIW5Xenon: Refuses an FxWorld buffer whose size does not follow its counts", "[iw5xenon][world][loading]")
{
    Fixture f;
    f.searchPath.AddFileData("fxworld/maps/mp/test.d3dbsp.bin", std::string(6u, '\0'));
    f.searchPath.AddFileData("fxworld/maps/mp/test.d3dbsp.json",
                             R"({"_type": "fxworld", "_version": 1, "initPieceCount": 4, "lightingHandles": {"offset": 0, "size": 6}})");
    const auto loader = fx_world::CreateLoaderIW5Xenon(f.zone.Memory(), f.searchPath);
    const auto result = loader->CreateAsset("maps/mp/test.d3dbsp", f.context);
    CHECK(result.HasTakenAction());
    CHECK_FALSE(result.HasBeenSuccessful());
}

TEST_CASE("WorldLoaderIW5Xenon: Creates a GfxWorld from its root record and arrays", "[iw5xenon][world][loading]")
{
    Fixture f;
    // Root: one plane (+8), one cell (+0x34), one tree in it with two model indices shared by a second cell's tree
    std::string blob(724u, '\0');
    PutBe32(blob, 8u, 1u);
    PutBe32(blob, 0x34u, 2u);
    blob += std::string(20u, '\x22');            // planes at 724
    blob += std::string("\0\0\0\1\0\0\0\1", 8u); // cell tree counts at 744
    blob += std::string(8u, '\0');               // cell tree records at 752
    std::string tree(40u, '\0');
    tree[0x1Fu] = 2;
    blob += tree + tree;                                 // trees at 760
    blob += std::string("\0\5\0\6", 4u);                 // model indices at 840
    blob += std::string("\xFF\xFF\xFF\xFE\0\0\0\0", 8u); // sources at 844: own, then offset 0
    f.searchPath.AddFileData("gfxworld/maps/mp/test.d3dbsp.bin", blob);
    f.searchPath.AddFileData("gfxworld/maps/mp/test.d3dbsp.json", R"({"_type": "gfxworld", "_version": 1, "baseName": "test",
        "record": {"offset": 0, "size": 724}, "planes": {"offset": 724, "size": 20}, "cellTreeCounts": {"offset": 744, "size": 8},
        "cellTrees": {"records": {"offset": 752, "size": 8}, "trees": {"offset": 760, "size": 80}, "modelIndices": {"offset": 840, "size": 4},
                      "modelIndexSources": {"offset": 844, "size": 8}}})");
    const auto loader = gfx_world::CreateLoaderIW5Xenon(f.zone.Memory(), f.searchPath);
    REQUIRE(loader->CreateAsset("maps/mp/test.d3dbsp", f.context).HasBeenSuccessful());

    const auto* world = f.zone.m_pools.GetAsset<AssetGfxWorld>("maps/mp/test.d3dbsp")->Asset();
    CHECK(std::string(world->baseName) == "test");
    REQUIRE(world->planes.bytes == 20u);
    CHECK(world->planes.data[19] == 0x22u);
    REQUIRE(world->cellTrees.count == 2u);
    const auto& first = world->cellTrees.data[0].trees.data[0].modelIndices;
    const auto& second = world->cellTrees.data[1].trees.data[0].modelIndices;
    REQUIRE(first.bytes == 4u);
    CHECK(first.data[3] == 6u);
    // The second tree's indices are the first tree's
    CHECK(second.data == first.data);
    // Runtime scene bits: 2048 bytes per cell
    CHECK(world->runtimeSceneBits.bytes == 4096u);
}

TEST_CASE("WorldLoaderIW5Xenon: Refuses a GfxWorld whose arrays do not match the root's counts", "[iw5xenon][world][loading]")
{
    Fixture f;
    std::string blob(724u, '\0');
    PutBe32(blob, 8u, 2u);
    blob += std::string(20u, '\0');
    f.searchPath.AddFileData("gfxworld/maps/mp/test.d3dbsp.bin", blob);
    f.searchPath.AddFileData("gfxworld/maps/mp/test.d3dbsp.json", R"({"_type": "gfxworld", "_version": 1, "baseName": "test",
        "record": {"offset": 0, "size": 724}, "planes": {"offset": 724, "size": 20}})");
    const auto loader = gfx_world::CreateLoaderIW5Xenon(f.zone.Memory(), f.searchPath);
    CHECK_FALSE(loader->CreateAsset("maps/mp/test.d3dbsp", f.context).HasBeenSuccessful());
}

TEST_CASE("WorldLoaderIW5Xenon: Creates a clipmap whose ClipInfos and brushes share arrays", "[iw5xenon][world][loading]")
{
    Fixture f;
    // Root record: one node (+0x54), one stage (+0xA0)
    std::string blob(256u, '\0');
    PutBe32(blob, 0x54u, 1u);
    blob[0xA0u] = 1;
    blob += std::string(40u, '\x33');            // planes at 256 (two)
    blob += std::string("\0\0\0\0\0\7\0\0", 8u); // brush side at 296
    blob += std::string("\0\0\0\1", 4u);         // side planes at 304: plane 1
    std::string brush(36u, '\0');
    brush[1] = 1;
    blob += brush;                                       // brush at 308
    blob += std::string("\0\0\0\0\xFF\xFF\xFF\xFE", 8u); // brush side and edge at 344: side 0, own edge 0
    blob += std::string("\0\0\0\0\0\1\0\2", 8u);         // node at 352
    blob += std::string("\0\0\0\2", 4u);                 // node plane at 360: own plane
    blob += std::string(20u, '\x44');                    // own plane at 364
    blob += std::string("\x09", 1u);                     // own edge at 384
    f.searchPath.AddFileData("clipmap/maps/mp/test.d3dbsp.bin", blob);
    f.searchPath.AddFileData("clipmap/maps/mp/test.d3dbsp.json", R"({"_type": "clipmap", "_version": 1,
        "record": {"offset": 0, "size": 256},
        "infos": [
            {"planeCount": 2, "numMaterials": 1, "numBrushSides": 1, "numBrushes": 1,
             "planes": {"offset": 256, "size": 40},
             "materials": [{"name": "clip", "surfaceFlags": 1, "contents": 65537}],
             "brushSides": {"records": {"offset": 296, "size": 8}, "planes": {"offset": 304, "size": 4}},
             "brushes": {"records": {"offset": 308, "size": 36}, "sides": {"offset": 344, "size": 4}, "edges": {"offset": 348, "size": 4}}},
            {"planeCount": 2, "numMaterials": 1, "planes": {"pool": 0}, "materials": {"pool": 0}}
        ],
        "pInfo": 1,
        "nodes": {"records": {"offset": 352, "size": 8}, "planes": {"offset": 360, "size": 4}},
        "stages": [{"name": "stage_a", "origin": [1.0, 2.0, 3.0], "triggerIndex": 4}],
        "ownPlanes": {"offset": 364, "size": 20}, "ownEdges": {"offset": 384, "size": 1}})");
    const auto loader = clip_map::CreateLoaderIW5Xenon(f.zone.Memory(), f.searchPath);
    REQUIRE(loader->CreateAsset("maps/mp/test.d3dbsp", f.context).HasBeenSuccessful());

    const auto* map = f.zone.m_pools.GetAsset<AssetClipMap>("maps/mp/test.d3dbsp")->Asset();
    const auto& info = map->info;
    CHECK(info.planeCount == 2);
    CHECK(Be32(StoredBytes(map->source) + CLIPMAP_INFO_OFFSET) == 2u);
    CHECK(std::string(info.materials[0].name) == "clip");
    CHECK(Be32(StoredBytes(info.materials[0].source) + 8u) == 65537u);
    CHECK(info.brushsides[0].plane == &info.planes[1]);
    CHECK(info.brushsides[0].materialNum == 7u);
    CHECK(info.brushes[0].sides == &info.brushsides[0]);
    REQUIRE(info.brushes[0].edge);
    CHECK(*info.brushes[0].edge == 9u);
    // pInfo shares the clipmap's arrays
    REQUIRE(map->pInfo);
    CHECK(map->pInfo->planes == info.planes);
    CHECK(map->pInfo->materials == info.materials);
    CHECK(Be32(StoredBytes(map->pInfo->source) + 8u) == 1u);
    // The node's plane is in no array
    REQUIRE(map->nodes[0].plane);
    CHECK(StoredBytes(map->nodes[0].plane->source)[0] == 0x44u);
    CHECK(map->nodes[0].children[1] == 2);
    CHECK(std::string(map->stages[0].name) == "stage_a");
    CHECK(Be32(StoredBytes(map->stages[0].source) + 4u) == 0x3F800000u);
    CHECK(StoredBytes(map->stages[0].source)[17] == 4u);
}

TEST_CASE("WorldLoaderIW5Xenon: Refuses a clipmap pointer outside its arrays", "[iw5xenon][world][loading]")
{
    Fixture f;
    std::string blob(256u, '\0');
    blob += std::string(8u, '\0');
    blob += std::string("\0\0\0\5", 4u);
    f.searchPath.AddFileData("clipmap/maps/mp/test.d3dbsp.bin", blob);
    f.searchPath.AddFileData("clipmap/maps/mp/test.d3dbsp.json", R"({"_type": "clipmap", "_version": 1, "record": {"offset": 0, "size": 256},
        "infos": [{"numBrushSides": 1, "brushSides": {"records": {"offset": 256, "size": 8}, "planes": {"offset": 264, "size": 4}}}]})");
    const auto loader = clip_map::CreateLoaderIW5Xenon(f.zone.Memory(), f.searchPath);
    CHECK_FALSE(loader->CreateAsset("maps/mp/test.d3dbsp", f.context).HasBeenSuccessful());
}

TEST_CASE("WorldLoaderIW5Xenon: Creates the brush collision of addon map entities from their collision file", "[iw5xenon][world][loading]")
{
    Fixture f;
    f.searchPath.AddFileData("maps/so_test.mapents", "{\n\"classname\" \"script_brushmodel\"\n}\n");
    std::string blob(72u, '\0');                 // one submodel
    blob += std::string("\0\0\0\0", 4u);         // its ClipInfo: 0
    blob += std::string(56u, '\x55');            // one brush model
    blob += std::string("\0\0\0\1\0\2\0\3", 8u); // one trigger model
    f.searchPath.AddFileData("addonmapents/maps/so_test.mapents.bin", blob);
    f.searchPath.AddFileData("addonmapents/maps/so_test.mapents.json", R"({"_type": "addonmapents", "_version": 1,
        "trigger": {"count": 1, "models": {"offset": 132, "size": 8}}, "info": 0, "numSubModels": 1,
        "cmodels": {"records": {"offset": 0, "size": 72}, "infos": {"offset": 72, "size": 4}}, "models": {"offset": 76, "size": 56},
        "infos": [{"leafbrushNodesCount": 0}]})");
    const auto loader = addon_map_ents::CreateLoaderIW5Xenon(f.zone.Memory(), f.searchPath);
    REQUIRE(loader->CreateAsset("maps/so_test.mapents", f.context).HasBeenSuccessful());

    const auto* ents = f.zone.m_pools.GetAsset<AssetAddonMapEnts>("maps/so_test.mapents")->Asset();
    REQUIRE(ents->info);
    CHECK(ents->info->leafbrushNodesCount == 0u);
    REQUIRE(ents->numSubModels == 1u);
    CHECK(ents->cmodels[0].info == ents->info);
    REQUIRE(ents->models);
    CHECK(ents->models[55] == 0x55u);
    REQUIRE(ents->trigger.count == 1u);
    CHECK(ents->trigger.models[0].contents == 1);
    CHECK(ents->trigger.models[0].firstHull == 3u);
}
