#include "XenosTexture.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <format>
#include <optional>
#include <vector>

namespace image::xenos
{
    namespace
    {
        struct FormatInfo
        {
            TextureFormat format;
            unsigned blockWidth;
            unsigned blockHeight;
            unsigned bytesPerBlock;
            const char* name;
        };

        constexpr FormatInfo FORMAT_INFOS[]{
            {TextureFormat::K_8,                 1u, 1u, 1u,  "8"                },
            {TextureFormat::K_1_5_5_5,           1u, 1u, 2u,  "1_5_5_5"          },
            {TextureFormat::K_5_6_5,             1u, 1u, 2u,  "5_6_5"            },
            {TextureFormat::K_6_5_5,             1u, 1u, 2u,  "6_5_5"            },
            {TextureFormat::K_8_8_8_8,           1u, 1u, 4u,  "8_8_8_8"          },
            {TextureFormat::K_2_10_10_10,        1u, 1u, 4u,  "2_10_10_10"       },
            {TextureFormat::K_8_A,               1u, 1u, 1u,  "8_A"              },
            {TextureFormat::K_8_B,               1u, 1u, 1u,  "8_B"              },
            {TextureFormat::K_8_8,               1u, 1u, 2u,  "8_8"              },
            {TextureFormat::K_4_4_4_4,           1u, 1u, 2u,  "4_4_4_4"          },
            {TextureFormat::K_10_11_11,          1u, 1u, 4u,  "10_11_11"         },
            {TextureFormat::K_11_11_10,          1u, 1u, 4u,  "11_11_10"         },
            {TextureFormat::K_DXT1,              4u, 4u, 8u,  "DXT1"             },
            {TextureFormat::K_DXT2_3,            4u, 4u, 16u, "DXT2_3"           },
            {TextureFormat::K_DXT4_5,            4u, 4u, 16u, "DXT4_5"           },
            {TextureFormat::K_16,                1u, 1u, 2u,  "16"               },
            {TextureFormat::K_16_16,             1u, 1u, 4u,  "16_16"            },
            {TextureFormat::K_16_16_16_16,       1u, 1u, 8u,  "16_16_16_16"      },
            {TextureFormat::K_16_FLOAT,          1u, 1u, 2u,  "16_FLOAT"         },
            {TextureFormat::K_16_16_FLOAT,       1u, 1u, 4u,  "16_16_FLOAT"      },
            {TextureFormat::K_16_16_16_16_FLOAT, 1u, 1u, 8u,  "16_16_16_16_FLOAT"},
            {TextureFormat::K_32_FLOAT,          1u, 1u, 4u,  "32_FLOAT"         },
            {TextureFormat::K_DXN,               4u, 4u, 16u, "DXN"              },
            {TextureFormat::K_DXT3A,             4u, 4u, 8u,  "DXT3A"            },
            {TextureFormat::K_DXT5A,             4u, 4u, 8u,  "DXT5A"            },
            {TextureFormat::K_CTX1,              4u, 4u, 8u,  "CTX1"             },
        };

        const FormatInfo* GetFormatInfo(const TextureFormat format)
        {
            for (const auto& info : FORMAT_INFOS)
            {
                if (info.format == format)
                    return &info;
            }
            return nullptr;
        }

        constexpr unsigned Align(const unsigned value, const unsigned alignment)
        {
            return (value + alignment - 1u) / alignment * alignment;
        }

        unsigned Log2Ceil(const unsigned value)
        {
            return value <= 1u ? 0u : static_cast<unsigned>(std::bit_width(value - 1u));
        }

        unsigned NextPow2(const unsigned value)
        {
            return value <= 1u ? 1u : std::bit_ceil(value);
        }

        unsigned Log2BytesPerBlock(const unsigned bytesPerBlock)
        {
            return static_cast<unsigned>(std::countr_zero(bytesPerBlock));
        }

        // XGAddress2DTiledOffset: the index of block (x, y) of a tiled surface whose row pitch is pitch blocks (a
        // multiple of 32). The address arithmetic follows the Xenia emulator's implementation of the function
        // (src/xenia/gpu/texture_conversion.cc), used under its BSD license:
        //
        //   Copyright (c) 2015, Ben Vanik. All rights reserved.
        //
        //   Redistribution and use in source and binary forms, with or without modification, are permitted provided
        //   that the following conditions are met:
        //   * Redistributions of source code must retain the above copyright notice, this list of conditions and the
        //     following disclaimer.
        //   * Redistributions in binary form must reproduce the above copyright notice, this list of conditions and
        //     the following disclaimer in the documentation and/or other materials provided with the distribution.
        //   * Neither the name of the project nor the names of its contributors may be used to endorse or promote
        //     products derived from this software without specific prior written permission.
        //
        //   THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED
        //   WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A
        //   PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY
        //   DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
        //   PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
        //   HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
        //   NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
        //   POSSIBILITY OF SUCH DAMAGE.
        std::uint32_t TiledOffset2D(const std::uint32_t x, const std::uint32_t y, const std::uint32_t pitch, const std::uint32_t log2Bpp)
        {
            const auto macroRow = ((y / 32u) * (pitch / 32u)) << (log2Bpp + 7u);
            const auto microRow = ((y & 6u) << 2u) << log2Bpp;
            const auto rowOffset = macroRow + ((microRow & ~0xFu) << 1u) + (microRow & 0xFu) + ((y & 8u) << (3u + log2Bpp)) + ((y & 1u) << 4u);

            const auto macroColumn = (x / 32u) << (log2Bpp + 7u);
            const auto microColumn = (x & 7u) << log2Bpp;
            const auto offset = rowOffset + (macroColumn + ((microColumn & ~0xFu) << 1u) + (microColumn & 0xFu));
            const auto address =
                ((offset & ~0x1FFu) << 3u) + ((offset & 0x1C0u) << 2u) + (offset & 0x3Fu) + ((y & 16u) << 7u) + (((((y & 8u) >> 2u) + (x >> 3u)) & 3u) << 6u);
            return address >> log2Bpp;
        }

