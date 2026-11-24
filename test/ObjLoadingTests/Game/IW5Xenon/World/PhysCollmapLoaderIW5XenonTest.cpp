#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/World/LoaderPhysCollmapIW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <string>

using namespace IW5Xenon;

namespace
{
    std::uint32_t Be32(const std::uint8_t* p)
    {
        return static_cast<std::uint32_t>(p[0]) << 24u | static_cast<std::uint32_t>(p[1]) << 16u | static_cast<std::uint32_t>(p[2]) << 8u | p[3];
    }

    struct Fixture
    {
        Zone zone{"MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX};
        MockSearchPath searchPath;
        AssetCreatorCollection creators{zone};
        IgnoredAssetLookup ignored;
        AssetCreationContext context{zone, &creators, &ignored};

        AssetCreationResult Load(const std::string& json)
        {
            searchPath.AddFileData("physcollmap/com_box.json", json);
            return phys_collmap::CreateLoaderIW5Xenon(zone.Memory(), searchPath)->CreateAsset("com_box", context);
        }
    };

    constexpr auto COLLMAP = R"({"_type": "physcollmap", "_version": 1, "_game": "iw5xenon",
        "mass": {"centerOfMass": [1.0, 0, 0]}, "bounds": {"midPoint": [0, 0, 2.0], "halfSize": [4.0, 4.0, 4.0]}, "count": 2,
        "geoms": [
            {"type": 1, "orientation": [[1.0, 0, 0], [0, 1.0, 0], [0, 0, 1.0]],
             "brush": {"numsides": 2, "glassPieceIndex": 7, "sides": [{"plane": 0, "materialNum": 3}, {"plane": 1, "edgeCount": 2}],
                       "baseAdjacentSide": "0102", "axialMaterialNum": [[-1, 0, 1], [2, 3, 4]], "totalEdgeCount": 2, "planes": 0}},
            {"type": 2, "brush": {"numsides": 1, "sides": [{"plane": 1}], "planes": 2}}],
        "planes": [{"normal": [1.0, 0, 0], "dist": 8.0, "type": 0, "signbits": 0, "pad": [0, 0]},
                   {"normal": [0, 1.0, 0], "dist": 16.0, "type": 1}, {"normal": [0, 0, 1.0], "dist": 32.0, "type": 2}]})";
} // namespace

TEST_CASE("PhysCollmapLoaderIW5Xenon: Creates a collmap whose brushes share its planes", "[iw5xenon][world][loading]")
{
    Fixture f;
    REQUIRE(f.Load(COLLMAP).HasBeenSuccessful());

    const auto* collmap = f.zone.m_pools.GetAsset<AssetPhysCollMap>("com_box")->Asset();
    CHECK(std::string(collmap->name) == "com_box");
    CHECK(Be32(StoredBytes(collmap->source) + 12u) == 0x3F800000u);
    CHECK(Be32(StoredBytes(collmap->source) + 56u) == 0x40000000u);
    REQUIRE(collmap->count == 2u);
    CHECK(Be32(StoredBytes(collmap->source) + 4u) == 2u);

    const auto& first = *collmap->geoms[0].brush;
    CHECK(Be32(StoredBytes(collmap->geoms[0].source) + 4u) == 1u);
    CHECK(Be32(StoredBytes(collmap->geoms[0].source) + 8u) == 0x3F800000u);
    CHECK(first.sideCount == 2u);
    CHECK(StoredBytes(first.source)[0x19] == 2u);
    CHECK(StoredBytes(first.source)[0x1B] == 7u);
    CHECK(StoredBytes(first.source)[0x24] == 0xFFu);
    CHECK(StoredBytes(first.source)[0x2F] == 4u);
    CHECK(StoredBytes(first.sides[0].source)[5] == 3u);
    CHECK(StoredBytes(first.sides[1].source)[7] == 2u);
    REQUIRE(first.adjacency);
    CHECK(first.adjacencyByteCount == 2u);
    CHECK(first.adjacency[1] == 2u);
    // The plane run starts at the first side's plane and continues over the second's
    CHECK(first.planes == first.sides[0].plane);
    CHECK(first.planes + 1 == first.sides[1].plane);
    CHECK(Be32(StoredBytes(first.planes[1].source) + 12u) == 0x41800000u);

    const auto& second = *collmap->geoms[1].brush;
    CHECK(second.sides[0].plane == first.sides[1].plane);
    CHECK(second.planes == first.planes + 2);
    CHECK(StoredBytes(second.planes[0].source)[16] == 2u);
    CHECK(second.adjacency == nullptr);
}

TEST_CASE("PhysCollmapLoaderIW5Xenon: Refuses plane indices outside its planes", "[iw5xenon][world][loading]")
{
    Fixture f;
    const auto result = f.Load(R"({"_type": "physcollmap", "_version": 1, "geoms": [{"brush": {"numsides": 2, "planes": 1}}],
        "planes": [{"dist": 1.0}, {"dist": 2.0}]})");
    CHECK(result.HasTakenAction());
    CHECK_FALSE(result.HasBeenSuccessful());
}

TEST_CASE("PhysCollmapLoaderIW5Xenon: Refuses a side count that does not match its sides", "[iw5xenon][world][loading]")
{
    Fixture f;
    const auto result = f.Load(R"({"_type": "physcollmap", "_version": 1, "geoms": [{"brush": {"numsides": 2, "sides": [{"plane": 0}]}}],
        "planes": [{"dist": 1.0}]})");
    CHECK(result.HasTakenAction());
    CHECK_FALSE(result.HasBeenSuccessful());
}

TEST_CASE("PhysCollmapLoaderIW5Xenon: Takes a plane of another collmap from that collmap", "[iw5xenon][world][loading]")
{
    Fixture f;
    f.searchPath.AddFileData("physcollmap/first.json", R"({"_type": "physcollmap", "_version": 1,
        "geoms": [{"brush": {"numsides": 2, "sides": [{"plane": 0}, {"plane": 1}]}}], "planes": [{"dist": 1.0}, {"dist": 2.0}]})");
    f.searchPath.AddFileData("physcollmap/second.json", R"({"_type": "physcollmap", "_version": 1,
        "geoms": [{"brush": {"numsides": 1, "sides": [{"plane": {"collmap": "first", "plane": 1}}], "planes": {"collmap": "first", "plane": 1}}}],
        "planes": []})");
    f.creators.AddAssetCreator(phys_collmap::CreateLoaderIW5Xenon(f.zone.Memory(), f.searchPath));
    auto* second = f.context.LoadDependency<AssetPhysCollMap>("second");
    REQUIRE(second);
    const auto* first = f.zone.m_pools.GetAsset<AssetPhysCollMap>("first");
    REQUIRE(first);

    const auto& firstBrush = *first->Asset()->geoms[0].brush;
    const auto& secondBrush = *second->Asset()->geoms[0].brush;
    CHECK(secondBrush.sides[0].plane == firstBrush.sides[1].plane);
    CHECK(secondBrush.planes == firstBrush.sides[1].plane);
    CHECK(second->m_dependencies.size() == 1u);
}
