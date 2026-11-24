#include "LoaderImageIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Image/JsonImageRecordIW5Xenon.h"
#include "Game/IW5Xenon/Image/JsonImageStreamIW5Xenon.h"
#include "Image/DdsLoader.h"
#include "Image/GfxImageRecordIW5Xenon.h"
#include "Image/ImageCommon.h"
#include "Image/XenosTexture.h"
#include "Utils/Logging/Log.h"

#include <bit>
#include <charconv>
#include <cstring>
#include <nlohmann/json.hpp>
#include <optional>
#include <sstream>
#include <vector>

using namespace IW5Xenon;

namespace
{
    void WriteBigEndian32(std::uint8_t* bytes, const std::uint32_t value)
    {
        bytes[0] = static_cast<std::uint8_t>(value >> 24u);
        bytes[1] = static_cast<std::uint8_t>(value >> 16u);
        bytes[2] = static_cast<std::uint8_t>(value >> 8u);
        bytes[3] = static_cast<std::uint8_t>(value);
    }

    // An image is read from images/<name>.xbox360.img (the GfxImage record and texture memory, as written by
    // XenonImageConverter), from images/<name>.stream.json (a streamed image: its record and the pak parts the
    // fastfile's streamed-image table gives it, as the dump writes them) or from images/<name>.dds, which is laid
    // out as the console stores it: with the record dumped with it (images/<name>.record.json) while the texture
    // still matches that record, otherwise with the record fields a texture file does not carry at the values of
    // most stock images.
    class ImageLoader final : public AssetCreator<AssetImage>
    {
    public:
        ImageLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            std::vector<std::uint8_t> record;
            std::vector<std::uint8_t> memory;

            if (const auto file = m_search_path.Open(image::GetFileNameForAsset(assetName, ".xbox360.img")); file.IsOpen())
            {
                std::vector<std::uint8_t> bytes(static_cast<size_t>(file.m_length));
                file.m_stream->read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
                if (bytes.size() < image::iw5xenon::GFX_IMAGE_RECORD_SIZE || file.m_stream->gcount() != file.m_length)
                {
                    con::error("Image \"{}\": the .xbox360.img file is shorter than its record", assetName);
                    return AssetCreationResult::Failure();
                }
                record.assign(bytes.begin(), bytes.begin() + image::iw5xenon::GFX_IMAGE_RECORD_SIZE);
                memory.assign(bytes.begin() + image::iw5xenon::GFX_IMAGE_RECORD_SIZE, bytes.end());
                const auto count = static_cast<size_t>(record[0x3Cu]) << 24u | static_cast<size_t>(record[0x3Du]) << 16u
                                   | static_cast<size_t>(record[0x3Eu]) << 8u | record[0x3Fu];
                if (count != memory.size())
                {
                    con::error("Image \"{}\": the record gives {} bytes of texture memory, the file holds {}", assetName, count, memory.size());
                    return AssetCreationResult::Failure();
                }
            }
            else if (const auto stream = m_search_path.Open(image::GetFileNameForAsset(assetName, IMAGE_STREAM_FILE_EXTENSION)); stream.IsOpen())
            {
                auto* image = LoadStream(assetName, *stream.m_stream);
                if (!image)
                    return AssetCreationResult::Failure();
                return AssetCreationResult::Success(context.AddAsset<AssetImage>(assetName, image));
            }
            else if (const auto dds = m_search_path.Open(image::GetFileNameForAsset(assetName, ".dds")); dds.IsOpen())
            {
                const auto texture = image::LoadDds(*dds.m_stream);
                if (!texture)
                {
                    con::error("Image \"{}\": not a readable DDS file", assetName);
                    return AssetCreationResult::Failure();
                }
                const auto storedRecord = LoadRecord(assetName);
                std::uint8_t stored[image::iw5xenon::GFX_IMAGE_RECORD_SIZE]{};
                if (storedRecord)
                    std::memcpy(stored, storedRecord->data(), sizeof(stored));
                if (storedRecord && image::iw5xenon::CreateTextureMemoryForRecord(stored, *texture, memory))
                {
                    WriteBigEndian32(&stored[0x3Cu], static_cast<std::uint32_t>(memory.size()));
                    record.assign(std::begin(stored), std::end(stored));
                }
                else
                {
                    if (storedRecord)
                        con::info("Image \"{}\": the texture file no longer matches its record; the record fields are not kept", assetName);

                    const auto fetch = image::xenos::CreateFetchConstant(*texture);
                    if (!fetch)
                    {
                        con::error("Image \"{}\": image format {} has no Xbox 360 texture format", assetName, texture->GetFormat()->GetName());
                        return AssetCreationResult::Failure();
                    }
                    std::vector<std::uint8_t> base, mips;
                    std::string error;
                    if (!image::xenos::CreateTextureMemory(*fetch, *texture, base, mips, error))
                    {
                        con::error("Image \"{}\": {}", assetName, error);
                        return AssetCreationResult::Failure();
                    }
                    memory = std::move(base);
                    memory.insert(memory.end(), mips.begin(), mips.end());
                    const auto built = image::iw5xenon::CreateGfxImageRecord(*fetch, static_cast<std::uint32_t>(memory.size()), {});
                    record.assign(built.begin(), built.end());
                }
            }
            else
                return AssetCreationResult::NoAction();

