#include "Game/IW5Xenon/Leaderboard/LoaderLeaderboardIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <string>

using namespace IW5Xenon;

TEST_CASE("LoaderLeaderboardIW5Xenon: Loads a leaderboard JSON file", "[iw5xenon][leaderboard][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("leaderboards/LB_TEST.json", R"JSON({
    "_type": "leaderboard",
    "_version": 1,
    "_game": "iw5",
    "id": 42,
    "xpColId": 1,
    "columns": [
        { "name": "Rank", "colId": 0, "type": "number", "aggregationFunction": "last" },
        { "name": "Score", "colId": 1, "statName": "score", "type": "bignumber", "precision": 2, "aggregationFunction": "max" }
    ],
    "updateType": "rank",
    "trackTypes": [ "ALLTIME", "WEEKLY" ]
})JSON");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = leaderboard::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    REQUIRE(loader->CreateAsset("LB_TEST", context).HasBeenSuccessful());

    const auto* info = zone.m_pools.GetAsset(ASSET_TYPE_LEADERBOARD, "LB_TEST");
    REQUIRE(info);
    const auto* leaderboard = static_cast<const IW5::LeaderboardDef*>(info->m_ptr);
    CHECK(std::string(leaderboard->name) == "LB_TEST");
    CHECK(leaderboard->id == 42);
    CHECK(leaderboard->xpColId == 1);
    CHECK(leaderboard->prestigeColId == -1);
    REQUIRE(leaderboard->columnCount == 2);
    // A column without a stat name gets an empty one, as the game's linker gives it.
    REQUIRE(leaderboard->columns[0].statName);
    CHECK(std::string(leaderboard->columns[0].statName).empty());
    CHECK(std::string(leaderboard->columns[1].name) == "Score");
    CHECK(std::string(leaderboard->columns[1].statName) == "score");
    CHECK(leaderboard->columns[1].type == IW5::LBCOL_TYPE_BIGNUMBER);
    CHECK(leaderboard->columns[1].precision == 2);
    CHECK(leaderboard->columns[1].agg == IW5::LBAGG_TYPE_MAX);
    CHECK(leaderboard->updateType == IW5::LBUPDATE_TYPE_RANK);
    CHECK(leaderboard->trackTypes == ((1 << IW5::TRK_ALLTIME) | (1 << IW5::TRK_WEEKLY)));
}
