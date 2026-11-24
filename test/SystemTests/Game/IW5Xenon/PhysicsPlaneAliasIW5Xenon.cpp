/*
This makes sure that a physics plane written once is aliased wherever it is used again, as retail collision maps do.

- The collision map `phys_planes` has two brushes; the first has two sides with adjacent planes and its planes array starts
  at its first side's plane, the second has one side that uses the first brush's second plane
- After the zone is loaded again, the first brush's planes array is its first side's plane and the second brush's side
  plane is the first brush's second side plane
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
    PhysicsBrush* MakeBrush(Zone& zone, PhysicsPlane* firstPlane, const std::uint16_t sideCount)
    {
        auto* brush = zone.Memory().Alloc<PhysicsBrush>();
        brush->sideCount = sideCount;
        StoredBytes(brush->source)[0x18] = static_cast<std::uint8_t>(sideCount >> 8u);
        StoredBytes(brush->source)[0x19] = static_cast<std::uint8_t>(sideCount);
        brush->sides = zone.Memory().Alloc<PhysicsBrushSide>(sideCount);
        for (auto i = 0u; i < sideCount; i++)
            brush->sides[i].plane = firstPlane + i;
        brush->planes = firstPlane;
        return brush;
    }

    TEST_CASE("IW5 Xenon aliases a physics plane written before", "[iw5][xbox][system]")
    {
        const std::string name = "PhysicsPlaneAliasIW5Xenon";
        const auto zonePath = (oat::paths::GetTempDirectory(name) / (name + ".ff")).string();
        {
            Zone zone(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            auto* planes = zone.Memory().Alloc<PhysicsPlane>(2u);
            std::memset(StoredBytes(planes[0].source), 0x11, sizeof(planes[0].source));
            std::memset(StoredBytes(planes[1].source), 0x22, sizeof(planes[1].source));

            auto* collmap = zone.Memory().Alloc<PhysCollmap>();
            collmap->name = "phys_planes";
            collmap->count = 2u;
            StoredBytes(collmap->source)[7] = 2u;
            collmap->geoms = zone.Memory().Alloc<PhysGeomInfo>(2u);
            collmap->geoms[0].brush = MakeBrush(zone, planes, 2u);
            collmap->geoms[1].brush = MakeBrush(zone, planes + 1, 1u);
            zone.m_pools.AddAsset<AssetPhysCollMap>(std::make_unique<XAssetInfo<PhysCollmap>>(ASSET_TYPE_PHYSCOLLMAP, collmap->name, collmap));

            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }

        const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        const auto* info = (*loaded)->m_pools.GetAsset<AssetPhysCollMap>("phys_planes");
        REQUIRE(info);
        const auto* collmap = info->Asset();
        REQUIRE(collmap->count == 2u);
        const auto* first = collmap->geoms[0].brush;
        const auto* second = collmap->geoms[1].brush;
        REQUIRE(first);
        REQUIRE(second);
        CHECK(first->planes == first->sides[0].plane);
        CHECK(second->sides[0].plane == first->sides[1].plane);
        CHECK(second->planes == first->sides[1].plane);
        CHECK(StoredBytes(first->sides[0].plane->source)[0] == 0x11u);
        CHECK(StoredBytes(first->sides[1].plane->source)[19] == 0x22u);
    }
} // namespace
