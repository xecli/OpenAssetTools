#pragma once

#include "Json/JsonExtension.h"
#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace IW5Xenon
{
    // A streamed image keeps its pixels in imagefile<n>.pak; the fastfile holds its GfxImage record and, in the
    // header's streamed-image table, one 12-byte record per stream part: the pak number and the start and end
    // offsets of the part in that pak. The dump writes both to images/<name>.stream.json so the image is linked
    // streamed again instead of with the pixels of its texture file.
    inline constexpr auto IMAGE_STREAM_FILE_EXTENSION = ".stream.json";
    inline constexpr unsigned IMAGE_STREAM_PARTS = 4u;
    inline constexpr std::size_t IMAGE_STREAM_RECORD_SIZE = 12u;

    class JsonImageStreamPart
    {
    public:
        std::uint32_t pak;
        std::uint32_t start;
        std::uint32_t end;
    };

    NLOHMANN_DEFINE_TYPE_EXTENSION(JsonImageStreamPart, pak, start, end);

    class JsonImageStream
    {
    public:
        // The 112-byte GfxImage record as hex, with its pixels and name pointers zero.
        std::string record;
        // The fastfile language flags the table was read with; one entry in languages per set language bit, in
        // the order of the header's table, each with the image's four parts.
        std::uint32_t languageFlags;
        std::vector<std::vector<JsonImageStreamPart>> languages;
    };

    NLOHMANN_DEFINE_TYPE_EXTENSION(JsonImageStream, record, languageFlags, languages);
} // namespace IW5Xenon