        // The block index of block (x, y, z) of a tiled volume whose slices are pitch blocks wide and rows blocks high
        // (both multiples of 32). Volumes are tiled in 32x16x4-block macro tiles, and their bank and pipe bits also
        // depend on z. Same source as TiledOffset2D (Xenia, texture_address.h, Tiled3D).
        std::uint32_t TiledOffset3D(const std::uint32_t x,
                                    const std::uint32_t y,
                                    const std::uint32_t z,
                                    const std::uint32_t pitch,
                                    const std::uint32_t rows,
                                    const std::uint32_t log2Bpp)
        {
            const auto outerBlocks = (((z >> 2u) * (rows >> 4u) + (y >> 4u)) * (pitch >> 5u) + (x >> 5u)) << 7u;
            const auto innerBlocks = ((z & 3u) << 5u) | (((y >> 1u) & 3u) << 3u) | (x & 7u);
            const auto bytes = (outerBlocks | innerBlocks) << log2Bpp;
            const auto bank = ((y >> 3u) ^ (z >> 2u)) & 1u;
            const auto pipe = ((x >> 3u) & 3u) ^ (bank << 1u);
            const auto address = ((y & 1u) << 4u) | (pipe << 6u) | (bank << 11u) | (bytes & 0xFu) | (((bytes >> 4u) & 1u) << 5u) | (((bytes >> 5u) & 7u) << 8u)
                                 | ((bytes >> 8u) << 12u);
            return address >> log2Bpp;
        }

        void SwapEndian(std::uint8_t* data, const size_t size, const Endian endian)
        {
            switch (endian)
            {
            case Endian::E_8IN16:
                for (size_t i = 0; i + 1u < size; i += 2u)
                    std::swap(data[i], data[i + 1u]);
                break;
            case Endian::E_8IN32:
                for (size_t i = 0; i + 3u < size; i += 4u)
                {
                    std::swap(data[i], data[i + 3u]);
                    std::swap(data[i + 1u], data[i + 2u]);
                }
                break;
            case Endian::E_16IN32:
                for (size_t i = 0; i + 3u < size; i += 4u)
                {
                    std::swap(data[i], data[i + 2u]);
                    std::swap(data[i + 1u], data[i + 3u]);
                }
                break;
            default:
                break;
            }
        }

        // Offset in blocks of a level inside the packed mip tail. tailLevel is the first level whose
        // shorter edge is at most 16 texels; the levels from it on share one 32x32 block tile.
        void GetPackedMipOffset(const unsigned width,
                                const unsigned height,
                                const FormatInfo& info,
                                const unsigned level,
                                const unsigned tailLevel,
                                const unsigned depth,
                                unsigned& xBlocks,
                                unsigned& yBlocks,
                                unsigned& zSlices)
        {
            const auto log2Width = Log2Ceil(width);
            const auto log2Height = Log2Ceil(height);
            const auto packedLevel = level - tailLevel;
            unsigned x, y;
            zSlices = 0u;
            if (packedLevel < 3u)
            {
                if (log2Width > log2Height)
                {
                    x = 0u;
                    y = 16u >> packedLevel;
                }
                else
                {
                    x = 16u >> packedLevel;
                    y = 0u;
                }
            }
            else
            {
                if (log2Width > log2Height)
                {
                    x = (1u << (log2Width - tailLevel)) >> (packedLevel - 2u);
                    y = 0u;
                }
                else
                {
                    x = 0u;
                    y = (1u << (log2Height - tailLevel)) >> (packedLevel - 2u);
                }
                // A volume packs its levels under four texels along z instead.
                if (depth > 1u && std::max(x, y) < 4u)
                {
                    const auto log2Depth = Log2Ceil(depth);
                    zSlices = log2Depth > 1u + level ? (log2Depth - level) * 4u : 4u;
                }
            }
            xBlocks = x / info.blockWidth;
            yBlocks = y / info.blockHeight;
        }

        unsigned PackedTailLevel(const unsigned width, const unsigned height)
        {
            const auto log2Size = std::min(Log2Ceil(width), Log2Ceil(height));
            return log2Size > 4u ? log2Size - 4u : 0u;
        }

