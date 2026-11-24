#include "ImageDumperIW5Xenon.h"

#include "Game/IW5Xenon/Image/JsonImageRecordIW5Xenon.h"
#include "Game/IW5Xenon/Image/JsonImageStreamIW5Xenon.h"
#include "Image/DdsLoader.h"
#include "Image/DdsWriter.h"
#include "Image/GfxImageRecordIW5Xenon.h"
#include "Image/ImageCommon.h"
#include "Image/IwiWriter8.h"
#include "ImageToCommonConverterIW5Xenon.h"
#include "ObjWriting.h"
#include "Utils/Logging/Log.h"

#include <bit>
#include <cassert>
#include <cstring>
#include <format>
#include <iomanip>
#include <sstream>
#include <vector>

using namespace IW5Xenon;

namespace
{
    std::uint32_t ReadBigEndian32(const std::uint8_t* bytes)
    {
        return (static_cast<std::uint32_t>(bytes[0]) << 24u) | (static_cast<std::uint32_t>(bytes[1]) << 16u) | (static_cast<std::uint32_t>(bytes[2]) << 8u)
               | static_cast<std::uint32_t>(bytes[3]);
    }

    // The record as the fastfile stores it, with its pointers zero (see ContentWriter::WriteAsset_Image).
    void GetRecord(const Image& image, std::uint8_t (&record)[sizeof(ImageWire)])
    {
        std::memset(record, 0, sizeof(record));
        std::memcpy(record, image.opaque00To38, sizeof(image.opaque00To38));
        record[0x39] = image.selectorBytePlus39;
        std::memcpy(record + 0x3A, image.opaque3ATo3B, sizeof(image.opaque3ATo3B));
        record[0x3C] = static_cast<std::uint8_t>(image.byteCountPlus3C >> 24u);
        record[0x3D] = static_cast<std::uint8_t>(image.byteCountPlus3C >> 16u);
        record[0x3E] = static_cast<std::uint8_t>(image.byteCountPlus3C >> 8u);
        record[0x3F] = static_cast<std::uint8_t>(image.byteCountPlus3C);
        std::memcpy(record + 0x40, image.opaque40To47, sizeof(image.opaque40To47));
        std::memcpy(record + 0x4C, image.opaque4CTo6B, sizeof(image.opaque4CTo6B));
    }

    std::string RecordHex(const Image& image)
    {
        std::uint8_t record[sizeof(ImageWire)];
        GetRecord(image, record);

        std::string hex;
        hex.reserve(sizeof(record) * 2u);
        for (const auto byte : record)
            hex += std::format("{:02x}", byte);
        return hex;
    }

    void DumpStream(AssetDumpingContext& context, const XAssetInfo<AssetImage::Type>& asset)
    {
        const auto& image = *asset.Asset();
        if (image.pixels)
        {
            con::warn("Image \"{}\" is streamed and holds pixels; it is dumped as a texture only", asset.m_name);
            return;
        }

        JsonImageStream stream;
        stream.record = RecordHex(image);
        stream.languageFlags = image.streamLanguageFlags;
        const auto languages = static_cast<unsigned>(std::popcount(image.streamLanguageFlags & 0x7FFFu));
        for (auto language = 0u; language < languages; language++)
        {
            auto& parts = stream.languages.emplace_back();
            for (auto part = 0u; part < IMAGE_STREAM_PARTS; part++)
            {
                const auto* record = image.streamFileNames + (language * IMAGE_STREAM_PARTS + part) * IMAGE_STREAM_RECORD_SIZE;
                parts.push_back({ReadBigEndian32(record), ReadBigEndian32(record + 4u), ReadBigEndian32(record + 8u)});
            }
        }

        const auto file = context.OpenAssetFile(image::GetFileNameForAsset(asset.m_name, IMAGE_STREAM_FILE_EXTENSION));
        if (!file)
            return;

        nlohmann::json jRoot = stream;
        jRoot["_type"] = "imageStream";
        jRoot["_version"] = 1;
        jRoot["_game"] = "iw5xenon";
        *file << std::setw(4) << jRoot << "\n";
    }

