#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5/IW5.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <istream>
#include <memory>

namespace attachment
{
    // The asset types that the assets an attachment references are loaded as.
    struct ReferencedAssetTypes
    {
        asset_type_t tracer;
        asset_type_t material;
        asset_type_t fx;
        asset_type_t sound;
        asset_type_t xmodel;
    };

    // Reads an attachment JSON file into attachment, whose internal name must already be set. Each pointer field gets
    // the referenced asset as loaded with the given asset types, so a game that stores the IW5 attachment with its own
    // asset types gets its own assets in them.
    bool LoadJsonIW5(std::istream& stream,
                     MemoryManager& memory,
                     AssetCreationContext& context,
                     GenericAssetRegistration& registration,
                     IW5::WeaponAttachment& attachment,
                     const ReferencedAssetTypes& assetTypes);

    std::unique_ptr<AssetCreator<IW5::AssetAttachment>> CreateLoaderIW5(MemoryManager& memory, ISearchPath& searchPath);
} // namespace attachment
