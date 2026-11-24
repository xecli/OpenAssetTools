#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"
#include "Zone/Zone.h"

#include <memory>

namespace raw_file
{
    std::unique_ptr<AssetCreator<IW5Xenon::AssetRawFile>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone);

    // Creates the empty rawfile the game's linker gives every zone, named after the zone, when neither a file nor a
    // loaded zone provides it: it is added after the creators that take assets from loaded zones.
    std::unique_ptr<AssetCreator<IW5Xenon::AssetRawFile>> CreateZoneRawFileCreatorIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone);
} // namespace raw_file