    // Writes the record of an image with its pixels in the fastfile, and its console image when the texture file
    // (ddsTexture, as written; none when the texture is not written as DDS) cannot reproduce its texture memory.
    void DumpRecord(AssetDumpingContext& context, const XAssetInfo<AssetImage::Type>& asset, const image::Texture* ddsTexture)
    {
        const auto& image = *asset.Asset();

        JsonImageRecord jRecord;
        jRecord.record = RecordHex(image);
        if (const auto file = context.OpenAssetFile(image::GetFileNameForAsset(asset.m_name, IMAGE_RECORD_FILE_EXTENSION)))
        {
            nlohmann::json jRoot = jRecord;
            jRoot["_type"] = "imageRecord";
            jRoot["_version"] = 1;
            jRoot["_game"] = "iw5xenon";
            *file << std::setw(4) << jRoot << "\n";
        }

        std::uint8_t record[sizeof(ImageWire)];
        GetRecord(image, record);

        auto reproduced = false;
        if (ddsTexture)
        {
            std::ostringstream dds;
            image::DdsWriter().DumpImage(dds, ddsTexture);
            std::istringstream ddsIn(dds.str());
            const auto loaded = image::LoadDds(ddsIn);
            std::vector<std::uint8_t> memory;
            reproduced = loaded && image::iw5xenon::CreateTextureMemoryForRecord(record, *loaded, memory) && memory.size() == image.byteCountPlus3C
                         && std::memcmp(memory.data(), image.pixels, memory.size()) == 0;
        }
        if (reproduced)
            return;

        if (const auto file = context.OpenAssetFile(image::GetFileNameForAsset(asset.m_name, ".xbox360.img")))
        {
            file->write(reinterpret_cast<const char*>(record), sizeof(record));
            file->write(reinterpret_cast<const char*>(image.pixels), static_cast<std::streamsize>(image.byteCountPlus3C));
        }
    }

    // Images whose pixels the fastfile holds, as the zone definition writer tells them (not streamed, a texture fetch
    // constant, no runtime pixels).
    bool HasStoredPixels(const Image& image)
    {
        constexpr size_t FETCH_CONSTANT_OFFSET = 0x1Cu;
        constexpr std::uint8_t RUNTIME_PIXELS_SELECTOR = 11u;

        return image.pixels && !image.streamFileNames && (image.opaque00To38[FETCH_CONSTANT_OFFSET] & 3u) == 2u
               && image.selectorBytePlus39 != RUNTIME_PIXELS_SELECTOR;
    }
} // namespace

namespace image
{
    DumperIW5Xenon::DumperIW5Xenon()
    {
        switch (ObjWriting::Configuration.ImageOutputFormat)
        {
        case ImageOutputFormat_e::DDS:
            m_writer = std::make_unique<DdsWriter>();
            break;
        case ImageOutputFormat_e::IWI:
            m_writer = std::make_unique<iwi8::IwiWriter>();
            break;
        default:
            assert(false);
            m_writer = nullptr;
            break;
        }
    }

    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetImage::Type>& asset)
    {
        // A streamed image is linked from its stream file and keeps its pixels in the pak. Its texture file is
        // written as well; without the stream file the image is linked with the texture file's pixels.
        if (asset.Asset()->streamFileNames)
            DumpStream(context, asset);

        auto texture = ToCommonConverterIW5Xenon().Convert(asset, context.m_obj_search_path);
        if (!texture)
            return;

        auto convertedTexture = ConvertTextureForDdsFileOutputIfNecessary(texture.get());
        if (convertedTexture)
            texture = std::move(convertedTexture);

        if (!m_writer->SupportsImageFormat(texture->GetFormat()))
        {
            con::warn("Not dumping image {} as {} does not support the image format {}",
                      asset.m_name,
                      GetImageOutputFormatName(ObjWriting::Configuration.ImageOutputFormat),
                      texture->GetFormat()->GetName());
            return;
        }

        if (HasStoredPixels(*asset.Asset()))
            DumpRecord(context, asset, ObjWriting::Configuration.ImageOutputFormat == ImageOutputFormat_e::DDS ? texture.get() : nullptr);

        const auto assetFile = context.OpenAssetFile(GetFileNameForAsset(asset.m_name, m_writer->GetFileExtension()));
        if (!assetFile)
            return;

        m_writer->DumpImage(*assetFile, texture.get());
    }
} // namespace image
