#include "Game/IW5Xenon/Sound/LoaderSoundIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Sound/LoaderLoadedSoundIW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace
{
    const std::string HEADER = "name,subtitle,secondary,chain,mixer_group,language_variant,file,sequence,vol_min,vol_max,vol_mod,pitch_min,pitch_max,"
                               "dist_min,dist_max,velocity_min,flags,master_priority,master_percentage,slave_percentage,probability,lfe_percentage,"
                               "center_percentage,start_delay,volume_falloff_curve,envelop_min,envelop_max,envelop_percentage,speaker_map,file_group\n";

    std::uint32_t Be32(const std::uint8_t* p)
    {
        return (static_cast<std::uint32_t>(p[0]) << 24u) | (static_cast<std::uint32_t>(p[1]) << 16u) | (static_cast<std::uint32_t>(p[2]) << 8u) | p[3];
    }

    const Sound* Load(Zone& zone, MockSearchPath& searchPath, const std::string& name)
    {
        AssetCreatorCollection creators(zone);
        IgnoredAssetLookup ignored;
        AssetCreationContext context(zone, &creators, &ignored);
        const auto loader = sound::CreateAliasLoaderIW5Xenon(zone.Memory(), searchPath, zone);
        if (!loader->CreateAsset(name, context).HasBeenSuccessful())
            return nullptr;
        return static_cast<const Sound*>(zone.m_pools.GetAsset(ASSET_TYPE_SOUND, name)->m_ptr);
    }
} // namespace

TEST_CASE("LoaderSoundIW5Xenon: Creates aliases with their stream files, fields and speaker maps", "[iw5xenon][sound][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("soundaliases/test_alias.csv",
                           HEADER
                               + "test_alias,SUB,,,mission,british,streamed:7:0x100:0x10,2,0.5,0.75,3,1,1,50,3200,0,0x00006100,4,0,1,1,0,0.1,0,,0,0,0,radio,\n"
                               + "test_alias,,,,,british,streamed:7:0x100:0x10,0,1,1,0,1,1,0,0,0,0,0,0,0,0,0,0,0,,0,0,0,radio,\n"
                               + "test_alias,,,,,british,streamed:7:0x100:0x10,0,1,1,0,1,1,0,0,0,0,0,0,0,0,0,0,0,,0,0,0,,1\n"
                               + "test_alias,,,,,british,stream:voiceovers/line,0,1,1,0,1,1,0,0,0,0,0,0,0,0,0,0,0,,0,0,0,,\n");
    searchPath.AddFileData(
        "soundaliases/speakermaps/radio.json",
        R"({"_type": "speakerMap", "_game": "iw5xenon", "_version": 1, "channelMaps": [[{"input": 0, "speaker": 1, "level": 0.5}], [], [], []]})");

    const auto* sound = Load(zone, searchPath, "test_alias");
    REQUIRE(sound);
    CHECK(sound->languageFlags == 0x20u);
    REQUIRE(sound->count == 4);

    const auto& first = sound->aliases[0];
    CHECK(std::string(first.strings[0]) == "test_alias");
    CHECK(std::string(first.strings[1]) == "SUB");
    CHECK(first.strings[2] == nullptr);
    CHECK(std::string(first.strings[4]) == "mission");
    CHECK(Be32(first.opaque18 + 0x00u) == 2u);
    CHECK(Be32(first.opaque18 + 0x04u) == 0x3F000000u);
    CHECK(Be32(first.opaque18 + 0x0Cu) == 3u);
    CHECK(Be32(first.opaque18 + 0x24u) == 0x6100u);
    CHECK(first.opaque18[0x28u] == 4u);
    CHECK(Be32(first.opaque18 + 0x3Cu) == 0x3DCCCCCDu);

    // Equal stream files keep one record unless the table puts them in another group.
    REQUIRE(first.files);
    CHECK(first.files->source.type == 2u);
    CHECK(first.files->source.opaque01[0] == 1u);
    CHECK(first.files->source.data04 == 7u);
    CHECK(first.files->source.data08 == 0x100u);
    CHECK(sound->aliases[1].files == first.files);
    CHECK(sound->aliases[2].files != first.files);
    CHECK(sound->aliases[2].files->source.data08 == 0x100u);
    CHECK(std::string(sound->aliases[3].files->directory) == "voiceovers");
    CHECK(std::string(sound->aliases[3].files->filename) == "line");
    CHECK(sound->aliases[3].files->source.data04 == 0u);

    // One record per speaker map; an alias without a name has the game's default map.
    CHECK(sound->aliases[1].speakers == first.speakers);
    CHECK(std::string(first.speakers->name) == "radio");
    CHECK(first.speakers->opaque00[0] == 0u);
    REQUIRE(first.speakers->channels[0].count == 1u);
    CHECK(first.speakers->channels[0].entries[1] == 1u);
    CHECK(Be32(first.speakers->channels[0].entries + 4u) == 0x3F000000u);
    const auto* standard = sound->aliases[2].speakers;
    CHECK(standard->opaque00[0] == 1u);
    CHECK(std::string(standard->name).empty());
    CHECK(standard->channels[0].count == 2u);
    CHECK(standard->channels[1].count == 6u);
    CHECK(standard->channels[2].count == 4u);
    CHECK(standard->channels[3].count == 12u);
}

