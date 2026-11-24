#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5/IW5.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <memory>

namespace attachment
{
    // Converts an IW5 attachment whose pointer fields hold IW5 Xbox 360 assets to the IW5 Xbox 360 attachment.
    IW5Xenon::WeaponAttachment* ConvertToIW5Xenon(IW5::WeaponAttachment& attachment, MemoryManager& memory);

    std::unique_ptr<AssetCreator<IW5Xenon::AssetAttachment>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath);
} // namespace attachment
