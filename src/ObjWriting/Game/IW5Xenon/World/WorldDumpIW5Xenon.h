#pragma once

#include "Dumping/AssetDumpingContext.h"
#include "Game/IW5Xenon/World/WorldFileIW5Xenon.h"

#include <iomanip>
#include <nlohmann/json.hpp>
#include <string>

namespace IW5Xenon
{
    inline nlohmann::ordered_json WorldJsonHeader(const char* type)
    {
        nlohmann::ordered_json j;
        j["_type"] = type;
        j["_version"] = 1;
        j["_game"] = "iw5xenon";
        return j;
    }

    // Writes <folder>/<name>.json and, when the file names any blob, <folder>/<name>.bin.
    inline void WriteWorldFiles(
        const AssetDumpingContext& context, const char* folder, const std::string& assetName, const nlohmann::ordered_json& j, const WorldBlobWriter& blobs)
    {
        if (const auto file = context.OpenAssetFile(GetWorldJsonFileName(folder, assetName)))
            *file << std::setw(4) << j << "\n";
        if (!blobs.Data().empty())
        {
            if (const auto file = context.OpenAssetFile(GetWorldBinFileName(folder, assetName)))
                file->write(blobs.Data().data(), static_cast<std::streamsize>(blobs.Data().size()));
        }
    }

    inline nlohmann::ordered_json WorldName(const char* name)
    {
        return name ? nlohmann::ordered_json(name) : nlohmann::ordered_json();
    }

    // The name of a referenced asset (without the leading ',' of an asset reference); null for no asset.
    inline nlohmann::ordered_json WorldAssetName(const char* name)
    {
        if (!name)
            return nullptr;
        return name[0] == ',' ? std::string(&name[1]) : std::string(name);
    }

    template<typename AssetType> nlohmann::ordered_json WorldAsset(typename AssetType::Type* asset)
    {
        if (!asset)
            return nullptr;
        return WorldAssetName(AssetNameAccessor<AssetType>::GetAssetName(*asset));
    }
} // namespace IW5Xenon
