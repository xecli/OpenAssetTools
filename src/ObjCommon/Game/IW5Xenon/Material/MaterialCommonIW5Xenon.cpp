#include "MaterialCommonIW5Xenon.h"

#include <array>
#include <format>

using namespace IW5;

namespace
{
    constexpr std::array CAMERA_REGION_NAMES{"litOpaque", "litTrans", "emissive", "depthHack", "lightMapOpaque", "none"};

    std::uint32_t Bits(const std::uint32_t word, const unsigned shift, const unsigned count)
    {
        return (word >> shift) & ((1u << count) - 1u);
    }

    void PutBits(std::uint32_t& word, const unsigned shift, const unsigned count, const std::uint32_t value)
    {
        word |= (value & ((1u << count) - 1u)) << shift;
    }

    JsonStencil DecodeStencil(const std::uint32_t word1, const unsigned shift)
    {
        return JsonStencil{
            .pass = static_cast<GfxStencilOp>(Bits(word1, shift, 3u)),
            .fail = static_cast<GfxStencilOp>(Bits(word1, shift + 3u, 3u)),
            .zfail = static_cast<GfxStencilOp>(Bits(word1, shift + 6u, 3u)),
            .func = static_cast<GfxStencilFunc>(Bits(word1, shift + 9u, 3u)),
        };
    }

    void EncodeStencil(const JsonStencil& stencil, std::uint32_t& word1, const unsigned shift)
    {
        PutBits(word1, shift, 3u, stencil.pass);
        PutBits(word1, shift + 3u, 3u, stencil.fail);
        PutBits(word1, shift + 6u, 3u, stencil.zfail);
        PutBits(word1, shift + 9u, 3u, stencil.func);
    }
} // namespace

namespace material
{
    const char* GetCameraRegionNameIW5Xenon(const std::uint8_t cameraRegion)
    {
        return cameraRegion < CAMERA_REGION_NAMES.size() ? CAMERA_REGION_NAMES[cameraRegion] : nullptr;
    }

    std::optional<std::uint8_t> GetCameraRegionByNameIW5Xenon(const std::string& name)
    {
        for (auto i = 0u; i < CAMERA_REGION_NAMES.size(); i++)
        {
            if (name == CAMERA_REGION_NAMES[i])
                return static_cast<std::uint8_t>(i);
        }
        return std::nullopt;
    }

    // Word 0: source/destination blend and blend op for colour (bits 0-10), alpha test disabled (11), alpha test
    // (12-13), cull face (14-15), source/destination blend and blend op for alpha (16-26), colour and alpha write
    // (27, 28), gamma write (30), line polygon mode (31). Word 1: depth write (0), depth test disabled (1), depth test
    // (2-3), polygon offset (4-5), stencil front and back enabled (6, 7), then pass, fail, depth fail and function of
    // the front (8-19) and back (20-31) stencil.
    JsonStateBitsTableEntry DecodeStateBitsIW5Xenon(const std::uint32_t word0, const std::uint32_t word1)
    {
        JsonStateBitsTableEntry entry{};
        entry.srcBlendRgb = static_cast<GfxBlend>(Bits(word0, 0u, 4u));
        entry.dstBlendRgb = static_cast<GfxBlend>(Bits(word0, 4u, 4u));
        entry.blendOpRgb = static_cast<GfxBlendOp>(Bits(word0, 8u, 3u));

        if (Bits(word0, 11u, 1u))
            entry.alphaTest = JsonAlphaTest::DISABLED;
        else
        {
            switch (Bits(word0, 12u, 2u))
            {
            case GFXS_ALPHA_TEST_GT_0:
                entry.alphaTest = JsonAlphaTest::GT0;
                break;
            case GFXS_ALPHA_TEST_LT_128:
                entry.alphaTest = JsonAlphaTest::LT128;
                break;
            case GFXS_ALPHA_TEST_GE_128:
                entry.alphaTest = JsonAlphaTest::GE128;
                break;
            default:
                entry.alphaTest = JsonAlphaTest::INVALID;
                break;
            }
        }

        switch (Bits(word0, 14u, 2u))
        {
        case GFXS_CULL_NONE:
            entry.cullFace = JsonCullFace::NONE;
            break;
        case GFXS_CULL_BACK:
            entry.cullFace = JsonCullFace::BACK;
            break;
        case GFXS_CULL_FRONT:
            entry.cullFace = JsonCullFace::FRONT;
            break;
        default:
            entry.cullFace = JsonCullFace::INVALID;
            break;
        }

        entry.srcBlendAlpha = static_cast<GfxBlend>(Bits(word0, 16u, 4u));
        entry.dstBlendAlpha = static_cast<GfxBlend>(Bits(word0, 20u, 4u));
        entry.blendOpAlpha = static_cast<GfxBlendOp>(Bits(word0, 24u, 3u));
        entry.colorWriteRgb = Bits(word0, 27u, 1u) != 0u;
        entry.colorWriteAlpha = Bits(word0, 28u, 1u) != 0u;
        entry.gammaWrite = Bits(word0, 30u, 1u) != 0u;
        entry.polymodeLine = Bits(word0, 31u, 1u) != 0u;

        entry.depthWrite = Bits(word1, 0u, 1u) != 0u;
        if (Bits(word1, 1u, 1u))
            entry.depthTest = JsonDepthTest::DISABLED;
        else
        {
            switch (Bits(word1, 2u, 2u))
            {
            case GFXS_DEPTHTEST_ALWAYS:
                entry.depthTest = JsonDepthTest::ALWAYS;
                break;
            case GFXS_DEPTHTEST_LESS:
                entry.depthTest = JsonDepthTest::LESS;
                break;
            case GFXS_DEPTHTEST_EQUAL:
                entry.depthTest = JsonDepthTest::EQUAL;
                break;
            default:
                entry.depthTest = JsonDepthTest::LESS_EQUAL;
                break;
            }
        }
        entry.polygonOffset = static_cast<GfxPolygonOffset_e>(Bits(word1, 4u, 2u));
        if (Bits(word1, 6u, 1u))
            entry.stencilFront = DecodeStencil(word1, 8u);
        if (Bits(word1, 7u, 1u))
            entry.stencilBack = DecodeStencil(word1, 20u);

        return entry;
    }

