#include "Game/IW5Xenon/Tracer/LoaderTracerIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <string>

using namespace IW5Xenon;
using namespace Catch;

namespace
{
    Material* AddMaterial(Zone& zone, const std::string& name)
    {
        auto* material = zone.Memory().Alloc<Material>();
        material->name = zone.Memory().Dup(name.c_str());
        zone.m_pools.AddAsset<AssetMaterial>(std::make_unique<XAssetInfo<Material>>(ASSET_TYPE_MATERIAL, name, material));
        return material;
    }

    std::uint32_t BigEndian32(const std::uint8_t* bytes)
    {
        return (static_cast<std::uint32_t>(bytes[0]) << 24u) | (static_cast<std::uint32_t>(bytes[1]) << 16u) | (static_cast<std::uint32_t>(bytes[2]) << 8u)
               | bytes[3];
    }
} // namespace

TEST_CASE("LoaderTracerIW5Xenon: Loads a raw tracer", "[iw5xenon][tracer][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    auto* material = AddMaterial(zone, "tracer_material");

    MockSearchPath searchPath;
    searchPath.AddFileData("tracer/test_tracer",
                           R"(TRACER\material\tracer_material\drawInterval\3\speed\7500\beamLength\160\beamWidth\4\screwRadius\0.5\screwDist\100)"
                           R"(\colorR0\1\colorG0\0.5\colorB0\0.25\colorA0\1\colorR4\0.125)");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = tracer::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    REQUIRE(loader->CreateAsset("test_tracer", context).HasBeenSuccessful());

    const auto* info = zone.m_pools.GetAsset(ASSET_TYPE_TRACER, "test_tracer");
    REQUIRE(info);
    const auto* tracer = static_cast<const TracerDef*>(info->m_ptr);
    CHECK(std::string(tracer->name) == "test_tracer");
    CHECK(tracer->material == material);
    CHECK(tracer->drawInterval == 3u);
    CHECK(tracer->speed == Approx(7500.0f));
    CHECK(tracer->beamLength == Approx(160.0f));
    CHECK(tracer->screwDist == Approx(100.0f));
    CHECK(tracer->colors[0][1] == Approx(0.5f));
    CHECK(tracer->colors[4][0] == Approx(0.125f));

    // The record bytes hold the same values big-endian at their record offsets.
    CHECK(BigEndian32(&tracer->source[0x08]) == 3u);
    CHECK(BigEndian32(&tracer->source[0x0C]) == 0x45EA6000u); // 7500.0f
    CHECK(BigEndian32(&tracer->source[0x24]) == 0x3F000000u); // colorG0 0.5f
}
