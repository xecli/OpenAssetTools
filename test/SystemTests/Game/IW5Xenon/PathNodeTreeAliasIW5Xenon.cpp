/*
This makes sure that a path node tree whose children are elements of its root array is written as one array, as retail
path data are.

- The path data `maps/mp/path_tree.d3dbsp` has a root array of three tree records: the first splits on axis 0 and its
  children are the second and third records, which are leaves without nodes
- After the zone is loaded again, the children of the first record are the second and third records of the array
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <memory>
#include <string>

using namespace IW5Xenon;

namespace
{
    TEST_CASE("IW5 Xenon aliases path node tree children that are elements of the root array", "[iw5][xbox][system]")
    {
        const std::string name = "PathNodeTreeAliasIW5Xenon";
        const auto zonePath = (oat::paths::GetTempDirectory(name) / (name + ".ff")).string();
        {
            Zone zone(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            auto* path = zone.Memory().Alloc<IW5::PathData>();
            path->name = "maps/mp/path_tree.d3dbsp";
            path->nodeTreeCount = 3;
            path->nodeTree = zone.Memory().Alloc<IW5::pathnode_tree_t>(3u);
            path->nodeTree[0].axis = 0;
            path->nodeTree[0].dist = 128.0f;
            path->nodeTree[0].u.child[0] = &path->nodeTree[1];
            path->nodeTree[0].u.child[1] = &path->nodeTree[2];
            for (auto i = 1u; i < 3u; i++)
            {
                path->nodeTree[i].axis = -1;
                path->nodeTree[i].u.s.nodeCount = 0;
                path->nodeTree[i].u.s.nodes = nullptr;
            }
            zone.m_pools.AddAsset<AssetPathData>(std::make_unique<XAssetInfo<IW5::PathData>>(ASSET_TYPE_PATHDATA, path->name, path));

            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }

        const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        const auto* info = (*loaded)->m_pools.GetAsset<AssetPathData>("maps/mp/path_tree.d3dbsp");
        REQUIRE(info);
        const auto* path = info->Asset();
        REQUIRE(path->nodeTreeCount == 3);
        CHECK(path->nodeTree[0].dist == 128.0f);
        CHECK(path->nodeTree[0].u.child[0] == &path->nodeTree[1]);
        CHECK(path->nodeTree[0].u.child[1] == &path->nodeTree[2]);
        CHECK(path->nodeTree[1].axis == -1);
    }
} // namespace
