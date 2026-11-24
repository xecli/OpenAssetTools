#include "Game/IW5Xenon/PhysPreset/LoaderPhysPresetIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <limits>
#include <string>

using namespace IW5Xenon;
using namespace Catch;

TEST_CASE("LoaderPhysPresetIW5Xenon: Loads a raw phys preset", "[iw5xenon][physpreset][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("physic/test_phys_preset",
                           R"(PHYSIC\mass\1.25\bounce\0.25\friction\0.5\isFrictionInfinity\1)"
                           R"(\bulletForceScale\0.5\explosiveForceScale\0.75\sndAliasPrefix\physics_metal)"
                           R"(\piecesSpreadFraction\0.125\piecesUpwardVelocity\64\minMomentum\1.0\maxMomentum\2.0)"
                           R"(\minPitch\3.0\maxPitch\4.0\volumeType\linear\pitchType\quadratic)"
                           R"(\tempDefaultToCylinder\1\perSurfaceSndAlias\1)");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = phys_preset::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    REQUIRE(loader->CreateAsset("test_phys_preset", context).HasBeenSuccessful());

    const auto* info = zone.m_pools.GetAsset(ASSET_TYPE_PHYSPRESET, "test_phys_preset");
    REQUIRE(info);
    const auto* physPreset = static_cast<const IW5::PhysPreset*>(info->m_ptr);
    CHECK(std::string(physPreset->name) == "test_phys_preset");
    CHECK(physPreset->mass == Approx(1.25f));
    CHECK(physPreset->bounce == Approx(0.25f));
    CHECK(physPreset->friction == Approx(std::numeric_limits<float>::max()));
    CHECK(std::string(physPreset->sndAliasPrefix) == "physics_metal");
    CHECK(physPreset->piecesUpwardVelocity == Approx(64.0f));
    CHECK(physPreset->volumeType == IW5::PHYSPRESET_SCALING_LINEAR);
    CHECK(physPreset->pitchType == IW5::PHYSPRESET_SCALING_QUADRATIC);
    CHECK(physPreset->tempDefaultToCylinder);
    CHECK(physPreset->perSurfaceSndAlias);
}
