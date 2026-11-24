#include "LoaderRawFileIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Pool/GlobalAssetPool.h"
#include "Utils/Logging/Log.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <format>
#include <iostream>
#include <vector>
#include <zlib.h>

using namespace IW5Xenon;

namespace
{
    constexpr size_t COMPRESSED_BUFFER_SIZE_PADDING = 64;

    class RawFileLoader final : public AssetCreator<AssetRawFile>
    {
    public:
        RawFileLoader(MemoryManager& memory, ISearchPath& searchPath, Zone& zone, const bool zoneRawFile)
            : m_memory(memory),
              m_search_path(searchPath),
              m_zone(zone),
              m_zone_raw_file(zoneRawFile)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            std::vector<char> content;
            if (m_zone_raw_file)
            {
                // The game's linker gives every zone an empty rawfile named after the zone, which has no file.
                if (assetName != m_zone.m_name)
                    return AssetCreationResult::NoAction();
            }
            else
            {
                // The dumper stores a rawfile named '*' as '_', a name Windows can hold.
                auto file = m_search_path.Open(assetName);
                if (!file.IsOpen() && assetName.find('*') != std::string::npos)
                {
                    auto fileName = assetName;
                    std::ranges::replace(fileName, '*', '_');
                    file = m_search_path.Open(fileName);
                }
                if (!file.IsOpen())
                    return AssetCreationResult::NoAction();

                content.resize(static_cast<size_t>(file.m_length));
                file.m_stream->read(content.data(), file.m_length);
                if (file.m_stream->gcount() != file.m_length)
                    return AssetCreationResult::Failure();
            }

            const auto compressionBufferSize = content.size() + COMPRESSED_BUFFER_SIZE_PADDING;
            auto* compressedBuffer = m_memory.Alloc<char>(compressionBufferSize);

            z_stream_s zs{};

            zs.zalloc = Z_NULL;
            zs.zfree = Z_NULL;
            zs.opaque = Z_NULL;
            zs.avail_in = static_cast<uInt>(content.size());
            zs.avail_out = static_cast<unsigned>(compressionBufferSize);
            zs.next_in = reinterpret_cast<const Bytef*>(content.data());
            zs.next_out = reinterpret_cast<Bytef*>(compressedBuffer);

            // The game's linker compresses rawfiles at the best compression level.
            int ret = deflateInit(&zs, Z_BEST_COMPRESSION);

            if (ret != Z_OK)
                throw std::runtime_error("Initializing deflate failed");

            ret = deflate(&zs, Z_FINISH);

            if (ret != Z_STREAM_END)
            {
                con::error("Deflate failed for loading rawfile \"{}\"", assetName);
                deflateEnd(&zs);
                return AssetCreationResult::Failure();
            }

            const auto compressedSize = compressionBufferSize - zs.avail_out;

            auto* rawFile = m_memory.Alloc<IW5::RawFile>();
            rawFile->name = m_memory.Dup(assetName.c_str());
            rawFile->compressedLen = static_cast<int>(compressedSize);
            rawFile->len = static_cast<int>(content.size());
            rawFile->buffer = static_cast<const char*>(compressedBuffer);

            deflateEnd(&zs);

            return AssetCreationResult::Success(context.AddAsset<AssetRawFile>(assetName, rawFile));
        }

    private:
        MemoryManager& m_memory;
        ISearchPath& m_search_path;
        Zone& m_zone;
        bool m_zone_raw_file;
    };
} // namespace

namespace raw_file
{
    std::unique_ptr<AssetCreator<AssetRawFile>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
    {
        return std::make_unique<RawFileLoader>(memory, searchPath, zone, false);
    }

    std::unique_ptr<AssetCreator<AssetRawFile>> CreateZoneRawFileCreatorIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
    {
        return std::make_unique<RawFileLoader>(memory, searchPath, zone, true);
    }
} // namespace raw_file
