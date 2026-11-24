#include "XAnimPackedQuatIW5Xenon.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <numeric>
#include <vector>

namespace
{
    constexpr auto MANTISSA_THREE = 0x40400000u; // 3.0f: field values are added to its mantissa

    // Scales the game applies to the fields once 3.0f is subtracted again.
    constexpr auto SIMPLE_SCALE_BITS = 0x44000400u;    // 14-bit fields
    constexpr auto QUAT32_X_SCALE_BITS = 0x46808081u;  // 9-bit field
    constexpr auto QUAT32_YZ_SCALE_BITS = 0x46004020u; // 10-bit fields
    constexpr auto QUAT48_SCALE = 256.015625f;         // 15-bit fields

    float FloatFromBits(const std::uint32_t bits)
    {
        return std::bit_cast<float>(bits);
    }

    // A signed field as the game unpacks it: added to the mantissa of 3.0f, 3.0f subtracted again and scaled.
    float UnpackField(const std::uint32_t value, const unsigned bits, const float scale)
    {
        const auto mask = (1u << bits) - 1u;
        const auto field = value & mask;
        const auto signedField = static_cast<std::int32_t>(field) - static_cast<std::int32_t>((field << 1u) & (1u << bits));
        return (FloatFromBits(static_cast<std::uint32_t>(static_cast<std::int32_t>(MANTISSA_THREE) + signedField)) - 3.0f) * scale;
    }

    // The ratio one unit of a field stands for.
    double FieldUnit(const float scale)
    {
        return static_cast<double>(scale) / 4194304.0; // the mantissa unit of 3.0f is 2^-22
    }

    std::array<float, 4> Normalised(const std::array<float, 4>& values, const float sign)
    {
        const auto length = std::sqrt(values[0] * values[0] + values[1] * values[1] + values[2] * values[2] + values[3] * values[3]);
        return {sign * values[0] / length, sign * values[1] / length, sign * values[2] / length, sign * values[3] / length};
    }

    // The dropped component (1 before normalising) sits in the last lane; the rotation bits rotate the lanes.
    std::array<float, 4> Rotated(const std::array<float, 4>& lanes, const unsigned rotation)
    {
        return {lanes[rotation & 3u], lanes[(rotation + 1u) & 3u], lanes[(rotation + 2u) & 3u], lanes[(rotation + 3u) & 3u]};
    }

    bool SameSign(const std::int16_t a, const std::int16_t b)
    {
        return a == 0 || b == 0 || (a < 0) == (b < 0);
    }

    bool FieldFits(const long value, const unsigned bits)
    {
        const auto limit = 1l << (bits - 1u);
        return value >= -limit && value < limit;
    }

    // Field offsets around an estimate, nearest first.
    const std::vector<std::array<int, 3>>& Offsets(const int radius)
    {
        static std::vector<std::array<int, 3>> offsets[3];
        auto& result = offsets[radius];
        if (result.empty())
        {
            for (auto a = -radius; a <= radius; a++)
                for (auto b = -radius; b <= radius; b++)
                    for (auto c = -radius; c <= radius; c++)
                        result.push_back({a, b, c});
            std::ranges::stable_sort(result,
                                     [](const std::array<int, 3>& lhs, const std::array<int, 3>& rhs)
                                     {
                                         return std::abs(lhs[0]) + std::abs(lhs[1]) + std::abs(lhs[2]) < std::abs(rhs[0]) + std::abs(rhs[1]) + std::abs(rhs[2]);
                                     });
        }
        return result;
    }

    // Components by magnitude, largest first: the candidates for the dropped component.
    std::array<unsigned, 4> DroppedOrder(const IW5Xenon::xanim_quat::Quat4& wanted)
    {
        std::array<unsigned, 4> order{0u, 1u, 2u, 3u};
        std::ranges::stable_sort(order,
                                 [&wanted](const unsigned lhs, const unsigned rhs)
                                 {
                                     return std::abs(static_cast<int>(wanted[lhs])) > std::abs(static_cast<int>(wanted[rhs]));
                                 });
        return order;
    }

    struct FullLayout
    {
        std::array<unsigned, 3> bits;
        std::array<double, 3> units;
    };

