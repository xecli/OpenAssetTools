#include "ShaderConstantTableIW5Xenon.h"

#include <algorithm>

namespace
{
    constexpr std::uint32_t TABLE_HEADER_SIZE = 0x1Cu;
    constexpr std::uint32_t CONSTANT_INFO_SIZE = 0x14u;
    constexpr std::uint32_t TYPE_INFO_SIZE = 0x10u;

    std::uint32_t ReadU32(const std::uint8_t* bytes)
    {
        return static_cast<std::uint32_t>(bytes[0]) << 24u | static_cast<std::uint32_t>(bytes[1]) << 16u | static_cast<std::uint32_t>(bytes[2]) << 8u
               | bytes[3];
    }

    std::uint16_t ReadU16(const std::uint8_t* bytes)
    {
        return static_cast<std::uint16_t>(bytes[0] << 8u | bytes[1]);
    }

    // The table starts with its header size and, two words on, the shader version (0xFFFF0300 for pixel and
    // 0xFFFE0300 for vertex shaders).
    bool IsTableStart(const std::uint8_t* bytes, const std::size_t remaining)
    {
        if (remaining < TABLE_HEADER_SIZE || ReadU32(bytes) != TABLE_HEADER_SIZE)
            return false;
        const auto version = ReadU32(bytes + 8u);
        return version == 0xFFFF0300u || version == 0xFFFE0300u;
    }

    std::optional<std::string> ReadName(const std::uint8_t* table, const std::size_t tableSize, const std::uint32_t offset)
    {
        if (offset >= tableSize)
            return std::nullopt;
        const auto* begin = reinterpret_cast<const char*>(table + offset);
        const auto* end = std::find(begin, reinterpret_cast<const char*>(table + tableSize), '\0');
        if (end == reinterpret_cast<const char*>(table + tableSize))
            return std::nullopt;
        return std::string(begin, end);
    }
} // namespace

namespace techset
{
    std::optional<std::vector<XenonShaderConstant>> ReadShaderConstantTableIW5Xenon(const std::uint8_t* cachedPart, const std::size_t size)
    {
        if (!cachedPart)
            return std::nullopt;

        for (std::size_t start = 0u; start + TABLE_HEADER_SIZE <= size; start += 4u)
        {
            if (!IsTableStart(cachedPart + start, size - start))
                continue;

            // The word before the table gives its size.
            const auto* table = cachedPart + start;
            auto tableSize = size - start;
            if (start >= 4u)
                tableSize = std::min<std::size_t>(tableSize, ReadU32(table - 4u));

            const auto constantCount = ReadU32(table + 12u);
            const auto constantInfo = ReadU32(table + 16u);
            if (constantInfo + static_cast<std::size_t>(constantCount) * CONSTANT_INFO_SIZE > tableSize)
                return std::nullopt;

            std::vector<XenonShaderConstant> constants;
            constants.reserve(constantCount);
            for (auto i = 0u; i < constantCount; i++)
            {
                const auto* info = table + constantInfo + i * CONSTANT_INFO_SIZE;
                const auto name = ReadName(table, tableSize, ReadU32(info));
                const auto typeInfo = ReadU32(info + 12u);
                if (!name || typeInfo + TYPE_INFO_SIZE > tableSize)
                    return std::nullopt;

                const auto* type = table + typeInfo;
                constants.emplace_back(XenonShaderConstant{
                    .m_name = *name,
                    .m_register_set = static_cast<XenonRegisterSet>(ReadU16(info + 4u)),
                    .m_register_index = ReadU16(info + 6u),
                    .m_register_count = ReadU16(info + 8u),
                    .m_class = static_cast<XenonParameterClass>(ReadU16(type)),
                    .m_rows = ReadU16(type + 4u),
                    .m_columns = ReadU16(type + 6u),
                    .m_elements = ReadU16(type + 8u),
                });
            }

            return constants;
        }

        return std::nullopt;
    }
} // namespace techset
