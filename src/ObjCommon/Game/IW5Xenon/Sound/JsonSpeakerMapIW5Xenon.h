#pragma once

#include "Json/JsonExtension.h"
#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace IW5Xenon
{
    // A speaker map tells how the channels of a sound reach the speakers: four channel maps (mono to stereo, mono to
    // 5.1, stereo to stereo, stereo to 5.1), each a list of levels from an input channel to a speaker. Sound alias lists
    // name their speaker map; the dump writes each to soundaliases/speakermaps/<name>.json. The unnamed default map is
    // the game's and has no file.
    inline constexpr auto SPEAKER_MAP_FOLDER = "soundaliases/speakermaps/";
    inline constexpr unsigned SPEAKER_MAP_CHANNEL_MAPS = 4u;

    class JsonSpeakerLevel
    {
    public:
        unsigned input;
        unsigned speaker;
        float level;
    };

    NLOHMANN_DEFINE_TYPE_EXTENSION(JsonSpeakerLevel, input, speaker, level);

    class JsonSpeakerMap
    {
    public:
        std::vector<std::vector<JsonSpeakerLevel>> channelMaps;
    };

    NLOHMANN_DEFINE_TYPE_EXTENSION(JsonSpeakerMap, channelMaps);

    inline std::string GetSpeakerMapFileName(const std::string& name)
    {
        return std::string(SPEAKER_MAP_FOLDER) + name + ".json";
    }
} // namespace IW5Xenon

namespace IW5Xenon
{
    // The game's unnamed default speaker map: each input to its own speaker at full level, a mono sound to both front
    // speakers at half level.
    inline JsonSpeakerMap DefaultSpeakerMap()
    {
        JsonSpeakerMap map;
        map.channelMaps.resize(SPEAKER_MAP_CHANNEL_MAPS);
        for (auto speaker = 0u; speaker < 6u; speaker++)
        {
            if (speaker < 2u)
                map.channelMaps[0].push_back({.input = 0u, .speaker = speaker, .level = 0.5f});
            map.channelMaps[1].push_back({.input = 0u, .speaker = speaker, .level = speaker < 2u ? 0.5f : 0.0f});
            for (auto input = 0u; input < 2u; input++)
            {
                if (speaker < 2u)
                    map.channelMaps[2].push_back({.input = input, .speaker = speaker, .level = input == speaker ? 1.0f : 0.0f});
                map.channelMaps[3].push_back({.input = input, .speaker = speaker, .level = input == speaker ? 1.0f : 0.0f});
            }
        }
        return map;
    }
} // namespace IW5Xenon
