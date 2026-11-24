#include "Game/IW5Xenon/XModel/LoaderXModelSurfsIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/XModel/XModelFileIW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <string>

using namespace IW5Xenon;
using namespace IW5Xenon::xmodel_file;

namespace
{
    // Builds a console file: little-endian integers and strings, records as given.
    class FileBuilder
    {
    public:
        FileBuilder& Raw(const std::string& bytes)
        {
            m_data += bytes;
            return *this;
        }

        FileBuilder& U8(const std::uint8_t value)
        {
            m_data += static_cast<char>(value);
            return *this;
        }

        FileBuilder& U16(const std::uint16_t value)
        {
            return U8(static_cast<std::uint8_t>(value)).U8(static_cast<std::uint8_t>(value >> 8u));
        }

        FileBuilder& U32(const std::uint32_t value)
        {
            return U16(static_cast<std::uint16_t>(value)).U16(static_cast<std::uint16_t>(value >> 16u));
        }

        FileBuilder& String(const std::string& value)
        {
            return U16(static_cast<std::uint16_t>(value.size())).Raw(value);
        }

        FileBuilder& Data(const std::string& bytes)
        {
            return U8(static_cast<std::uint8_t>(Kind::DATA)).U32(static_cast<std::uint32_t>(bytes.size())).Raw(bytes);
        }

        FileBuilder& None()
        {
            return U8(static_cast<std::uint8_t>(Kind::NONE));
        }

        FileBuilder& Alias(const std::string& owner, const std::uint16_t surface, const std::uint32_t offset)
        {
            return U8(static_cast<std::uint8_t>(Kind::ALIAS)).String(owner).U16(surface).U32(offset);
        }

        [[nodiscard]] const std::string& Get() const
        {
            return m_data;
        }

    private:
        std::string m_data;
    };

    std::string SurfsRecord(const std::uint16_t count)
    {
        std::string record(XMODEL_SURFS_RECORD_SIZE, '\0');
        record[8] = static_cast<char>(count >> 8u);
        record[9] = static_cast<char>(count);
        record[0x10] = 0x5A;
        return record;
    }

    // A surface record: rigid vertices of 20 bytes (flags 0x28), the vertex and triangle counts, one rigid list.
    std::string SurfaceRecord(const std::uint16_t vertices, const std::uint16_t triangles, const std::uint32_t rigidLists)
    {
        std::string record(XSURFACE_RECORD_SIZE, '\0');
        record[1] = 0x28;
        record[2] = static_cast<char>(vertices >> 8u);
        record[3] = static_cast<char>(vertices);
        record[4] = static_cast<char>(triangles >> 8u);
        record[5] = static_cast<char>(triangles);
        record[0x43] = static_cast<char>(rigidLists);
        return record;
    }

    std::string TreeRecord(const std::uint8_t nodes, const std::uint8_t leaves)
    {
        std::string record(COLLISION_TREE_RECORD_SIZE, '\0');
        record[0x1B] = static_cast<char>(nodes);
        record[0x23] = static_cast<char>(leaves);
        return record;
    }

    std::string Bytes(const std::size_t count, const char first)
    {
        std::string bytes(count, '\0');
        for (auto i = 0uz; i < count; i++)
            bytes[i] = static_cast<char>(first + i);
        return bytes;
    }

    struct LoaderFixture
    {
        LoaderFixture()
            : zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX),
              creators(zone),
              context(zone, &creators, &ignored)
        {
            creators.AddAssetCreator(xmodel_surfs::CreateLoaderIW5Xenon(zone.Memory(), searchPath));
        }

        AssetCreationResult Load(const std::string& name)
        {
            return xmodel_surfs::CreateLoaderIW5Xenon(zone.Memory(), searchPath)->CreateAsset(name, context);
        }

        const XModelSurfs* Get(const std::string& name)
        {
            const auto* info = zone.m_pools.GetAsset(ASSET_TYPE_XMODEL_SURFS, name);
            return info ? static_cast<const XModelSurfs*>(info->m_ptr) : nullptr;
        }

        Zone zone;
        MockSearchPath searchPath;
        AssetCreatorCollection creators;
        IgnoredAssetLookup ignored;
        AssetCreationContext context;
    };

    std::string Header()
    {
        return std::string(XMODEL_SURFS_MAGIC, 4) + std::string("\x01\x00\x00\x00", 4);
    }
} // namespace