        // Where one level of a texture lives in the console's texture memory. Levels after the base level are in
        // the mip buffer unless the whole chain shares the base level's packed tail.
        struct LevelLayout
        {
            bool inMips;
            size_t offset;     // of the level's first face
            size_t faceStride; // bytes between faces
            unsigned pitch;    // row pitch in blocks
            unsigned rows;     // rows of one slice in blocks (volumes)
            unsigned xOffset;  // packed tail offset in blocks
            unsigned yOffset;
            unsigned zOffset; // packed tail offset in slices (volumes)
        };

        // Calls visit(level, blocksX, blocksY, layout) for each level in the order the console stores them and
        // returns the number of bytes the levels after the base level take in the mip buffer.
        template<typename Visitor> size_t VisitLevels(const FetchConstant& fetch, const FormatInfo& info, const unsigned levelCount, Visitor&& visit)
        {
            const auto width = fetch.width;
            const auto height = fetch.height;
            const auto faces = fetch.dimension == Dimension::D_CUBE ? 6u : 1u;
            const auto volume = fetch.dimension == Dimension::D_3D;
            const auto depth = volume ? std::max(fetch.depth, 1u) : 1u;
            const auto tailLevel = fetch.packedMips ? PackedTailLevel(width, height) : ~0u;
            const auto baseBlocksX = (width + info.blockWidth - 1u) / info.blockWidth;
            const auto baseBlocksY = (height + info.blockHeight - 1u) / info.blockHeight;

            LevelLayout layout{};
            size_t mipOffset = 0u;
            for (unsigned level = 0u; level < levelCount; ++level)
            {
                const auto levelWidth = std::max(width >> level, 1u);
                const auto levelHeight = std::max(height >> level, 1u);
                const auto blocksX = (levelWidth + info.blockWidth - 1u) / info.blockWidth;
                const auto blocksY = (levelHeight + info.blockHeight - 1u) / info.blockHeight;

                if (level == 0u)
                {
                    const auto pitch =
                        fetch.tiled ? Align(std::max(fetch.pitch / info.blockWidth, baseBlocksX), 32u) : std::max(fetch.pitch / info.blockWidth, baseBlocksX);
                    const auto rows = fetch.tiled ? Align(baseBlocksY, 32u) : baseBlocksY;
                    // A volume's slices are stored in groups of four; a base level in the packed tail has
                    // power-of-two slices like the levels after it.
                    const auto slices = volume ? Align(tailLevel == 0u ? NextPow2(depth) : depth, 4u) : 1u;
                    layout = {false, 0u, Align(pitch * rows * info.bytesPerBlock * slices, 4096u), pitch, rows, 0u, 0u, 0u};
                }
                else if (tailLevel == ~0u || level <= tailLevel || (tailLevel == 0u && level == 1u))
                {
                    // Levels after the base are laid out with power-of-two edges. When the base level is already
                    // in the packed tail, the levels after it share one tail of their own, laid out as level 0.
                    const auto storageLevel = tailLevel == 0u ? 0u : level;
                    const auto storageWidth = std::max(NextPow2(width) >> storageLevel, 1u);
                    const auto storageHeight = std::max(NextPow2(height) >> storageLevel, 1u);
                    const auto storageBlocksX = (storageWidth + info.blockWidth - 1u) / info.blockWidth;
                    const auto storageBlocksY = (storageHeight + info.blockHeight - 1u) / info.blockHeight;
                    const auto pitch = fetch.tiled ? Align(storageBlocksX, 32u) : storageBlocksX;
                    const auto rows = fetch.tiled ? Align(storageBlocksY, 32u) : storageBlocksY;
                    const auto slices = volume ? Align(std::max(NextPow2(depth) >> storageLevel, 1u), 4u) : 1u;
                    const auto faceStride = static_cast<size_t>(Align(pitch * rows * info.bytesPerBlock * slices, 4096u));
                    layout = {true, mipOffset, faceStride, pitch, rows, 0u, 0u, 0u};
                    mipOffset += faceStride * faces;
                }

                // Levels in the packed tail (the base level too, for small textures) sit at fixed offsets in it.
                if (fetch.packedMips && level >= tailLevel)
                    GetPackedMipOffset(width, height, info, level, tailLevel, depth, layout.xOffset, layout.yOffset, layout.zOffset);
                else
                    layout.xOffset = layout.yOffset = layout.zOffset = 0u;

                visit(level, blocksX, blocksY, layout);
            }

            return mipOffset;
        }

        // face is the face of a cube map or the slice of a volume.
        size_t BlockAddress(
            const LevelLayout& layout, const unsigned face, const FormatInfo& info, const bool tiled, const bool volume, const unsigned x, const unsigned y)
        {
            const auto sx = x + layout.xOffset;
            const auto sy = y + layout.yOffset;
            if (volume)
            {
                const auto sz = face + layout.zOffset;
                const size_t block = tiled ? TiledOffset3D(sx, sy, sz, layout.pitch, layout.rows, Log2BytesPerBlock(info.bytesPerBlock))
                                           : (static_cast<size_t>(sz) * layout.rows + sy) * layout.pitch + sx;
                return layout.offset + block * info.bytesPerBlock;
            }
            const size_t block =
                tiled ? TiledOffset2D(sx, sy, layout.pitch, Log2BytesPerBlock(info.bytesPerBlock)) : static_cast<size_t>(sy) * layout.pitch + sx;
            return layout.offset + layout.faceStride * face + block * info.bytesPerBlock;
        }

