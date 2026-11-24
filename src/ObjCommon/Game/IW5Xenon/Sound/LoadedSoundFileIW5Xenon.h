#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>

namespace IW5Xenon
{
    // A loaded sound is written to sound/<name>.xma: a RIFF WAVE file with an XMA2 format chunk, the seek table
    // ("seek", big-endian words), the XMA data ("data") and, in an "iw5r" chunk, the parts of the record that an XMA2
    // file does not hold (the XAudio packet's loop count and loop regions, the source format with the length in
    // milliseconds, and the context byte). A file without that chunk is linked with the record derived from the XMA2
    // format and data.
    inline constexpr std::size_t LOADED_SOUND_PACKET_SIZE = 76u;
    inline constexpr std::size_t LOADED_SOUND_FORMAT_SIZE = 60u;
    inline constexpr std::size_t LOADED_SOUND_RECORD_CHUNK_SIZE = LOADED_SOUND_PACKET_SIZE + LOADED_SOUND_FORMAT_SIZE + 4u;
    inline constexpr auto LOADED_SOUND_RECORD_CHUNK = "iw5r";

    // The source format's +0x00 is the XAudio sample type. The game's sound system always creates the voice of a loaded
    // sound as XMA (4) and ignores the stored byte, so the tool writes and accepts only 4 for a record with data.
    inline constexpr std::uint8_t LOADED_SOUND_SAMPLE_TYPE_XMA = 4u;

    inline std::string GetLoadedSoundBaseName(const std::string& assetName)
    {
        auto name = assetName;
        if (const auto dot = name.find_last_of('.'); dot != std::string::npos && name.find('/', dot) == std::string::npos)
            name.resize(dot);
        std::ranges::replace(name, '*', '_');
        return name;
    }

    inline std::string GetLoadedSoundFileName(const std::string& assetName)
    {
        return std::format("sound/{}.xma", GetLoadedSoundBaseName(assetName));
    }
} // namespace IW5Xenon