TEST_CASE("LoaderXModelSurfsIW5Xenon: Loads surfaces with their buffers, rigid lists and collision trees", "[iw5xenon][xmodel][loading]")
{
    LoaderFixture fixture;
    FileBuilder file;
    file.Raw(Header()).Raw(SurfsRecord(2u)).U8(1u).Raw(SurfaceRecord(2u, 1u, 1u)).Raw(SurfaceRecord(1u, 1u, 0u));
    // Surface 0: no blends, two vertices, one rigid list with a tree of one node and two leaves, one triangle.
    file.None().Data(Bytes(40u, 1)).U8(static_cast<std::uint8_t>(Kind::DATA)).Raw(std::string(RIGID_LIST_RECORD_SIZE, '\x07'));
    file.U8(static_cast<std::uint8_t>(Kind::DATA)).Raw(TreeRecord(1u, 2u)).Data(Bytes(16u, 0x30)).Data(Bytes(4u, 0x50));
    file.Data(Bytes(6u, 0x60));
    // Surface 1: its vertex is the second vertex of surface 0 and its triangle that of surface 0.
    file.None().Alias("", 0u, 20u).None().Alias("", 0u, 0u);
    fixture.searchPath.AddFileData(GetXModelSurfsFileName("surfs_a"), file.Get());

    REQUIRE(fixture.Load("surfs_a").HasBeenSuccessful());
    const auto* surfs = fixture.Get("surfs_a");
    REQUIRE(surfs);
    CHECK(std::string(surfs->name) == "surfs_a");
    CHECK(surfs->count == 2u);
    CHECK(surfs->source[0x10] == 0x5Au);
    REQUIRE(surfs->surfaces);

    const auto& first = surfs->surfaces[0];
    CHECK(first.vertexCount == 2u);
    CHECK(first.vertexStride == 20u);
    CHECK(first.blends == nullptr);
    REQUIRE(first.vertices);
    CHECK(first.vertices[39] == 40u);
    REQUIRE(first.rigidLists);
    CHECK(first.rigidCount == 1u);
    CHECK(first.rigidLists[0].source[0] == 7u);
    REQUIRE(first.rigidLists[0].tree);
    CHECK(first.rigidLists[0].tree->nodeCount == 1u);
    CHECK(first.rigidLists[0].tree->leafCount == 2u);
    REQUIRE(first.rigidLists[0].tree->leaves);
    CHECK(first.rigidLists[0].tree->leaves[3] == 0x53u);
    REQUIRE(first.triangles);
    CHECK(first.triangles[5] == 0x65u);

    // The aliases point into the buffers of the first surface, as the fastfile stores them.
    const auto& second = surfs->surfaces[1];
    CHECK(second.vertices == first.vertices + 20);
    CHECK(second.triangles == first.triangles);
    CHECK(second.rigidLists == nullptr);
}

TEST_CASE("LoaderXModelSurfsIW5Xenon: Points into the buffers of earlier surfaces of the zone", "[iw5xenon][xmodel][loading]")
{
    LoaderFixture fixture;
    FileBuilder owner;
    owner.Raw(Header()).Raw(SurfsRecord(1u)).U8(1u).Raw(SurfaceRecord(3u, 0u, 1u)).None().Data(Bytes(60u, 1));
    owner.U8(static_cast<std::uint8_t>(Kind::DATA)).Raw(std::string(RIGID_LIST_RECORD_SIZE, '\0')).None().None();
    fixture.searchPath.AddFileData(GetXModelSurfsFileName("surfs_owner"), owner.Get());

    FileBuilder user;
    user.Raw(Header()).Raw(SurfsRecord(1u)).U8(1u).Raw(SurfaceRecord(2u, 0u, 1u)).None().Alias("surfs_owner", 0u, 20u);
    user.U8(static_cast<std::uint8_t>(Kind::ALIAS)).String("surfs_owner").U16(0u).U32(0u).None();
    fixture.searchPath.AddFileData(GetXModelSurfsFileName("surfs_user"), user.Get());

    REQUIRE(fixture.Load("surfs_user").HasBeenSuccessful());
    const auto* ownerSurfs = fixture.Get("surfs_owner");
    const auto* userSurfs = fixture.Get("surfs_user");
    REQUIRE(ownerSurfs);
    REQUIRE(userSurfs);
    CHECK(userSurfs->surfaces[0].vertices == ownerSurfs->surfaces[0].vertices + 20);
    CHECK(userSurfs->surfaces[0].rigidLists == ownerSurfs->surfaces[0].rigidLists);
}

TEST_CASE("LoaderXModelSurfsIW5Xenon: Refuses buffers that do not match their counts", "[iw5xenon][xmodel][loading]")
{
    LoaderFixture fixture;
    FileBuilder shortVertices;
    shortVertices.Raw(Header()).Raw(SurfsRecord(1u)).U8(1u).Raw(SurfaceRecord(2u, 0u, 0u)).None().Data(Bytes(20u, 1)).None().None();
    fixture.searchPath.AddFileData(GetXModelSurfsFileName("short_vertices"), shortVertices.Get());

    FileBuilder outside;
    outside.Raw(Header()).Raw(SurfsRecord(2u)).U8(1u).Raw(SurfaceRecord(1u, 0u, 0u)).Raw(SurfaceRecord(1u, 0u, 0u));
    outside.None().Data(Bytes(20u, 1)).None().None().None().Alias("", 0u, 20u).None().None();
    fixture.searchPath.AddFileData(GetXModelSurfsFileName("outside"), outside.Get());

    FileBuilder trailing;
    trailing.Raw(Header()).Raw(SurfsRecord(0u)).U8(0u).U8(0u);
    fixture.searchPath.AddFileData(GetXModelSurfsFileName("trailing"), trailing.Get());

    CHECK(fixture.Load("short_vertices").HasFailed());
    CHECK(fixture.Load("outside").HasFailed());
    CHECK(fixture.Load("trailing").HasFailed());
    CHECK(fixture.Load("missing").HasTakenAction() == false);
}
