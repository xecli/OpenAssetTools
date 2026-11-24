#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"
#include "Zone/Zone.h"

#include <memory>

namespace path_data
{
    // Creates the asset from pathdata/<name>.json and its .bin (Game/IW5Xenon/World/WorldFileIW5Xenon.h); script strings are
    // added to the zone's table.
    std::unique_ptr<AssetCreator<IW5Xenon::AssetPathData>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone);
} // namespace path_data