    bool EncodeStateBitsIW5Xenon(const JsonStateBitsTableEntry& entry, std::uint32_t& word0, std::uint32_t& word1, std::string& error)
    {
        word0 = 0u;
        word1 = 0u;
        PutBits(word0, 0u, 4u, entry.srcBlendRgb);
        PutBits(word0, 4u, 4u, entry.dstBlendRgb);
        PutBits(word0, 8u, 3u, entry.blendOpRgb);

        switch (entry.alphaTest)
        {
        case JsonAlphaTest::DISABLED:
            PutBits(word0, 11u, 1u, 1u);
            break;
        case JsonAlphaTest::GT0:
            PutBits(word0, 12u, 2u, GFXS_ALPHA_TEST_GT_0);
            break;
        case JsonAlphaTest::LT128:
            PutBits(word0, 12u, 2u, GFXS_ALPHA_TEST_LT_128);
            break;
        case JsonAlphaTest::GE128:
            PutBits(word0, 12u, 2u, GFXS_ALPHA_TEST_GE_128);
            break;
        default:
            error = "Invalid value for alphaTest";
            return false;
        }

        switch (entry.cullFace)
        {
        case JsonCullFace::NONE:
            PutBits(word0, 14u, 2u, GFXS_CULL_NONE);
            break;
        case JsonCullFace::BACK:
            PutBits(word0, 14u, 2u, GFXS_CULL_BACK);
            break;
        case JsonCullFace::FRONT:
            PutBits(word0, 14u, 2u, GFXS_CULL_FRONT);
            break;
        default:
            error = "Invalid value for cull face";
            return false;
        }

        PutBits(word0, 16u, 4u, entry.srcBlendAlpha);
        PutBits(word0, 20u, 4u, entry.dstBlendAlpha);
        PutBits(word0, 24u, 3u, entry.blendOpAlpha);
        PutBits(word0, 27u, 1u, entry.colorWriteRgb ? 1u : 0u);
        PutBits(word0, 28u, 1u, entry.colorWriteAlpha ? 1u : 0u);
        PutBits(word0, 30u, 1u, entry.gammaWrite ? 1u : 0u);
        PutBits(word0, 31u, 1u, entry.polymodeLine ? 1u : 0u);

        PutBits(word1, 0u, 1u, entry.depthWrite ? 1u : 0u);
        switch (entry.depthTest)
        {
        case JsonDepthTest::DISABLED:
            PutBits(word1, 1u, 1u, 1u);
            break;
        case JsonDepthTest::ALWAYS:
            PutBits(word1, 2u, 2u, GFXS_DEPTHTEST_ALWAYS);
            break;
        case JsonDepthTest::LESS:
            PutBits(word1, 2u, 2u, GFXS_DEPTHTEST_LESS);
            break;
        case JsonDepthTest::EQUAL:
            PutBits(word1, 2u, 2u, GFXS_DEPTHTEST_EQUAL);
            break;
        case JsonDepthTest::LESS_EQUAL:
            PutBits(word1, 2u, 2u, GFXS_DEPTHTEST_LESSEQUAL);
            break;
        default:
            error = "Invalid value for depth test";
            return false;
        }

        PutBits(word1, 4u, 2u, entry.polygonOffset);
        if (entry.stencilFront)
        {
            PutBits(word1, 6u, 1u, 1u);
            EncodeStencil(*entry.stencilFront, word1, 8u);
        }
        if (entry.stencilBack)
        {
            PutBits(word1, 7u, 1u, 1u);
            EncodeStencil(*entry.stencilBack, word1, 20u);
        }

        return true;
    }

