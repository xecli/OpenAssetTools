#include "SoundDumperIW5Xenon.h"

#include "Csv/CsvStream.h"
#include "Dumping/IZoneAssetDumperState.h"
#include "Game/IW5Xenon/Sound/JsonSpeakerMapIW5Xenon.h"
#include "Game/IW5Xenon/Sound/LoadedSoundFileIW5Xenon.h"
#include "Localize/LocalizeCommon.h"
#include "Utils/Logging/Log.h"

#include <algorithm>
#include <bit>
#include <format>
#include <iomanip>
#include <ostream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace IW5Xenon;

namespace
{
    std::uint32_t Be32(const std::uint8_t* p)
    {
        return (static_cast<std::uint32_t>(p[0]) << 24u) | (static_cast<std::uint32_t>(p[1]) << 16u) | (static_cast<std::uint32_t>(p[2]) << 8u) | p[3];
    }

    float BeFloat(const std::uint8_t* p)
    {
        return std::bit_cast<float>(Be32(p));
    }

    void PutLe16(std::vector<char>& out, const unsigned value)
    {
        out.push_back(static_cast<char>(value & 0xFFu));
        out.push_back(static_cast<char>((value >> 8u) & 0xFFu));
    }

    void PutLe32(std::vector<char>& out, const std::uint32_t value)
    {
        for (auto i = 0u; i < 4u; i++)
            out.push_back(static_cast<char>((value >> (8u * i)) & 0xFFu));
    }

    void PutTag(std::vector<char>& out, const char* tag)
    {
        out.insert(out.end(), tag, tag + 4);
    }

    // LoadedSound (TU24, 160 bytes; build 419 symbol layout): the XAudio packet (+0x04 buffer, +0x08 size,
    // +0x0C loop count, +0x10 six XMA loop regions of 12 bytes), +0x5C the source format (+0x00 sample type,
    // +0x04 stream count, +0x08 six streams: BE32 sample rate, channel count, decode buffer size), +0x94
    // the length in milliseconds and +0x98 the seek table. Host fields opaque0C and opaque5C start at
    // +0x0C and +0x5C.
    constexpr std::uint8_t SOUND_FILE_LOADED = 1u;
    constexpr std::uint8_t SOUND_FILE_STREAMED = 2u;

    // The zone's sound file records by what they hold. Aliases whose files hold the same keep one record when the game's
    // linker made them from the same source file, which the zone does not name: equal records the zone keeps apart
    // are numbered in the order the dump meets them (file_group, empty for the first), so that they link apart again.
    class AliasDumperState final : public IZoneAssetDumperState
    {
    public:
        unsigned FileGroup(const SoundFile* files, const SoundFile& first)
        {
            auto& records = m_records_by_content[FileContent(first)];
            const auto found = std::ranges::find(records, files);
            if (found != records.end())
                return static_cast<unsigned>(found - records.begin());
            records.push_back(files);
            return static_cast<unsigned>(records.size() - 1u);
        }

        std::unordered_set<std::string> m_speaker_maps;

    private:
        static std::string FileContent(const SoundFile& file)
        {
            if (file.source.type == SOUND_FILE_LOADED)
                return std::format("loaded:{}", file.loaded && file.loaded->name ? file.loaded->name : "");
            if (file.source.data04 == 0u)
                return std::format("named:{}/{}", file.directory ? file.directory : "", file.filename ? file.filename : "");
            return std::string(reinterpret_cast<const char*>(&file.source), sizeof(file.source));
        }

        std::unordered_map<std::string, std::vector<const SoundFile*>> m_records_by_content;
    };

    std::string SoundFileText(const std::string& assetName, const SoundFile& file)
    {
        const auto& source = file.source;
        if (source.opaque01[0] > 1u || source.opaque01[1] != 0u || source.opaque01[2] != 0u
            || (source.type == SOUND_FILE_LOADED && (source.data08 || source.data0C))
            || (source.type != SOUND_FILE_LOADED && source.type != SOUND_FILE_STREAMED))
            con::warn("Sound \"{}\": a sound file record of type {} is not kept whole by the table", assetName, source.type);
        if (source.type == SOUND_FILE_LOADED)
            return file.loaded && file.loaded->name ? file.loaded->name : "";
        // A stream file given by name: its directory, when it has one, and its file name.
        if (source.data04 == 0u)
            return std::format("stream:{}{}{}", file.directory ? file.directory : "", file.directory ? "/" : "", file.filename ? file.filename : "");
        return std::format("streamed:{}:{:#x}:{:#x}", source.data04, source.data08, source.data0C);
    }