TEST_CASE("LoaderSoundIW5Xenon: Gives each alias one file per language", "[iw5xenon][sound][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("soundaliases/test_alias.csv",
                           HEADER + "test_alias,,,,,english,streamed:1:0x10:0x10,0,1,1,0,1,1,0,0,0,0,0,0,0,0,0,0,0,,0,0,0,,\n"
                               + "test_alias,,,,,french,streamed:1:0x20:0x10,0,1,1,0,1,1,0,0,0,0,0,0,0,0,0,0,0,,0,0,0,,\n"
                               + "test_alias,,,,,english,streamed:1:0x30:0x10,0,1,1,0,1,1,0,0,0,0,0,0,0,0,0,0,0,,0,0,0,,\n"
                               + "test_alias,,,,,french,streamed:1:0x40:0x10,0,1,1,0,1,1,0,0,0,0,0,0,0,0,0,0,0,,0,0,0,,\n");

    const auto* sound = Load(zone, searchPath, "test_alias");
    REQUIRE(sound);
    CHECK(sound->languageFlags == 0x3u);
    REQUIRE(sound->count == 2);
    CHECK(sound->aliases[0].files[1].source.data08 == 0x20u);
    CHECK(sound->aliases[1].files[0].source.data08 == 0x30u);
}

TEST_CASE("LoaderSoundIW5Xenon: A missing speaker map fails the sound", "[iw5xenon][sound][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("soundaliases/test_alias.csv",
                           HEADER + "test_alias,,,,,english,streamed:1:0x10:0x10,0,1,1,0,1,1,0,0,0,0,0,0,0,0,0,0,0,,0,0,0,missing,\n");

    CHECK(Load(zone, searchPath, "test_alias") == nullptr);
}

namespace
{
    void PutLe(std::string& out, const std::uint32_t value, const unsigned bytes)
    {
        for (auto i = 0u; i < bytes; i++)
            out.push_back(static_cast<char>((value >> (8u * i)) & 0xFFu));
    }

