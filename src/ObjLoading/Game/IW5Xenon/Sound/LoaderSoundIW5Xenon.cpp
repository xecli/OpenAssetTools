#include "LoaderSoundIW5Xenon.h"

#include "Csv/CsvStream.h"
#include "Game/IW5Xenon/Sound/JsonSpeakerMapIW5Xenon.h"
#include "Localize/LocalizeCommon.h"
#include "Utils/Logging/Log.h"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cstring>
#include <format>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

using namespace IW5Xenon;

namespace
{
    constexpr std::uint8_t SOUND_FILE_LOADED = 1u;
    constexpr std::uint8_t SOUND_FILE_STREAMED = 2u;
    constexpr unsigned LANGUAGE_BITS = 15u;

    void PutBe32(std::uint8_t* out, const std::uint32_t value)
    {
        out[0] = static_cast<std::uint8_t>(value >> 24u);
        out[1] = static_cast<std::uint8_t>(value >> 16u);
        out[2] = static_cast<std::uint8_t>(value >> 8u);
        out[3] = static_cast<std::uint8_t>(value);
    }

    std::optional<std::uint32_t> ParseUnsigned(const std::string& text)
    {
        auto base = 10;
        auto begin = text.data();
        const auto end = text.data() + text.size();
        if (text.size() > 2u && text[0] == '0' && (text[1] == 'x' || text[1] == 'X'))
        {
            base = 16;
            begin += 2;
        }
        std::uint32_t value = 0u;
        const auto [ptr, error] = std::from_chars(begin, end, value, base);
        if (error != std::errc() || ptr != end || begin == end)
            return std::nullopt;
        return value;
    }

    std::optional<std::int32_t> ParseSigned(const std::string& text)
    {
        std::int32_t value = 0;
        const auto [ptr, error] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (error != std::errc() || ptr != text.data() + text.size() || text.empty())
            return std::nullopt;
        return value;
    }

    std::optional<float> ParseFloat(const std::string& text)
    {
        float value = 0.0f;
        const auto [ptr, error] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (error != std::errc() || ptr != text.data() + text.size() || text.empty())
            return std::nullopt;
        return value;
    }

    // The language bit of a variant (1 << (language - 1)), from its name.
    std::optional<unsigned> LanguageBitOfName(const std::string& name)
    {
        for (auto bit = 0u; bit < LANGUAGE_BITS; bit++)
        {
            if (LocalizeCommon::GetNameOfLanguage(static_cast<GameLanguage>(bit + 1u)) == name)
                return bit;
        }
        return std::nullopt;
    }

    // A name with a leading comma names an asset of another zone, as the zone loader names a reference: the asset of
    // that name is taken when the zone has it, otherwise the reference.
    template<typename Asset_t> XAssetInfo<typename Asset_t::Type>* LoadNamedDependency(AssetCreationContext& context, const std::string& name)
    {
        if (name.starts_with(','))
        {
            if (auto* asset = context.LoadDependencyGeneric(Asset_t::EnumEntry, name.substr(1u), false))
                return static_cast<XAssetInfo<typename Asset_t::Type>*>(asset);
        }
        return context.LoadDependency<Asset_t>(name);
    }

    class LoaderSound final : public AssetCreator<AssetSound>
    {
        struct Row
        {
            std::vector<std::string> cells;
            std::optional<unsigned> languageBit;
            unsigned variantIndex;
        };

    public:
        LoaderSound(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
            : m_memory(memory),
              m_search_path(searchPath),
              m_zone(zone)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            auto fileName = std::format("soundaliases/{}.csv", assetName);
            std::ranges::replace(fileName, '*', '_');
            const auto file = m_search_path.Open(fileName);
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            const CsvInputStream csv(*file.m_stream);
            std::vector<std::string> header;
            if (!csv.NextRow(header))
                return Fail(assetName, "the table has no header");
            m_columns.clear();
            for (auto i = 0u; i < header.size(); i++)
                m_columns.emplace(header[i], i);
            for (const auto* required : {"name", "file", "flags", "speaker_map"})
            {
                if (!m_columns.contains(required))
                    return Fail(assetName, std::format("the table has no column \"{}\"", required));
            }

            // One row per alias and language: the rows of an alias follow each other in the order of their languages.
            std::vector<std::vector<Row>> aliasRows;
            std::vector<std::string> cells;
            while (csv.NextRow(cells))
            {
                if (cells.size() == 1u && cells[0].empty())
                    continue;
                cells.resize(header.size());
                Row row{.cells = cells, .languageBit = std::nullopt, .variantIndex = 0u};
                const auto& variant = Cell(row, "language_variant");
                if (const auto bit = LanguageBitOfName(variant))
                    row.languageBit = *bit;
                else if (const auto index = ParseUnsigned(variant.empty() ? "0" : variant))
                    row.variantIndex = *index;
                else
                    return Fail(assetName, std::format("unknown language variant \"{}\"", variant));

                const auto startsAlias = aliasRows.empty()
                                         || (row.languageBit ? !aliasRows.back().back().languageBit || *row.languageBit <= *aliasRows.back().back().languageBit
                                                             : row.variantIndex == 0u);
                if (startsAlias)
                    aliasRows.emplace_back();
                aliasRows.back().emplace_back(std::move(row));
            }

            const auto languageFlags = LanguageFlags(assetName, aliasRows);
            if (!languageFlags)
                return AssetCreationResult::Failure();
            const auto variantCount = static_cast<unsigned>(std::popcount(*languageFlags & 0x7FFFu));

            auto* sound = m_memory.Alloc<Sound>();
            sound->name = m_memory.Dup(assetName.c_str());
            sound->count = static_cast<std::int32_t>(aliasRows.size());
            sound->languageFlags = *languageFlags;
            sound->aliases = aliasRows.empty() ? nullptr : m_memory.Alloc<SoundAlias>(aliasRows.size());

            AssetRegistration<AssetSound> registration(assetName, sound);
            for (auto i = 0u; i < aliasRows.size(); i++)
            {
                if (!LoadAlias(assetName, sound->aliases[i], aliasRows[i], variantCount, context, registration))
                    return AssetCreationResult::Failure();
            }

            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        }