    void DumpSpeakerMap(AssetDumpingContext& context, AliasDumperState& state, const SpeakerMap& speakers)
    {
        const std::string name = speakers.name ? speakers.name : "";
        if (!state.m_speaker_maps.emplace(name).second)
            return;

        JsonSpeakerMap map;
        map.channelMaps.resize(SPEAKER_MAP_CHANNEL_MAPS);
        auto kept = speakers.opaque00[0] == (name.empty() ? 1u : 0u) && !speakers.opaque00[1] && !speakers.opaque00[2] && !speakers.opaque00[3];
        for (auto c = 0u; c < SPEAKER_MAP_CHANNEL_MAPS; c++)
        {
            const auto& channel = speakers.channels[c];
            kept = kept && !channel.opaque01[0] && !channel.opaque01[1] && !channel.opaque01[2];
            for (auto i = 0u; channel.entries && i < channel.count; i++)
            {
                const auto* entry = channel.entries + i * 8u;
                kept = kept && !entry[2] && !entry[3];
                map.channelMaps[c].push_back({.input = entry[0], .speaker = entry[1], .level = BeFloat(entry + 4u)});
            }
        }
        if (!kept)
            con::warn("Sound speaker map \"{}\" has bytes its file does not keep", name);

        if (name.empty())
        {
            if (nlohmann::json(map) != nlohmann::json(DefaultSpeakerMap()))
                con::warn("The unnamed speaker map differs from the game's default map");
            return;
        }

        const auto file = context.OpenAssetFile(GetSpeakerMapFileName(name));
        if (!file)
            return;
        nlohmann::json jRoot = map;
        jRoot["_type"] = "speakerMap";
        jRoot["_game"] = "iw5xenon";
        jRoot["_version"] = 1;
        *file << std::setw(4) << jRoot << "\n";
    }
} // namespace

