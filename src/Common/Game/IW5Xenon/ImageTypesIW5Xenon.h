#pragma once

#include <cstddef>
#include <cstdint>

namespace IW5Xenon
{
    // TU24's Image root is a 112-byte Xenon wire record. Only the stream
    // routing fields below have been established for this title. The other
    // ranges deliberately retain their serialized bytes without assigning
    // texture, format, map, or renderer semantics to them.
    struct ImageWire
    {
        std::uint8_t opaque00To38[0x39];
        std::uint8_t selectorBytePlus39;
        std::uint8_t opaque3ATo3B[2];
        std::uint32_t byteCountPlus3C;
        std::uint8_t opaque40To47[8];
        std::uint32_t pixels;
        std::uint8_t opaque4CTo6B[0x20];
        std::uint32_t name;
    };

    // Host form of ImageWire. Pointers are expanded for the host ABI while
    // opaque ranges are copied verbatim from their Xenon wire positions.
    struct Image
    {
        std::uint8_t opaque00To38[0x39];
        std::uint8_t selectorBytePlus39;
        std::uint8_t opaque3ATo3B[2];
        std::uint32_t byteCountPlus3C;
        std::uint8_t opaque40To47[8];
        std::uint8_t* pixels;
        std::uint8_t opaque4CTo6B[0x20];
        const char* name;

        // Not on the wire: the image's entries in the fastfile's streamed-image table
        // (12-byte big-endian StreamFileName records, 4 parts per language, languages
        // in header order), the header language flags they were read with, and the
        // table's 8 trailing bytes. Null when not streamed.
        std::uint8_t* streamFileNames;
        std::uint32_t streamLanguageFlags;
        std::uint8_t streamTableTail[8];
    };

    static_assert(sizeof(ImageWire) == 0x70u);
    static_assert(offsetof(ImageWire, selectorBytePlus39) == 0x39u);
    static_assert(offsetof(ImageWire, byteCountPlus3C) == 0x3Cu);
    static_assert(offsetof(ImageWire, pixels) == 0x48u);
    static_assert(offsetof(ImageWire, name) == 0x6Cu);
} // namespace IW5Xenon