            auto* image = m_memory.Alloc<Image>();
            std::memset(image, 0, sizeof(*image));
            image->name = m_memory.Dup(assetName.c_str());
            std::memcpy(image->opaque00To38, record.data(), sizeof(image->opaque00To38));
            image->selectorBytePlus39 = record[0x39u];
            std::memcpy(image->opaque3ATo3B, &record[0x3Au], sizeof(image->opaque3ATo3B));
            image->byteCountPlus3C = static_cast<std::uint32_t>(memory.size());
            std::memcpy(image->opaque40To47, &record[0x40u], sizeof(image->opaque40To47));
            // Streamed images keep their pixels in pak files; an image built from a file holds them itself.
            image->opaque40To47[7] = 0u;
            image->pixels = m_memory.Alloc<std::uint8_t>(memory.size());
            std::memcpy(image->pixels, memory.data(), memory.size());

            return AssetCreationResult::Success(context.AddAsset<AssetImage>(assetName, image));
        }

    private:
        // The record dumped with the texture file of an image whose pixels the zone held (images/<name>.record.json).
        std::optional<std::vector<std::uint8_t>> LoadRecord(const std::string& assetName) const
        {
            const auto file = m_search_path.Open(image::GetFileNameForAsset(assetName, IMAGE_RECORD_FILE_EXTENSION));
            if (!file.IsOpen())
                return std::nullopt;

            JsonImageRecord jRecord;
            try
            {
                const auto jRoot = nlohmann::json::parse(*file.m_stream);
                if (jRoot.value("_type", "") != "imageRecord" || jRoot.value("_version", 0) != 1)
                {
                    con::error("Image \"{}\": the record file is not an image record of version 1", assetName);
                    return std::nullopt;
                }
                jRoot.get_to(jRecord);
            }
            catch (const nlohmann::json::exception& e)
            {
                con::error("Image \"{}\": the record file is not valid: {}", assetName, e.what());
                return std::nullopt;
            }

            std::vector<std::uint8_t> record(image::iw5xenon::GFX_IMAGE_RECORD_SIZE);
            if (jRecord.record.size() != record.size() * 2u)
            {
                con::error("Image \"{}\": the image record must be {} hex digits", assetName, record.size() * 2u);
                return std::nullopt;
            }
            for (auto i = 0u; i < record.size(); i++)
            {
                const auto* digits = jRecord.record.data() + i * 2u;
                const auto [end, error] = std::from_chars(digits, digits + 2, record[i], 16);
                if (error != std::errc() || end != digits + 2)
                {
                    con::error("Image \"{}\": the image record is not hex", assetName);
                    return std::nullopt;
                }
            }
            return record;
        }

