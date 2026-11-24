#include "Game/IW5Xenon/XModel/XModelSurfsDumperIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/XModel/XModelFileIW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <nlohmann/json.hpp>
#include <string>

using namespace IW5Xenon;
using namespace IW5Xenon::xmodel_file;

namespace
{
    // One surface of rigid 20-byte vertices (flags 0x28) without triangles or rigid lists.
    XSurface* GivenSurfaces(Zone& zone, const std::string& name, std::uint8_t* vertices, const std::uint16_t vertexCount)
    {
        auto* surfs = zone.Memory().Alloc<XModelSurfs>();
        surfs->name = zone.Memory().Dup(name.c_str());
        surfs->count = 1u;
        surfs->source[9] = 1u;
        surfs->surfaces = zone.Memory().Alloc<XSurface>();
        auto& surface = surfs->surfaces[0];
        surface.source[1] = 0x28u;
        surface.source[3] = static_cast<std::uint8_t>(vertexCount);
        surface.flags = 0x28u;
        surface.vertexStride = 20u;
        surface.vertexCount = vertexCount;
        surface.vertices = vertices;
        zone.m_pools.AddAsset<AssetXModelSurfs>(std::make_unique<XAssetInfo<XModelSurfs>>(ASSET_TYPE_XMODEL_SURFS, name, surfs));
        return &surface;
    }

    std::uint32_t Le32(const std::string& data, const std::size_t at)
    {
        return static_cast<std::uint8_t>(data[at]) | static_cast<std::uint8_t>(data[at + 1u]) << 8u | static_cast<std::uint8_t>(data[at + 2u]) << 16u
               | static_cast<std::uint32_t>(static_cast<std::uint8_t>(data[at + 3u])) << 24u;
    }
} // namespace

TEST_CASE("XModelSurfsDumperIW5Xenon: Writes a buffer once and later surfaces as aliases into it", "[iw5xenon][xmodel][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

    auto* vertices = zone.Memory().Alloc<std::uint8_t>(60u);
    for (auto i = 0u; i < 60u; i++)
        vertices[i] = static_cast<std::uint8_t>(i);
    GivenSurfaces(zone, "surfs_owner", vertices, 3u);
    GivenSurfaces(zone, "surfs_user", vertices + 20, 2u);

    xmodel_surfs::DumperIW5Xenon dumper;
    dumper.Dump(context);

    // magic, version, the 36-byte record, surfaces present, the 128-byte surface record, then the buffers.
    constexpr auto buffers = 8u + XMODEL_SURFS_RECORD_SIZE + 1u + XSURFACE_RECORD_SIZE;

    const auto* ownerFile = mockOutput.GetMockedFile(GetXModelSurfsFileName("surfs_owner"));
    REQUIRE(ownerFile);
    const auto owner = ownerFile->AsString();
    REQUIRE(owner.size() == buffers + 1u + 1u + 4u + 60u + 1u + 1u);
    CHECK(owner.substr(0u, 4u) == "X5XS");
    CHECK(owner[buffers] == static_cast<char>(Kind::NONE));
    CHECK(owner[buffers + 1u] == static_cast<char>(Kind::DATA));
    CHECK(Le32(owner, buffers + 2u) == 60u);
    CHECK(owner[buffers + 6u + 59u] == 59);

    const auto* userFile = mockOutput.GetMockedFile(GetXModelSurfsFileName("surfs_user"));
    REQUIRE(userFile);
    const auto user = userFile->AsString();
    // The vertices alias the owner's surface 0 at byte 20.
    const auto alias = buffers + 1u;
    CHECK(user[alias] == static_cast<char>(Kind::ALIAS));
    CHECK(user.substr(alias + 1u, 2u) == std::string("\x0B\x00", 2));
    CHECK(user.substr(alias + 3u, 11u) == "surfs_owner");
    CHECK(user.substr(alias + 14u, 2u) == std::string("\x00\x00", 2));
    CHECK(Le32(user, alias + 16u) == 20u);
    CHECK(user.size() == alias + 20u + 1u + 1u);
}

TEST_CASE("XModelSurfsDumperIW5Xenon: Names the model that builds surfaces without their console file", "[iw5xenon][xmodel][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

    auto* vertices = zone.Memory().Alloc<std::uint8_t>(60u);
    GivenSurfaces(zone, "lod_surfs", vertices, 3u);
    GivenSurfaces(zone, "unused_surfs", vertices, 3u);
    auto* model = zone.Memory().Alloc<XModel>();
    model->name = zone.Memory().Dup("builder");
    model->lodInfo[0].modelSurfs = zone.m_pools.GetAsset<AssetXModelSurfs>("lod_surfs")->Asset();
    zone.m_pools.AddAsset<AssetXModel>(std::make_unique<XAssetInfo<XModel>>(ASSET_TYPE_XMODEL, "builder", model));

    xmodel_surfs::DumperIW5Xenon dumper;
    dumper.Dump(context);

    const auto* jsonFile = mockOutput.GetMockedFile("xmodelsurfs/lod_surfs.json");
    REQUIRE(jsonFile);
    const auto json = nlohmann::json::parse(jsonFile->AsString());
    CHECK(json.at("_type") == "xmodelsurfs");
    CHECK(json.at("_version") == 1);
    CHECK(json.at("model") == "builder");
    // Surfaces no model of the zone uses have no model to be built by.
    CHECK_FALSE(mockOutput.GetMockedFile("xmodelsurfs/unused_surfs.json"));
}