    void AddInactiveStateBitsIW5Xenon(nlohmann::json& jEntry, const std::uint32_t word0, const std::uint32_t word1)
    {
        if (Bits(word0, 11u, 1u) && Bits(word0, 12u, 2u))
        {
            const auto entry = DecodeStateBitsIW5Xenon(word0 & ~(1u << 11u), word1);
            jEntry["inactiveAlphaTest"] = entry.alphaTest;
        }
        if (Bits(word1, 1u, 1u) && Bits(word1, 2u, 2u))
        {
            const auto entry = DecodeStateBitsIW5Xenon(word0, word1 & ~(1u << 1u));
            jEntry["inactiveDepthTest"] = entry.depthTest;
        }
        if (!Bits(word1, 6u, 1u) && Bits(word1, 8u, 12u))
            jEntry["inactiveStencilFront"] = DecodeStencil(word1, 8u);
        if (!Bits(word1, 7u, 1u) && Bits(word1, 20u, 12u))
            jEntry["inactiveStencilBack"] = DecodeStencil(word1, 20u);
    }

    bool ApplyInactiveStateBitsIW5Xenon(const nlohmann::json& jEntry, std::uint32_t& word0, std::uint32_t& word1, std::string& error)
    {
        if (jEntry.contains("inactiveAlphaTest"))
        {
            if (!Bits(word0, 11u, 1u))
            {
                error = "inactiveAlphaTest needs a disabled alpha test";
                return false;
            }
            JsonStateBitsTableEntry entry = DecodeStateBitsIW5Xenon(0u, 0u);
            entry.cullFace = JsonCullFace::NONE;
            entry.depthTest = JsonDepthTest::DISABLED;
            jEntry["inactiveAlphaTest"].get_to(entry.alphaTest);
            std::uint32_t encoded0, encoded1;
            if (entry.alphaTest == JsonAlphaTest::DISABLED || !EncodeStateBitsIW5Xenon(entry, encoded0, encoded1, error))
            {
                error = "Invalid value for inactiveAlphaTest";
                return false;
            }
            word0 |= encoded0 & (3u << 12u);
        }
        if (jEntry.contains("inactiveDepthTest"))
        {
            if (!Bits(word1, 1u, 1u))
            {
                error = "inactiveDepthTest needs a disabled depth test";
                return false;
            }
            JsonStateBitsTableEntry entry = DecodeStateBitsIW5Xenon(0u, 0u);
            entry.cullFace = JsonCullFace::NONE;
            entry.alphaTest = JsonAlphaTest::DISABLED;
            jEntry["inactiveDepthTest"].get_to(entry.depthTest);
            std::uint32_t encoded0, encoded1;
            if (entry.depthTest == JsonDepthTest::DISABLED || !EncodeStateBitsIW5Xenon(entry, encoded0, encoded1, error))
            {
                error = "Invalid value for inactiveDepthTest";
                return false;
            }
            word1 |= encoded1 & (3u << 2u);
        }
        if (jEntry.contains("inactiveStencilFront"))
        {
            if (Bits(word1, 6u, 1u))
            {
                error = "inactiveStencilFront cannot be used with stencilFront";
                return false;
            }
            EncodeStencil(jEntry["inactiveStencilFront"].get<JsonStencil>(), word1, 8u);
        }
        if (jEntry.contains("inactiveStencilBack"))
        {
            if (Bits(word1, 7u, 1u))
            {
                error = "inactiveStencilBack cannot be used with stencilBack";
                return false;
            }
            EncodeStencil(jEntry["inactiveStencilBack"].get<JsonStencil>(), word1, 20u);
        }
        return true;
    }

    JsonSamplerState DecodeSamplerStateIW5Xenon(const std::uint8_t samplerState)
    {
        return JsonSamplerState{
            .filter = static_cast<TextureFilter>(samplerState & SAMPLER_FILTER_MASK),
            .mipMap = static_cast<SamplerStateBitsMipMap_e>((samplerState & SAMPLER_MIPMAP_MASK) >> SAMPLER_MIPMAP_SHIFT),
            .clampU = (samplerState & SAMPLER_CLAMP_U) != 0,
            .clampV = (samplerState & SAMPLER_CLAMP_V) != 0,
            .clampW = (samplerState & SAMPLER_CLAMP_W) != 0,
        };
    }

    std::uint8_t EncodeSamplerStateIW5Xenon(const JsonSamplerState& samplerState)
    {
        auto value = static_cast<unsigned>(samplerState.filter) & SAMPLER_FILTER_MASK;
        value |= (static_cast<unsigned>(samplerState.mipMap) << SAMPLER_MIPMAP_SHIFT) & SAMPLER_MIPMAP_MASK;
        if (samplerState.clampU)
            value |= SAMPLER_CLAMP_U;
        if (samplerState.clampV)
            value |= SAMPLER_CLAMP_V;
        if (samplerState.clampW)
            value |= SAMPLER_CLAMP_W;
        return static_cast<std::uint8_t>(value);
    }

    bool IsNamedTextureSemanticIW5Xenon(const std::uint8_t semantic)
    {
        return semantic <= TS_DISPLACEMENT_MAP;
    }
} // namespace material