        std::uint8_t Expand(const unsigned value, const unsigned bits)
        {
            const auto max = (1u << bits) - 1u;
            return static_cast<std::uint8_t>((value * 255u + max / 2u) / max);
        }

        unsigned SwizzleSource(const std::uint16_t swizzle, const unsigned component)
        {
            return (swizzle >> (component * 3u)) & 7u;
        }

        // A single channel format reads as alpha when the shader's alpha takes the channel and its colour
        // channels take constants.
        bool SingleChannelIsAlpha(const std::uint16_t swizzle)
        {
            return SwizzleSource(swizzle, 3u) == 0u && SwizzleSource(swizzle, 0u) >= 4u && SwizzleSource(swizzle, 1u) >= 4u && SwizzleSource(swizzle, 2u) >= 4u;
        }

        const ImageFormat* OutputFormatFor(const FetchConstant& fetch)
        {
            switch (fetch.format)
            {
            case TextureFormat::K_DXT1:
                return &format::BC1;
            case TextureFormat::K_DXT2_3:
                return &format::BC2;
            case TextureFormat::K_DXT4_5:
                return &format::BC3;
            case TextureFormat::K_DXN:
                return &format::BC5;
            case TextureFormat::K_DXT5A:
                return &format::BC4;
            case TextureFormat::K_8:
            case TextureFormat::K_DXT3A:
                return SingleChannelIsAlpha(fetch.swizzle) ? static_cast<const ImageFormat*>(&format::A8) : &format::R8;
            case TextureFormat::K_8_8:
                return &format::R8_A8;
            case TextureFormat::K_8_8_8_8:
            case TextureFormat::K_5_6_5:
            case TextureFormat::K_1_5_5_5:
            case TextureFormat::K_4_4_4_4:
            case TextureFormat::K_CTX1:
                return &format::B8_G8_R8_A8;
            case TextureFormat::K_16_16_16_16_FLOAT:
                return &format::R16_G16_B16_A16_FLOAT;
            case TextureFormat::K_16:
                return &format::R16;
            default:
                return nullptr;
            }
        }

        // Converts one face of one level from (endian-corrected) Xenos blocks to the output format.
        void ConvertBlocks(const FetchConstant& fetch,
                           const std::vector<std::uint8_t>& blocks,
                           const unsigned width,
                           const unsigned height,
                           const unsigned blocksX,
                           std::uint8_t* out,
                           const size_t outSize)
        {
            switch (fetch.format)
            {
            case TextureFormat::K_DXT1:
            case TextureFormat::K_DXT2_3:
            case TextureFormat::K_DXT4_5:
            case TextureFormat::K_DXN:
            case TextureFormat::K_DXT5A:
            case TextureFormat::K_8:
            case TextureFormat::K_8_8:
            case TextureFormat::K_8_8_8_8:
            case TextureFormat::K_16_16_16_16_FLOAT:
            case TextureFormat::K_16:
                std::memcpy(out, blocks.data(), std::min(outSize, blocks.size()));
                return;

            case TextureFormat::K_5_6_5:
            case TextureFormat::K_1_5_5_5:
            case TextureFormat::K_4_4_4_4:
                for (size_t i = 0; i < static_cast<size_t>(width) * height && i * 4u + 3u < outSize; ++i)
                {
                    const unsigned v = blocks[i * 2u] | (blocks[i * 2u + 1u] << 8u);
                    std::uint8_t r, g, b, a;
                    if (fetch.format == TextureFormat::K_5_6_5)
                    {
                        b = Expand(v & 0x1Fu, 5u);
                        g = Expand((v >> 5u) & 0x3Fu, 6u);
                        r = Expand((v >> 11u) & 0x1Fu, 5u);
                        a = 255u;
                    }
                    else if (fetch.format == TextureFormat::K_1_5_5_5)
                    {
                        b = Expand(v & 0x1Fu, 5u);
                        g = Expand((v >> 5u) & 0x1Fu, 5u);
                        r = Expand((v >> 10u) & 0x1Fu, 5u);
                        a = (v & 0x8000u) ? 255u : 0u;
                    }
                    else
                    {
                        b = Expand(v & 0xFu, 4u);
                        g = Expand((v >> 4u) & 0xFu, 4u);
                        r = Expand((v >> 8u) & 0xFu, 4u);
                        a = Expand((v >> 12u) & 0xFu, 4u);
                    }
                    out[i * 4u + 0u] = b;
                    out[i * 4u + 1u] = g;
                    out[i * 4u + 2u] = r;
                    out[i * 4u + 3u] = a;
                }
                return;

            case TextureFormat::K_DXT3A:
                // Four bits per texel, rows of four texels in little-endian 16-bit words.
                for (unsigned y = 0u; y < height; ++y)
                {
                    for (unsigned x = 0u; x < width; ++x)
                    {
                        const auto* block = &blocks[(static_cast<size_t>(y / 4u) * blocksX + x / 4u) * 8u];
                        const unsigned row = block[(y & 3u) * 2u] | (block[(y & 3u) * 2u + 1u] << 8u);
                        const auto index = static_cast<size_t>(y) * width + x;
                        if (index < outSize)
                            out[index] = Expand((row >> ((x & 3u) * 4u)) & 0xFu, 4u);
                    }
                }
                return;

            case TextureFormat::K_CTX1:
                // Two 8:8 endpoints and sixteen two-bit indices; the third component is rebuilt from the
                // first two, as for a normal map.
                for (unsigned y = 0u; y < height; ++y)
                {
                    for (unsigned x = 0u; x < width; ++x)
                    {
                        const auto* block = &blocks[(static_cast<size_t>(y / 4u) * blocksX + x / 4u) * 8u];
                        const float x0 = block[0], y0 = block[1], x1 = block[2], y1 = block[3];
                        const std::uint32_t indices = block[4] | (block[5] << 8u) | (block[6] << 16u) | (static_cast<std::uint32_t>(block[7]) << 24u);
                        const auto index = (indices >> (((y & 3u) * 4u + (x & 3u)) * 2u)) & 3u;
                        static constexpr float WEIGHTS[4]{0.0f, 1.0f, 1.0f / 3.0f, 2.0f / 3.0f};
                        const auto w = WEIGHTS[index];
                        const auto cx = x0 + (x1 - x0) * w;
                        const auto cy = y0 + (y1 - y0) * w;
                        const auto nx = cx / 127.5f - 1.0f;
                        const auto ny = cy / 127.5f - 1.0f;
                        const auto nz = std::sqrt(std::max(0.0f, 1.0f - nx * nx - ny * ny));
                        const auto pixel = (static_cast<size_t>(y) * width + x) * 4u;
                        if (pixel + 3u >= outSize)
                            continue;
                        out[pixel + 0u] = static_cast<std::uint8_t>(std::lround((nz + 1.0f) * 127.5f));
                        out[pixel + 1u] = static_cast<std::uint8_t>(std::lround(cy));
                        out[pixel + 2u] = static_cast<std::uint8_t>(std::lround(cx));
                        out[pixel + 3u] = 255u;
                    }
                }
                return;

            default:
                return;
            }
        }
    } // namespace

