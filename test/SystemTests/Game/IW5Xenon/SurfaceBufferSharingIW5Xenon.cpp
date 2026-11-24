/*
This makes sure that the zone writer stores equal surface vertex and triangle buffers once, as the game's linker does in
every stock zone, and keeps blend buffers per surface, which stock zones store again when they are equal.

- Two XModelSurfs whose surfaces have equal vertices, triangles and blends in memory of their own
- The written zone loads with the second surface's vertices and triangles in the first surface's buffers
- Each surface keeps its own blends
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>

using namespace IW5Xenon;
namespace fs = std::filesystem;

namespace
{
    void PutBe16(std::uint8_t* p, const std::uint16_t value)
    {
        p[0] = static_cast<std::uint8_t>(value >> 8u);
        p[1] = static_cast<std::uint8_t>(value);
    }

    XModelSurfs* AddSurfs(Zone& zone, const char* name)
    {
        auto& memory = zone.Memory();
        auto* surfs = memory.Alloc<XModelSurfs>();
        surfs->name = memory.Dup(name);
        surfs->count = 1u;
        PutBe16(surfs->source + 8u, 1u);
        surfs->surfaces = memory.Alloc<XSurface>(1u);
        auto& surface = surfs->surfaces[0];
        surface.flags = 0x38u; // quantized, without color, deformed: 20-byte vertices
        surface.vertexStride = 20u;
        surface.vertexCount = 3u;
        surface.triangleCount = 1u;
        surface.blendCounts[1] = 3;
        surface.source[1] = surface.flags;
        PutBe16(surface.source + 2u, 3u);
        PutBe16(surface.source + 4u, 1u);
        PutBe16(surface.source + 0x12u, 3u);

        surface.vertices = static_cast<std::uint8_t*>(memory.AllocRaw(60u));
        for (auto i = 0u; i < 60u; i++)
            surface.vertices[i] = static_cast<std::uint8_t>(i * 7u + 1u);
        surface.triangles = static_cast<std::uint8_t*>(memory.AllocRaw(6u));
        for (auto i = 0u; i < 3u; i++)
            PutBe16(surface.triangles + i * 2u, static_cast<std::uint16_t>(i));
        surface.blends = static_cast<std::uint8_t*>(memory.AllocRaw(18u));
        for (auto i = 0u; i < 9u; i++)
            PutBe16(surface.blends + i * 2u, static_cast<std::uint16_t>(i % 3u == 2u ? 0x8000u : 0x40u));

        zone.m_pools.AddAsset<AssetXModelSurfs>(std::make_unique<XAssetInfo<XModelSurfs>>(ASSET_TYPE_XMODEL_SURFS, name, surfs));
        return surfs;
    }

    TEST_CASE("IW5 Xenon zone stores equal surface vertices and triangles once and blends per surface", "[iw5][xbox][system]")
    {
        Zone zone("SurfaceBufferSharingIW5Xenon", 0, GameId::IW5XENON, GamePlatform::XBOX);
        zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
        AddSurfs(zone, "first_surfs");
        AddSurfs(zone, "second_surfs");

        const auto path = oat::paths::GetTempDirectory("SurfaceBufferSharingIW5Xenon") / "SurfaceBufferSharingIW5Xenon.ff";
        {
            std::ofstream out(path, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(out, zone));
        }

        const auto loaded = ZoneLoading::LoadZone(path.string(), std::nullopt);
        REQUIRE(loaded);
        const auto* first = (*loaded)->m_pools.GetAsset<AssetXModelSurfs>("first_surfs");
        const auto* second = (*loaded)->m_pools.GetAsset<AssetXModelSurfs>("second_surfs");
        REQUIRE(first);
        REQUIRE(second);
        const auto& a = first->Asset()->surfaces[0];
        const auto& b = second->Asset()->surfaces[0];
        CHECK(b.vertices == a.vertices);
        CHECK(b.triangles == a.triangles);
        CHECK(b.blends != a.blends);
        CHECK(std::memcmp(a.blends, b.blends, 18u) == 0);
    }
} // namespace
