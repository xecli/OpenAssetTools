/*
This makes sure that path data without nodes keeps its node arrays, as the game's linker writes them.

- The path data `maps/mp/path_empty.d3dbsp` has no nodes but both node arrays
- After the zone is loaded again, the node array is still present
- An array that starts where the empty node array lies (a clipmap's materials, aliased by its pInfo) loads its aliases
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <fstream>
#include <memory>
#include <string>

using namespace IW5Xenon;

namespace
{
    TEST_CASE("IW5 Xenon keeps the node arrays of path data without nodes", "[iw5][xbox][system]")
    {
        const std::string name = "PathDataEmptyIW5Xenon";
        const auto zonePath = (oat::paths::GetTempDirectory(name) / (name + ".ff")).string();
        {
            Zone zone(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            auto* path = zone.Memory().Alloc<IW5::PathData>();
            path->name = "maps/mp/path_empty.d3dbsp";
            path->nodeCount = 0u;
            path->nodes = zone.Memory().Alloc<IW5::pathnode_t>(1u);
            path->basenodes = zone.Memory().Alloc<IW5::pathbasenode_t>(1u);
            zone.m_pools.AddAsset<AssetPathData>(std::make_unique<XAssetInfo<IW5::PathData>>(ASSET_TYPE_PATHDATA, path->name, path));

            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }

        const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        const auto* info = (*loaded)->m_pools.GetAsset<AssetPathData>("maps/mp/path_empty.d3dbsp");
        REQUIRE(info);
        CHECK(info->Asset()->nodeCount == 0u);
        CHECK(info->Asset()->nodes != nullptr);
        // The base nodes are runtime memory, which this zone has none of: only the node array can be read back here.
    }

    // The empty node array holds nothing at its address, where the clipmap's materials then start (the clipmap's name is
    // the path data's, so it is not written again). The pInfo's alias to those materials must load as them.
    TEST_CASE("IW5 Xenon loads an alias into an array that starts where empty path data nodes lie", "[iw5][xbox][system]")
    {
        const std::string name = "PathDataEmptyThenClipMapIW5Xenon";
        const auto zonePath = (oat::paths::GetTempDirectory(name) / (name + ".ff")).string();
        const auto putBe32 = [](std::uint8_t* data, const std::uint32_t value)
        {
            data[0] = static_cast<std::uint8_t>(value >> 24u);
            data[1] = static_cast<std::uint8_t>(value >> 16u);
            data[2] = static_cast<std::uint8_t>(value >> 8u);
            data[3] = static_cast<std::uint8_t>(value);
        };
        {
            Zone zone(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            auto* path = zone.Memory().Alloc<IW5::PathData>();
            path->name = "maps/mp/shared.d3dbsp";
            path->nodes = zone.Memory().Alloc<IW5::pathnode_t>(1u);
            zone.m_pools.AddAsset<AssetPathData>(std::make_unique<XAssetInfo<IW5::PathData>>(ASSET_TYPE_PATHDATA, path->name, path));

            auto* clipMap = zone.Memory().Alloc<ClipMap>();
            clipMap->name = "maps/mp/shared.d3dbsp";
            auto* materials = zone.Memory().Alloc<ClipMapMaterial>(1u);
            materials[0].name = "clip_material";
            clipMap->info.materials = materials;
            clipMap->info.numMaterials = 1u;
            putBe32(StoredBytes(clipMap->source) + CLIPMAP_INFO_OFFSET + 8u, 1u);
            auto* pInfo = zone.Memory().Alloc<ClipInfo>();
            pInfo->materials = materials;
            pInfo->numMaterials = 1u;
            putBe32(StoredBytes(pInfo->source) + 8u, 1u);
            clipMap->pInfo = pInfo;
            zone.m_pools.AddAsset<AssetClipMap>(std::make_unique<XAssetInfo<ClipMap>>(ASSET_TYPE_CLIPMAP, clipMap->name, clipMap));

            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }

        const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        const auto* info = (*loaded)->m_pools.GetAsset<AssetClipMap>("maps/mp/shared.d3dbsp");
        REQUIRE(info);
        const auto* clipMap = info->Asset();
        REQUIRE(clipMap->info.materials);
        REQUIRE(clipMap->pInfo);
        CHECK(clipMap->pInfo->materials == clipMap->info.materials);
    }
} // namespace