    FetchConstant DecodeFetchConstant(const std::uint32_t (&dwords)[6])
    {
        FetchConstant fetch{};
        fetch.pitch = ((dwords[0] >> 22u) & 0x1FFu) * 32u;
        fetch.tiled = (dwords[0] >> 31u) != 0u;
        fetch.format = static_cast<TextureFormat>(dwords[1] & 0x3Fu);
        fetch.endian = static_cast<Endian>((dwords[1] >> 6u) & 3u);
        fetch.stacked = ((dwords[1] >> 10u) & 1u) != 0u;
        fetch.baseAddress = dwords[1] & 0xFFFFF000u;
        fetch.swizzle = static_cast<std::uint16_t>((dwords[3] >> 1u) & 0xFFFu);
        fetch.mipMinLevel = (dwords[4] >> 2u) & 0xFu;
        fetch.mipMaxLevel = (dwords[4] >> 6u) & 0xFu;
        fetch.dimension = static_cast<Dimension>((dwords[5] >> 9u) & 3u);
        fetch.packedMips = ((dwords[5] >> 11u) & 1u) != 0u;
        fetch.mipAddress = dwords[5] & 0xFFFFF000u;

        switch (fetch.dimension)
        {
        case Dimension::D_1D:
            fetch.width = (dwords[2] & 0xFFFFFFu) + 1u;
            fetch.height = 1u;
            fetch.depth = 1u;
            break;
        case Dimension::D_3D:
            fetch.width = (dwords[2] & 0x7FFu) + 1u;
            fetch.height = ((dwords[2] >> 11u) & 0x7FFu) + 1u;
            fetch.depth = ((dwords[2] >> 22u) & 0x3FFu) + 1u;
            break;
        default:
            fetch.width = (dwords[2] & 0x1FFFu) + 1u;
            fetch.height = ((dwords[2] >> 13u) & 0x1FFFu) + 1u;
            fetch.depth = 1u;
            break;
        }

        return fetch;
    }

    size_t GetBaseLevelSize(const FetchConstant& fetch)
    {
        const auto* info = GetFormatInfo(fetch.format);
        if (!info)
            return 0u;

        const auto blocksX = (fetch.width + info->blockWidth - 1u) / info->blockWidth;
        const auto blocksY = (fetch.height + info->blockHeight - 1u) / info->blockHeight;
        const auto pitch = fetch.tiled ? Align(std::max(fetch.pitch / info->blockWidth, blocksX), 32u) : std::max(fetch.pitch / info->blockWidth, blocksX);
        const auto rows = fetch.tiled ? Align(blocksY, 32u) : blocksY;
        const auto faces = fetch.dimension == Dimension::D_CUBE ? 6u : 1u;
        auto slices = 1u;
        if (fetch.dimension == Dimension::D_3D)
        {
            const auto depth = std::max(fetch.depth, 1u);
            slices = Align(fetch.packedMips && PackedTailLevel(fetch.width, fetch.height) == 0u ? NextPow2(depth) : depth, 4u);
        }
        return static_cast<size_t>(Align(pitch * rows * info->bytesPerBlock * slices, 4096u)) * faces;
    }

