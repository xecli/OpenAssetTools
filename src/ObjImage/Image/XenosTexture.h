#pragma once

#include "Image/Texture.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace image::xenos
{
    // Xbox 360 GPU (Xenos) texture formats, as stored in the low six bits of a texture fetch constant's
    // second dword and of an Xbox 360 D3DFORMAT.
    enum class TextureFormat : std::uint8_t
    {
        K_1_REVERSE = 0,
        K_1 = 1,
        K_8 = 2,
        K_1_5_5_5 = 3,
        K_5_6_5 = 4,
        K_6_5_5 = 5,
        K_8_8_8_8 = 6,
        K_2_10_10_10 = 7,
        K_8_A = 8,
        K_8_B = 9,
        K_8_8 = 10,
        K_4_4_4_4 = 15,
        K_10_11_11 = 16,
        K_11_11_10 = 17,
        K_DXT1 = 18,
        K_DXT2_3 = 19,
        K_DXT4_5 = 20,
        K_16 = 24,
        K_16_16 = 25,
        K_16_16_16_16 = 26,
        K_16_FLOAT = 30,
        K_16_16_FLOAT = 31,
        K_16_16_16_16_FLOAT = 32,
        K_32_FLOAT = 36,
        K_DXN = 49,
        K_DXT3A = 58,
        K_DXT5A = 59,
        K_CTX1 = 60,
    };

    enum class Endian : std::uint8_t
    {
        NONE = 0,
        E_8IN16 = 1,
        E_8IN32 = 2,
        E_16IN32 = 3,
    };

    enum class Dimension : std::uint8_t
    {
        D_1D = 0,
        D_2D = 1,
        D_3D = 2,
        D_CUBE = 3,
    };

    // The fields of a six-dword texture fetch constant that describe the texture's memory.
    struct FetchConstant
    {
        bool tiled;
        unsigned pitch; // row pitch of the base level in texels
        TextureFormat format;
        Endian endian;
        bool stacked;
        std::uint32_t baseAddress; // in bytes
        unsigned width;
        unsigned height;
        unsigned depth;        // depth of a volume texture, 1 otherwise
        std::uint16_t swizzle; // four three-bit selectors: X, Y, Z, W
        unsigned mipMinLevel;
        unsigned mipMaxLevel;
        Dimension dimension;
        bool packedMips;
        std::uint32_t mipAddress; // in bytes
    };

    // Decodes a fetch constant from six dwords as the GPU sees them (already in host order).
    FetchConstant DecodeFetchConstant(const std::uint32_t (&dwords)[6]);

    // Converts the texture memory a fetch constant describes into a linear texture. baseData holds the
    // base level, mipData the levels from 1 on (it may be the same buffer as baseData). Returns nullptr and
    // sets error when the format or memory layout is not supported or the buffers are too small.
    std::unique_ptr<Texture> ConvertTexture(
        const FetchConstant& fetch, const std::uint8_t* baseData, size_t baseSize, const std::uint8_t* mipData, size_t mipSize, std::string& error);

    // Bytes the base level takes (all faces of a cube map), up to the 4 KiB boundary where the levels after
    // it start. Zero for an unsupported format.
    [[nodiscard]] size_t GetBaseLevelSize(const FetchConstant& fetch);

    [[nodiscard]] const char* GetFormatName(TextureFormat format);

    // Encodes the fields of FetchConstant into six dwords (host order); the bits it does not describe are those
    // the stock images carry.
    void EncodeFetchConstant(const FetchConstant& fetch, std::uint32_t (&dwords)[6]);

    // The texture format an image format is stored as, for the formats ConvertTexture copies unchanged.
    [[nodiscard]] std::optional<TextureFormat> GetTextureFormatFor(const ImageFormat& format);

    // The fetch constant the console uses for a texture of this size, format and level count: tiled, in the stored
    // word order of its format, with packed small levels and the levels after the base at mipAddress.
    [[nodiscard]] std::optional<FetchConstant> CreateFetchConstant(const Texture& texture);

    // The inverse of ConvertTexture: lays out a texture in the memory a fetch constant describes. base receives the
    // base level (all faces), mips the levels after it. Bytes no level occupies are zero.
    bool CreateTextureMemory(
        const FetchConstant& fetch, const Texture& texture, std::vector<std::uint8_t>& base, std::vector<std::uint8_t>& mips, std::string& error);
} // namespace image::xenos