    // An XMA2 RIFF WAVE file of one 2048-byte packet (one block), or of two packets with a frame running on from the first
    // when chained. An encoder file (no record chunk) has the seek table xma2encode writes: the samples encoded at the end
    // of each block.
    std::string XmaFile(const bool withRecord,
                        const std::uint8_t recordSampleType = 4u,
                        const bool withData = true,
                        const std::uint32_t bytesPerBlock = 2048u,
                        const bool chained = false)
    {
        std::string format;
        PutLe(format, 0x166u, 2u);
        PutLe(format, 1u, 2u);     // channels
        PutLe(format, 44100u, 4u); // sample rate
        PutLe(format, 0u, 4u);
        PutLe(format, 4u, 2u);
        PutLe(format, 16u, 2u);
        PutLe(format, 34u, 2u);
        PutLe(format, 1u, 2u); // streams
        PutLe(format, 4u, 4u);
        PutLe(format, 44100u, 4u); // samples encoded
        PutLe(format, bytesPerBlock, 4u);
        PutLe(format, 0u, 4u);
        PutLe(format, 44100u, 4u); // play length
        PutLe(format, 0u, 12u);
        PutLe(format, 0u, 0u);
        format.resize(52u, '\0');
        format[50] = chained ? '\x02' : '\x01'; // block count

        // One packet: frames start right after the header; a frame of 100 bits, one of 200 bits, then the end.
        std::string data(withData ? (chained ? 4096u : 2048u) : 0u, '\0');
        const auto putBits = [&data](const unsigned at, const unsigned value, const unsigned count)
        {
            for (auto i = 0u; i < count; i++)
            {
                if ((value >> (count - 1u - i)) & 1u)
                    data[(at + i) / 8u] = static_cast<char>(data[(at + i) / 8u] | (0x80u >> ((at + i) % 8u)));
            }
        };
        if (withData)
        {
            putBits(32u, 100u, 15u);
            putBits(132u, 200u, 15u);
            // The second packet's header: its first frame starts 40 bits in, so a frame ran on from the first packet.
            if (chained)
                putBits(2048u * 8u + 6u, 40u, 15u);
        }

        std::string body = "WAVEfmt ";
        PutLe(body, 52u, 4u);
        body += format;
        body += "seek";
        PutLe(body, 4u, 4u);
        body += withRecord ? std::string("\0\0\0\x01", 4u) : std::string("\0\0\xAC\x44", 4u);
        if (withRecord)
        {
            body += "iw5r";
            PutLe(body, 140u, 4u);
            std::string record(140u, '\0');
            record[0] = '\x12';
            record[76] = static_cast<char>(recordSampleType);
            record[137] = 0;
            body += record;
        }
        body += "data";
        PutLe(body, static_cast<std::uint32_t>(data.size()), 4u);
        body += data;
        std::string riff = "RIFF";
        PutLe(riff, static_cast<std::uint32_t>(body.size()), 4u);
        return riff + body;
    }

    // An XMA2 RIFF WAVE file without the record chunk: the given block layout over packets whose frames start right after
    // the header in the first packet, the given seek table and, when chained, a frame running on from each packet into the
    // next (every later packet's first frame starts 40 bits in).
    std::string XmaFileWithoutRecord(const std::uint32_t bytesPerBlock,
                                     const std::uint16_t blockCount,
                                     const unsigned packets,
                                     const std::vector<std::uint32_t>& seek,
                                     const bool chained)
    {
        std::string format;
        PutLe(format, 0x166u, 2u);
        PutLe(format, 1u, 2u);     // channels
        PutLe(format, 44100u, 4u); // sample rate
        PutLe(format, 0u, 4u);
        PutLe(format, 4u, 2u);
        PutLe(format, 16u, 2u);
        PutLe(format, 34u, 2u);
        PutLe(format, 1u, 2u); // streams
        PutLe(format, 4u, 4u);
        PutLe(format, 44100u, 4u); // samples encoded
        PutLe(format, bytesPerBlock, 4u);
        PutLe(format, 0u, 4u);
        PutLe(format, 44100u, 4u); // play length
        format.resize(50u, '\0');
        PutLe(format, blockCount, 2u);

        std::string data(packets * 2048u, '\0');
        const auto putBits = [&data](const unsigned at, const unsigned value, const unsigned count)
        {
            for (auto i = 0u; i < count; i++)
            {
                if ((value >> (count - 1u - i)) & 1u)
                    data[(at + i) / 8u] = static_cast<char>(data[(at + i) / 8u] | (0x80u >> ((at + i) % 8u)));
            }
        };
        if (packets)
        {
            putBits(32u, 100u, 15u);
            putBits(132u, 200u, 15u);
        }
        for (auto packet = 1u; chained && packet < packets; packet++)
            putBits(packet * 2048u * 8u + 6u, 40u, 15u);

        std::string body = "WAVEfmt ";
        PutLe(body, 52u, 4u);
        body += format;
        body += "seek";
        PutLe(body, static_cast<std::uint32_t>(seek.size() * 4u), 4u);
        for (const auto word : seek)
        {
            for (auto shift = 24; shift >= 0; shift -= 8)
                body.push_back(static_cast<char>((word >> shift) & 0xFFu));
        }
        body += "data";
        PutLe(body, static_cast<std::uint32_t>(data.size()), 4u);
        body += data;
        std::string riff = "RIFF";
        PutLe(riff, static_cast<std::uint32_t>(body.size()), 4u);
        return riff + body;
    }

