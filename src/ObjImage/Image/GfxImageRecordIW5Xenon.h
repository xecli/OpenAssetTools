#pragma once

#include "Image/XenosTexture.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace image::iw5xenon
{
    // An IW5 Xbox 360 GfxImage record as a fastfile stores it (build 419 type record, 112 bytes):
    //   +0x00 D3D texture header: six resource words and the six-dword fetch constant, in the GPU's
    //         little-endian word order; +0x34 D3DFORMAT (big-endian); +0x38 map type; +0x39 semantic;
    //   +0x3A category; +0x3B flags; +0x3C byte count of the texture memory; +0x40 width, +0x42 height,
    //   +0x44 depth; +0x46 level count; +0x47 streamed flag; +0x48 pixels; +0x4C four stream parts; +0x6C name.
    // The pointers, stream parts and streamed flag are left zero.
    constexpr size_t GFX_IMAGE_RECORD_SIZE = 0x70u;

    struct GfxImageRecordFields
    {
        std::uint8_t semantic = 0u;
        std::uint8_t category = 3u;
        std::uint8_t flags = 0u;
    };

    // The D3DFORMAT of a texture: format, endian, tiled and swizzle bits as the fetch constant carries them.
    [[nodiscard]] std::uint32_t GetD3DFormat(const xenos::FetchConstant& fetch);

    [[nodiscard]] std::array<std::uint8_t, GFX_IMAGE_RECORD_SIZE>
        CreateGfxImageRecord(const xenos::FetchConstant& fetch, std::uint32_t byteCount, const GfxImageRecordFields& fields);

    // The record of the image a water texture samples (the game fills its pixels at run time; its texture memory is
    // reserved in the zone's runtime block, not stored). The game's linker writes the same record for the water image of
    // every water material: a tiled 64x64 8-bit texture with a seven-level chain, semantic 11 (runtime pixels), category
    // 5, 0x3000 bytes, and 0 in the level count byte.
    [[nodiscard]] std::array<std::uint8_t, GFX_IMAGE_RECORD_SIZE> CreateWaterImageRecord();

    // Lays out a texture in the memory the fetch constant of a stored record describes (base level, then the levels
    // after it), when the texture has the record's edge lengths, level count, kind and storage format. Returns false
    // and leaves memory empty when the record holds no texture fetch constant or the texture does not match it.
    bool CreateTextureMemoryForRecord(const std::uint8_t (&record)[GFX_IMAGE_RECORD_SIZE], const Texture& texture, std::vector<std::uint8_t>& memory);
} // namespace image::iw5xenon
