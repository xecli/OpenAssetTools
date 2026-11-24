#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Image/LoaderImageIW5Xenon.h"
#include "Image/DdsWriter.h"
#include "Image/GfxImageRecordIW5Xenon.h"
#include "Image/Texture.h"
#include "Image/XenosTexture.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <format>
#include <sstream>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace
{
    std::unique_ptr<image::Texture2D> MakeTexture(const unsigned size)
    {
        auto texture = std::make_unique<image::Texture2D>(&image::format::B8_G8_R8_A8, size, size);
        texture->Allocate();
        auto* pixels = texture->GetBufferForMipLevel(0, 0);
        for (auto i = 0u; i < texture->GetSizeOfMipLevel(0); i++)
            pixels[i] = static_cast<std::uint8_t>(i * 3u);
        return texture;
    }

    std::string DdsFile(const image::Texture& texture)
    {
        std::ostringstream stream;
        image::DdsWriter().DumpImage(stream, &texture);
        return stream.str();
    }

    // The record of the texture with semantic 7, category 2, flags 4 and D3D header words a texture file does not carry.
    std::string RecordFile(const image::Texture& texture, std::uint32_t& byteCount)
    {
        const auto fetch = image::xenos::CreateFetchConstant(texture);
        REQUIRE(fetch);
        std::vector<std::uint8_t> base, mips;
        std::string error;
        REQUIRE(image::xenos::CreateTextureMemory(*fetch, texture, base, mips, error));
        byteCount = static_cast<std::uint32_t>(base.size() + mips.size());
        auto record = image::iw5xenon::CreateGfxImageRecord(*fetch, byteCount, {7u, 2u, 4u});
        record[0x08] = 0x5Au;

        std::string hex;
        for (const auto byte : record)
            hex += std::format("{:02x}", byte);
        return R"({"_type": "imageRecord", "_version": 1, "_game": "iw5xenon", "record": ")" + hex + R"("})";
    }

    struct LoaderFixture
    {
        LoaderFixture()
            : zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX),
              creators(zone),
              context(zone, &creators, &ignored)
        {
        }

        const Image* Load(const std::string& name)
        {
            const auto result = image::CreateLoaderIW5Xenon(zone.Memory(), searchPath)->CreateAsset(name, context);
            REQUIRE(result.HasTakenAction());
            REQUIRE_FALSE(result.HasFailed());
            const auto* info = zone.m_pools.GetAsset(ASSET_TYPE_IMAGE, name);
            REQUIRE(info);
            return static_cast<const Image*>(info->m_ptr);
        }

        Zone zone;
        MockSearchPath searchPath;
        AssetCreatorCollection creators;
        IgnoredAssetLookup ignored;
        AssetCreationContext context;
    };
} // namespace

TEST_CASE("LoaderImageIW5Xenon: Links a texture file with the record dumped with it", "[iw5xenon][image][loading]")
{
    LoaderFixture fixture;
    const auto texture = MakeTexture(16u);
    std::uint32_t byteCount;
    fixture.searchPath.AddFileData("images/kept.dds", DdsFile(*texture));
    fixture.searchPath.AddFileData("images/kept.record.json", RecordFile(*texture, byteCount));

    const auto* image = fixture.Load("kept");

    CHECK(image->opaque00To38[0x08] == 0x5Au);
    CHECK(image->selectorBytePlus39 == 7u);
    CHECK(image->opaque3ATo3B[0] == 2u);
    CHECK(image->opaque3ATo3B[1] == 4u);
    CHECK(image->byteCountPlus3C == byteCount);
}

TEST_CASE("LoaderImageIW5Xenon: Does not keep a record its texture file no longer matches", "[iw5xenon][image][loading]")
{
    LoaderFixture fixture;
    const auto texture = MakeTexture(16u);
    const auto edited = MakeTexture(32u);
    std::uint32_t byteCount;
    fixture.searchPath.AddFileData("images/edited.dds", DdsFile(*edited));
    fixture.searchPath.AddFileData("images/edited.record.json", RecordFile(*texture, byteCount));

    const auto* image = fixture.Load("edited");

    CHECK(image->opaque00To38[0x08] == 0u);
    CHECK(image->selectorBytePlus39 == 0u);
    CHECK(image->opaque3ATo3B[0] == 3u);
    CHECK(image->opaque40To47[1] == 32u);
}
