#pragma once
#include <cstdint>

namespace IW5Xenon
{
    struct PrimaryLight
    {
        std::uint8_t source[80];
        const char* definitionName;
    };

    struct ComWorld
    {
        const char* name;
        std::uint8_t source[16];
        std::uint32_t inUse, primaryLightCount;
        PrimaryLight* primaryLights;
    };
} // namespace IW5Xenon
