#include "Game/IW5Xenon/Sound/LoaderSoundCurveIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <array>
#include <bit>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <string>

using namespace IW5Xenon;

namespace
{
    // The 132 bytes the fastfile stores after the name: knot count, two bytes of padding and the knots, big-endian.
    std::array<std::uint8_t, 132> StoredValues(const SoundCurve& curve)
    {
        std::array<std::uint8_t, 132> out{};
        const auto put32 = [&out](const size_t offset, const std::uint32_t value)
        {
            for (auto i = 0u; i < 4u; i++)
                out[offset + i] = static_cast<std::uint8_t>(value >> (24u - 8u * i));
        };
        out[0] = static_cast<std::uint8_t>(curve.knotCount >> 8u);
        out[1] = static_cast<std::uint8_t>(curve.knotCount);
        out[2] = curve.pad06[0];
        out[3] = curve.pad06[1];
        for (auto i = 0u; i < SOUND_CURVE_MAX_KNOTS; i++)
        {
            put32(4u + i * 8u, std::bit_cast<std::uint32_t>(curve.knots[i][0]));
            put32(8u + i * 8u, std::bit_cast<std::uint32_t>(curve.knots[i][1]));
        }
        return out;
    }
} // namespace

TEST_CASE("LoaderSoundCurveIW5Xenon: Writes the knots big-endian", "[iw5xenon][soundcurve][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("soundaliases/test_curve.vfcurve", "SNDCURVE\n\n2\n0.0000 1.0000\n1.0000 0.5000");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = sound_curve::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    REQUIRE(loader->CreateAsset("test_curve", context).HasBeenSuccessful());

    const auto* info = zone.m_pools.GetAsset(ASSET_TYPE_SOUND_CURVE, "test_curve");
    REQUIRE(info);
    const auto* curve = static_cast<const SoundCurve*>(info->m_ptr);
    CHECK(std::string(curve->name) == "test_curve");

    // Knot count 2, two bytes of padding, then (0, 1) and (1, 0.5) as big-endian floats; unused knots stay zero.
    constexpr std::uint8_t EXPECTED[]{0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3F, 0x80, 0x00, 0x00,
                                      0x3F, 0x80, 0x00, 0x00, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    const auto stored = StoredValues(*curve);
    for (auto i = 0u; i < sizeof(EXPECTED); i++)
        CHECK(stored[i] == EXPECTED[i]);
    for (auto i = static_cast<unsigned>(sizeof(EXPECTED)); i < stored.size(); i++)
        CHECK(stored[i] == 0u);
}

TEST_CASE("LoaderSoundCurveIW5Xenon: Rejects more than sixteen knots", "[iw5xenon][soundcurve][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    std::string data = "SNDCURVE\n\n17";
    for (auto i = 0; i < 17; i++)
        data += "\n0.0000 0.0000";
    MockSearchPath searchPath;
    searchPath.AddFileData("soundaliases/test_curve.vfcurve", data);

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = sound_curve::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    CHECK(loader->CreateAsset("test_curve", context).HasFailed());
}
