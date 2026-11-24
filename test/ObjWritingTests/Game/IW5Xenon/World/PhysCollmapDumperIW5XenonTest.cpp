#include "Game/IW5Xenon/World/PhysCollmapDumperIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <bit>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <initializer_list>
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

    struct Dumping
    {
        Zone zone{"MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX};
        MockSearchPath objPath;
        MockOutputPath output;

        Dumping()
        {
            zone.Register();
        }

        void Dump()
        {
            AssetDumpingContext context(zone, "", output, objPath, std::nullopt);
            phys_collmap::DumperIW5Xenon().Dump(context);
        }

        PhysicsPlane* Planes(const size_t count, const float firstDist)
        {
            auto* planes = zone.Memory().Alloc<PhysicsPlane>(count);
            for (size_t i = 0u; i < count; i++)
                PutBe32(StoredBytes(planes[i].source) + 12u, std::bit_cast<std::uint32_t>(firstDist + static_cast<float>(i)));
            return planes;
        }

        PhysicsBrush* Brush(const std::initializer_list<PhysicsPlane*> sidePlanes, PhysicsPlane* planes)
        {
            auto* brush = zone.Memory().Alloc<PhysicsBrush>();
            brush->sideCount = static_cast<std::uint16_t>(sidePlanes.size());
            StoredBytes(brush->source)[0x19] = static_cast<std::uint8_t>(sidePlanes.size());
            brush->sides = zone.Memory().Alloc<PhysicsBrushSide>(sidePlanes.size());
            size_t i = 0u;
            for (auto* plane : sidePlanes)
            {
                brush->sides[i].plane = plane;
                StoredBytes(brush->sides[i].source)[5] = static_cast<std::uint8_t>(10u + i);
                i++;
            }
            brush->planes = planes;
            return brush;
        }

        PhysCollmap* Add(const char* name, const std::initializer_list<PhysicsBrush*> brushes)
        {
            auto* collmap = zone.Memory().Alloc<PhysCollmap>();
            collmap->name = name;
            collmap->count = static_cast<std::uint32_t>(brushes.size());
            collmap->geoms = zone.Memory().Alloc<PhysGeomInfo>(brushes.size());
            size_t i = 0u;
            for (auto* brush : brushes)
            {
                collmap->geoms[i].brush = brush;
                PutBe32(StoredBytes(collmap->geoms[i].source) + 4u, static_cast<std::uint32_t>(i + 1u));
                i++;
            }
            PutBe32(StoredBytes(collmap->source) + 12u, 0x3F800000u);
            zone.m_pools.AddAsset<AssetPhysCollMap>(std::make_unique<XAssetInfo<PhysCollmap>>(ASSET_TYPE_PHYSCOLLMAP, name, collmap));
            return collmap;
        }

        nlohmann::json Json(const std::string& name) const
        {
            const auto* file = output.GetMockedFile(name);
            REQUIRE(file);
            return nlohmann::json::parse(file->AsString());
        }
    };
} // namespace

TEST_CASE("PhysCollmapDumperIW5Xenon: Indexes planes in the order the fastfile stores them", "[iw5xenon][world][dumper]")
{
    Dumping d;
    // Two side planes, the first brush's plane run starting at them; the second brush reuses a side plane and has a plane
    // array of its own.
    auto* sidePlanes = d.Planes(2u, 1.0f);
    auto* ownPlanes = d.Planes(1u, 9.0f);
    d.Add("com_box", {d.Brush({&sidePlanes[0], &sidePlanes[1]}, sidePlanes), d.Brush({&sidePlanes[1]}, ownPlanes), nullptr});
    d.Dump();

    const auto j = d.Json("physcollmap/com_box.json");
    CHECK(j["_type"] == "physcollmap");
    CHECK(j["mass"]["centerOfMass"][0] == 1.0);
    CHECK(j["count"] == 3);
    REQUIRE(j["planes"].size() == 3u);
    CHECK(j["planes"][0]["dist"] == 1.0);
    CHECK(j["planes"][1]["dist"] == 2.0);
    CHECK(j["planes"][2]["dist"] == 9.0);

    const auto& geoms = j["geoms"];
    REQUIRE(geoms.size() == 3u);
    CHECK(geoms[0]["type"] == 1);
    const auto& first = geoms[0]["brush"];
    CHECK(first["numsides"] == 2);
    CHECK(first["sides"][0]["plane"] == 0);
    CHECK(first["sides"][1]["plane"] == 1);
    CHECK(first["sides"][1]["materialNum"] == 11);
    CHECK(first["planes"] == 0);
    CHECK(first["baseAdjacentSide"].is_null());
    const auto& second = geoms[1]["brush"];
    CHECK(second["sides"][0]["plane"] == 1);
    CHECK(second["planes"] == 2);
    CHECK(geoms[2]["brush"].is_null());
}

TEST_CASE("PhysCollmapDumperIW5Xenon: Refers to the planes of a collmap stored before it", "[iw5xenon][world][dumper]")
{
    Dumping d;
    // The second collmap's brush shares the first's side plane and starts its plane run there
    auto* planes = d.Planes(2u, 1.0f);
    d.Add("first", {d.Brush({&planes[0], &planes[1]}, nullptr)});
    d.Add("second", {d.Brush({&planes[1]}, &planes[1])});
    d.Dump();

    const auto first = d.Json("physcollmap/first.json");
    CHECK(first["planes"].size() == 2u);
    const auto second = d.Json("physcollmap/second.json");
    CHECK(second["planes"].empty());
    const auto& side = second["geoms"][0]["brush"]["sides"][0]["plane"];
    CHECK(side["collmap"] == "first");
    CHECK(side["plane"] == 1);
    CHECK(second["geoms"][0]["brush"]["planes"]["collmap"] == "first");
    CHECK(second["geoms"][0]["brush"]["planes"]["plane"] == 1);
}