    // A WAVE file with a PCM format chunk; the game cannot play such a loaded sound, so the loader must refuse it.
    std::string PcmFile(const unsigned tag, const unsigned bits, const std::string& samples)
    {
        std::string body = "WAVEfmt ";
        PutLe(body, 16u, 4u);
        PutLe(body, tag, 2u);
        PutLe(body, 2u, 2u);
        PutLe(body, 22050u, 4u);
        PutLe(body, 22050u * 2u * bits / 8u, 4u);
        PutLe(body, 2u * bits / 8u, 2u);
        PutLe(body, bits, 2u);
        body += "data";
        PutLe(body, static_cast<std::uint32_t>(samples.size()), 4u);
        body += samples;
        std::string riff = "RIFF";
        PutLe(riff, static_cast<std::uint32_t>(body.size()), 4u);
        return riff + body;
    }

    const LoadedSound* LoadXma(Zone& zone, const std::string& file, const std::string& fileName = "sound/test/loaded.xma")
    {
        MockSearchPath searchPath;
        searchPath.AddFileData(fileName, file);
        AssetCreatorCollection creators(zone);
        IgnoredAssetLookup ignored;
        AssetCreationContext context(zone, &creators, &ignored);
        const auto loader = sound::CreateLoadedSoundLoaderIW5Xenon(zone.Memory(), searchPath);
        if (!loader->CreateAsset("test/loaded.wav", context).HasBeenSuccessful())
            return nullptr;
        return static_cast<const LoadedSound*>(zone.m_pools.GetAsset(ASSET_TYPE_LOADED_SOUND, "test/loaded.wav")->m_ptr);
    }
} // namespace

TEST_CASE("LoaderLoadedSoundIW5Xenon: Takes the record from its chunk", "[iw5xenon][sound][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    const auto* sound = LoadXma(zone, XmaFile(true));
    REQUIRE(sound);
    CHECK(sound->payloadSize == 2048u);
    REQUIRE(sound->wordCount98 == 1u);
    CHECK(sound->words9C[0] == 1u);
    CHECK(sound->opaque0C[0] == 0x12u);
    CHECK(sound->opaque0C[4] == 0u);
    CHECK(sound->opaque5C[0] == 4u);
    CHECK(sound->marker == nullptr);
}

TEST_CASE("LoaderLoadedSoundIW5Xenon: Derives the record from the XMA2 file without its chunk", "[iw5xenon][sound][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    const auto* sound = LoadXma(zone, XmaFile(false));
    REQUIRE(sound);
    CHECK(Be32(sound->opaque0C) == 0xFFFFFFFFu);
    CHECK(Be32(sound->opaque0C + 4u) == 32u);
    CHECK(Be32(sound->opaque0C + 8u) == 132u); // the play length runs past the last frame: all of it plays
    CHECK(sound->opaque0C[12] == 3u);
    CHECK(sound->opaque0C[13] == 3u);
    REQUIRE(sound->wordCount98 == 3u); // the stock seek table: 1, the packet count, 0
    CHECK(sound->words9C[0] == 1u);
    CHECK(sound->words9C[1] == 1u);
    CHECK(sound->words9C[2] == 0u);
    CHECK(sound->opaque5C[0] == 4u);
    CHECK(sound->opaque5C[4] == 1u);
    CHECK(Be32(sound->opaque5C + 8u) == 44100u);
    CHECK(sound->opaque5C[12] == 1u);
    CHECK(Be32(sound->opaque5C + 0x38u) == 1000u);
}

TEST_CASE("LoaderSoundIW5Xenon: A falloff curve named as a reference takes the zone's curve of that name", "[iw5xenon][sound][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    auto* curve = zone.Memory().Alloc<SoundCurve>();
    curve->name = "weapon5";
    zone.m_pools.AddAsset<AssetSoundCurve>(std::make_unique<XAssetInfo<SoundCurve>>(ASSET_TYPE_SOUND_CURVE, "weapon5", curve));

    MockSearchPath searchPath;
    searchPath.AddFileData("soundaliases/test_alias.csv",
                           HEADER + "test_alias,,,,,english,streamed:1:0x10:0x10,0,1,1,0,1,1,0,0,0,0,0,0,0,0,0,0,0,\",weapon5\",0,0,0,,\n");

    const auto* sound = Load(zone, searchPath, "test_alias");
    REQUIRE(sound);
    CHECK(sound->aliases[0].curve == curve);
}

