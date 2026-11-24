/*
This makes sure that a dumped IW5 Xbox 360 sound curve links back to the stored curve byte for byte.

- A curve of knots that are not short decimals (as the game's curves are)
- The dumper writes the curve file and the loader reads it back
- The loaded body equals the stored one
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Sound/LoaderSoundCurveIW5Xenon.h"
#include "Game/IW5Xenon/Sound/SndCurveDumperIW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"
#include "Sound/SoundCurveCommon.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <memory>

using namespace IW5Xenon;

namespace
{
    TEST_CASE("IW5 Xenon sound curves link back from their dumped files exactly", "[iw5][xbox][system]")
    {
        Zone zone("SoundCurveRoundTripIW5Xenon", 0, GameId::IW5XENON, GamePlatform::XBOX);
        zone.Register();

        constexpr float knots[][2]{
            {0.0f,  1.0f        },
            {0.1f,  0.63096440f },
            {0.35f, 0.012345679f},
            {1.0f,  0.001953125f},
        };
        auto* curve = zone.Memory().Alloc<SoundCurve>();
        curve->name = "round_trip_curve";
        curve->knotCount = static_cast<std::uint16_t>(std::size(knots));
        for (auto i = 0u; i < std::size(knots); i++)
        {
            curve->knots[i][0] = knots[i][0];
            curve->knots[i][1] = knots[i][1];
        }
        zone.m_pools.AddAsset<AssetSoundCurve>(std::make_unique<XAssetInfo<SoundCurve>>(ASSET_TYPE_SOUND_CURVE, curve->name, curve));

        MockSearchPath objPath;
        MockOutputPath output;
        AssetDumpingContext dumping(zone, "", output, objPath, std::nullopt);
        sound_curve::DumperIW5Xenon().Dump(dumping);
        const auto fileName = sound_curve::GetFileNameForAssetName("round_trip_curve");
        const auto* file = output.GetMockedFile(fileName);
        REQUIRE(file);

        Zone linked("SoundCurveRoundTripIW5XenonLinked", 0, GameId::IW5XENON, GamePlatform::XBOX);
        MockSearchPath searchPath;
        searchPath.AddFileData(fileName, file->AsString());
        AssetCreatorCollection creators(linked);
        IgnoredAssetLookup ignored;
        AssetCreationContext context(linked, &creators, &ignored);
        const auto loader = sound_curve::CreateLoaderIW5Xenon(linked.Memory(), searchPath);
        REQUIRE(loader->CreateAsset("round_trip_curve", context).HasBeenSuccessful());

        const auto* loaded = linked.m_pools.GetAsset<AssetSoundCurve>("round_trip_curve");
        REQUIRE(loaded);
        CHECK((loaded->Asset()->knotCount == curve->knotCount && std::memcmp(loaded->Asset()->knots, curve->knots, sizeof(curve->knots)) == 0));
    }
} // namespace
