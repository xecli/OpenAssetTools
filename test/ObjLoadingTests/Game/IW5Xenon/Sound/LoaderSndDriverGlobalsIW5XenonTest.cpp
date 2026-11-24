#include "Game/IW5Xenon/Sound/LoaderSndDriverGlobalsIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <bit>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <string>

using namespace IW5Xenon;

TEST_CASE("LoaderSndDriverGlobalsIW5Xenon: Loads the sound driver globals block as stored", "[iw5xenon][sound][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    std::string block(0x548u, '\0');
    block[0] = '\x12';
    block[0x547] = '\x34';

    MockSearchPath searchPath;
    searchPath.AddFileData("snddriverglobals/singleton.bin", block);
    searchPath.AddFileData("snddriverglobals/short.bin", std::string(0x100u, '\0'));

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = snd_driver_globals::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    REQUIRE(loader->CreateAsset("singleton", context).HasBeenSuccessful());
    const auto* globals = static_cast<const SndDriverGlobals*>(zone.m_pools.GetAsset(ASSET_TYPE_SNDDRIVER_GLOBALS, "singleton")->m_ptr);
    REQUIRE(globals->reverbSettings);
    CHECK(std::string(globals->name) == "singleton");
    // The first byte is the high byte of the first preset flag, the last one the low byte of the last room size.
    CHECK(static_cast<std::uint32_t>(globals->reverbSettings[0].presetOverridden) == 0x12000000u);
    CHECK((std::bit_cast<std::uint32_t>(globals->reverbSettings[SND_DRIVER_GLOBALS_REVERB_SETTINGS_COUNT - 1u].reverbSettings.RoomSize)) == 0x34u);

    // A block of another size is refused, a missing file left to other creators.
    CHECK_FALSE(loader->CreateAsset("short", context).HasBeenSuccessful());
    CHECK_FALSE(loader->CreateAsset("missing", context).HasTakenAction());
}