TEST_CASE("LoaderLoadedSoundIW5Xenon: Fails on a PCM WAVE file, as the game plays loaded sounds only as XMA", "[iw5xenon][sound][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    CHECK_FALSE(LoadXma(zone, PcmFile(1u, 16u, std::string(16u, '\x01'))));

    Zone floatZone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    CHECK_FALSE(LoadXma(floatZone, PcmFile(3u, 32u, std::string(8u, '\x01'))));
}

TEST_CASE("LoaderLoadedSoundIW5Xenon: Does not look for a .wav file", "[iw5xenon][sound][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    MockSearchPath searchPath;
    searchPath.AddFileData("sound/test/loaded.wav", PcmFile(1u, 16u, std::string(16u, '\x01')));
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = sound::CreateLoadedSoundLoaderIW5Xenon(zone.Memory(), searchPath);
    const auto result = loader->CreateAsset("test/loaded", context);
    CHECK_FALSE(result.HasBeenSuccessful());
    CHECK_FALSE(result.HasTakenAction());
    CHECK(zone.m_pools.GetAsset(ASSET_TYPE_LOADED_SOUND, "test/loaded") == nullptr);
}

// 64 KB blocks froze the console on a looped weapon sound: one block the data does not fill. 2 KB blocks whose frames run
// on from one block into the next are no layout the game has either. Both are refused; files with the record chunk (from
// the Unlinker) are not checked.
TEST_CASE("LoaderLoadedSoundIW5Xenon: Refuses encoder files with blocks other than 2 KB or chained packets", "[iw5xenon][sound][loading]")
{
    Zone blockZone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    CHECK_FALSE(LoadXma(blockZone, XmaFile(false, 4u, true, 65536u)));

    Zone chainZone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    CHECK_FALSE(LoadXma(chainZone, XmaFile(false, 4u, true, 2048u, true)));

    Zone recordZone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    CHECK(LoadXma(recordZone, XmaFile(true, 4u, true, 65536u)));
}

// Every stock loaded sound is one block that its data fills, with frames running on from packet to packet and the stock
// seek table (1, the packet count, then the sample each packet starts at). A dump without the record chunk keeps that.
TEST_CASE("LoaderLoadedSoundIW5Xenon: Takes files without the record in the stock layout", "[iw5xenon][sound][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    const auto* sound = LoadXma(zone, XmaFileWithoutRecord(8192u, 1u, 4u, {1u, 4u, 0u, 512u, 1024u, 1536u}, true));
    REQUIRE(sound);
    CHECK(sound->payloadSize == 8192u);
    REQUIRE(sound->wordCount98 == 6u);
    CHECK(sound->words9C[1] == 4u);
    CHECK(sound->opaque5C[0] == 4u);

    Zone packetZone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    CHECK(LoadXma(packetZone, XmaFileWithoutRecord(2048u, 1u, 1u, {1u, 1u, 0u}, false)));

    Zone encoderZone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    const auto* encoder = LoadXma(encoderZone, XmaFileWithoutRecord(2048u, 4u, 4u, {11000u, 22000u, 33000u, 44100u}, false));
    REQUIRE(encoder);
    // The encoder's table (the samples at the end of each block) is rewritten to the stock one the game seeks with.
    REQUIRE(encoder->wordCount98 == 6u);
    CHECK(encoder->words9C[0] == 1u);
    CHECK(encoder->words9C[1] == 4u);
    CHECK(encoder->words9C[2] == 0u);
    CHECK(encoder->words9C[3] == 11000u);
    CHECK(encoder->words9C[4] == 22000u);
    CHECK(encoder->words9C[5] == 33000u);
}