    const char* GetFormatName(const TextureFormat format)
    {
        const auto* info = GetFormatInfo(format);
        return info ? info->name : "unknown";
    }

    std::unique_ptr<Texture> ConvertTexture(
        const FetchConstant& fetch, const std::uint8_t* baseData, const size_t baseSize, const std::uint8_t* mipData, const size_t mipSize, std::string& error)
    {
        const auto* info = GetFormatInfo(fetch.format);
        const auto* outputFormat = OutputFormatFor(fetch);
        if (!info || !outputFormat)
        {
            error = std::format("texture format {} ({}) is not supported", static_cast<unsigned>(fetch.format), GetFormatName(fetch.format));
            return nullptr;
        }
        // A one-dimensional texture is a single linear row and converts as a 2D texture one texel high.
        const auto isCube = fetch.dimension == Dimension::D_CUBE;
        const auto isVolume = fetch.dimension == Dimension::D_3D;
        const auto faces = isCube ? 6u : 1u;
        const auto width = fetch.width;
        const auto height = fetch.height;
        const auto depth = isVolume ? std::max(fetch.depth, 1u) : 1u;
        const auto fullChain = static_cast<unsigned>(std::bit_width(std::max({width, height, depth})));
        const auto storedLevels = fetch.mipMaxLevel + 1u;
        // The texture holds the stored levels; a chain may stop before 1x1.
        const auto levelCount = std::min(storedLevels, fullChain);
        const auto hasMipMaps = levelCount > 1u;

        // Swap the stored words into host order once per buffer.
        std::vector<std::uint8_t> base(baseData, baseData + baseSize);
        SwapEndian(base.data(), base.size(), fetch.endian);
        std::vector<std::uint8_t> mips;
        if (mipData && mipData != baseData)
        {
            mips.assign(mipData, mipData + mipSize);
            SwapEndian(mips.data(), mips.size(), fetch.endian);
        }

        std::unique_ptr<Texture> texture;
        if (isCube)
            texture = std::make_unique<TextureCube>(outputFormat, width, height, hasMipMaps);
        else if (isVolume)
            texture = std::make_unique<Texture3D>(outputFormat, width, height, depth, hasMipMaps);
        else
            texture = std::make_unique<Texture2D>(outputFormat, width, height, hasMipMaps);
        texture->LimitMipMapCount(static_cast<int>(levelCount));
        texture->Allocate();

        std::vector<std::uint8_t> blocks;
        bool ok = true;
        VisitLevels(fetch,
                    *info,
                    levelCount,
                    [&](const unsigned level, const unsigned blocksX, const unsigned blocksY, const LevelLayout& layout)
                    {
                        const auto& source = layout.inMips && !mips.empty() ? mips : base;
                        const auto levelWidth = std::max(width >> level, 1u);
                        const auto levelHeight = std::max(height >> level, 1u);
                        // A volume's slices are converted one after another into its level buffer.
                        const auto slices = isVolume ? std::max(depth >> level, 1u) : faces;
                        const auto sliceSize = isVolume ? texture->GetSizeOfMipLevel(static_cast<int>(level)) / slices : 0u;
                        blocks.resize(static_cast<size_t>(blocksX) * blocksY * info->bytesPerBlock);
                        for (unsigned face = 0u; face < slices && ok; ++face)
                        {
                            for (unsigned y = 0u; y < blocksY && ok; ++y)
                            {
                                for (unsigned x = 0u; x < blocksX; ++x)
                                {
                                    const auto from = BlockAddress(layout, face, *info, fetch.tiled, isVolume, x, y);
                                    if (from + info->bytesPerBlock > source.size())
                                    {
                                        error = std::format("level {} face {} lies outside the {} stored bytes", level, face, source.size());
                                        ok = false;
                                        break;
                                    }
                                    std::memcpy(&blocks[(static_cast<size_t>(y) * blocksX + x) * info->bytesPerBlock], &source[from], info->bytesPerBlock);
                                }
                            }
                            if (ok && isVolume)
                                ConvertBlocks(fetch,
                                              blocks,
                                              levelWidth,
                                              levelHeight,
                                              blocksX,
                                              texture->GetBufferForMipLevel(static_cast<int>(level), 0) + sliceSize * face,
                                              sliceSize);
                            else if (ok)
                                ConvertBlocks(fetch,
                                              blocks,
                                              levelWidth,
                                              levelHeight,
                                              blocksX,
                                              texture->GetBufferForMipLevel(static_cast<int>(level), static_cast<int>(face)),
                                              texture->GetSizeOfMipLevel(static_cast<int>(level)));
                        }
                    });
        if (!ok)
            return nullptr;

        return texture;
    }

