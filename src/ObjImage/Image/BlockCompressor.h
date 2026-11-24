#pragma once

#include "Image/Texture.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace image
{
    // Compresses an RGBA8 image to BC1 when it is opaque and to BC3 otherwise, optionally with a full mip chain
    // (box-filtered).
    std::unique_ptr<Texture> CompressRgbaToBlocks(std::vector<std::uint8_t> rgba, unsigned width, unsigned height, bool mipMaps);
} // namespace image
