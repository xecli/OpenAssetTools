#pragma once

#include "Game/IW5/Material/JsonMaterialIW5.h"
#include "Game/IW5Xenon/IW5Xenon.h"

#include <cstdint>
#include <optional>
#include <string>

namespace material
{
    // The Xbox 360 material uses the IW5 material JSON. These are the parts where the Xbox 360 record differs from the
    // PC one: 37 techniques instead of 54, a camera region for opaque light-mapped surfaces before "none", a material
    // type byte, and water with separate real and imaginary wave arrays.
    constexpr auto IW5XENON_TECHNIQUE_COUNT = 37u;
    constexpr std::uint8_t IW5XENON_TEXTURE_SEMANTIC_WATER = IW5::TS_WATER_MAP;

    // Camera regions; "lightMapOpaque" exists on the Xbox 360 and comes before "none".
    const char* GetCameraRegionNameIW5Xenon(std::uint8_t cameraRegion);
    std::optional<std::uint8_t> GetCameraRegionByNameIW5Xenon(const std::string& name);

    // State bits are the IW5 GfxStateBits load bits, as two words.
    IW5::JsonStateBitsTableEntry DecodeStateBitsIW5Xenon(std::uint32_t word0, std::uint32_t word1);
    bool EncodeStateBitsIW5Xenon(const IW5::JsonStateBitsTableEntry& entry, std::uint32_t& word0, std::uint32_t& word1, std::string& error);

    // Stock state bits keep stencil settings for a disabled stencil side, and an alpha or depth test for a disabled
    // test. The IW5 JSON has no place for them, so they are written as "inactiveStencilFront", "inactiveStencilBack",
    // "inactiveAlphaTest" and "inactiveDepthTest" next to the decoded fields. Any other bit that the fields do not
    // reproduce is kept by writing both words as "loadBits".
    void AddInactiveStateBitsIW5Xenon(nlohmann::json& jEntry, std::uint32_t word0, std::uint32_t word1);
    bool ApplyInactiveStateBitsIW5Xenon(const nlohmann::json& jEntry, std::uint32_t& word0, std::uint32_t& word1, std::string& error);

    // The sampler state byte is the IW5 one (filter, mip map, clamps).
    IW5::JsonSamplerState DecodeSamplerStateIW5Xenon(std::uint8_t samplerState);
    std::uint8_t EncodeSamplerStateIW5Xenon(const IW5::JsonSamplerState& samplerState);

    // Whether a texture semantic, sampler filter or mip map value has a name in the IW5 material JSON.
    bool IsNamedTextureSemanticIW5Xenon(std::uint8_t semantic);
} // namespace material
