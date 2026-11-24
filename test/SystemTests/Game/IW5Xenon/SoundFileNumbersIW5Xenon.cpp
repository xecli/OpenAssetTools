/*
This makes sure that a sound's stream file given by number keeps its words.

- The sound `snd_numbered` has one alias whose file is a stream file given by number (not a loaded sound, a non-zero word
  at offset 4): its words at offsets 4, 8 and 12 are not pointers
- After the zone is loaded again, the file keeps the three words
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>

using namespace IW5Xenon;

namespace
{
    TEST_CASE("IW5 Xenon keeps the words of a stream file given by number", "[iw5][xbox][system]")
    {
        // Type 2, then the big-endian words 1, 0x1C5D2EE4 and 0xC0B8.
        constexpr std::uint8_t FILE_WORDS[16]{2u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0x1Cu, 0x5Du, 0x2Eu, 0xE4u, 0u, 0u, 0xC0u, 0xB8u};

        const std::string name = "SoundFileNumbersIW5Xenon";
        const auto zonePath = (oat::paths::GetTempDirectory(name) / (name + ".ff")).string();
        {
            Zone zone(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            auto* sound = zone.Memory().Alloc<Sound>();
            sound->name = "snd_numbered";
            sound->count = 1;
            sound->languageFlags = 1u;
            sound->aliases = zone.Memory().Alloc<SoundAlias>();
            sound->aliases->strings[0] = "snd_numbered";
            sound->aliases->files = zone.Memory().Alloc<SoundFile>();
            std::memcpy(&sound->aliases->files->source, FILE_WORDS, sizeof(FILE_WORDS));
            zone.m_pools.AddAsset<AssetSound>(std::make_unique<XAssetInfo<Sound>>(ASSET_TYPE_SOUND, sound->name, sound));

            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }

        const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        const auto* info = (*loaded)->m_pools.GetAsset<AssetSound>("snd_numbered");
        REQUIRE(info);
        const auto* sound = info->Asset();
        REQUIRE(sound->count == 1);
        REQUIRE(sound->aliases->files);
        CHECK(std::memcmp(&sound->aliases->files->source, FILE_WORDS, sizeof(FILE_WORDS)) == 0);
    }
} // namespace