    void EncodeFetchConstant(const FetchConstant& fetch, std::uint32_t (&dwords)[6])
    {
        std::memset(dwords, 0, sizeof(dwords));
        dwords[0] = 2u | ((fetch.pitch / 32u) & 0x1FFu) << 22u | (fetch.tiled ? 1u << 31u : 0u);
        dwords[1] = static_cast<std::uint32_t>(fetch.format) | static_cast<std::uint32_t>(fetch.endian) << 6u | (fetch.stacked ? 1u << 10u : 0u)
                    | (fetch.baseAddress & 0xFFFFF000u);
        switch (fetch.dimension)
        {
        case Dimension::D_1D:
            dwords[2] = (fetch.width - 1u) & 0xFFFFFFu;
            break;
        case Dimension::D_3D:
            dwords[2] = ((fetch.width - 1u) & 0x7FFu) | ((fetch.height - 1u) & 0x7FFu) << 11u | ((fetch.depth - 1u) & 0x3FFu) << 22u;
            break;
        default:
            // A cube map stores its six faces as a stack depth of 6 in the top bits.
            dwords[2] = ((fetch.width - 1u) & 0x1FFFu) | ((fetch.height - 1u) & 0x1FFFu) << 13u | (fetch.dimension == Dimension::D_CUBE ? 5u << 26u : 0u);
            break;
        }
        dwords[3] = (fetch.swizzle & 0xFFFu) << 1u;
        dwords[4] = (fetch.mipMinLevel & 0xFu) << 2u | (fetch.mipMaxLevel & 0xFu) << 6u;
        dwords[5] = static_cast<std::uint32_t>(fetch.dimension) << 9u | (fetch.packedMips ? 1u << 11u : 0u) | (fetch.mipAddress & 0xFFFFF000u);
    }

    std::optional<FetchConstant> CreateFetchConstant(const Texture& texture)
    {
        const auto format = GetTextureFormatFor(*texture.GetFormat());
        if (!format)
            return std::nullopt;

        FetchConstant fetch{};
        fetch.format = *format;
        switch (fetch.format)
        {
        case TextureFormat::K_8_8_8_8:
            fetch.endian = Endian::E_8IN32;
            break;
        case TextureFormat::K_8:
            fetch.endian = Endian::NONE;
            break;
        default:
            fetch.endian = Endian::E_8IN16;
            break;
        }
        fetch.tiled = true;
        fetch.width = texture.GetWidth();
        fetch.height = texture.GetHeight();
        fetch.depth = texture.GetTextureType() == TextureType::T_3D ? texture.GetDepth() : 1u;
        // Tiled rows are whole 32-block tiles wide.
        fetch.pitch = Align(fetch.width, 32u * GetFormatInfo(fetch.format)->blockWidth);
        switch (texture.GetTextureType())
        {
        case TextureType::T_CUBE:
            fetch.dimension = Dimension::D_CUBE;
            break;
        case TextureType::T_3D:
            fetch.dimension = Dimension::D_3D;
            break;
        default:
            fetch.dimension = Dimension::D_2D;
            break;
        }
        fetch.mipMaxLevel = texture.HasMipMaps() ? static_cast<unsigned>(texture.GetMipMapCount()) - 1u : 0u;
        fetch.packedMips = fetch.mipMaxLevel > 0u;
        // Component selectors as the stock images use them: alpha-only 8 bits read W from the texel, B8G8R8A8 texels
        // (D3DFMT_A8R8G8B8, stored as big-endian ARGB words) select z, y, x, w, everything else x, y, z, w.
        switch (texture.GetFormat()->GetId())
        {
        case ImageFormatId::A8:
            fetch.swizzle = 0x124u;
            break;
        case ImageFormatId::B8_G8_R8_A8:
            fetch.swizzle = 0x60Au;
            break;
        default:
            fetch.swizzle = 0x688u;
            break;
        }
        // When the base level is already in the packed tail, every level shares its tile and there is no mip address.
        fetch.mipAddress = fetch.mipMaxLevel > 0u && PackedTailLevel(fetch.width, fetch.height) > 0u ? static_cast<std::uint32_t>(GetBaseLevelSize(fetch)) : 0u;
        return fetch;
    }

    std::optional<TextureFormat> GetTextureFormatFor(const ImageFormat& format)
    {
        switch (format.GetId())
        {
        case ImageFormatId::BC1:
            return TextureFormat::K_DXT1;
        case ImageFormatId::BC2:
            return TextureFormat::K_DXT2_3;
        case ImageFormatId::BC3:
            return TextureFormat::K_DXT4_5;
        case ImageFormatId::BC4:
            return TextureFormat::K_DXT5A;
        case ImageFormatId::BC5:
            return TextureFormat::K_DXN;
        case ImageFormatId::A8:
        case ImageFormatId::R8:
            return TextureFormat::K_8;
        case ImageFormatId::R8_A8:
            return TextureFormat::K_8_8;
        case ImageFormatId::B8_G8_R8_A8:
            return TextureFormat::K_8_8_8_8;
        case ImageFormatId::R16_G16_B16_A16_FLOAT:
            return TextureFormat::K_16_16_16_16_FLOAT;
        case ImageFormatId::R16:
            return TextureFormat::K_16;
        default:
            return std::nullopt;
        }
    }

