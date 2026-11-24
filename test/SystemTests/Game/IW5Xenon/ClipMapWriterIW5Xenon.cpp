#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

using namespace IW5Xenon;

namespace
{
    void PutBE32(std::uint8_t* data, const size_t offset, const std::uint32_t value)
    {
        data[offset] = static_cast<std::uint8_t>(value >> 24u);
        data[offset + 1u] = static_cast<std::uint8_t>(value >> 16u);
        data[offset + 2u] = static_cast<std::uint8_t>(value >> 8u);
        data[offset + 3u] = static_cast<std::uint8_t>(value);
    }

    void SetPlanes(ClipInfo& info, std::uint8_t* wire, ClipMapPlane* planes, const std::uint32_t count)
    {
        info.planeCount = static_cast<std::int32_t>(count);
        info.planes = planes;
        PutBE32(wire, 0u, count);
    }

    void SetBrushSides(ClipInfo& info, std::uint8_t* wire, ClipMapBrushSide* sides, const std::uint32_t count)
    {
        info.numBrushSides = count;
        info.brushsides = sides;
        PutBE32(wire, 0x10u, count);
    }

    ClipMapPlane* MakePlanes(Zone& zone, const size_t count, const std::uint8_t firstByte)
    {
        auto* planes = zone.Memory().Alloc<ClipMapPlane>(count);
        for (size_t i = 0; i < count; ++i)
            std::memset(StoredBytes(planes[i].source), static_cast<int>(firstByte + i), sizeof(planes[i].source));
        return planes;
    }

    // A clipmap whose inline ClipInfo owns two planes and whose pInfo, which the game loads in TEMP, owns one plane and
    // one brush side. The brush side's plane is the second plane of the inline ClipInfo, or, when selfReference is set,
    // the pInfo's own plane.
    ClipMap* MakeClipMap(Zone& zone, const char* name, const bool selfReference)
    {
        auto* clipMap = zone.Memory().Alloc<ClipMap>();
        clipMap->name = name;
        SetPlanes(clipMap->info, StoredBytes(clipMap->source) + CLIPMAP_INFO_OFFSET, MakePlanes(zone, 2u, 0x10u), 2u);

        auto* pInfo = zone.Memory().Alloc<ClipInfo>();
        SetPlanes(*pInfo, StoredBytes(pInfo->source), MakePlanes(zone, 1u, 0x40u), 1u);
        auto* side = zone.Memory().Alloc<ClipMapBrushSide>();
        side->plane = selfReference ? &pInfo->planes[0] : &clipMap->info.planes[1];
        SetBrushSides(*pInfo, StoredBytes(pInfo->source), side, 1u);
        clipMap->pInfo = pInfo;

        zone.m_pools.AddAsset<AssetClipMap>(std::make_unique<XAssetInfo<ClipMap>>(ASSET_TYPE_CLIPMAP, clipMap->name, clipMap));
        return clipMap;
    }

    struct CaptureErrors
    {
        std::ostringstream text;
        std::streambuf* original = std::cerr.rdbuf(text.rdbuf());

        ~CaptureErrors()
        {
            std::cerr.rdbuf(original);
        }
    };

