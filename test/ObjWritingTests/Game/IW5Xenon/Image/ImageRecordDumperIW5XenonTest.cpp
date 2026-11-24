#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Image/ImageDumperIW5Xenon.h"
#include "Image/GfxImageRecordIW5Xenon.h"
#include "Image/Texture.h"
#include "Image/XenosTexture.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <format>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace
{
    // An image with its pixels in the zone: a tiled 16x16 B8G8R8A8 texture as the console lays it out, with semantic 7,
    // category 2 and flags 4, which a texture file does not carry.
    Image* GivenStoredImage(Zone& zone, const std::string& name, std::string& recordHex)
    {
        image::Texture2D texture(&image::format::B8_G8_R8_A8, 16u, 16u);
        texture.Allocate();
        auto* pixels = texture.GetBufferForMipLevel(0, 0);
        for (auto i = 0u; i < texture.GetSizeOfMipLevel(0); i++)
            pixels[i] = static_cast<std::uint8_t>(i * 7u);

        const auto fetch = image::xenos::CreateFetchConstant(texture);
        REQUIRE(fetch);
        std::vector<std::uint8_t> base, mips;
        std::string error;
        REQUIRE(image::xenos::CreateTextureMemory(*fetch, texture, base, mips, error));
        base.insert(base.end(), mips.begin(), mips.end());
        const auto record = image::iw5xenon::CreateGfxImageRecord(*fetch, static_cast<std::uint32_t>(base.size()), {7u, 2u, 4u});

        auto* image = zone.Memory().Alloc<Image>();
        std::memset(image, 0, sizeof(*image));
        image->name = zone.Memory().Dup(name.c_str());
        std::memcpy(image->opaque00To38, record.data(), sizeof(image->opaque00To38));
        image->selectorBytePlus39 = record[0x39];
        std::memcpy(image->opaque3ATo3B, &record[0x3A], sizeof(image->opaque3ATo3B));
        image->byteCountPlus3C = static_cast<std::uint32_t>(base.size());
        std::memcpy(image->opaque40To47, &record[0x40], sizeof(image->opaque40To47));
        image->pixels = zone.Memory().Alloc<std::uint8_t>(base.size());
        std::memcpy(image->pixels, base.data(), base.size());
        zone.m_pools.AddAsset<AssetImage>(std::make_unique<XAssetInfo<Image>>(ASSET_TYPE_IMAGE, name, image));

        recordHex.clear();
        for (const auto byte : record)
            recordHex += std::format("{:02x}", byte);
        return image;
    }
} // namespace

TEST_CASE("ImageDumperIW5Xenon: Writes the record of an image with its pixels in the zone", "[iw5xenon][image][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

    std::string plainRecord;
    GivenStoredImage(zone, "plain", plainRecord);
    std::string paddedRecord;
    auto* padded = GivenStoredImage(zone, "padded", paddedRecord);
    // A byte no level occupies: the texture file cannot carry it.
    padded->pixels[padded->byteCountPlus3C - 1u] = 0x55u;

    image::DumperIW5Xenon dumper;
    dumper.Dump(context);

    SECTION("Writes the record next to the texture file")
    {
        const auto* file = mockOutput.GetMockedFile("images/plain.record.json");
        REQUIRE(file);
        const auto jRoot = nlohmann::json::parse(file->AsString());
        CHECK(jRoot["_type"] == "imageRecord");
        CHECK(jRoot["_version"] == 1);
        CHECK(jRoot["_game"] == "iw5xenon");
        CHECK(jRoot["record"] == plainRecord);
        CHECK(mockOutput.GetMockedFile("images/plain.dds"));
    }

    SECTION("Writes no console image when the texture file reproduces the texture memory")
    {
        CHECK(mockOutput.GetMockedFile("images/plain.xbox360.img") == nullptr);
    }

    SECTION("Writes the console image when the texture file cannot reproduce the texture memory")
    {
        const auto* file = mockOutput.GetMockedFile("images/padded.xbox360.img");
        REQUIRE(file);
        const auto bytes = file->AsString();
        REQUIRE(bytes.size() == image::iw5xenon::GFX_IMAGE_RECORD_SIZE + padded->byteCountPlus3C);
        CHECK(static_cast<std::uint8_t>(bytes.back()) == 0x55u);
        CHECK(static_cast<std::uint8_t>(bytes[0x39]) == 7u);
        CHECK(mockOutput.GetMockedFile("images/padded.record.json"));
    }
}
