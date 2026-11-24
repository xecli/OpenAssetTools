#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Image/ImageToCommonConverterIW5Xenon.h"
#include "Image/Texture.h"
#include "Image/XenosTexture.h"
#include "SearchPath/SearchPaths.h"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace
{
    std::unique_ptr<image::Texture> CreateTexture(const image::ImageFormat* format, const unsigned size, const bool cube)
    {
        std::unique_ptr<image::Texture> texture;
        if (cube)
            texture = std::make_unique<image::TextureCube>(format, size, size, true);
        else
            texture = std::make_unique<image::Texture2D>(format, size, size, true);
        texture->Allocate();

        // The bytes differ in every level and face, and a block of a compressed format is as valid as any other.
        auto seed = 17u + size;
        for (auto level = 0; level < texture->GetMipMapCount(); level++)
            for (auto face = 0; face < texture->GetFaceCount(); face++)
            {
                auto* pixels = texture->GetBufferForMipLevel(level, face);
                for (size_t i = 0; i < texture->GetSizeOfMipLevel(level); i++)
                {
                    seed = seed * 1103515245u + 12345u;
                    pixels[i] = static_cast<std::uint8_t>(seed >> 16u);
                }
            }
        return texture;
    }

    // A synthetic image of the console: the texture laid out the way the console does, with the fetch constant and
    // the pixels in the record, converted to a texture the way the Unlinker dumps it and laid out again from that
    // texture alone. The texture, its fetch constant and its memory have to come back unchanged.
    TEST_CASE("IW5 Xenon synthetic images are rebuilt from their dumped textures", "[iw5][xbox][system][image]")
    {
        const auto [format, size, cube] = GENERATE(Catch::Generators::table<const image::ImageFormat*, unsigned, bool>({
            {&image::format::B8_G8_R8_A8, 64u,  false},
            {&image::format::B8_G8_R8_A8, 32u,  true },
            {&image::format::BC1,         128u, false},
            {&image::format::BC1,         64u,  true },
            {&image::format::BC2,         32u,  false},
            {&image::format::BC3,         256u, false},
            {&image::format::BC5,         64u,  false},
            {&image::format::A8,          128u, false},
        }));
        CAPTURE(size, cube);

        const auto texture = CreateTexture(format, size, cube);
        const auto fetch = image::xenos::CreateFetchConstant(*texture);
        REQUIRE(fetch);
        std::vector<std::uint8_t> base, mips;
        std::string error;
        REQUIRE(image::xenos::CreateTextureMemory(*fetch, *texture, base, mips, error));

        // The image record: fetch constant at 0x1C, the pixels behind it.
        std::vector<std::uint8_t> pixels(base);
        if (fetch->mipAddress)
            pixels.resize(std::max<size_t>(pixels.size(), fetch->mipAddress));
        pixels.insert(fetch->mipAddress ? pixels.begin() + fetch->mipAddress : pixels.end(), mips.begin(), mips.end());

        IW5Xenon::Image stock{};
        std::uint32_t dwords[6];
        image::xenos::EncodeFetchConstant(*fetch, dwords);
        for (auto i = 0u; i < 6u; i++)
            for (auto b = 0u; b < 4u; b++)
                stock.opaque00To38[0x1Cu + i * 4u + b] = static_cast<std::uint8_t>(dwords[i] >> (8u * b));
        stock.byteCountPlus3C = static_cast<std::uint32_t>(pixels.size());
        stock.pixels = pixels.data();
        stock.name = "synthetic";

        const auto stockFetch = image::xenos::DecodeFetchConstant(dwords);
        XAssetInfo<IW5Xenon::Image> info(IW5Xenon::ASSET_TYPE_IMAGE, "synthetic", &stock);
        SearchPaths searchPaths;
        const auto rebuilt = image::ToCommonConverterIW5Xenon().Convert(info, searchPaths);
        REQUIRE(rebuilt);

        REQUIRE(rebuilt->GetTextureType() == texture->GetTextureType());
        REQUIRE(rebuilt->GetWidth() == texture->GetWidth());
        REQUIRE(rebuilt->GetHeight() == texture->GetHeight());
        REQUIRE(rebuilt->GetMipMapCount() == texture->GetMipMapCount());
        for (auto level = 0; level < texture->GetMipMapCount(); level++)
            for (auto face = 0; face < texture->GetFaceCount(); face++)
            {
                INFO("level " << level << " face " << face);
                REQUIRE(rebuilt->GetSizeOfMipLevel(level) == texture->GetSizeOfMipLevel(level));
                CHECK(std::memcmp(rebuilt->GetBufferForMipLevel(level, face), texture->GetBufferForMipLevel(level, face), texture->GetSizeOfMipLevel(level))
                      == 0);
            }

        const auto rebuiltFetch = image::xenos::CreateFetchConstant(*rebuilt);
        REQUIRE(rebuiltFetch);
        CHECK(rebuiltFetch->format == stockFetch.format);
        CHECK(rebuiltFetch->endian == stockFetch.endian);
        CHECK(rebuiltFetch->tiled == stockFetch.tiled);
        CHECK(rebuiltFetch->pitch == stockFetch.pitch);
        CHECK(rebuiltFetch->mipAddress == stockFetch.mipAddress);
        CHECK(rebuiltFetch->mipMaxLevel == stockFetch.mipMaxLevel);

        std::vector<std::uint8_t> rebuiltBase, rebuiltMips;
        REQUIRE(image::xenos::CreateTextureMemory(*rebuiltFetch, *rebuilt, rebuiltBase, rebuiltMips, error));
        CHECK(rebuiltBase == base);
        CHECK(rebuiltMips == mips);
    }
} // namespace