    // The game reads an array of a ClipInfo in TEMP when its pointer is -1 and treats every other value as a block
    // offset, so the pInfo's own arrays must carry -1 markers: a stream insert marker (-2) would be read as an offset and
    // the plane would not come back. Arrays of the inline ClipInfo stay shared by alias.
    TEST_CASE("IW5 Xenon ClipInfo in TEMP is written with its own arrays and aliases to earlier ones", "[iw5][xbox][system]")
    {
        const std::string name = "ClipInfoTempIW5Xenon";
        const auto zonePath = (oat::paths::GetTempDirectory(name) / (name + ".ff")).string();
        {
            Zone zone(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            MakeClipMap(zone, "maps/mp/clipinfo_temp.d3dbsp", false);
            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }

        const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        const auto* info = (*loaded)->m_pools.GetAsset<AssetClipMap>("maps/mp/clipinfo_temp.d3dbsp");
        REQUIRE(info);
        const auto* clipMap = info->Asset();
        REQUIRE(clipMap->info.planeCount == 2);
        REQUIRE(clipMap->pInfo);
        REQUIRE(clipMap->pInfo->planeCount == 1);
        REQUIRE(clipMap->pInfo->planes);
        CHECK(StoredBytes(clipMap->pInfo->planes[0].source)[0] == 0x40u);
        CHECK(StoredBytes(clipMap->pInfo->planes[0].source)[19] == 0x40u);
        REQUIRE(clipMap->pInfo->numBrushSides == 1u);
        REQUIRE(clipMap->pInfo->brushsides);
        CHECK(clipMap->pInfo->brushsides[0].plane == &clipMap->info.planes[1]);
    }

    // A pointer into an array that a ClipInfo in TEMP writes itself has no stored form. The writer refuses the asset
    // before it writes any part of the record and names the clipmap.
    TEST_CASE("IW5 Xenon ClipInfo in TEMP that refers to its own planes is refused with the clipmap name", "[iw5][xbox][system]")
    {
        Zone zone("ClipInfoTempSelfIW5Xenon", 0, GameId::IW5XENON, GamePlatform::XBOX);
        zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
        MakeClipMap(zone, "maps/mp/clipinfo_self.d3dbsp", true);

        CaptureErrors errors;
        std::ostringstream stream(std::ios::binary);
        REQUIRE_FALSE(ZoneWriting::WriteZone(stream, zone));
        const auto message = errors.text.str();
        CHECK(message.find("maps/mp/clipinfo_self.d3dbsp") != std::string::npos);
        CHECK(message.find("own planes") != std::string::npos);
    }

    // TU24 creates one D3D vertex declaration per vertex shader routing that can place every stream of the declaration:
    // 12 bytes per stream plus 56, each allocation aligned to 16 bytes in the CALLBACK block.
    TEST_CASE("IW5 Xenon CALLBACK size of a vertex declaration follows its routings", "[iw5][xbox][system]")
    {
        VertexDeclaration declaration{};

        // One stream from source 0: every one of the 21 routings places it.
        declaration.streamCount = 1u;
        declaration.routing[0].source = 0u;
        CHECK(ContentWriter::CallbackVertexDeclaration(0u, declaration) == 20u * 80u + 68u);

        // Source 1 has no register in the last routing.
        declaration.routing[0].source = 1u;
        CHECK(ContentWriter::CallbackVertexDeclaration(0u, declaration) == 19u * 80u + 68u);

        // Source 8 has a register only in routings 13, 16 and 19; two streams take 80 bytes each.
        declaration.streamCount = 2u;
        declaration.routing[0].source = 0u;
        declaration.routing[1].source = 8u;
        CHECK(ContentWriter::CallbackVertexDeclaration(0u, declaration) == 2u * 80u + 80u);

        // The used size is aligned before each request.
        declaration.streamCount = 1u;
        declaration.routing[0].source = 0u;
        CHECK(ContentWriter::CallbackVertexDeclaration(4u, declaration) == 16u + 20u * 80u + 68u);
        CHECK(ContentWriter::CallbackRequest(5u, 16u, 4u) == 24u);
        CHECK(ContentWriter::CallbackRequest(16u, 16u, 16u) == 32u);
    }

    TEST_CASE("IW5 Xenon vertex declarations the game cannot create are refused", "[iw5][xbox][system]")
    {
        VertexDeclaration declaration{};
        declaration.streamCount = 14u;
        CHECK_THROWS(ContentWriter::CallbackVertexDeclaration(0u, declaration));

        declaration.streamCount = 1u;
        declaration.routing[0].source = 9u;
        CHECK_THROWS(ContentWriter::CallbackVertexDeclaration(0u, declaration));
    }
} // namespace
