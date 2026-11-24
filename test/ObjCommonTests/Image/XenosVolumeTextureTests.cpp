#include "Image/GfxImageRecordIW5Xenon.h"
#include "Image/ImageFormat.h"
#include "Image/Texture.h"
#include "Image/XenosTexture.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace image;

namespace
{
    // Every byte of every level gets a value that depends on its level and position, so a level stored over
    // another one or a misplaced block changes the texture that comes back.
    void FillVolume(Texture3D& texture)
    {
        for (auto level = 0; level < texture.GetMipMapCount(); level++)
        {
            auto* buffer = texture.GetBufferForMipLevel(level, 0);
            const auto size = texture.GetSizeOfMipLevel(level);
            for (size_t i = 0; i < size; i++)
                buffer[i] = static_cast<std::uint8_t>((i * 7u + i / 251u + static_cast<size_t>(level) * 31u + 1u) & 0xFFu);
        }
    }

    void RequireSameLevels(const Texture& expected, const Texture& actual)
    {
        REQUIRE(actual.GetTextureType() == TextureType::T_3D);
        REQUIRE(actual.GetWidth() == expected.GetWidth());
        REQUIRE(actual.GetHeight() == expected.GetHeight());
        REQUIRE(actual.GetDepth() == expected.GetDepth());
        REQUIRE(actual.GetMipMapCount() == expected.GetMipMapCount());
        for (auto level = 0; level < expected.GetMipMapCount(); level++)
        {
            const auto size = expected.GetSizeOfMipLevel(level);
            REQUIRE(actual.GetSizeOfMipLevel(level) == size);
            REQUIRE(std::memcmp(actual.GetBufferForMipLevel(level, 0), expected.GetBufferForMipLevel(level, 0), size) == 0);
        }
    }

    std::unique_ptr<Texture> RoundTrip(const Texture& texture, xenos::FetchConstant& fetch)
    {
        const auto created = xenos::CreateFetchConstant(texture);
        REQUIRE(created);
        fetch = *created;

        std::vector<std::uint8_t> base, mips;
        std::string error;
        REQUIRE(xenos::CreateTextureMemory(fetch, texture, base, mips, error));
        REQUIRE(error.empty());

        // As a fastfile stores it: the levels after the base follow it at mipAddress.
        std::vector<std::uint8_t> memory = base;
        if (fetch.mipAddress)
        {
            REQUIRE(memory.size() == fetch.mipAddress);
            memory.insert(memory.end(), mips.begin(), mips.end());
        }
        const auto* mipData = fetch.mipAddress ? memory.data() + fetch.mipAddress : memory.data();
        const auto mipSize = fetch.mipAddress ? memory.size() - fetch.mipAddress : memory.size();
        auto converted = xenos::ConvertTexture(fetch, memory.data(), memory.size(), mipData, mipSize, error);
        INFO(error);
        REQUIRE(converted);
        return converted;
    }
} // namespace

namespace xenos_volume_texture
{
    TEST_CASE("XenosTexture: a block-compressed volume with mip levels is laid out and read back", "[image][xenos]")
    {
        Texture3D texture(&format::BC1, 64u, 32u, 8u, true);
        texture.Allocate();
        FillVolume(texture);

        xenos::FetchConstant fetch{};
        const auto converted = RoundTrip(texture, fetch);

        REQUIRE(fetch.dimension == xenos::Dimension::D_3D);
        REQUIRE(fetch.width == 64u);
        REQUIRE(fetch.height == 32u);
        REQUIRE(fetch.depth == 8u);
        REQUIRE(fetch.mipMaxLevel == 6u);
        REQUIRE(fetch.packedMips);
        RequireSameLevels(texture, *converted);
    }