    private:
        AssetCreationResult Fail(const std::string& assetName, const std::string& message) const
        {
            con::error("Sound \"{}\": {}", assetName, message);
            return AssetCreationResult::Failure();
        }

        const std::string& Cell(const Row& row, const std::string& column) const
        {
            static const std::string EMPTY;
            const auto found = m_columns.find(column);
            return found == m_columns.end() ? EMPTY : row.cells[found->second];
        }

        // Rows named by language give the languages themselves; rows numbered by variant take the zone's language.
        std::optional<std::uint32_t> LanguageFlags(const std::string& assetName, const std::vector<std::vector<Row>>& aliasRows) const
        {
            std::optional<std::uint32_t> flags;
            for (const auto& rows : aliasRows)
            {
                if (rows.size() == 1u && Cell(rows[0], "file").empty())
                    continue;
                std::uint32_t aliasFlags = 0u;
                for (const auto& row : rows)
                    aliasFlags |= row.languageBit ? 1u << *row.languageBit : 0u;
                if (!aliasFlags)
                {
                    const auto language = m_zone.m_language == GameLanguage::LANGUAGE_NONE ? GameLanguage::LANGUAGE_ENGLISH : m_zone.m_language;
                    aliasFlags = 1u << (static_cast<unsigned>(language) - 1u);
                    if (rows.size() != 1u)
                    {
                        con::error("Sound \"{}\": an alias numbered by variant has {} rows; name the languages of its rows", assetName, rows.size());
                        return std::nullopt;
                    }
                }
                if (flags && *flags != aliasFlags)
                {
                    con::error("Sound \"{}\": its aliases are not given for the same languages", assetName);
                    return std::nullopt;
                }
                flags = aliasFlags;
            }
            if (!flags)
            {
                const auto language = m_zone.m_language == GameLanguage::LANGUAGE_NONE ? GameLanguage::LANGUAGE_ENGLISH : m_zone.m_language;
                flags = 1u << (static_cast<unsigned>(language) - 1u);
            }
            return flags;
        }

