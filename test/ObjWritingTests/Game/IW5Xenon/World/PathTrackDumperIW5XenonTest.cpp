#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/World/PathDataDumperIW5Xenon.h"
#include "Game/IW5Xenon/World/VehicleTrackDumperIW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>
#include <string>

using namespace IW5Xenon;

namespace
{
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
    };
} // namespace

TEST_CASE("PathTrackDumperIW5Xenon: Dumps path data with script strings and tree children by index", "[iw5xenon][world][dumper]")
{
    Dumping d;
    auto& memory = d.zone.Memory();
    const auto door = static_cast<IW5::ScriptString>(d.zone.m_script_strings.AddOrGetScriptString("door_a"));
    auto* data = memory.Alloc<IW5::PathData>();
    data->name = "maps/test.d3dbsp";
    data->nodeCount = 1u;
    data->nodes = memory.Alloc<IW5::pathnode_t>();
    data->nodes[0].constant.type = IW5::NODE_PATHNODE;
    data->nodes[0].constant.targetname = door;
    data->nodes[0].constant.target = static_cast<IW5::ScriptString>(d.zone.m_script_strings.AddOrGetScriptString(nullptr));
    data->visBytes = 1;
    data->pathVis = memory.Alloc<unsigned char>(1u);
    data->pathVis[0] = 0xAAu;
    // Root 0 splits into root 1 and a child of its own, which splits into a leaf of its own and root 1 again
    data->nodeTreeCount = 2;
    data->nodeTree = memory.Alloc<IW5::pathnode_tree_t>(2u);
    auto* inner = memory.Alloc<IW5::pathnode_tree_t>();
    auto* leaf = memory.Alloc<IW5::pathnode_tree_t>();
    leaf->axis = -1;
    data->nodeTree[0].u.child[0] = &data->nodeTree[1];
    data->nodeTree[0].u.child[1] = inner;
    data->nodeTree[1].axis = -1;
    inner->u.child[0] = leaf;
    inner->u.child[1] = &data->nodeTree[1];
    d.zone.m_pools.AddAsset<AssetPathData>(std::make_unique<XAssetInfo<IW5::PathData>>(ASSET_TYPE_PATHDATA, data->name, data));
    d.Dump<path_data::DumperIW5Xenon>();

    const auto j = d.Json("pathdata/maps/test.d3dbsp.json");
    CHECK(j["nodes"][0]["targetname"] == "door_a");
    CHECK(j["nodes"][0]["target"].is_null());
    CHECK(j["nodes"][0]["Links"].is_null());
    CHECK(j["pathVis"]["size"] == 1);
    const auto& trees = j["nodeTree"];
    REQUIRE(trees.size() == 4u);
    CHECK(trees[0]["child"][0] == 1);
    CHECK(trees[0]["child"][1] == 2);
    CHECK(trees[2]["child"][0] == 3);
    CHECK(trees[2]["child"][1] == 1);
    CHECK(trees[3]["axis"] == -1);
}

TEST_CASE("PathTrackDumperIW5Xenon: Dumps branch segments outside the track's array after it", "[iw5xenon][world][dumper]")
{
    Dumping d;
    auto& memory = d.zone.Memory();
    auto* track = memory.Alloc<IW5::VehicleTrack>();
    track->name = "track_a";
    track->segmentCount = 2u;
    track->segments = memory.Alloc<IW5::VehicleTrackSegment>(2u);
    auto* side = memory.Alloc<IW5::VehicleTrackSegment>();
    side->targetName = "side";
    track->segments[0].nextBranchesCount = 2u;
    track->segments[0].nextBranches = memory.Alloc<IW5::VehicleTrackSegment*>(2u);
    track->segments[0].nextBranches[0] = side;
    track->segments[0].nextBranches[1] = &track->segments[1];
    track->segments[1].prevBranchesCount = 1u;
    track->segments[1].prevBranches = memory.Alloc<IW5::VehicleTrackSegment*>(1u);
    track->segments[1].prevBranches[0] = side;
    d.zone.m_pools.AddAsset<AssetVehicleTrack>(std::make_unique<XAssetInfo<IW5::VehicleTrack>>(ASSET_TYPE_VEHICLE_TRACK, track->name, track));
    d.Dump<vehicle_track::DumperIW5Xenon>();

    const auto j = d.Json("vehicletrack/track_a.json");
    CHECK(j["segmentCount"] == 2);
    REQUIRE(j["segments"].size() == 3u);
    CHECK(j["segments"][0]["nextBranches"][0] == 2);
    CHECK(j["segments"][0]["nextBranches"][1] == 1);
    CHECK(j["segments"][1]["prevBranches"][0] == 2);
    CHECK(j["segments"][2]["targetName"] == "side");
    CHECK(j["segments"][0]["sectors"].is_null());
}
