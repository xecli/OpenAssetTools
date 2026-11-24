#include "Game/IW5Xenon/Techset/ShaderConstantTableIW5Xenon.h"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <string>
#include <vector>

using namespace techset;

namespace
{
    void PutU32(std::vector<std::uint8_t>& bytes, const size_t offset, const std::uint32_t value)
    {
        for (auto i = 0u; i < 4u; i++)
            bytes[offset + i] = static_cast<std::uint8_t>(value >> (24u - 8u * i));
    }

    void PutU16(std::vector<std::uint8_t>& bytes, const size_t offset, const std::uint16_t value)
    {
        bytes[offset] = static_cast<std::uint8_t>(value >> 8u);
        bytes[offset + 1u] = static_cast<std::uint8_t>(value);
    }

    // A cached part with 16 bytes before the table (the last word is the table's size) and a table of two constants: a
    // float4 vector "uvScale" in c5 and a sampler "colorMapSampler" in s1.
    std::vector<std::uint8_t> GivenCachedPart()
    {
        constexpr size_t TABLE = 16u;
        constexpr size_t TABLE_SIZE = 0x80u;
        std::vector<std::uint8_t> bytes(TABLE + TABLE_SIZE, 0u);
        PutU32(bytes, TABLE - 4u, TABLE_SIZE);
        PutU32(bytes, TABLE + 0u, 0x1Cu);       // header size
        PutU32(bytes, TABLE + 8u, 0xFFFF0300u); // pixel shader 3.0
        PutU32(bytes, TABLE + 12u, 2u);         // constant count
        PutU32(bytes, TABLE + 16u, 0x1Cu);      // constant infos

        const auto constant = [&](const size_t index, const std::uint32_t name, const XenonRegisterSet set, const std::uint16_t reg, const std::uint32_t type)
        {
            const auto info = TABLE + 0x1Cu + index * 0x14u;
            PutU32(bytes, info, name);
            PutU16(bytes, info + 4u, static_cast<std::uint16_t>(set));
            PutU16(bytes, info + 6u, reg);
            PutU16(bytes, info + 8u, 1u);
            PutU32(bytes, info + 12u, type);
        };
        constant(0u, 0x44u, XenonRegisterSet::FLOAT4, 5u, 0x60u);
        constant(1u, 0x4Cu, XenonRegisterSet::SAMPLER, 1u, 0x70u);

        const std::string names("uvScale\0colorMapSampler", 24u);
        std::ranges::copy(names, bytes.begin() + TABLE + 0x44u);

        PutU16(bytes, TABLE + 0x60u, static_cast<std::uint16_t>(XenonParameterClass::VECTOR));
        PutU16(bytes, TABLE + 0x64u, 1u);
        PutU16(bytes, TABLE + 0x66u, 4u);
        PutU16(bytes, TABLE + 0x68u, 1u);
        PutU16(bytes, TABLE + 0x70u, static_cast<std::uint16_t>(XenonParameterClass::OBJECT));
        PutU16(bytes, TABLE + 0x78u, 1u);
        return bytes;
    }
} // namespace

TEST_CASE("ShaderConstantTableIW5Xenon: Reads the constants of a cached shader part", "[iw5xenon][techset]")
{
    const auto bytes = GivenCachedPart();

    const auto constants = ReadShaderConstantTableIW5Xenon(bytes.data(), bytes.size());

    REQUIRE(constants);
    REQUIRE(constants->size() == 2u);
    CHECK((*constants)[0].m_name == "uvScale");
    CHECK((*constants)[0].m_register_set == XenonRegisterSet::FLOAT4);
    CHECK((*constants)[0].m_register_index == 5u);
    CHECK((*constants)[0].m_class == XenonParameterClass::VECTOR);
    CHECK((*constants)[0].m_columns == 4u);
    CHECK((*constants)[1].m_name == "colorMapSampler");
    CHECK((*constants)[1].m_register_set == XenonRegisterSet::SAMPLER);
    CHECK((*constants)[1].m_register_index == 1u);
    CHECK((*constants)[1].m_class == XenonParameterClass::OBJECT);
}

TEST_CASE("ShaderConstantTableIW5Xenon: Reads nothing from a part without a table", "[iw5xenon][techset]")
{
    const std::vector<std::uint8_t> bytes(64u, 0u);
    CHECK_FALSE(ReadShaderConstantTableIW5Xenon(bytes.data(), bytes.size()));
    CHECK_FALSE(ReadShaderConstantTableIW5Xenon(nullptr, 0u));
}

TEST_CASE("ShaderConstantTableIW5Xenon: Rejects a table whose names lie outside it", "[iw5xenon][techset]")
{
    auto bytes = GivenCachedPart();
    PutU32(bytes, 16u + 0x1Cu, 0x400u);

    CHECK_FALSE(ReadShaderConstantTableIW5Xenon(bytes.data(), bytes.size()));
}