        bool LoadAlias(const std::string& assetName,
                       SoundAlias& alias,
                       const std::vector<Row>& rows,
                       const unsigned variantCount,
                       AssetCreationContext& context,
                       GenericAssetRegistration& registration)
        {
            const auto& row = rows[0];
            static constexpr const char* STRINGS[]{"name", "subtitle", "secondary", "chain", "mixer_group"};
            for (auto i = 0u; i < std::size(STRINGS); i++)
            {
                const auto& value = Cell(row, STRINGS[i]);
                alias.strings[i] = value.empty() ? nullptr : m_memory.Dup(value.c_str());
            }

            auto* p = alias.opaque18;
            std::memset(p, 0, sizeof(alias.opaque18));
            const auto putInt = [&](const std::size_t offset, const char* column)
            {
                const auto& text = Cell(row, column);
                const auto value = ParseSigned(text.empty() ? "0" : text);
                if (!value)
                    con::error("Sound \"{}\": \"{}\" is not a whole number in column {}", assetName, text, column);
                else
                    PutBe32(p + offset, static_cast<std::uint32_t>(*value));
                return value.has_value();
            };
            const auto putFloat = [&](std::uint8_t* out, const char* column)
            {
                const auto& text = Cell(row, column);
                const auto value = ParseFloat(text.empty() ? "0" : text);
                if (!value)
                    con::error("Sound \"{}\": \"{}\" is not a number in column {}", assetName, text, column);
                else
                    PutBe32(out, std::bit_cast<std::uint32_t>(*value));
                return value.has_value();
            };
            auto ok = putInt(0x00u, "sequence") && putFloat(p + 0x04u, "vol_min") && putFloat(p + 0x08u, "vol_max") && putInt(0x0Cu, "vol_mod")
                      && putFloat(p + 0x10u, "pitch_min") && putFloat(p + 0x14u, "pitch_max") && putFloat(p + 0x18u, "dist_min")
                      && putFloat(p + 0x1Cu, "dist_max") && putFloat(p + 0x20u, "velocity_min") && putFloat(p + 0x2Cu, "master_percentage")
                      && putFloat(p + 0x30u, "slave_percentage") && putFloat(p + 0x34u, "probability") && putFloat(p + 0x38u, "lfe_percentage")
                      && putFloat(p + 0x3Cu, "center_percentage") && putInt(0x40u, "start_delay") && putFloat(alias.opaque60, "envelop_min")
                      && putFloat(alias.opaque60 + 4u, "envelop_max") && putFloat(alias.opaque60 + 8u, "envelop_percentage");
            const auto flags = ParseUnsigned(Cell(row, "flags").empty() ? "0" : Cell(row, "flags"));
            const auto priority = ParseUnsigned(Cell(row, "master_priority").empty() ? "0" : Cell(row, "master_priority"));
            if (!ok || !flags || !priority || *priority > 0xFFu)
            {
                if (ok)
                    con::error("Sound \"{}\": the flags or master priority of alias {} are not valid", assetName, Cell(row, "name"));
                return false;
            }
            PutBe32(p + 0x24u, *flags);
            p[0x28u] = static_cast<std::uint8_t>(*priority);

            alias.curve = nullptr;
            if (const auto& curveName = Cell(row, "volume_falloff_curve"); !curveName.empty())
            {
                auto* curve = LoadNamedDependency<AssetSoundCurve>(context, curveName);
                if (!curve)
                    return Fail(assetName, std::format("cannot find the sound curve \"{}\"", curveName)).HasBeenSuccessful();
                registration.AddDependency(curve);
                alias.curve = curve->Asset();
            }

            alias.speakers = SpeakerMapOf(assetName, Cell(row, "speaker_map"));
            if (!alias.speakers)
                return false;

            return LoadFiles(assetName, alias, rows, variantCount, context, registration);
        }

        // Aliases with the same sound files keep one record of them, unless the table puts them in different groups.
        bool LoadFiles(const std::string& assetName,
                       SoundAlias& alias,
                       const std::vector<Row>& rows,
                       const unsigned variantCount,
                       AssetCreationContext& context,
                       GenericAssetRegistration& registration)
        {
            alias.files = nullptr;
            if (rows.size() == 1u && Cell(rows[0], "file").empty())
                return true;
            if (rows.size() != variantCount)
                return Fail(assetName, std::format("alias {} has {} sound files for {} languages", Cell(rows[0], "name"), rows.size(), variantCount))
                    .HasBeenSuccessful();

            auto key = Cell(rows[0], "file_group");
            for (const auto& row : rows)
                key += '\n' + Cell(row, "file") + '\n' + Cell(row, "file_exists");
            if (const auto found = m_files_by_content.find(key); found != m_files_by_content.end())
            {
                alias.files = found->second;
                for (auto i = 0u; i < variantCount; i++)
                {
                    if (alias.files[i].loaded)
                    {
                        if (auto* loaded = LoadNamedDependency<AssetLoadedSound>(context, alias.files[i].loaded->name))
                            registration.AddDependency(loaded);
                    }
                }
                return true;
            }

            auto* files = m_memory.Alloc<SoundFile>(variantCount);
            for (auto i = 0u; i < variantCount; i++)
            {
                auto& file = files[i];
                const auto& text = Cell(rows[i], "file");
                std::memset(&file, 0, sizeof(file));
                // The "exists" byte of the record: 1 unless the table gives 0 (optional column).
                file.source.opaque01[0] = Cell(rows[i], "file_exists") == "0" ? 0u : 1u;
                if (text.starts_with("streamed:"))
                {
                    // A stream file given by number: the words of its record.
                    std::vector<std::string> words;
                    std::size_t start = 9u;
                    while (start <= text.size())
                    {
                        const auto colon = text.find(':', start);
                        words.emplace_back(text.substr(start, colon == std::string::npos ? std::string::npos : colon - start));
                        if (colon == std::string::npos)
                            break;
                        start = colon + 1u;
                    }
                    std::optional<std::uint32_t> values[3];
                    for (auto w = 0u; w < 3u && w < words.size(); w++)
                        values[w] = ParseUnsigned(words[w]);
                    if (words.size() != 3u || !values[0] || !values[1] || !values[2] || *values[0] == 0u)
                        return Fail(assetName, std::format("\"{}\" is no stream file", text)).HasBeenSuccessful();
                    file.source.type = SOUND_FILE_STREAMED;
                    file.source.data04 = *values[0];
                    file.source.data08 = *values[1];
                    file.source.data0C = *values[2];
                }
                else if (text.starts_with("stream:"))
                {
                    // A stream file given by name: directory and file name, split at the last slash.
                    const auto path = text.substr(7u);
                    const auto slash = path.rfind('/');
                    file.source.type = SOUND_FILE_STREAMED;
                    file.directory = slash == std::string::npos ? nullptr : m_memory.Dup(path.substr(0u, slash).c_str());
                    file.filename = m_memory.Dup(slash == std::string::npos ? path.c_str() : path.substr(slash + 1u).c_str());
                }
                else
                {
                    auto* loaded = LoadNamedDependency<AssetLoadedSound>(context, text);
                    if (!loaded)
                        return Fail(assetName, std::format("cannot find the loaded sound \"{}\"", text)).HasBeenSuccessful();
                    registration.AddDependency(loaded);
                    file.source.type = SOUND_FILE_LOADED;
                    file.loaded = loaded->Asset();
                }
            }
            m_files_by_content.emplace(std::move(key), files);
            alias.files = files;
            return true;
        }

