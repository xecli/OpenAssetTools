#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <memory>

namespace vehicle_track
{
    // Creates the asset from vehicletrack/<name>.json (Game/IW5Xenon/World/WorldFileIW5Xenon.h).
    std::unique_ptr<AssetCreator<IW5Xenon::AssetVehicleTrack>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath);
} // namespace vehicle_track
