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
    void Fill(Texture& texture)
    {
        for (auto face = 0; face < texture.GetFaceCount(); face++)
        {
            for (auto level = 0; level < texture.GetMipMapCount(); level++)
            {
                auto* buffer = texture.GetBufferForMipLevel(level, face);
                for (size_t i = 0; i < texture.GetSizeOfMipLevel(level); i++)
                    buffer[i] = static_cast<std::uint8_t>((i * 13u + static_cast<size_t>(level) * 29u + static_cast<size_t>(face) * 71u + 3u) & 0xFFu);
            }
        }
    }

    void RequireSameLevels(const Texture& expected, const Texture& actual)
    {
        REQUIRE(actual.GetTextureType() == expected.GetTextureType());
        REQUIRE(actual.HasMipMaps() == expected.HasMipMaps());
        REQUIRE(actual.GetMipMapCount() == expected.GetMipMapCount());
        for (auto face = 0; face < expected.GetFaceCount(); face++)
        {
            for (auto level = 0; level < expected.GetMipMapCount(); level++)
                REQUIRE(std::memcmp(actual.GetBufferForMipLevel(level, face), expected.GetBufferForMipLevel(level, face), expected.GetSizeOfMipLevel(level))
                        == 0);
        }
    }

    // Lays the texture out as the console stores it and reads it back.
    std::unique_ptr<Texture> RoundTrip(const Texture& texture, xenos::FetchConstant& fetch, std::vector<std::uint8_t>& memory)
    {
        const auto created = xenos::CreateFetchConstant(texture);
        REQUIRE(created);
        fetch = *created;

        std::vector<std::uint8_t> base, mips;
        std::string error;
        REQUIRE(xenos::CreateTextureMemory(fetch, texture, base, mips, error));
        // As a fastfile stores it: the levels after the base follow it at mipAddress.
        memory = base;
        if (fetch.mipAddress)
            memory.insert(memory.end(), mips.begin(), mips.end());

        const auto* mipData = fetch.mipAddress ? memory.data() + fetch.mipAddress : memory.data();
        const auto mipSize = fetch.mipAddress ? memory.size() - fetch.mipAddress : memory.size();
        auto converted = xenos::ConvertTexture(fetch, memory.data(), memory.size(), mipData, mipSize, error);
        INFO(error);
        REQUIRE(converted);
        return converted;
    }
} // namespace

namespace xenos_mip_count
{
    TEST_CASE("XenosTexture: a 2D texture keeps a mip chain shorter than the full chain", "[image][xenos]")
    {
        for (auto levels = 2; levels < 7; levels++)
        {
            INFO("levels " << levels);
            Texture2D texture(&format::BC1, 64u, 32u, true);
            texture.LimitMipMapCount(levels);
            texture.Allocate();
            Fill(texture);

            xenos::FetchConstant fetch{};
            std::vector<std::uint8_t> memory;
            const auto converted = RoundTrip(texture, fetch, memory);
            REQUIRE(fetch.mipMaxLevel == static_cast<unsigned>(levels - 1));
            RequireSameLevels(texture, *converted);
        }
    }

    TEST_CASE("XenosTexture: a cube map keeps a mip chain shorter than the full chain", "[image][xenos]")
    {
        TextureCube texture(&format::B8_G8_R8_A8, 32u, 32u, true);
        texture.LimitMipMapCount(3);
        texture.Allocate();
        Fill(texture);

        xenos::FetchConstant fetch{};
        std::vector<std::uint8_t> memory;
        const auto converted = RoundTrip(texture, fetch, memory);
        REQUIRE(fetch.mipMaxLevel == 2u);
        RequireSameLevels(texture, *converted);
    }

    TEST_CASE("XenosTexture: a stored record with a partial chain takes a texture of the same levels only", "[image][xenos]")
    {
        Texture2D texture(&format::BC3, 128u, 128u, true);
        texture.LimitMipMapCount(4);
        texture.Allocate();
        Fill(texture);

        xenos::FetchConstant fetch{};
        std::vector<std::uint8_t> memory;
        const auto converted = RoundTrip(texture, fetch, memory);
        const auto built = iw5xenon::CreateGfxImageRecord(fetch, static_cast<std::uint32_t>(memory.size()), {});
        std::uint8_t record[iw5xenon::GFX_IMAGE_RECORD_SIZE];
        std::memcpy(record, built.data(), sizeof(record));
        REQUIRE(record[0x46u] == 4u);

        std::vector<std::uint8_t> rebuilt;
        REQUIRE(iw5xenon::CreateTextureMemoryForRecord(record, *converted, rebuilt));
        REQUIRE(rebuilt == memory);

        Texture2D fullChain(&format::BC3, 128u, 128u, true);
        fullChain.Allocate();
        CHECK_FALSE(iw5xenon::CreateTextureMemoryForRecord(record, fullChain, rebuilt));
    }
} // namespace xenos_mip_count