    // Searches the fields of a full quaternion: build makes the word from the fields, the rotation and the sign.
    template<typename Word, typename Build, typename Decode>
    std::optional<Word> SearchFullAround(
        const IW5Xenon::xanim_quat::Quat4& wanted, const FullLayout& layout, const int radius, const bool widenLast, Build build, Decode decode)
    {
        for (const auto dropped : DroppedOrder(wanted))
        {
            if (wanted[dropped] == 0)
                break;

            std::array<double, 3> estimate{};
            auto fits = true;
            for (auto lane = 0u; lane < 3u; lane++)
            {
                const auto ratio = static_cast<double>(wanted[(dropped + 1u + lane) & 3u]) / static_cast<double>(wanted[dropped]);
                if (std::abs(ratio) > 1.01)
                    fits = false;
                estimate[lane] = ratio / layout.units[lane];
            }
            if (!fits)
                continue;

            const auto rotation = (3u - dropped) & 3u;
            const auto sign = wanted[dropped] < 0;
            const auto tryOffset = [&](const std::array<int, 3>& offset) -> std::optional<Word>
            {
                std::array<long, 3> fields{};
                for (auto lane = 0u; lane < 3u; lane++)
                {
                    fields[lane] = std::lround(estimate[lane]) + offset[lane];
                    if (!FieldFits(fields[lane], layout.bits[lane]))
                        return std::nullopt;
                }
                const auto word = build(fields, rotation, sign);
                if (IW5Xenon::xanim_quat::Matches(decode(word), wanted))
                    return word;
                return std::nullopt;
            };

            if (!widenLast)
            {
                for (const auto& offset : Offsets(radius))
                {
                    if (auto word = tryOffset(offset))
                        return word;
                }
                continue;
            }

            if (dropped == 3u)
                continue;
            const auto lastLane = (2u - dropped) & 3u;
            auto spread = 0.0;
            for (auto i = 0u; i < 3u; i++)
                spread += std::abs(static_cast<double>(wanted[i])) * 0.5;
            spread /= std::max(std::abs(static_cast<double>(wanted[3])), 1.0);
            const auto reach =
                static_cast<int>(std::min(std::ceil(spread / std::abs(static_cast<double>(wanted[dropped])) / layout.units[lastLane]), 4096.0)) + 1;
            for (auto distance = radius + 1; distance <= reach; distance++)
            {
                for (const auto step : {-distance, distance})
                {
                    for (const auto& offset : Offsets(radius))
                    {
                        if (offset[lastLane] != 0)
                            continue;
                        auto widened = offset;
                        widened[lastLane] = step;
                        if (auto word = tryOffset(widened))
                            return word;
                    }
                }
            }
        }

        return std::nullopt;
    }

    // When the fields around the estimate give no word, the field of the last component is searched further: that
    // component only has to keep its sign, and the compiled files rebuild it from the others, so rounding of those moves
    // a small rebuilt component by about (|a| + |b| + |c|) / 2 / |last| steps of 16 bits.
    template<typename Word, typename Build, typename Decode>
    std::optional<Word> SearchFull(const IW5Xenon::xanim_quat::Quat4& wanted, const FullLayout& layout, const int radius, Build build, Decode decode)
    {
        if (auto word = SearchFullAround<Word>(wanted, layout, radius, false, build, decode))
            return word;
        return SearchFullAround<Word>(wanted, layout, radius, true, build, decode);
    }

    const FullLayout& Quat32Layout()
    {
        static const FullLayout layout{
            .bits = {9u,                                            10u, 10u},
            .units = {FieldUnit(FloatFromBits(QUAT32_X_SCALE_BITS)),
                     FieldUnit(FloatFromBits(QUAT32_YZ_SCALE_BITS)),
                     FieldUnit(FloatFromBits(QUAT32_YZ_SCALE_BITS))         },
        };
        return layout;
    }

    const FullLayout& Quat48Layout()
    {
        static const FullLayout layout{
            .bits = {15u,                     15u,                     15u                    },
            .units = {FieldUnit(QUAT48_SCALE), FieldUnit(QUAT48_SCALE), FieldUnit(QUAT48_SCALE)},
        };
        return layout;
    }