    TEST_CASE("XenosTexture: a volume deeper than it is wide keeps its smallest levels apart", "[image][xenos]")
    {
        // Levels under one block are packed along z in the mip tail; 4x4x32 runs to a 1x1x1 level.
        Texture3D texture(&format::B8_G8_R8_A8, 4u, 4u, 32u, true);
        texture.Allocate();
        FillVolume(texture);

        xenos::FetchConstant fetch{};
        const auto converted = RoundTrip(texture, fetch);

        REQUIRE(fetch.mipMaxLevel == 5u);
        RequireSameLevels(texture, *converted);
    }

    TEST_CASE("XenosTexture: volume slices are tiled in groups of four", "[image][xenos]")
    {
        Texture3D texture(&format::B8_G8_R8_A8, 32u, 32u, 4u, false);
        texture.Allocate();
        auto* texels = texture.GetBufferForMipLevel(0, 0);
        std::memset(texels, 0, texture.GetSizeOfMipLevel(0));
        // Texel (0, 0) of slice 1 and texel (0, 1) of slice 0.
        const std::uint8_t slice1[4]{0x11u, 0x22u, 0x33u, 0x44u};
        const std::uint8_t row1[4]{0x55u, 0x66u, 0x77u, 0x88u};
        std::memcpy(texels + 32u * 32u * 4u, slice1, 4u);
        std::memcpy(texels + 32u * 4u, row1, 4u);

        const auto fetch = xenos::CreateFetchConstant(texture);
        REQUIRE(fetch);
        std::vector<std::uint8_t> base, mips;
        std::string error;
        REQUIRE(xenos::CreateTextureMemory(*fetch, texture, base, mips, error));

        // One 32x32x4 tile of 4-byte texels: the slice is in address bits 7-8 of the micro tile and y's lowest
        // bit is address bit 4. 8_8_8_8 texels are stored as big-endian words.
        REQUIRE(base.size() == 32u * 32u * 4u * 4u);
        REQUIRE(base[0x400u] == 0x44u);
        REQUIRE(base[0x401u] == 0x33u);
        REQUIRE(base[0x402u] == 0x22u);
        REQUIRE(base[0x403u] == 0x11u);
        REQUIRE(base[0x10u] == 0x88u);
        REQUIRE(base[0x13u] == 0x55u);
    }

    TEST_CASE("XenosTexture: a volume's fetch constant and image record carry its depth", "[image][xenos]")
    {
        Texture3D texture(&format::BC3, 16u, 16u, 16u, true);
        texture.Allocate();

        const auto fetch = xenos::CreateFetchConstant(texture);
        REQUIRE(fetch);

        std::uint32_t dwords[6];
        xenos::EncodeFetchConstant(*fetch, dwords);
        const auto decoded = xenos::DecodeFetchConstant(dwords);
        REQUIRE(decoded.dimension == xenos::Dimension::D_3D);
        REQUIRE(decoded.width == 16u);
        REQUIRE(decoded.height == 16u);
        REQUIRE(decoded.depth == 16u);
        // The whole chain is in the base level's packed tail.
        REQUIRE(decoded.mipAddress == 0u);

        const auto record = iw5xenon::CreateGfxImageRecord(*fetch, 0x1000u, {});
        REQUIRE(record[0x38u] == 4u);
        REQUIRE(record[0x44u] == 0u);
        REQUIRE(record[0x45u] == 16u);
        REQUIRE(record[0x46u] == 5u);
    }

    TEST_CASE("XenosTexture: a volume whose depth differs from the fetch constant is refused", "[image][xenos]")
    {
        Texture3D texture(&format::BC1, 16u, 16u, 4u, false);
        texture.Allocate();
        auto fetch = xenos::CreateFetchConstant(texture);
        REQUIRE(fetch);
        fetch->depth = 8u;

        std::vector<std::uint8_t> base, mips;
        std::string error;
        REQUIRE_FALSE(xenos::CreateTextureMemory(*fetch, texture, base, mips, error));
        REQUIRE_FALSE(error.empty());
    }
} // namespace xenos_volume_texture
