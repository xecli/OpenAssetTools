#include "Game/IW5Xenon/XModel/LoaderXModelIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/XModel/XModelFileIW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <bit>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <string>

using namespace IW5Xenon;
using namespace IW5Xenon::xmodel_file;

namespace
{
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

        FileBuilder& NoString()
        {
            return U16(NO_STRING);
        }

        FileBuilder& Data(const std::string& bytes)
        {
            return U8(static_cast<std::uint8_t>(Kind::DATA)).U32(static_cast<std::uint32_t>(bytes.size())).Raw(bytes);
        }

        FileBuilder& None()
        {
            return U8(static_cast<std::uint8_t>(Kind::NONE));
        }

        FileBuilder& Alias(const std::string& owner, const std::uint32_t offset)
        {
            return U8(static_cast<std::uint8_t>(Kind::ALIAS)).String(owner).U32(offset);
        }

        [[nodiscard]] const std::string& Get() const
        {
            return m_data;
        }

    private:
        std::string m_data;
    };

    // A model record with two bones, one of them a root, and no surfaces.
    std::string ModelRecord()
    {
        std::string record(XMODEL_RECORD_SIZE, '\0');
        record[4] = 2;
        record[5] = 1;
        record[0x08] = 0x3F;
        record[0x09] = static_cast<char>(0x80);
        return record;
    }

    std::string Header()
    {
        return std::string(XMODEL_MAGIC, 4) + std::string("\x01\x00\x00\x00", 4);
    }

    // The model's tail: no materials, no LODs, no collision surfaces, bone info, no surface info, no physics.
    void Tail(FileBuilder& file)
    {
        file.U8(0u).NoString().NoString().NoString().NoString().None().Data(std::string(2u * BONE_INFO_SIZE, '\x11')).None().NoString().NoString();
    }

    struct LoaderFixture
    {
        LoaderFixture()
            : zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX),
              creators(zone),
              context(zone, &creators, &ignored)
        {
            creators.AddAssetCreator(xmodel::CreateLoaderIW5Xenon(zone.Memory(), searchPath, zone));
        }

        AssetCreationResult Load(const std::string& name)
        {
            return xmodel::CreateLoaderIW5Xenon(zone.Memory(), searchPath, zone)->CreateAsset(name, context);
        }

        const XAssetInfo<XModel>* Get(const std::string& name)
        {
            return static_cast<const XAssetInfo<XModel>*>(zone.m_pools.GetAsset(ASSET_TYPE_XMODEL, name));
        }

        Zone zone;
        MockSearchPath searchPath;
        AssetCreatorCollection creators;
        IgnoredAssetLookup ignored;
        AssetCreationContext context;
    };
} // namespace

TEST_CASE("LoaderXModelIW5Xenon: Loads a model from its console file", "[iw5xenon][xmodel][loading]")
{
    LoaderFixture fixture;
    FileBuilder file;
    file.Raw(Header()).Raw(ModelRecord()).U8(static_cast<std::uint8_t>(Kind::DATA)).U16(2u).String("tag_origin").String("j_main");
    file.Data(std::string(1u, '\0')).Data(std::string(8u, '\x22')).Data(std::string(12u, '\x33')).Data("\x01\x02").Data(std::string(64u, '\x44'));
    Tail(file);
    fixture.searchPath.AddFileData(GetXModelFileName("model_a"), file.Get());

    REQUIRE(fixture.Load("model_a").HasBeenSuccessful());
    const auto* info = fixture.Get("model_a");
    REQUIRE(info);
    const auto& model = *info->Asset();
    CHECK(std::string(model.name) == "model_a");
    CHECK(model.boneCount == 2u);
    CHECK(model.rootBoneCount == 1u);
    CHECK(std::bit_cast<std::uint32_t>(model.scale) >> 24u == 0x3Fu);

    // The bone names are script strings of the zone, added sorted by value and stored big-endian.
    REQUIRE(model.boneData[0]);
    CHECK(fixture.zone.m_script_strings[model.BoneName(0)] == "tag_origin");
    CHECK(fixture.zone.m_script_strings[model.BoneName(1)] == "j_main");
    CHECK(model.BoneName(1) < model.BoneName(0));
    CHECK(info->m_used_script_strings.size() == 2u);

    REQUIRE(model.boneData[3]);
    CHECK(model.boneData[3][11] == 0x33u);
    REQUIRE(model.boneData[4]);
    CHECK(model.boneData[4][1] == 2u);
    REQUIRE(model.boneInfo);
    CHECK(model.boneInfo[55] == 0x11u);
    CHECK(model.materials == nullptr);
    CHECK(model.lodInfo[0].modelSurfs == nullptr);
    CHECK(model.collisionSurfaces == nullptr);
    CHECK(model.physPreset == nullptr);
}

TEST_CASE("LoaderXModelIW5Xenon: Points bone arrays into the arrays of an earlier model", "[iw5xenon][xmodel][loading]")
{
    LoaderFixture fixture;
    FileBuilder owner;
    owner.Raw(Header()).Raw(ModelRecord()).U8(static_cast<std::uint8_t>(Kind::DATA)).U16(2u).String("tag_origin").String("j_main");
    owner.Data(std::string(1u, '\0')).Data(std::string(8u, '\x22')).Data(std::string(12u, '\x33')).Data("\x01\x02").Data(std::string(64u, '\x44'));
    Tail(owner);
    fixture.searchPath.AddFileData(GetXModelFileName("model_owner"), owner.Get());

    FileBuilder user;
    user.Raw(Header()).Raw(ModelRecord());
    for (auto array = 0u; array < BONE_ARRAY_COUNT; array++)
        user.Alias("model_owner", 0u);
    Tail(user);
    fixture.searchPath.AddFileData(GetXModelFileName("model_user"), user.Get());

    REQUIRE(fixture.Load("model_user").HasBeenSuccessful());
    const auto* ownerInfo = fixture.Get("model_owner");
    const auto* userInfo = fixture.Get("model_user");
    REQUIRE(ownerInfo);
    REQUIRE(userInfo);
    for (auto array = 0u; array < BONE_ARRAY_COUNT; array++)
        CHECK(userInfo->Asset()->boneData[array] == ownerInfo->Asset()->boneData[array]);
    CHECK(userInfo->m_used_script_strings.size() == 2u);
}

TEST_CASE("LoaderXModelIW5Xenon: Refuses bone arrays that do not match the bone counts", "[iw5xenon][xmodel][loading]")
{
    LoaderFixture fixture;
    FileBuilder names;
    names.Raw(Header()).Raw(ModelRecord()).U8(static_cast<std::uint8_t>(Kind::DATA)).U16(1u).String("tag_origin");
    fixture.searchPath.AddFileData(GetXModelFileName("one_name"), names.Get());

    FileBuilder parents;
    parents.Raw(Header()).Raw(ModelRecord()).None().Data(std::string(2u, '\0'));
    fixture.searchPath.AddFileData(GetXModelFileName("two_parents"), parents.Get());

    CHECK(fixture.Load("one_name").HasFailed());
    CHECK(fixture.Load("two_parents").HasFailed());
}
