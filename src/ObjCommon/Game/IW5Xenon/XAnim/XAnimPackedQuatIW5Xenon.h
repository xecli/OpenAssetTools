#pragma once

#include <array>
#include <cstdint>
#include <optional>

// Packed quaternions of the IW5 Xbox 360 flat animation data (xanim_calc.cpp of the console build).
// The packed forms keep three components of a quaternion divided by the dropped one, which is 1 before
// normalising; two bits say where the dropped component goes and one bit gives its sign:
//   16 bit, rotation about z: a 14-bit ratio in bits 0-13, bit 14 swaps z and w, bit 15 is the sign;
//   32 bit: 9, 10 and 10-bit ratios in bits 0-8, 9-18 and 19-28, rotation in bits 29-30, sign in bit 31;
//   48 bit (three 16-bit words, the first one highest): three 15-bit ratios in bits 0-14, 15-29 and 30-44,
//   rotation in bits 45-46, sign in bit 47.
// Decoding unpacks the way the game does and rounds the components to the 16-bit form of the IW5 PC data.
// Encoding searches the packed word whose decoding gives the wanted 16-bit components: the first three
// components (the half form: the first one) exactly and the last one with the same sign. The last
// component is the one the compiled animation files leave out and rebuild from the others.
namespace IW5Xenon::xanim_quat
{
    using Quat2 = std::array<std::int16_t, 2>;
    using Quat4 = std::array<std::int16_t, 4>;
    using Quat48 = std::array<std::uint16_t, 3>;

    [[nodiscard]] std::array<float, 2> UnpackSimpleQuat(std::uint16_t word);
    [[nodiscard]] std::array<float, 4> UnpackQuat32(std::uint32_t word);
    [[nodiscard]] std::array<float, 4> UnpackQuat48(const Quat48& words);

    [[nodiscard]] std::int16_t ToShort(float value);

    [[nodiscard]] Quat2 DecodeSimpleQuat(std::uint16_t word);
    [[nodiscard]] Quat4 DecodeQuat32(std::uint32_t word);
    [[nodiscard]] Quat4 DecodeQuat48(const Quat48& words);

    [[nodiscard]] bool Matches(const Quat2& decoded, const Quat2& wanted);
    [[nodiscard]] bool Matches(const Quat4& decoded, const Quat4& wanted);

    [[nodiscard]] std::optional<std::uint16_t> EncodeSimpleQuat(const Quat2& wanted);
    [[nodiscard]] std::optional<std::uint32_t> EncodeQuat32(const Quat4& wanted);
    [[nodiscard]] std::optional<Quat48> EncodeQuat48(const Quat4& wanted);

    // The closest encodings by value, for components no packed word decodes to exactly.
    [[nodiscard]] std::uint16_t EncodeSimpleQuatNearest(const Quat2& wanted);
    [[nodiscard]] Quat48 EncodeQuat48Nearest(const Quat4& wanted);
} // namespace IW5Xenon::xanim_quat