    bool CreateTextureMemory(
        const FetchConstant& fetch, const Texture& texture, std::vector<std::uint8_t>& base, std::vector<std::uint8_t>& mips, std::string& error)
    {
        const auto* info = GetFormatInfo(fetch.format);
        const auto expected = GetTextureFormatFor(*texture.GetFormat());
        if (!info || !expected || *expected != fetch.format)
        {
            error = std::format("image format {} cannot be stored as texture format {} ({})",
                                static_cast<unsigned>(texture.GetFormat()->GetId()),
                                static_cast<unsigned>(fetch.format),
                                GetFormatName(fetch.format));
            return false;
        }
        const auto isVolume = fetch.dimension == Dimension::D_3D;
        const auto depth = isVolume ? std::max(fetch.depth, 1u) : 1u;
        if (texture.GetWidth() != fetch.width || texture.GetHeight() != fetch.height || (isVolume && texture.GetDepth() != depth))
        {
            error = std::format("texture is {}x{}x{}, the fetch constant describes {}x{}x{}",
                                texture.GetWidth(),
                                texture.GetHeight(),
                                texture.GetDepth(),
                                fetch.width,
                                fetch.height,
                                depth);
            return false;
        }
        if (isVolume != (texture.GetTextureType() == TextureType::T_3D))
        {
            error = "the texture's type does not match the fetch constant's dimension";
            return false;
        }

        const auto faces = static_cast<unsigned>(texture.GetFaceCount());
        if (faces != (fetch.dimension == Dimension::D_CUBE ? 6u : 1u))
        {
            error = "the texture's face count does not match the fetch constant's dimension";
            return false;
        }

        const auto fullChain = static_cast<unsigned>(std::bit_width(std::max({fetch.width, fetch.height, depth})));
        const auto storedLevels = fetch.mipMaxLevel + 1u;
        const auto textureLevels = texture.HasMipMaps() ? static_cast<unsigned>(texture.GetMipMapCount()) : 1u;
        const auto levelCount = std::min(storedLevels, fullChain);
        if (textureLevels < levelCount)
        {
            error = std::format("the texture has {} levels, the fetch constant describes {}", textureLevels, levelCount);
            return false;
        }

        base.assign(GetBaseLevelSize(fetch), 0u);
        const auto mipsSize = VisitLevels(fetch, *info, levelCount, [](unsigned, unsigned, unsigned, const LevelLayout&) {});
        mips.assign(mipsSize, 0u);

        bool ok = true;
        size_t baseEnd = 0u, mipsEnd = 0u;
        VisitLevels(fetch,
                    *info,
                    levelCount,
                    [&](const unsigned level, const unsigned blocksX, const unsigned blocksY, const LevelLayout& layout)
                    {
                        const auto inMips = layout.inMips && fetch.mipAddress != 0u;
                        auto& target = inMips ? mips : base;
                        const auto slices = isVolume ? std::max(depth >> level, 1u) : faces;
                        const auto sliceSize = static_cast<size_t>(blocksX) * blocksY * info->bytesPerBlock;
                        for (unsigned face = 0u; face < slices && ok; ++face)
                        {
                            const auto* source = isVolume ? texture.GetBufferForMipLevel(static_cast<int>(level), 0) + sliceSize * face
                                                          : texture.GetBufferForMipLevel(static_cast<int>(level), static_cast<int>(face));
                            for (unsigned y = 0u; y < blocksY && ok; ++y)
                            {
                                for (unsigned x = 0u; x < blocksX; ++x)
                                {
                                    const auto to = BlockAddress(layout, face, *info, fetch.tiled, isVolume, x, y);
                                    if (to + info->bytesPerBlock > target.size())
                                    {
                                        error = std::format("level {} face {} does not fit the texture memory", level, face);
                                        ok = false;
                                        break;
                                    }
                                    std::memcpy(&target[to], source + (static_cast<size_t>(y) * blocksX + x) * info->bytesPerBlock, info->bytesPerBlock);
                                    auto& end = inMips ? mipsEnd : baseEnd;
                                    end = std::max(end, to + info->bytesPerBlock);
                                }
                            }
                        }
                    });
        if (!ok)
            return false;

        // Texture memory ends at the 4 KiB page after the last byte a level occupies (the tiled extent of the
        // XDK's XGAddress2DTiledExtent). Each level after the base starts on its own 4 KiB boundary, so only the
        // last one is cut short; with levels the base keeps its whole size, as the levels follow at mipAddress.
        if (levelCount == 1u || fetch.mipAddress == 0u)
            base.resize(Align(static_cast<unsigned>(baseEnd), 4096u));
        mips.resize(Align(static_cast<unsigned>(mipsEnd), 4096u));

        // Back into the stored word order (the swaps are their own inverse).
        SwapEndian(base.data(), base.size(), fetch.endian);
        SwapEndian(mips.data(), mips.size(), fetch.endian);
        return true;
    }
} // namespace image::xenos