    std::uint32_t BuildQuat32(const std::array<long, 3>& fields, const unsigned rotation, const bool sign)
    {
        return (static_cast<std::uint32_t>(fields[0]) & 0x1FFu) | (static_cast<std::uint32_t>(fields[1]) & 0x3FFu) << 9u
               | (static_cast<std::uint32_t>(fields[2]) & 0x3FFu) << 19u | rotation << 29u | (sign ? 0x80000000u : 0u);
    }

    IW5Xenon::xanim_quat::Quat48 BuildQuat48(const std::array<long, 3>& fields, const unsigned rotation, const bool sign)
    {
        const auto value = (static_cast<std::uint64_t>(fields[0]) & 0x7FFFu) | (static_cast<std::uint64_t>(fields[1]) & 0x7FFFu) << 15u
                           | (static_cast<std::uint64_t>(fields[2]) & 0x7FFFu) << 30u | static_cast<std::uint64_t>(rotation) << 45u
                           | (sign ? 1ull << 47u : 0ull);
        return {static_cast<std::uint16_t>(value >> 32u), static_cast<std::uint16_t>(value >> 16u), static_cast<std::uint16_t>(value)};
    }
} // namespace

namespace IW5Xenon::xanim_quat
{
    // Rotation about z (g_unpack*SimpleQuat). Returns (z, w).
    std::array<float, 2> UnpackSimpleQuat(const std::uint16_t word)
    {
        const auto z = UnpackField(word, 14u, FloatFromBits(SIMPLE_SCALE_BITS));
        const auto lanes = Normalised({0.0f, 0.0f, z, 1.0f}, (word & 0x8000u) ? -1.0f : 1.0f);
        if (word & 0x4000u)
            return {lanes[3], lanes[2]};
        return {lanes[2], lanes[3]};
    }

    // Full rotation in 32 bits (g_unpack*Quat).
    std::array<float, 4> UnpackQuat32(const std::uint32_t word)
    {
        const auto x = UnpackField(word, 9u, FloatFromBits(QUAT32_X_SCALE_BITS));
        const auto y = UnpackField(word >> 9u, 10u, FloatFromBits(QUAT32_YZ_SCALE_BITS));
        const auto z = UnpackField(word >> 19u, 10u, FloatFromBits(QUAT32_YZ_SCALE_BITS));
        return Rotated(Normalised({x, y, z, 1.0f}, (word & 0x80000000u) ? -1.0f : 1.0f), (word >> 29u) & 3u);
    }

    // Full rotation in 48 bits.
    std::array<float, 4> UnpackQuat48(const Quat48& words)
    {
        const auto value = static_cast<std::uint64_t>(words[0]) << 32u | static_cast<std::uint64_t>(words[1]) << 16u | words[2];
        const auto a = UnpackField(static_cast<std::uint32_t>(value), 15u, QUAT48_SCALE);
        const auto b = UnpackField(static_cast<std::uint32_t>(value >> 15u), 15u, QUAT48_SCALE);
        const auto c = UnpackField(static_cast<std::uint32_t>(value >> 30u), 15u, QUAT48_SCALE);
        return Rotated(Normalised({a, b, c, 1.0f}, (value >> 47u) & 1u ? -1.0f : 1.0f), static_cast<unsigned>(value >> 45u) & 3u);
    }

    std::int16_t ToShort(const float value)
    {
        return static_cast<std::int16_t>(std::lround(std::clamp(value, -1.0f, 1.0f) * 32767.0f));
    }

    Quat2 DecodeSimpleQuat(const std::uint16_t word)
    {
        const auto zw = UnpackSimpleQuat(word);
        return {ToShort(zw[0]), ToShort(zw[1])};
    }

    Quat4 DecodeQuat32(const std::uint32_t word)
    {
        const auto quat = UnpackQuat32(word);
        return {ToShort(quat[0]), ToShort(quat[1]), ToShort(quat[2]), ToShort(quat[3])};
    }

