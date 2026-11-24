#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/World/LoaderPathDataIW5Xenon.h"
#include "Game/IW5Xenon/World/LoaderVehicleTrackIW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <string>

using namespace IW5Xenon;

namespace
{
    struct Fixture
    {
        Zone zone{"MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX};
        MockSearchPath searchPath;
        AssetCreatorCollection creators{zone};
        IgnoredAssetLookup ignored;
        AssetCreationContext context{zone, &creators, &ignored};
    };
} // namespace

TEST_CASE("PathTrackLoaderIW5Xenon: Creates path data with its script strings and tree", "[iw5xenon][world][loading]")
{
    Fixture f;
    f.searchPath.AddFileData("pathdata/maps/test.d3dbsp.bin", std::string("\x0F\xF0", 2u));
    f.searchPath.AddFileData("pathdata/maps/test.d3dbsp.json", R"({"_type": "pathdata", "_version": 1, "nodeCount": 2,
        "nodes": [{"type": 1, "targetname": "door_a", "vOrigin": [1.0, 2.0, 3.0], "totalLinkCount": 1,
                   "Links": [{"fDist": 64.0, "nodeNum": 1, "ubBadPlaceCount": [0, 1, 2]}]},
                  {"type": 2, "targetname": null, "wOverlapNode": [-1, 0], "Links": null, "totalLinkCount": 0}],
        "basenodes": true, "chainNodeCount": 2, "chainNodeForNode": [0, 1], "nodeForChainNode": null, "visBytes": 2,
        "pathVis": {"offset": 0, "size": 2}, "nodeTreeCount": 2,
        "nodeTree": [{"axis": 0, "dist": 8.0, "child": [1, 2]}, {"axis": -1, "dist": 0, "nodeCount": 1, "nodes": [0]},
                     {"axis": -1, "dist": 0, "nodeCount": 1, "nodes": [1]}]})");
    const auto loader = path_data::CreateLoaderIW5Xenon(f.zone.Memory(), f.searchPath, f.zone);
    REQUIRE(loader->CreateAsset("maps/test.d3dbsp", f.context).HasBeenSuccessful());

    const auto* data = f.zone.m_pools.GetAsset<AssetPathData>("maps/test.d3dbsp")->Asset();
    REQUIRE(data->nodeCount == 2u);
    const auto& first = data->nodes[0].constant;
    CHECK(std::string(f.zone.m_script_strings.CValue(first.targetname)) == "door_a");
    CHECK(first.vOrigin[2] == 3.0f);
    REQUIRE(first.Links);
    CHECK(first.Links[0].nodeNum == 1u);
    CHECK(first.Links[0].ubBadPlaceCount[2] == 2u);
    CHECK(data->nodes[1].constant.wOverlapNode[0] == -1);
    CHECK(data->nodes[1].constant.Links == nullptr);
    CHECK(data->basenodes != nullptr);
    CHECK(data->chainNodeForNode[1] == 1u);
    CHECK(data->nodeForChainNode == nullptr);
    CHECK(data->pathVis[1] == 0xF0u);
    // A child that is an element of the root array points into it; any other child is a record of its own
    CHECK(data->nodeTree[0].u.child[0] == &data->nodeTree[1]);
    REQUIRE(data->nodeTree[0].u.child[1]);
    CHECK(data->nodeTree[0].u.child[1] != &data->nodeTree[1]);
    CHECK(data->nodeTree[0].u.child[1]->u.s.nodes[0] == 1u);
}

TEST_CASE("PathTrackLoaderIW5Xenon: Creates a vehicle track whose branches point at its segments", "[iw5xenon][world][loading]")
{
    Fixture f;
    f.searchPath.AddFileData("vehicletrack/track_a.json", R"({"_type": "vehicletrack", "_version": 1, "segmentCount": 2,
        "segments": [{"targetName": "start", "sectors": [{"sectorLength": 32.0, "obstacles": [{"origin": [1.0, 2.0], "radius": 4.0}]}],
                      "nextBranches": [1, 2], "prevBranches": null, "totalLength": 32.0},
                     {"targetName": "end", "sectors": null, "sectorCount": 0, "prevBranches": [0]},
                     {"targetName": "side", "nextBranches": [null]}]})");
    const auto loader = vehicle_track::CreateLoaderIW5Xenon(f.zone.Memory(), f.searchPath);
    REQUIRE(loader->CreateAsset("track_a", f.context).HasBeenSuccessful());

    const auto* track = f.zone.m_pools.GetAsset<AssetVehicleTrack>("track_a")->Asset();
    REQUIRE(track->segmentCount == 2u);
    const auto& start = track->segments[0];
    CHECK(std::string(start.targetName) == "start");
    REQUIRE(start.sectorCount == 1u);
    CHECK(start.sectors[0].obstacles[0].radius == 4.0f);
    REQUIRE(start.nextBranchesCount == 2u);
    CHECK(start.nextBranches[0] == &track->segments[1]);
    CHECK(std::string(start.nextBranches[1]->targetName) == "side");
    CHECK(start.prevBranches == nullptr);
    CHECK(track->segments[1].prevBranches[0] == &track->segments[0]);
    CHECK(start.nextBranches[1]->nextBranches[0] == nullptr);
}

TEST_CASE("PathTrackLoaderIW5Xenon: Refuses a branch that is not a segment of the track", "[iw5xenon][world][loading]")
{
    Fixture f;
    f.searchPath.AddFileData("vehicletrack/track_a.json", R"({"_type": "vehicletrack", "_version": 1, "segments": [{"nextBranches": [3]}]})");
    const auto result = vehicle_track::CreateLoaderIW5Xenon(f.zone.Memory(), f.searchPath)->CreateAsset("track_a", f.context);
    CHECK(result.HasTakenAction());
    CHECK_FALSE(result.HasBeenSuccessful());
}
