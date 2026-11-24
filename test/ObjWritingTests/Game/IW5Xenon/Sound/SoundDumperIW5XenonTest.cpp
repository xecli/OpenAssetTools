#include "Game/IW5Xenon/Sound/SoundDumperIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace
{
    SoundFile* StreamFile(Zone& zone, const std::uint32_t pack, const std::uint32_t start)
    {
        auto* file = zone.Memory().Alloc<SoundFile>();
        file->source.type = 2u;
        file->source.opaque01[0] = 1u;
        file->source.data04 = pack;
        file->source.data08 = start;
        file->source.data0C = 0x10u;
        return file;
    }

    SpeakerMap* NamedSpeakerMap(Zone& zone, const char* name)
    {
        auto* map = zone.Memory().Alloc<SpeakerMap>();
        map->name = name;
        map->channels[0].count = 1u;
        static std::uint8_t entry[8]{0x00, 0x01, 0x00, 0x00, 0x3F, 0x00, 0x00, 0x00};
        map->channels[0].entries = entry;
        return map;
    }

    std::vector<std::string> Lines(const std::string& text)
    {
        std::vector<std::string> lines;
        std::istringstream stream(text);
        for (std::string line; std::getline(stream, line);)
            lines.emplace_back(line.ends_with('\r') ? line.substr(0, line.size() - 1u) : line);
        return lines;
    }
} // namespace

TEST_CASE("AliasDumperIW5Xenon: Writes sound alias lists that link back", "[iw5xenon][sound][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

    // Three aliases: the first two keep one record of their stream file, the third an equal record of its own; the
    // fourth names its stream file.
    auto* shared = StreamFile(zone, 7u, 0x100u);
    auto* apart = StreamFile(zone, 7u, 0x100u);
    auto* named = zone.Memory().Alloc<SoundFile>();
    named->source.type = 2u;
    named->source.opaque01[0] = 0u; // a record whose "exists" byte is 0
    named->directory = "voiceovers";
    named->filename = "line";
    auto* speakers = NamedSpeakerMap(zone, "radio");

    auto* sound = zone.Memory().Alloc<Sound>();
    sound->name = "test_alias";
    sound->count = 4;
    sound->languageFlags = 0x20u;
    sound->aliases = zone.Memory().Alloc<SoundAlias>(4u);
    SoundFile* files[]{shared, shared, apart, named};
    for (auto i = 0u; i < 4u; i++)
    {
        sound->aliases[i].strings[0] = "test_alias";
        sound->aliases[i].files = files[i];
        sound->aliases[i].speakers = speakers;
        sound->aliases[i].opaque18[0x28u] = 3u;
    }
    zone.m_pools.AddAsset<AssetSound>(std::make_unique<XAssetInfo<Sound>>(ASSET_TYPE_SOUND, "test_alias", sound));

    sound::AliasDumperIW5Xenon dumper;
    dumper.Dump(context);

    const auto* table = mockOutput.GetMockedFile("soundaliases/test_alias.csv");
    REQUIRE(table);
    const auto lines = Lines(table->AsString());
    REQUIRE(lines.size() == 5u);
    CHECK(lines[0].ends_with(",speaker_map,file_group,file_exists"));
    CHECK(lines[1] == "test_alias,,,,,british,streamed:7:0x100:0x10,0,0,0,0,0,0,0,0,0,0x00000000,3,0,0,0,0,0,0,,0,0,0,radio,,");
    CHECK(lines[2] == lines[1]);
    CHECK(lines[3] == "test_alias,,,,,british,streamed:7:0x100:0x10,0,0,0,0,0,0,0,0,0,0x00000000,3,0,0,0,0,0,0,,0,0,0,radio,1,");
    CHECK(lines[4].starts_with("test_alias,,,,,british,stream:voiceovers/line,"));
    CHECK(lines[4].ends_with(",0"));

    const auto* map = mockOutput.GetMockedFile("soundaliases/speakermaps/radio.json");
    REQUIRE(map);
    const auto json = map->AsString();
    CHECK(json.find("\"_type\": \"speakerMap\"") != std::string::npos);
    CHECK(json.find("\"speaker\": 1") != std::string::npos);
    CHECK(json.find("\"level\": 0.5") != std::string::npos);
}

TEST_CASE("LoadedSoundDumperIW5Xenon: Writes the seek table and the record with the XMA data", "[iw5xenon][sound][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

    static std::uint8_t payload[4]{1, 2, 3, 4};
    static std::uint32_t words[2]{0x1u, 0x200u};
    auto* sound = zone.Memory().Alloc<LoadedSound>();
    sound->name = "test/loaded.wav";
    sound->payload = payload;
    sound->payloadSize = 4u;
    sound->opaque0C[0] = 0xFFu;
    sound->opaque5C[0] = 4u;
    sound->opaque5C[4] = 1u;
    sound->opaque5C[10] = 0xACu;
    sound->opaque5C[11] = 0x44u;
    sound->opaque5C[12] = 1u;
    sound->wordCount98 = 2u;
    sound->words9C = words;
    zone.m_pools.AddAsset<AssetLoadedSound>(std::make_unique<XAssetInfo<LoadedSound>>(ASSET_TYPE_LOADED_SOUND, "test/loaded.wav", sound));

    sound::LoadedSoundDumperIW5Xenon dumper;
    dumper.Dump(context);

    const auto* file = mockOutput.GetMockedFile("sound/test/loaded.xma");
    REQUIRE(file);
    const auto data = file->AsString();
    const auto seek = data.find("seek");
    REQUIRE(seek != std::string::npos);
    CHECK(data.substr(seek + 8u, 8u) == std::string("\0\0\0\x01\0\0\x02\0", 8u));
    const auto record = data.find("iw5r");
    REQUIRE(record != std::string::npos);
    CHECK(static_cast<std::uint8_t>(data[record + 8u]) == 0xFFu);
    CHECK(data[record + 8u + 76u] == 4);
    CHECK(data.substr(data.size() - 4u) == std::string("\x01\x02\x03\x04", 4u));
}

TEST_CASE("LoadedSoundDumperIW5Xenon: Writes a record with data and a non-XMA sample type as XMA, not as a WAVE file", "[iw5xenon][sound][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

    static std::uint8_t payload[4]{0x3F, 0x80, 0x00, 0x00}; // one float sample, 1.0
    auto* sound = zone.Memory().Alloc<LoadedSound>();
    sound->name = "test/pcm";
    sound->payload = payload;
    sound->payloadSize = 4u;
    sound->opaque5C[0] = 0u;
    sound->opaque5C[4] = 1u;
    sound->opaque5C[10] = 0x56u;
    sound->opaque5C[11] = 0x22u;
    zone.m_pools.AddAsset<AssetLoadedSound>(std::make_unique<XAssetInfo<LoadedSound>>(ASSET_TYPE_LOADED_SOUND, "test/pcm", sound));

    sound::LoadedSoundDumperIW5Xenon dumper;
    dumper.Dump(context);

    CHECK_FALSE(mockOutput.GetMockedFile("sound/test/pcm.wav"));
    const auto* file = mockOutput.GetMockedFile("sound/test/pcm.xma");
    REQUIRE(file);
    const auto data = file->AsString();
    CHECK(data.substr(20u, 2u) == std::string("\x66\x01", 2u)); // XMA2 format chunk
    CHECK(data.find("iw5r") != std::string::npos);
    CHECK(data.substr(data.size() - 4u) == std::string("\x3f\x80\x00\x00", 4u));
}
