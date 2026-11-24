#pragma once

#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    constexpr auto SOUND_CURVE_MAX_KNOTS = 16u;

    struct SoundCurveWire
    {
        std::uint32_t name;
        std::uint16_t knotCount;
        std::uint8_t pad06[2];
        float knots[SOUND_CURVE_MAX_KNOTS][2];
    };

    // The game's SndCurve. Values are held in host byte order; the two bytes after the knot count are kept as stored.
    struct SoundCurve
    {
        const char* name;
        std::uint16_t knotCount;
        std::uint8_t pad06[2];
        float knots[SOUND_CURVE_MAX_KNOTS][2];
    };

    struct LoadedSoundWire
    {
        std::uint32_t name;
        std::uint32_t payload;
        std::uint32_t payloadSize;
        std::uint8_t opaque0C[76];
        std::uint32_t marker;
        std::uint8_t opaque5C[60];
        std::uint32_t wordCount98;
        std::uint32_t words9C;
    };

    // Keep codec metadata verbatim until its Xbox semantics are established.
    struct LoadedSound
    {
        const char* name;
        std::uint8_t* payload;
        std::uint32_t payloadSize;
        std::uint8_t opaque0C[76];
        std::uint8_t* marker;
        std::uint8_t opaque5C[60];
        std::uint32_t wordCount98;
        std::uint32_t* words9C;
    };

    static_assert(sizeof(SoundCurveWire) == 136u);
    static_assert(offsetof(SoundCurveWire, knotCount) == 4u);
    static_assert(offsetof(SoundCurveWire, pad06) == 6u);
    static_assert(offsetof(SoundCurveWire, knots) == 8u);

    struct SpeakerChannelWire
    {
        std::uint8_t count;
        std::uint8_t opaque01[3];
        std::uint32_t entries;
    };

    struct SpeakerMapWire
    {
        std::uint8_t opaque00[4];
        std::uint32_t name;
        SpeakerChannelWire channels[4];
    };

    struct SpeakerChannel
    {
        std::uint8_t count;
        std::uint8_t opaque01[3];
        std::uint8_t* entries; // Eight preserved bytes per entry.
    };

    struct SpeakerMap
    {
        std::uint8_t opaque00[4];
        const char* name;
        SpeakerChannel channels[4];
    };

    struct SoundFileWire
    {
        std::uint8_t type;
        std::uint8_t opaque01[3];
        std::uint32_t data04;
        std::uint32_t data08;
        std::uint32_t data0C;
    };

    struct SoundFile
    {
        // Preserve the entire original descriptor, including unused union bytes.
        SoundFileWire source;
        LoadedSound* loaded;
        const char* directory;
        const char* filename;
    };

    struct SoundAliasWire
    {
        std::uint32_t strings[5];
        std::uint32_t files;
        std::uint8_t opaque18[68];
        std::uint32_t curve;
        std::uint8_t opaque60[12];
        std::uint32_t speakers;
    };

    struct SoundAlias
    {
        const char* strings[5];
        SoundFile* files;
        std::uint8_t opaque18[68];
        SoundCurve* curve;
        std::uint8_t opaque60[12];
        SpeakerMap* speakers;
    };

    struct SoundWire
    {
        std::uint32_t name;
        std::uint32_t aliases;
        std::int32_t count;
    };

    struct Sound
    {
        const char* name;
        SoundAlias* aliases;
        std::int32_t count;
        std::uint32_t languageFlags;
    };

    static_assert(sizeof(SpeakerChannelWire) == 8u);
    static_assert(sizeof(SpeakerMapWire) == 40u);
    static_assert(offsetof(SpeakerMapWire, channels) == 8u);
    static_assert(sizeof(SoundFileWire) == 16u);
    static_assert(sizeof(SoundAliasWire) == 112u);
    static_assert(offsetof(SoundAliasWire, files) == 0x14u);
    static_assert(offsetof(SoundAliasWire, curve) == 0x5Cu);
    static_assert(offsetof(SoundAliasWire, speakers) == 0x6Cu);
    static_assert(sizeof(SoundWire) == 12u);
    static_assert(sizeof(LoadedSoundWire) == 160u);
    static_assert(offsetof(LoadedSoundWire, payload) == 4u);
    static_assert(offsetof(LoadedSoundWire, payloadSize) == 8u);
    static_assert(offsetof(LoadedSoundWire, marker) == 0x58u);
    static_assert(offsetof(LoadedSoundWire, wordCount98) == 0x98u);
    static_assert(offsetof(LoadedSoundWire, words9C) == 0x9Cu);
} // namespace IW5Xenon