namespace sound
{
    void LoadedSoundDumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetLoadedSound::Type>& asset)
    {
        const auto& sound = *asset.Asset();
        const auto* format = sound.opaque5C;
        // A few stock loaded sounds are empty records (no data, no packet, an all-zero format); they are written as
        // files without data so that they link again.
        if (sound.payloadSize && format[0] != LOADED_SOUND_SAMPLE_TYPE_XMA)
            con::warn("Loaded sound \"{}\" has sample type {}, which the game does not play (loaded sounds are always XMA); it is written as XMA",
                      asset.m_name,
                      format[0]);

        const auto streamCount = std::clamp<unsigned>(format[4], 1u, 6u);
        const auto sampleRate = Be32(format + 8u);
        unsigned channels = 0u;
        for (auto i = 0u; i < streamCount; i++)
            channels += format[8u + i * 8u + 4u];
        const auto lengthMsec = Be32(format + 0x38u);
        const auto samples = static_cast<std::uint32_t>(static_cast<std::uint64_t>(lengthMsec) * sampleRate / 1000u);

        // RIFF WAVE with an XMA2WAVEFORMATEX format chunk; the XMA packets are copied as stored.
        std::vector<char> out;
        PutTag(out, "RIFF");
        PutLe32(out, 0u);
        PutTag(out, "WAVE");
        PutTag(out, "fmt ");
        PutLe32(out, 52u);
        PutLe16(out, 0x0166u);
        PutLe16(out, channels);
        PutLe32(out, sampleRate);
        PutLe32(out, lengthMsec ? static_cast<std::uint32_t>(static_cast<std::uint64_t>(sound.payloadSize) * 1000u / lengthMsec) : sampleRate * 2u);
        PutLe16(out, 4u);
        PutLe16(out, 16u);
        PutLe16(out, 34u);
        PutLe16(out, streamCount);
        PutLe32(out, channels == 1u ? 0x4u : channels == 2u ? 0x3u : 0u);
        PutLe32(out, samples);
        PutLe32(out, (sound.payloadSize + 2047u) & ~2047u);
        PutLe32(out, 0u);
        PutLe32(out, samples);
        // The packet's loop region is given in bits of the XMA data and spans the whole sound; whether a
        // sound loops is decided by its alias, so no loop is declared here.
        PutLe32(out, 0u);
        PutLe32(out, 0u);
        out.push_back(0);
        out.push_back(4);
        PutLe16(out, 1u);

        // The seek table, big-endian as in XMA2 files.
        if (sound.words9C && sound.wordCount98)
        {
            PutTag(out, "seek");
            PutLe32(out, sound.wordCount98 * 4u);
            for (auto i = 0u; i < sound.wordCount98; i++)
            {
                for (auto shift = 24; shift >= 0; shift -= 8)
                    out.push_back(static_cast<char>((sound.words9C[i] >> shift) & 0xFFu));
            }
        }

        PutRecordChunk(out, sound);

        PutTag(out, "data");
        PutLe32(out, sound.payloadSize);
        if (sound.payload)
            out.insert(out.end(), reinterpret_cast<const char*>(sound.payload), reinterpret_cast<const char*>(sound.payload) + sound.payloadSize);
        WriteRiff(context, GetLoadedSoundFileName(asset.m_name), out);
    }

    // What the record holds beyond the WAVE file: the packet from its loop count on, the source format and the context
    // byte.
    void LoadedSoundDumperIW5Xenon::PutRecordChunk(std::vector<char>& out, const LoadedSound& sound)
    {
        PutTag(out, LOADED_SOUND_RECORD_CHUNK);
        PutLe32(out, static_cast<std::uint32_t>(LOADED_SOUND_RECORD_CHUNK_SIZE));
        out.insert(out.end(), reinterpret_cast<const char*>(sound.opaque0C), reinterpret_cast<const char*>(sound.opaque0C) + LOADED_SOUND_PACKET_SIZE);
        out.insert(out.end(), reinterpret_cast<const char*>(sound.opaque5C), reinterpret_cast<const char*>(sound.opaque5C) + LOADED_SOUND_FORMAT_SIZE);
        out.push_back(sound.marker ? 1 : 0);
        out.push_back(sound.marker ? static_cast<char>(*sound.marker) : 0);
        out.push_back(0);
        out.push_back(0);
    }

    void LoadedSoundDumperIW5Xenon::WriteRiff(AssetDumpingContext& context, const std::string& fileName, std::vector<char>& out)
    {
        if (out.size() & 1u)
            out.push_back(0);
        const auto riffSize = static_cast<std::uint32_t>(out.size() - 8u);
        for (auto i = 0u; i < 4u; i++)
            out[4u + i] = static_cast<char>((riffSize >> (8u * i)) & 0xFFu);

        const auto assetFile = context.OpenAssetFile(fileName);
        if (!assetFile)
            return;
        assetFile->write(out.data(), static_cast<std::streamsize>(out.size()));
    }

    void AliasDumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetSound::Type>& asset)
    {
        const auto& list = *asset.Asset();
        auto fileName = std::format("soundaliases/{}.csv", asset.m_name);
        std::ranges::replace(fileName, '*', '_');
        const auto assetFile = context.OpenAssetFile(fileName);
        if (!assetFile)
            return;

        auto& state = *context.GetZoneAssetDumperState<AliasDumperState>();
        CsvOutputStream csv(*assetFile);
        static constexpr const char* HEADERS[]{
            "name",
            "subtitle",
            "secondary",
            "chain",
            "mixer_group",
            "language_variant",
            "file",
            "sequence",
            "vol_min",
            "vol_max",
            "vol_mod",
            "pitch_min",
            "pitch_max",
            "dist_min",
            "dist_max",
            "velocity_min",
            "flags",
            "master_priority",
            "master_percentage",
            "slave_percentage",
            "probability",
            "lfe_percentage",
            "center_percentage",
            "start_delay",
            "volume_falloff_curve",
            "envelop_min",
            "envelop_max",
            "envelop_percentage",
            "speaker_map",
            "file_group",
            "file_exists",
        };
        for (const auto* header : HEADERS)
            csv.WriteColumn(header);
        csv.NextRow();

        // snd_alias_t (112 bytes): five strings, the sound files, then from +0x18 sequence, volume range,
        // volume mod index, pitch and distance ranges, minimum velocity, flags, master priority (a byte in a
        // word), master and slave percentages, probability, LFE and centre percentages and start delay; the
        // falloff curve at +0x5C, the envelope range and percentage at +0x60 and the speaker map at +0x6C.
        // Each alias has one sound file per language of the zone, one row each (language_variant names it).
        std::vector<GameLanguage> languages;
        for (auto bit = 0u; bit < 15u; bit++)
        {
            if (list.languageFlags & (1u << bit))
                languages.emplace_back(static_cast<GameLanguage>(bit + 1u));
        }
        if (languages.empty())
            languages.emplace_back(GameLanguage::LANGUAGE_ENGLISH);
        for (auto aliasIndex = 0; list.aliases && aliasIndex < list.count; aliasIndex++)
        {
            const auto& alias = list.aliases[aliasIndex];
            if (alias.opaque18[0x29u] || alias.opaque18[0x2Au] || alias.opaque18[0x2Bu])
                con::warn("Sound \"{}\": alias {} has bytes after its master priority that the table does not keep", asset.m_name, aliasIndex);
            if (!alias.speakers)
                con::warn("Sound \"{}\": alias {} has no speaker map; it is written with the default map", asset.m_name, aliasIndex);
            else
                DumpSpeakerMap(context, state, *alias.speakers);
            const auto group = alias.files ? state.FileGroup(alias.files, alias.files[0]) : 0u;

            for (auto variant = 0u; variant < (alias.files ? languages.size() : 1u); variant++)
            {
                for (auto i = 0u; i < 5u; i++)
                    csv.WriteColumn(alias.strings[i] ? alias.strings[i] : "");
                csv.WriteColumn(LocalizeCommon::GetNameOfLanguage(languages[variant]));
                csv.WriteColumn(alias.files ? SoundFileText(asset.m_name, alias.files[variant]) : "");

                const auto* p = alias.opaque18;
                csv.WriteColumn(std::to_string(static_cast<std::int32_t>(Be32(p + 0x00u))));
                csv.WriteColumn(std::format("{}", BeFloat(p + 0x04u)));
                csv.WriteColumn(std::format("{}", BeFloat(p + 0x08u)));
                csv.WriteColumn(std::to_string(static_cast<std::int32_t>(Be32(p + 0x0Cu))));
                for (auto offset = 0x10u; offset <= 0x20u; offset += 4u)
                    csv.WriteColumn(std::format("{}", BeFloat(p + offset)));
                csv.WriteColumn(std::format("{:#010x}", Be32(p + 0x24u)));
                csv.WriteColumn(std::to_string(p[0x28u]));
                for (auto offset = 0x2Cu; offset <= 0x3Cu; offset += 4u)
                    csv.WriteColumn(std::format("{}", BeFloat(p + offset)));
                csv.WriteColumn(std::to_string(static_cast<std::int32_t>(Be32(p + 0x40u))));
                csv.WriteColumn(alias.curve && alias.curve->name ? alias.curve->name : "");
                for (auto offset = 0u; offset < 12u; offset += 4u)
                    csv.WriteColumn(std::format("{}", BeFloat(alias.opaque60 + offset)));
                csv.WriteColumn(alias.speakers && alias.speakers->name ? alias.speakers->name : "");
                csv.WriteColumn(group ? std::to_string(group) : "");
                // The sound file's "exists" byte: 1 in nearly every stock record, written only when it is 0.
                csv.WriteColumn(alias.files && alias.files[variant].source.opaque01[0] == 0u ? "0" : "");
                csv.NextRow();
            }
        }
    }
} // namespace sound
