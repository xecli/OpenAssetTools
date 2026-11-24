#pragma once

#include "Json/JsonExtension.h"
#include <nlohmann/json.hpp>
#include <string>

namespace IW5Xenon
{
    // An image with its pixels in the fastfile is dumped as a texture file, which does not carry every field of the
    // GfxImage record (the D3D header words, the fetch constant bits a texture does not describe, semantic, category
    // and flags). The dump writes the record to images/<name>.record.json, so that the texture is linked again into
    // the memory layout and record the zone held, as long as it still has the record's size, level count and storage
    // format. When its texture file cannot reproduce the stored texture memory (a storage format a texture file holds
    // in another form), the dump also writes images/<name>.xbox360.img, which is linked in its place.
    inline constexpr auto IMAGE_RECORD_FILE_EXTENSION = ".record.json";

    class JsonImageRecord
    {
    public:
        // The 112-byte GfxImage record as hex, with its pixels and name pointers zero.
        std::string record;
    };

    NLOHMANN_DEFINE_TYPE_EXTENSION(JsonImageRecord, record);
} // namespace IW5Xenon
