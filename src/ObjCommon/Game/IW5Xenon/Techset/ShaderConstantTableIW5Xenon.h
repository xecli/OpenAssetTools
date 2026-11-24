#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace techset
{
    // Register sets and parameter classes of a shader constant table, as in D3D9.
    enum class XenonRegisterSet : std::uint16_t
    {
        BOOL = 0,
        INT4 = 1,
        FLOAT4 = 2,
        SAMPLER = 3,
    };

    enum class XenonParameterClass : std::uint16_t
    {
        SCALAR = 0,
        VECTOR = 1,
        MATRIX_ROWS = 2,
        MATRIX_COLUMNS = 3,
        OBJECT = 4,
        STRUCT = 5,
    };

    struct XenonShaderConstant
    {
        std::string m_name;
        XenonRegisterSet m_register_set;
        unsigned m_register_index;
        unsigned m_register_count;
        XenonParameterClass m_class;
        unsigned m_rows;
        unsigned m_columns;
        unsigned m_elements;
    };

    // The cached part of an Xbox 360 shader holds the compiler's constant table (big-endian, laid out as the D3D9
    // one) after the microcode header and the source path. Returns the constants, or nothing when the part has no
    // readable table.
    std::optional<std::vector<XenonShaderConstant>> ReadShaderConstantTableIW5Xenon(const std::uint8_t* cachedPart, std::size_t size);
} // namespace techset
