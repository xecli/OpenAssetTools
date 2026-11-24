#pragma once

#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    // Host representation of TU24's 12-byte shader definition. The wire
    // order is cached pointer, physical pointer, cached bytes, physical bytes.
    // Pointers deliberately name their storage rather than renderer objects:
    // the loader preserves the two opaque GPU byte sequences verbatim.
    struct ShaderLoadDef
    {
        std::uint8_t* cachedProgram;
        std::uint8_t* physicalProgram;
        std::uint16_t cachedBytes;
        std::uint16_t physicalBytes;
    };

    struct VertexShader
    {
        const char* name;
        ShaderLoadDef program;
    };

    struct PixelShader
    {
        const char* name;
        ShaderLoadDef program;
    };

    static_assert(offsetof(ShaderLoadDef, cachedProgram) == 0u);
    static_assert(offsetof(ShaderLoadDef, physicalProgram) == sizeof(void*));
} // namespace IW5Xenon
