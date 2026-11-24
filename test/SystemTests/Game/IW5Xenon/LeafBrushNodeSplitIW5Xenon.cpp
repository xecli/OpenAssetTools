/*
This makes sure that a leaf brush node with children keeps its split distance.

- The clipmap `maps/mp/leaf_nodes.d3dbsp` has two leaf brush nodes: the first has children (leaf brush count -1) and its
  split distance at offset 8, where a leaf holds its leaf brushes pointer; the second is an empty leaf
- After the zone is loaded again, the first node keeps its split distance
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>

using namespace IW5Xenon;

namespace
{
    TEST_CASE("IW5 Xenon keeps the split distance of a leaf brush node with children", "[iw5][xbox][system]")
    {
        constexpr std::uint8_t SPLIT[4]{0x45u, 0x43u, 0x18u, 0x00u};

        const std::string name = "LeafBrushNodeSplitIW5Xenon";
        const auto zonePath = (oat::paths::GetTempDirectory(name) / (name + ".ff")).string();
        {
            Zone zone(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            auto* clipMap = zone.Memory().Alloc<ClipMap>();
            clipMap->name = "maps/mp/leaf_nodes.d3dbsp";
            auto& info = clipMap->info;
            info.leafbrushNodesCount = 2u;
            StoredBytes(clipMap->source)[CLIPMAP_INFO_OFFSET + 0x23] = 2u;
            info.leafbrushNodes = zone.Memory().Alloc<ClipMapLeafBrushNode>(2u);
            auto& parent = info.leafbrushNodes[0];
            parent.leafBrushCount = -1;
            StoredBytes(parent.source)[0] = 1u;
            StoredBytes(parent.source)[2] = 0xFFu;
            StoredBytes(parent.source)[3] = 0xFFu;
            std::memcpy(StoredBytes(parent.source) + 8, SPLIT, sizeof(SPLIT));
            zone.m_pools.AddAsset<AssetClipMap>(std::make_unique<XAssetInfo<ClipMap>>(ASSET_TYPE_CLIPMAP, clipMap->name, clipMap));

            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }

        const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        const auto* info = (*loaded)->m_pools.GetAsset<AssetClipMap>("maps/mp/leaf_nodes.d3dbsp");
        REQUIRE(info);
        const auto& clipInfo = info->Asset()->info;
        REQUIRE(clipInfo.leafbrushNodesCount == 2u);
        CHECK(clipInfo.leafbrushNodes[0].leafBrushCount == -1);
        CHECK(std::memcmp(StoredBytes(clipInfo.leafbrushNodes[0].source) + 8, SPLIT, sizeof(SPLIT)) == 0);
        CHECK(clipInfo.leafbrushNodes[1].leafBrushCount == 0);
    }
} // namespace
