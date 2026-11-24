#include "RawFileDumperIW5Xenon.h"

#include "Utils/Logging/Log.h"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <vector>
#include <zlib.h>

using namespace IW5Xenon;

namespace raw_file
{
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetRawFile::Type>& asset)
    {
        const auto* rawFile = asset.Asset();

        // Inflate first: a rawfile whose data inflates to nothing has no content.
        std::vector<char> content;
        if (rawFile->compressedLen > 0)
        {
            z_stream_s zs{};
            if (inflateInit(&zs) != Z_OK)
                throw std::runtime_error("Initializing inflate failed");

            zs.next_in = reinterpret_cast<const Bytef*>(rawFile->buffer);
            zs.avail_in = static_cast<uInt>(rawFile->compressedLen);

            Bytef buffer[0x1000];
            while (zs.avail_in > 0)
            {
                zs.next_out = buffer;
                zs.avail_out = sizeof(buffer);
                const auto ret = inflate(&zs, Z_SYNC_FLUSH);
                if (ret < 0)
                {
                    con::error("Inflate failed when attempting to dump rawfile '{}'", asset.m_name);
                    inflateEnd(&zs);
                    return;
                }
                content.insert(content.end(), reinterpret_cast<char*>(buffer), reinterpret_cast<char*>(buffer) + (sizeof(buffer) - zs.avail_out));
                if (ret == Z_STREAM_END)
                    break;
            }
            inflateEnd(&zs);
        }

        // Every zone carries an empty rawfile named after itself, which the loader creates without a file; writing an empty
        // file for it would block a folder of the same name (ui_mp has a rawfile "ui_mp" next to its ui_mp/ menus). Any
        // other empty rawfile (code_post_gfx's codescripts/$default) is written as an empty file.
        if (content.empty() && asset.m_name == context.m_zone.m_name)
        {
            con::debug("Rawfile '{}' has no content; no file written", asset.m_name);
            return;
        }

        // A rawfile may be named '*', which Windows cannot store as a file name.
        std::string fileName(asset.m_name);
        std::ranges::replace(fileName, '*', '_');

        const auto assetFile = context.OpenAssetFile(fileName);
        if (!assetFile)
            return;
        assetFile->write(content.data(), static_cast<std::streamsize>(content.size()));
    }
} // namespace raw_file