        // The image is rebuilt as the zone held it: its record with the streamed flag set and no pixels, and its
        // records of the streamed-image table, which the zone writer gives the header in write order.
        Image* LoadStream(const std::string& assetName, std::istream& stream) const
        {
            JsonImageStream jStream;
            try
            {
                const auto jRoot = nlohmann::json::parse(stream);
                if (jRoot.value("_type", "") != "imageStream" || jRoot.value("_version", 0) != 1)
                {
                    con::error("Image \"{}\": the stream file is not an image stream of version 1", assetName);
                    return nullptr;
                }
                jRoot.get_to(jStream);
            }
            catch (const nlohmann::json::exception& e)
            {
                con::error("Image \"{}\": the stream file is not valid: {}", assetName, e.what());
                return nullptr;
            }

            std::uint8_t record[sizeof(ImageWire)];
            if (jStream.record.size() != sizeof(record) * 2u)
            {
                con::error("Image \"{}\": the stream record must be {} hex digits", assetName, sizeof(record) * 2u);
                return nullptr;
            }
            for (auto i = 0u; i < sizeof(record); i++)
            {
                const auto* digits = jStream.record.data() + i * 2u;
                const auto [end, error] = std::from_chars(digits, digits + 2, record[i], 16);
                if (error != std::errc() || end != digits + 2)
                {
                    con::error("Image \"{}\": the stream record is not hex", assetName);
                    return nullptr;
                }
            }
            if (record[0x47u] == 0u)
            {
                con::error("Image \"{}\": the stream record is not marked streamed (+0x47)", assetName);
                return nullptr;
            }

            const auto languages = static_cast<unsigned>(std::popcount(jStream.languageFlags & 0x7FFFu));
            if (languages == 0u || jStream.languages.size() != languages)
            {
                con::error("Image \"{}\": the stream file needs one part list per language of its flags {:#x}", assetName, jStream.languageFlags);
                return nullptr;
            }

            auto* image = m_memory.Alloc<Image>();
            std::memset(image, 0, sizeof(*image));
            image->name = m_memory.Dup(assetName.c_str());
            std::memcpy(image->opaque00To38, record, sizeof(image->opaque00To38));
            image->selectorBytePlus39 = record[0x39u];
            std::memcpy(image->opaque3ATo3B, &record[0x3Au], sizeof(image->opaque3ATo3B));
            image->byteCountPlus3C = static_cast<std::uint32_t>(record[0x3Cu]) << 24u | static_cast<std::uint32_t>(record[0x3Du]) << 16u
                                     | static_cast<std::uint32_t>(record[0x3Eu]) << 8u | record[0x3Fu];
            std::memcpy(image->opaque40To47, &record[0x40u], sizeof(image->opaque40To47));
            std::memcpy(image->opaque4CTo6B, &record[0x4Cu], sizeof(image->opaque4CTo6B));

            image->streamLanguageFlags = jStream.languageFlags;
            image->streamFileNames = m_memory.Alloc<std::uint8_t>(languages * IMAGE_STREAM_PARTS * IMAGE_STREAM_RECORD_SIZE);
            for (auto language = 0u; language < languages; language++)
            {
                const auto& parts = jStream.languages[language];
                if (parts.size() != IMAGE_STREAM_PARTS)
                {
                    con::error(
                        "Image \"{}\": language {} of the stream file lists {} parts, {} expected", assetName, language, parts.size(), IMAGE_STREAM_PARTS);
                    return nullptr;
                }
                for (auto part = 0u; part < IMAGE_STREAM_PARTS; part++)
                {
                    if (parts[part].end < parts[part].start)
                    {
                        con::error("Image \"{}\": stream part {} ends before it starts", assetName, part);
                        return nullptr;
                    }
                    auto* out = image->streamFileNames + (language * IMAGE_STREAM_PARTS + part) * IMAGE_STREAM_RECORD_SIZE;
                    WriteBigEndian32(out, parts[part].pak);
                    WriteBigEndian32(out + 4u, parts[part].start);
                    WriteBigEndian32(out + 8u, parts[part].end);
                }
            }

            return image;
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace image
{
    std::unique_ptr<AssetCreator<AssetImage>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<ImageLoader>(memory, searchPath);
    }
} // namespace image
