#include "Game/IW5Xenon/XAnim/XAnimPackedQuatIW5Xenon.h"

#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <cstdint>

using namespace IW5Xenon::xanim_quat;

namespace
{
    // A small deterministic generator, so the tests walk many words without a fixed table.
    std::uint32_t Next(std::uint32_t& state)
    {
        state = state * 1664525u + 1013904223u;
        return state;
    }

    // Packed words that store the largest component as the dropped one, as the encoder writes them: every field
    // below one in magnitude.
    bool IsCanonical32(const std::uint32_t word)
    {
        const auto x = static_cast<int>(word & 0x1FFu);
        const auto y = static_cast<int>((word >> 9u) & 0x3FFu);
        const auto z = static_cast<int>((word >> 19u) & 0x3FFu);
        const auto magnitude = [](const int field, const int bits)
        {
            const auto value = field >= (1 << (bits - 1)) ? field - (1 << bits) : field;
            return value < 0 ? -value : value;
        };
        return magnitude(x, 9) < 255 && magnitude(y, 10) < 511 && magnitude(z, 10) < 511;
    }
} // namespace

TEST_CASE("XAnimPackedQuatIW5Xenon: Decodes the identity rotation", "[iw5xenon][xanim]")
{
    // No ratios, the dropped component in the last lane (w): (0, 0, 0, 1).
    CHECK(DecodeQuat32(0u) == Quat4{0, 0, 0, 32767});
    CHECK(DecodeQuat48({0u, 0u, 0u}) == Quat4{0, 0, 0, 32767});
    CHECK(DecodeSimpleQuat(0u) == Quat2{0, 32767});

    // The sign bit negates the rotation; the rotation bits move the dropped component.
    CHECK(DecodeQuat32(0x80000000u) == Quat4{0, 0, 0, -32767});
    CHECK(DecodeQuat32(3u << 29u) == Quat4{32767, 0, 0, 0});
    CHECK(DecodeSimpleQuat(0x4000u) == Quat2{32767, 0});
}

TEST_CASE("XAnimPackedQuatIW5Xenon: Encodes 32-bit words back from their decoding", "[iw5xenon][xanim]")
{
    std::uint32_t state = 1u;
    auto tested = 0u;
    while (tested < 2000u)
    {
        const auto word = Next(state);
        if (!IsCanonical32(word))
            continue;
        tested++;

        const auto decoded = DecodeQuat32(word);
        const auto encoded = EncodeQuat32(decoded);
        REQUIRE(encoded.has_value());
        CHECK(Matches(DecodeQuat32(*encoded), decoded));
        CHECK(*encoded == word);
    }
}

TEST_CASE("XAnimPackedQuatIW5Xenon: Encodes 48-bit words that decode to the same components", "[iw5xenon][xanim]")
{
    std::uint32_t state = 7u;
    for (auto i = 0u; i < 2000u; i++)
    {
        // Fields up to about 0.7 in magnitude keep the dropped component the largest one.
        const auto field = [&state]
        {
            return static_cast<std::uint64_t>(static_cast<std::int64_t>(Next(state) % 22000u) - 11000) & 0x7FFFu;
        };
        const auto value = field() | field() << 15u | field() << 30u | static_cast<std::uint64_t>(Next(state) & 7u) << 45u;
        const Quat48 words{static_cast<std::uint16_t>(value >> 32u), static_cast<std::uint16_t>(value >> 16u), static_cast<std::uint16_t>(value)};

        const auto decoded = DecodeQuat48(words);
        const auto encoded = EncodeQuat48(decoded);
        REQUIRE(encoded.has_value());
        CHECK(Matches(DecodeQuat48(*encoded), decoded));
    }
}

TEST_CASE("XAnimPackedQuatIW5Xenon: Encodes rotations about z back from their decoding", "[iw5xenon][xanim]")
{
    for (auto word = 0u; word < 0x10000u; word += 7u)
    {
        const auto field = static_cast<int>(word & 0x3FFFu);
        const auto ratio = field >= 0x2000 ? field - 0x4000 : field;
        if (ratio <= -8191 || ratio >= 8191)
            continue;

        const auto decoded = DecodeSimpleQuat(static_cast<std::uint16_t>(word));
        const auto encoded = EncodeSimpleQuat(decoded);
        REQUIRE(encoded.has_value());
        CHECK(Matches(DecodeSimpleQuat(*encoded), decoded));
    }
}

TEST_CASE("XAnimPackedQuatIW5Xenon: Matches the last component by sign only", "[iw5xenon][xanim]")
{
    // The compiled animation files rebuild the last component from the other three.
    CHECK(Matches(Quat4{100, -200, 300, 32700}, Quat4{100, -200, 300, 32699}));
    CHECK_FALSE(Matches(Quat4{100, -200, 300, 32700}, Quat4{100, -200, 300, -32699}));
    CHECK_FALSE(Matches(Quat4{100, -200, 301, 32700}, Quat4{100, -200, 300, 32700}));
    CHECK(Matches(Quat2{5000, 32000}, Quat2{5000, 31999}));
}

TEST_CASE("XAnimPackedQuatIW5Xenon: Gives no 32-bit word for components between its steps", "[iw5xenon][xanim]")
{
    // About 0.1 in x (a 15-bit field of 1647) is between two 9-bit steps (1/255), so only the 48-bit form holds it.
    const auto quat = DecodeQuat48({0u, 0u, 1647u});
    CHECK(quat[1] == 0);
    CHECK(quat[2] == 0);
    CHECK_FALSE(EncodeQuat32(quat).has_value());
    const auto words = EncodeQuat48(quat);
    REQUIRE(words.has_value());
    CHECK(Matches(DecodeQuat48(*words), quat));
}

// The compiled animation files keep three components and rebuild the last one (non-negative, after the quaternion is
// flipped to make it so) from the others; rounding moves a small rebuilt component by several steps of the 48-bit fields.
TEST_CASE("XAnimPackedQuatIW5Xenon: Encodes 48-bit words for components whose last one was rebuilt", "[iw5xenon][xanim]")
{
    std::uint32_t state = 11u;
    for (auto i = 0u; i < 20000u; i++)
    {
        const auto field = [&state]
        {
            return static_cast<std::uint64_t>(static_cast<std::int64_t>(Next(state) % 22000u) - 11000) & 0x7FFFu;
        };
        const auto value = field() | field() << 15u | field() << 30u | static_cast<std::uint64_t>(Next(state) & 7u) << 45u;
        const Quat48 words{static_cast<std::uint16_t>(value >> 32u), static_cast<std::uint16_t>(value >> 16u), static_cast<std::uint16_t>(value)};

        auto wanted = DecodeQuat48(words);
        if (wanted[3] < 0)
        {
            for (auto& component : wanted)
                component = static_cast<std::int16_t>(-component);
        }
        const auto rest = 0x3FFF0001 - (wanted[0] * wanted[0] + wanted[1] * wanted[1] + wanted[2] * wanted[2]);
        wanted[3] = static_cast<std::int16_t>(rest <= 0 ? 0 : static_cast<std::int32_t>(std::floor(std::sqrt(static_cast<float>(rest)) + 0.5f)));

        CAPTURE(i, wanted[0], wanted[1], wanted[2], wanted[3]);
        const auto encoded = EncodeQuat48(wanted);
        REQUIRE(encoded.has_value());
        CHECK(Matches(DecodeQuat48(*encoded), wanted));
    }
}
