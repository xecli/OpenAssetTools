#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Maps/AddonMapEntsDumperIW5Xenon.h"
#include "Game/IW5Xenon/World/ClipMapDumperIW5Xenon.h"
#include "Game/IW5Xenon/World/ComWorldDumperIW5Xenon.h"
#include "Game/IW5Xenon/World/FxWorldDumperIW5Xenon.h"
#include "Game/IW5Xenon/World/GfxWorldDumperIW5Xenon.h"
#include "Game/IW5Xenon/World/GlassWorldDumperIW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <nlohmann/json.hpp>
#include <string>

using namespace IW5Xenon;

namespace
{
    void PutBe32(std::uint8_t* p, const std::uint32_t value)
    {
        p[0] = static_cast<std::uint8_t>(value >> 24u);
        p[1] = static_cast<std::uint8_t>(value >> 16u);
        p[2] = static_cast<std::uint8_t>(value >> 8u);
        p[3] = static_cast<std::uint8_t>(value);
    }

    std::string Blob(const nlohmann::json& ref, const std::string& bin)
    {
        return bin.substr(ref["offset"].get<size_t>(), ref["size"].get<size_t>());
    }

    struct Dumping
    {
        Zone zone{"MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX};
        MockSearchPath objPath;
        MockOutputPath output;

        Dumping()
        {
            zone.Register();
        }

        template<typename Dumper> void Dump()
        {
            AssetDumpingContext context(zone, "", output, objPath, std::nullopt);
            Dumper().Dump(context);
        }

        nlohmann::json Json(const std::string& name) const
        {
            const auto* file = output.GetMockedFile(name);
            REQUIRE(file);
            return nlohmann::json::parse(file->AsString());
        }

        std::string Bin(const std::string& name) const
        {
            const auto* file = output.GetMockedFile(name);
            REQUIRE(file);
            return file->AsString();
        }
    };
} // namespace

TEST_CASE("WorldDumperIW5Xenon: Dumps a ComWorld's primary lights by member name", "[iw5xenon][world][dumper]")
{
    Dumping d;
    auto* world = d.zone.Memory().Alloc<ComWorld>();
    world->name = "maps/mp/test.d3dbsp";
    world->primaryLightCount = 1u;
    world->primaryLights = d.zone.Memory().Alloc<PrimaryLight>();
    world->primaryLights[0].source[0] = 3u;
    PutBe32(world->primaryLights[0].source + 52u, 0x44000000u);
    PutBe32(world->primaryLights[0].source + 56u, 0x7FC00000u);
    world->primaryLights[0].definitionName = "light_spot";
    d.zone.m_pools.AddAsset<AssetComWorld>(std::make_unique<XAssetInfo<ComWorld>>(ASSET_TYPE_COMWORLD, world->name, world));
    d.Dump<com_world::DumperIW5Xenon>();

    const auto j = d.Json("comworld/maps/mp/test.d3dbsp.json");
    CHECK(j["_type"] == "comworld");
    REQUIRE(j["primaryLights"].size() == 1u);
    CHECK(j["primaryLights"][0]["type"] == 3);
    CHECK(j["primaryLights"][0]["radius"] == 512.0);
    CHECK(j["primaryLights"][0]["cosHalfFovOuter"] == "0x7FC00000");
    CHECK(j["primaryLights"][0]["defName"] == "light_spot");
    CHECK(d.output.GetMockedFile("comworld/maps/mp/test.d3dbsp.bin") == nullptr);
}

TEST_CASE("WorldDumperIW5Xenon: Dumps a GlassWorld and keeps an array without elements", "[iw5xenon][world][dumper]")
{
    Dumping d;
    auto* world = d.zone.Memory().Alloc<GlassWorld>();
    world->name = "maps/mp/test.d3dbsp";
    world->g_glassData = d.zone.Memory().Alloc<GlassData>();
    StoredBytes(world->g_glassData->source)[9] = 50u;
    world->g_glassData->glassPieces = d.zone.Memory().Alloc<GlassPiece>();
    world->g_glassData->glassNameCount = 1u;
    world->g_glassData->glassNames = d.zone.Memory().Alloc<GlassName>();
    world->g_glassData->glassNames[0].nameStr = "pane";
    d.zone.m_pools.AddAsset<AssetGlassWorld>(std::make_unique<XAssetInfo<GlassWorld>>(ASSET_TYPE_GLASSWORLD, world->name, world));
    d.Dump<glass_world::DumperIW5Xenon>();

    const auto j = d.Json("glassworld/maps/mp/test.d3dbsp.json");
    CHECK(j["glassData"]["damageToWeaken"] == 50);
    CHECK(j["glassData"]["pieces"] == nlohmann::json::array());
    CHECK(j["glassData"]["names"][0]["name"] == "pane");
    CHECK_FALSE(j["glassData"]["names"][0].contains("pieceIndices"));
}

TEST_CASE("WorldDumperIW5Xenon: Dumps an FxWorld and names a runtime buffer that is missing", "[iw5xenon][world][dumper]")
{
    Dumping d;
    auto* world = d.zone.Memory().Alloc<FxWorld>();
    world->name = "maps/mp/test.d3dbsp";
    PutBe32(StoredBytes(world->source) + 0x10u, 2u);
    PutBe32(StoredBytes(world->source) + 0x18u, 1u);
    world->runtime[0] = {d.zone.Memory().Alloc<std::uint8_t>(64u), 64u};
    std::uint8_t handles[2]{0xAB, 0xCD};
    world->initial[0] = {handles, 2u};
    d.zone.m_pools.AddAsset<AssetFxWorld>(std::make_unique<XAssetInfo<FxWorld>>(ASSET_TYPE_FXWORLD, world->name, world));
    d.Dump<fx_world::DumperIW5Xenon>();

    const auto j = d.Json("fxworld/maps/mp/test.d3dbsp.json");
    CHECK(j["pieceLimit"] == 2);
    CHECK(j["initPieceCount"] == 1);
    CHECK(Blob(j["lightingHandles"], d.Bin("fxworld/maps/mp/test.d3dbsp.bin")) == "\xAB\xCD");
    // Every other runtime buffer with a size is missing
    CHECK(j["absentRuntime"][0] == "pieceStates");
}

TEST_CASE("WorldDumperIW5Xenon: Dumps a GfxWorld's root with its pointer words zeroed and a shared index buffer by offset", "[iw5xenon][world][dumper]")
{
    Dumping d;
    auto* world = d.zone.Memory().Alloc<GfxWorld>();
    world->name = "maps/mp/test.d3dbsp";
    world->baseName = "test";
    world->record.skies.Set(0xFFFFFFFFu);
    world->record.cellCount.Set(1u);
    auto* counts = d.zone.Memory().Alloc<std::uint8_t>(4u);
    PutBe32(counts, 2u);
    world->cellTreeCounts = {counts, 4u};
    world->cellTrees = {d.zone.Memory().Alloc<GfxWorldCellTree>(), 1u};
    auto& trees = world->cellTrees.data[0].trees;
    trees = {d.zone.Memory().Alloc<GfxWorldAabb>(2u), 2u};
    auto* indices = d.zone.Memory().Alloc<std::uint8_t>(4u);
    indices[1] = 7u;
    indices[3] = 8u;
    trees.data[0].record.smodelIndexCount.Set(2u);
    trees.data[0].modelIndices = {indices, 4u};
    trees.data[1].record.smodelIndexCount.Set(1u);
    trees.data[1].modelIndices = {indices + 2u, 2u};
    d.zone.m_pools.AddAsset<AssetGfxWorld>(std::make_unique<XAssetInfo<GfxWorld>>(ASSET_TYPE_GFXWORLD, world->name, world));
    d.Dump<gfx_world::DumperIW5Xenon>();

    const auto j = d.Json("gfxworld/maps/mp/test.d3dbsp.json");
    const auto bin = d.Bin("gfxworld/maps/mp/test.d3dbsp.bin");
    CHECK(j["baseName"] == "test");
    const auto root = Blob(j["record"], bin);
    REQUIRE(root.size() == 724u);
    CHECK(root.substr(0x18u, 4u) == std::string(4u, '\0'));
    CHECK(root[0x37u] == 1);
    CHECK(Blob(j["cellTrees"]["modelIndices"], bin) == std::string("\0\7\0\x08", 4u));
    // The second tree's indices are inside the first tree's: byte offset 2
    CHECK(Blob(j["cellTrees"]["modelIndexSources"], bin) == std::string("\xFF\xFF\xFF\xFE\0\0\0\2", 8u));
}

TEST_CASE("WorldDumperIW5Xenon: Dumps a clipmap's ClipInfos with shared arrays as pool indices", "[iw5xenon][world][dumper]")
{
    Dumping d;
    auto& memory = d.zone.Memory();
    auto* map = memory.Alloc<ClipMap>();
    map->name = "maps/mp/test.d3dbsp";
    auto* planes = memory.Alloc<ClipMapPlane>(2u);
    StoredBytes(planes[1].source)[0] = 0x66u;
    map->info.planeCount = 2;
    map->info.planes = planes;
    map->info.numBrushSides = 1u;
    map->info.brushsides = memory.Alloc<ClipMapBrushSide>();
    map->info.brushsides[0].plane = &planes[1];
    auto* pInfo = memory.Alloc<ClipInfo>();
    pInfo->planeCount = 1;
    pInfo->planes = &planes[1];
    map->pInfo = pInfo;
    auto* ownPlane = memory.Alloc<ClipMapPlane>();
    map->numNodes = 1u;
    map->nodes = memory.Alloc<ClipMapNode>();
    map->nodes[0].plane = ownPlane;
    d.zone.m_pools.AddAsset<AssetClipMap>(std::make_unique<XAssetInfo<ClipMap>>(ASSET_TYPE_CLIPMAP, map->name, map));
    d.Dump<clip_map::DumperIW5Xenon>();

    const auto j = d.Json("clipmap/maps/mp/test.d3dbsp.json");
    const auto bin = d.Bin("clipmap/maps/mp/test.d3dbsp.bin");
    REQUIRE(j["infos"].size() == 2u);
    CHECK(j["pInfo"] == 1);
    CHECK(Blob(j["infos"][0]["brushSides"]["planes"], bin) == std::string("\0\0\0\1", 4u));
    CHECK(j["infos"][1]["planes"] == nlohmann::json::parse(R"({"pool": 1})"));
    // A plane in no array follows the arrays' planes
    CHECK(Blob(j["nodes"]["planes"], bin) == std::string("\0\0\0\2", 4u));
    CHECK(Blob(j["ownPlanes"], bin).size() == 20u);
}

TEST_CASE("WorldDumperIW5Xenon: Dumps the collision file only for addon map entities with brushes", "[iw5xenon][world][dumper]")
{
    Dumping d;
    auto& memory = d.zone.Memory();
    auto* plain = memory.Alloc<AddonMapEnts>();
    plain->name = "maps/plain.mapents";
    plain->entityString = const_cast<char*>("{}\n");
    plain->numEntityChars = 4;
    plain->info = memory.Alloc<ClipInfo>();
    plain->info->leafbrushNodesCount = 1u;
    plain->info->leafbrushNodes = memory.Alloc<ClipMapLeafBrushNode>();
    d.zone.m_pools.AddAsset<AssetAddonMapEnts>(std::make_unique<XAssetInfo<AddonMapEnts>>(ASSET_TYPE_ADDON_MAP_ENTS, plain->name, plain));

    auto* brushes = memory.Alloc<AddonMapEnts>();
    brushes->name = "maps/brushes.mapents";
    brushes->entityString = const_cast<char*>("{}\n");
    brushes->numEntityChars = 4;
    brushes->info = memory.Alloc<ClipInfo>();
    brushes->numSubModels = 1u;
    brushes->cmodels = memory.Alloc<ClipMapModel>();
    brushes->cmodels[0].info = brushes->info;
    d.zone.m_pools.AddAsset<AssetAddonMapEnts>(std::make_unique<XAssetInfo<AddonMapEnts>>(ASSET_TYPE_ADDON_MAP_ENTS, brushes->name, brushes));
    d.Dump<addon_map_ents::DumperIW5Xenon>();

    CHECK(d.output.GetMockedFile("maps/plain.mapents"));
    CHECK(d.output.GetMockedFile("addonmapents/maps/plain.mapents.json") == nullptr);
    const auto j = d.Json("addonmapents/maps/brushes.mapents.json");
    CHECK(j["info"] == 0);
    CHECK(j["numSubModels"] == 1);
    CHECK(Blob(j["cmodels"]["infos"], d.Bin("addonmapents/maps/brushes.mapents.bin")) == std::string(4u, '\0'));
}