    Quat4 DecodeQuat48(const Quat48& words)
    {
        const auto quat = UnpackQuat48(words);
        return {ToShort(quat[0]), ToShort(quat[1]), ToShort(quat[2]), ToShort(quat[3])};
    }

    bool Matches(const Quat2& decoded, const Quat2& wanted)
    {
        return decoded[0] == wanted[0] && SameSign(decoded[1], wanted[1]);
    }

    bool Matches(const Quat4& decoded, const Quat4& wanted)
    {
        return decoded[0] == wanted[0] && decoded[1] == wanted[1] && decoded[2] == wanted[2] && SameSign(decoded[3], wanted[3]);
    }

    std::optional<std::uint16_t> EncodeSimpleQuat(const Quat2& wanted)
    {
        const auto unit = FieldUnit(FloatFromBits(SIMPLE_SCALE_BITS));
        // Dropped w (bit 14 clear) or dropped z (bit 14 set), the larger one first.
        const auto swapFirst = std::abs(static_cast<int>(wanted[0])) > std::abs(static_cast<int>(wanted[1]));
        for (const auto swap : {swapFirst, !swapFirst})
        {
            const auto dropped = swap ? wanted[0] : wanted[1];
            const auto other = swap ? wanted[1] : wanted[0];
            if (dropped == 0)
                continue;
            const auto ratio = static_cast<double>(other) / static_cast<double>(dropped);
            if (std::abs(ratio) > 1.01)
                continue;
            const auto estimate = std::lround(ratio / unit);
            for (const auto offset : {0, -1, 1, -2, 2})
            {
                const auto field = estimate + offset;
                if (!FieldFits(field, 14u))
                    continue;
                const auto word =
                    static_cast<std::uint16_t>((static_cast<std::uint32_t>(field) & 0x3FFFu) | (swap ? 0x4000u : 0u) | (dropped < 0 ? 0x8000u : 0u));
                if (Matches(DecodeSimpleQuat(word), wanted))
                    return word;
            }
        }

        return std::nullopt;
    }

    std::optional<std::uint32_t> EncodeQuat32(const Quat4& wanted)
    {
        return SearchFull<std::uint32_t>(wanted, Quat32Layout(), 1, BuildQuat32, DecodeQuat32);
    }

    std::optional<Quat48> EncodeQuat48(const Quat4& wanted)
    {
        return SearchFull<Quat48>(wanted, Quat48Layout(), 2, BuildQuat48, DecodeQuat48);
    }

    std::uint16_t EncodeSimpleQuatNearest(const Quat2& wanted)
    {
        const auto swap = std::abs(static_cast<int>(wanted[0])) > std::abs(static_cast<int>(wanted[1]));
        const auto dropped = swap ? wanted[0] : wanted[1];
        const auto other = swap ? wanted[1] : wanted[0];
        if (dropped == 0)
            return 0u;
        const auto field =
            std::clamp(std::lround(static_cast<double>(other) / static_cast<double>(dropped) / FieldUnit(FloatFromBits(SIMPLE_SCALE_BITS))), -8191l, 8191l);
        return static_cast<std::uint16_t>((static_cast<std::uint32_t>(field) & 0x3FFFu) | (swap ? 0x4000u : 0u) | (dropped < 0 ? 0x8000u : 0u));
    }

    Quat48 EncodeQuat48Nearest(const Quat4& wanted)
    {
        const auto dropped = DroppedOrder(wanted)[0];
        if (wanted[dropped] == 0)
            return BuildQuat48({0, 0, 0}, 0u, false);

        const auto& layout = Quat48Layout();
        std::array<long, 3> fields{};
        for (auto lane = 0u; lane < 3u; lane++)
        {
            const auto ratio = static_cast<double>(wanted[(dropped + 1u + lane) & 3u]) / static_cast<double>(wanted[dropped]);
            const auto limit = (1l << (layout.bits[lane] - 1u)) - 1l;
            fields[lane] = std::clamp(std::lround(ratio / layout.units[lane]), -limit, limit);
        }
        return BuildQuat48(fields, (3u - dropped) & 3u, wanted[dropped] < 0);
    }
} // namespace IW5Xenon::xanim_quat