// Stock loop regions end at the subframe holding the last source sample plus the decoder's 384 samples (512 per frame).
TEST_CASE("LoaderLoadedSoundIW5Xenon: Ends the derived loop region where the play length ends", "[iw5xenon][sound][loading]")
{
    const auto withPlayLength = [](const std::uint32_t samples)
    {
        auto file = XmaFile(false);
        for (auto i = 0u; i < 4u; i++)
            file[56u + i] = static_cast<char>((samples >> (8u * i)) & 0xFFu);
        return file;
    };

    Zone secondZone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    const auto* second = LoadXma(secondZone, withPlayLength(300u)); // sample 683 of the output: frame 1, subframe 1
    REQUIRE(second);
    CHECK(Be32(second->opaque0C + 8u) == 132u);
    CHECK(second->opaque0C[12] == 1u);

    Zone firstZone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    const auto* first = LoadXma(firstZone, withPlayLength(10u)); // sample 393: frame 0, subframe 3
    REQUIRE(first);
    CHECK(Be32(first->opaque0C + 8u) == 32u);
    CHECK(first->opaque0C[12] == 3u);
}

TEST_CASE("LoaderLoadedSoundIW5Xenon: Refuses files without the record in a layout no stock loaded sound has", "[iw5xenon][sound][loading]")
{
    // A 64 KB block holding 8 KB of data, as xma2encode writes by default for a short sound.
    Zone unfilledZone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    CHECK_FALSE(LoadXma(unfilledZone, XmaFileWithoutRecord(65536u, 1u, 4u, {44100u}, true)));

    // One block the data fills, but with the encoder's seek table.
    Zone encoderSeekZone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    CHECK_FALSE(LoadXma(encoderSeekZone, XmaFileWithoutRecord(8192u, 1u, 4u, {44100u}, true)));

    // Two blocks larger than a packet.
    Zone blocksZone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    CHECK_FALSE(LoadXma(blocksZone, XmaFileWithoutRecord(8192u, 2u, 8u, {1u, 8u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u}, false)));

    // The stock seek table out of order.
    Zone seekZone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    CHECK_FALSE(LoadXma(seekZone, XmaFileWithoutRecord(8192u, 1u, 4u, {1u, 4u, 0u, 1024u, 512u, 1536u}, true)));

    // The encoder's seek table out of order.
    Zone encoderOrderZone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    CHECK_FALSE(LoadXma(encoderOrderZone, XmaFileWithoutRecord(2048u, 2u, 2u, {44100u, 22000u}, false)));
}

TEST_CASE("LoaderLoadedSoundIW5Xenon: Keeps a file without the record and without data as an empty record", "[iw5xenon][sound][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    const auto* sound = LoadXma(zone, XmaFileWithoutRecord(0u, 0u, 0u, {}, false));
    REQUIRE(sound);
    CHECK(sound->payloadSize == 0u);
    CHECK(sound->payload == nullptr);
    CHECK(Be32(sound->opaque0C) == 0u);
    CHECK(sound->opaque5C[0] == 0u);
}

TEST_CASE("LoaderLoadedSoundIW5Xenon: Fails on a record with data whose sample type is not XMA", "[iw5xenon][sound][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    CHECK_FALSE(LoadXma(zone, XmaFile(true, 1u)));
}

TEST_CASE("LoaderLoadedSoundIW5Xenon: Keeps an empty record whatever its format bytes are", "[iw5xenon][sound][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    const auto* sound = LoadXma(zone, XmaFile(true, 0u, false));
    REQUIRE(sound);
    CHECK(sound->payloadSize == 0u);
    CHECK(sound->payload == nullptr);
}

TEST_CASE("LoaderSoundIW5Xenon: Keeps a sound file record whose exists byte the table gives as 0", "[iw5xenon][sound][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    const auto header = HEADER.substr(0u, HEADER.size() - 1u) + ",file_exists\n";
    searchPath.AddFileData("soundaliases/exists_alias.csv",
                           header + "exists_alias,,,,,british,stream:voiceovers/kept,0,1,1,0,1,1,0,0,0,0,0,0,0,0,0,0,0,,0,0,0,,,\n"
                               + "exists_alias,,,,,british,stream:voiceovers/kept,0,1,1,0,1,1,0,0,0,0,0,0,0,0,0,0,0,,0,0,0,,,0\n");

    const auto* sound = Load(zone, searchPath, "exists_alias");
    REQUIRE(sound);
    REQUIRE(sound->count == 2);
    CHECK(sound->aliases[0].files->source.opaque01[0] == 1u);
    CHECK(sound->aliases[1].files->source.opaque01[0] == 0u);
    // Records that differ in the byte are not shared.
    CHECK(sound->aliases[1].files != sound->aliases[0].files);
}
