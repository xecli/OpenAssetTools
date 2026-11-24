#include "Image/BlockCompressor.h"
#include "Image/ImageFormat.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <vector>

namespace
{
    std::vector<std::uint8_t> Solid(const unsigned width, const unsigned height, const std::uint8_t alpha)
    {
        std::vector<std::uint8_t> rgba(static_cast<size_t>(width) * height * 4u);
        for (size_t i = 0; i < rgba.size(); i += 4u)
        {
            rgba[i] = 255u;
            rgba[i + 1u] = 0u;
            rgba[i + 2u] = 0u;
            rgba[i + 3u] = alpha;
        }
        return rgba;
    }

    // The map packager turns PNG interface images into block-compressed images: BC1 when every pixel is opaque, BC3
    // otherwise.
    TEST_CASE("BlockCompressor: opaque images become BC1 and others BC3", "[iw5][xbox][system][image]")
    {
        const auto opaque = image::CompressRgbaToBlocks(Solid(8u, 4u, 255u), 8u, 4u, false);
        REQUIRE(opaque);
        CHECK(opaque->GetFormat()->GetId() == image::ImageFormatId::BC1);
        CHECK_FALSE(opaque->HasMipMaps());
        // Pure red as an RGB565 colour end point.
        const auto* block = opaque->GetBufferForMipLevel(0);
        CHECK(((block[1] << 8u) | block[0]) == 0xF800u);

        const auto translucent = image::CompressRgbaToBlocks(Solid(4u, 4u, 128u), 4u, 4u, false);
        REQUIRE(translucent);
        CHECK(translucent->GetFormat()->GetId() == image::ImageFormatId::BC3);
        // The alpha end points of the BC3 block.
        CHECK(translucent->GetBufferForMipLevel(0)[0] == 128u);
    }

    TEST_CASE("BlockCompressor: a mip chain goes down to one pixel", "[iw5][xbox][system][image]")
    {
        const auto texture = image::CompressRgbaToBlocks(Solid(16u, 4u, 255u), 16u, 4u, true);
        REQUIRE(texture);
        CHECK(texture->HasMipMaps());
        CHECK(texture->GetMipMapCount() == 5);
        for (auto level = 0; level < texture->GetMipMapCount(); level++)
            CHECK(texture->GetBufferForMipLevel(level));
    }
} // namespace
