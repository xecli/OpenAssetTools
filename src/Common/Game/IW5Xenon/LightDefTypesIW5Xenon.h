#pragma once

#include "Game/IW5Xenon/ImageTypesIW5Xenon.h"

#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    struct LightDefWire
    {
        std::uint32_t name;
        std::uint32_t attenuation;
        std::uint8_t opaque08[4];
        std::uint32_t cucoloris;
        std::uint8_t opaque10[4];
        std::uint32_t word14;
    };

    // Only the stream relationships are established here. Preserve the two
    // four-byte Image settings and trailing word without guessing their uses.
    struct LightDef
    {
        const char* name;
        Image* attenuation;
        std::uint8_t opaque08[4];
        Image* cucoloris;
        std::uint8_t opaque10[4];
        std::uint32_t word14;
    };

    static_assert(sizeof(LightDefWire) == 24u);
    static_assert(offsetof(LightDefWire, attenuation) == 4u);
    static_assert(offsetof(LightDefWire, cucoloris) == 12u);
    static_assert(offsetof(LightDefWire, word14) == 20u);
} // namespace IW5Xenon
