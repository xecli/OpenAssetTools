#include "GfxImageRecordIW5Xenon.h"

namespace image::iw5xenon
{
    namespace
    {
        // D3D resource words of a texture header as the Xbox 360 SDK initialises them (d3d9.h): the common word
        // holds D3DCOMMON_TYPE_TEXTURE, one reference, no fences, no identifier, and both flush words hold
        // D3DFLUSH_INITIAL_VALUE.
        constexpr std::uint32_t D3DCOMMON_TYPE_TEXTURE = 3u;
        constexpr std::uint32_t D3DFLUSH_INITIAL_VALUE = 0xFFFF0000u;
        constexpr std::uint8_t MAP_TYPE_2D = 3u;
        constexpr std::uint8_t MAP_TYPE_3D = 4u;
        constexpr std::uint8_t MAP_TYPE_CUBE = 5u;

        void PutLittleEndian32(std::uint8_t* out, const std::uint32_t value)
        {
            for (auto i = 0u; i < 4u; i++)
                out[i] = static_cast<std::uint8_t>(value >> (8u * i));
        }

        void PutBigEndian32(std::uint8_t* out, const std::uint32_t value)
        {
            for (auto i = 0u; i < 4u; i++)
                out[i] = static_cast<std::uint8_t>(value >> (24u - 8u * i));
        }

        std::uint32_t ReadLittleEndian32(const std::uint8_t* bytes)
        {
            return static_cast<std::uint32_t>(bytes[0]) | static_cast<std::uint32_t>(bytes[1]) << 8u | static_cast<std::uint32_t>(bytes[2]) << 16u
                   | static_cast<std::uint32_t>(bytes[3]) << 24u;
        }

        void PutBigEndian16(std::uint8_t* out, const unsigned value)
        {
            out[0] = static_cast<std::uint8_t>(value >> 8u);
            out[1] = static_cast<std::uint8_t>(value);
        }
    } // namespace

    std::uint32_t GetD3DFormat(const xenos::FetchConstant& fetch)
    {
        return static_cast<std::uint32_t>(fetch.format) | static_cast<std::uint32_t>(fetch.endian) << 6u | (fetch.tiled ? 1u << 8u : 0u)
               | static_cast<std::uint32_t>(fetch.swizzle) << 18u;
    }

    std::array<std::uint8_t, GFX_IMAGE_RECORD_SIZE>
        CreateGfxImageRecord(const xenos::FetchConstant& fetch, const std::uint32_t byteCount, const GfxImageRecordFields& fields)
    {
        std::array<std::uint8_t, GFX_IMAGE_RECORD_SIZE> record{};
        PutLittleEndian32(&record[0x00u], D3DCOMMON_TYPE_TEXTURE);
        PutLittleEndian32(&record[0x04u], 1u);
        PutLittleEndian32(&record[0x14u], D3DFLUSH_INITIAL_VALUE);
        PutLittleEndian32(&record[0x18u], D3DFLUSH_INITIAL_VALUE);

        std::uint32_t dwords[6];
        xenos::EncodeFetchConstant(fetch, dwords);
        for (auto i = 0u; i < 6u; i++)
            PutLittleEndian32(&record[0x1Cu + i * 4u], dwords[i]);

        PutBigEndian32(&record[0x34u], GetD3DFormat(fetch));
        record[0x38u] = fetch.dimension == xenos::Dimension::D_CUBE ? MAP_TYPE_CUBE : fetch.dimension == xenos::Dimension::D_3D ? MAP_TYPE_3D : MAP_TYPE_2D;
        record[0x39u] = fields.semantic;
        record[0x3Au] = fields.category;
        record[0x3Bu] = fields.flags;
        PutBigEndian32(&record[0x3Cu], byteCount);
        PutBigEndian16(&record[0x40u], fetch.width);
        PutBigEndian16(&record[0x42u], fetch.height);
        PutBigEndian16(&record[0x44u], fetch.depth);
        record[0x46u] = static_cast<std::uint8_t>(fetch.mipMaxLevel + 1u);
        return record;
    }

    std::array<std::uint8_t, GFX_IMAGE_RECORD_SIZE> CreateWaterImageRecord()
    {
        constexpr unsigned WATER_IMAGE_SIZE = 64u;
        constexpr std::uint32_t WATER_IMAGE_BYTES = 0x3000u;
        constexpr std::uint8_t RUNTIME_PIXELS_SEMANTIC = 11u;
        constexpr std::uint8_t WATER_IMAGE_CATEGORY = 5u;
        // A bit of the last fetch constant dword that the FetchConstant fields do not describe.
        constexpr std::uint32_t WATER_FETCH_WORD5_EXTRA = 0x1000u;

        xenos::FetchConstant fetch{};
        fetch.tiled = true;
        fetch.pitch = WATER_IMAGE_SIZE;
        fetch.format = xenos::TextureFormat::K_8;
        fetch.endian = xenos::Endian::NONE;
        fetch.width = WATER_IMAGE_SIZE;
        fetch.height = WATER_IMAGE_SIZE;
        fetch.depth = 1u;
        fetch.swizzle = 0xA00u;
        fetch.mipMaxLevel = 6u;
        fetch.dimension = xenos::Dimension::D_2D;
        fetch.packedMips = true;

        auto record = CreateGfxImageRecord(fetch, WATER_IMAGE_BYTES, {.semantic = RUNTIME_PIXELS_SEMANTIC, .category = WATER_IMAGE_CATEGORY, .flags = 0u});
        PutLittleEndian32(&record[0x30u], ReadLittleEndian32(&record[0x30u]) | WATER_FETCH_WORD5_EXTRA);
        record[0x46u] = 0u;
        return record;
    }

    bool CreateTextureMemoryForRecord(const std::uint8_t (&record)[GFX_IMAGE_RECORD_SIZE], const Texture& texture, std::vector<std::uint8_t>& memory)
    {
        memory.clear();

        std::uint32_t dwords[6];
        for (auto i = 0u; i < 6u; i++)
            dwords[i] = ReadLittleEndian32(&record[0x1Cu + i * 4u]);
        // A texture fetch constant has type 2 in its low bits.
        if ((dwords[0] & 3u) != 2u)
            return false;

        const auto fetch = xenos::DecodeFetchConstant(dwords);
        const auto format = xenos::GetTextureFormatFor(*texture.GetFormat());
        const auto levels = texture.HasMipMaps() ? static_cast<unsigned>(texture.GetMipMapCount()) : 1u;
        const auto cube = texture.GetTextureType() == TextureType::T_CUBE;
        const auto volume = texture.GetTextureType() == TextureType::T_3D;
        if (!format || *format != fetch.format || volume != (fetch.dimension == xenos::Dimension::D_3D) || cube != (fetch.dimension == xenos::Dimension::D_CUBE)
            || texture.GetWidth() != fetch.width || texture.GetHeight() != fetch.height || (volume && texture.GetDepth() != fetch.depth)
            || levels != fetch.mipMaxLevel + 1u)
            return false;

        std::vector<std::uint8_t> base, mips;
        std::string error;
        if (!xenos::CreateTextureMemory(fetch, texture, base, mips, error))
            return false;

        memory = std::move(base);
        memory.insert(memory.end(), mips.begin(), mips.end());
        return true;
    }
} // namespace image::iw5xenon
