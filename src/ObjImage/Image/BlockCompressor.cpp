#include "BlockCompressor.h"

#include <algorithm>
#include <cstring>
#include <stb_dxt.h>

namespace
{
    // Box-filters an RGBA8 level to the next smaller one.
    std::vector<std::uint8_t> Downsample(const std::vector<std::uint8_t>& rgba, const unsigned width, const unsigned height)
    {
        const auto outWidth = std::max(width / 2u, 1u);
        const auto outHeight = std::max(height / 2u, 1u);
        std::vector<std::uint8_t> out(static_cast<size_t>(outWidth) * outHeight * 4u);
        for (auto y = 0u; y < outHeight; y++)
        {
            for (auto x = 0u; x < outWidth; x++)
            {
                for (auto c = 0u; c < 4u; c++)
                {
                    unsigned sum = 0u;
                    for (auto dy = 0u; dy < 2u; dy++)
                        for (auto dx = 0u; dx < 2u; dx++)
                            sum += rgba[(static_cast<size_t>(std::min(y * 2u + dy, height - 1u)) * width + std::min(x * 2u + dx, width - 1u)) * 4u + c];
                    out[(static_cast<size_t>(y) * outWidth + x) * 4u + c] = static_cast<std::uint8_t>((sum + 2u) / 4u);
                }
            }
        }
        return out;
    }

    void CompressLevel(const std::vector<std::uint8_t>& rgba, const unsigned width, const unsigned height, const bool alpha, std::uint8_t* out)
    {
        const auto blocksX = (width + 3u) / 4u;
        const auto blocksY = (height + 3u) / 4u;
        const auto blockSize = alpha ? 16u : 8u;
        for (auto by = 0u; by < blocksY; by++)
        {
            for (auto bx = 0u; bx < blocksX; bx++)
            {
                std::uint8_t block[64];
                for (auto y = 0u; y < 4u; y++)
                    for (auto x = 0u; x < 4u; x++)
                        std::memcpy(&block[(y * 4u + x) * 4u],
                                    &rgba[(static_cast<size_t>(std::min(by * 4u + y, height - 1u)) * width + std::min(bx * 4u + x, width - 1u)) * 4u],
                                    4u);
                stb_compress_dxt_block(out + (static_cast<size_t>(by) * blocksX + bx) * blockSize, block, alpha ? 1 : 0, STB_DXT_HIGHQUAL);
            }
        }
    }
} // namespace

namespace image
{
    std::unique_ptr<Texture> CompressRgbaToBlocks(std::vector<std::uint8_t> rgba, const unsigned width, const unsigned height, const bool mipMaps)
    {
        bool alpha = false;
        for (size_t i = 3u; i < rgba.size(); i += 4u)
            alpha |= rgba[i] != 255u;

        auto texture = std::make_unique<Texture2D>(alpha ? &format::BC3 : &format::BC1, width, height, mipMaps);
        texture->Allocate();
        auto levelWidth = width;
        auto levelHeight = height;
        const auto levels = mipMaps ? texture->GetMipMapCount() : 1;
        for (auto level = 0; level < levels; level++)
        {
            CompressLevel(rgba, levelWidth, levelHeight, alpha, texture->GetBufferForMipLevel(level, 0));
            if (level + 1 < levels)
            {
                rgba = Downsample(rgba, levelWidth, levelHeight);
                levelWidth = std::max(levelWidth / 2u, 1u);
                levelHeight = std::max(levelHeight / 2u, 1u);
            }
        }
        return texture;
    }
} // namespace image