        // A speaker map is written once and shared by name; the unnamed one is the game's default map.
        SpeakerMap* SpeakerMapOf(const std::string& assetName, const std::string& name)
        {
            if (const auto found = m_speaker_maps.find(name); found != m_speaker_maps.end())
                return found->second;

            JsonSpeakerMap map;
            if (name.empty())
                map = DefaultSpeakerMap();
            else
            {
                const auto file = m_search_path.Open(GetSpeakerMapFileName(name));
                if (!file.IsOpen())
                {
                    con::error("Sound \"{}\": cannot find the speaker map \"{}\" ({})", assetName, name, GetSpeakerMapFileName(name));
                    return nullptr;
                }
                try
                {
                    const auto jRoot = nlohmann::json::parse(*file.m_stream);
                    if (jRoot.value("_type", "") != "speakerMap" || jRoot.value("_version", 0) != 1)
                    {
                        con::error("Speaker map \"{}\": the file is not a speaker map of version 1", name);
                        return nullptr;
                    }
                    jRoot.get_to(map);
                }
                catch (const nlohmann::json::exception& e)
                {
                    con::error("Speaker map \"{}\": the file is not valid: {}", name, e.what());
                    return nullptr;
                }
            }
            if (map.channelMaps.size() != SPEAKER_MAP_CHANNEL_MAPS)
            {
                con::error("Speaker map \"{}\" must have {} channel maps", name, SPEAKER_MAP_CHANNEL_MAPS);
                return nullptr;
            }

            auto* speakers = m_memory.Alloc<SpeakerMap>();
            std::memset(speakers, 0, sizeof(*speakers));
            speakers->opaque00[0] = name.empty() ? 1u : 0u;
            speakers->name = m_memory.Dup(name.c_str());
            for (auto c = 0u; c < SPEAKER_MAP_CHANNEL_MAPS; c++)
            {
                const auto& levels = map.channelMaps[c];
                if (levels.size() > 0xFFu)
                {
                    con::error("Speaker map \"{}\" has too many levels", name);
                    return nullptr;
                }
                auto& channel = speakers->channels[c];
                channel.count = static_cast<std::uint8_t>(levels.size());
                channel.entries = levels.empty() ? nullptr : m_memory.Alloc<std::uint8_t>(levels.size() * 8u);
                for (auto i = 0u; i < levels.size(); i++)
                {
                    if (levels[i].input > 0xFFu || levels[i].speaker > 0xFFu)
                    {
                        con::error("Speaker map \"{}\" names a channel out of range", name);
                        return nullptr;
                    }
                    auto* entry = channel.entries + i * 8u;
                    entry[0] = static_cast<std::uint8_t>(levels[i].input);
                    entry[1] = static_cast<std::uint8_t>(levels[i].speaker);
                    PutBe32(entry + 4u, std::bit_cast<std::uint32_t>(levels[i].level));
                }
            }
            m_speaker_maps.emplace(name, speakers);
            return speakers;
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
        Zone& m_zone;
        std::unordered_map<std::string, std::size_t> m_columns;
        std::unordered_map<std::string, SoundFile*> m_files_by_content;
        std::unordered_map<std::string, SpeakerMap*> m_speaker_maps;
    };
} // namespace

namespace sound
{
    std::unique_ptr<AssetCreator<AssetSound>> CreateAliasLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
    {
        return std::make_unique<LoaderSound>(memory, searchPath, zone);
    }
} // namespace sound
