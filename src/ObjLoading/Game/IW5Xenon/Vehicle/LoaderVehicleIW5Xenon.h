#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Gdt/IGdtQueryable.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <memory>

namespace vehicle
{
    std::unique_ptr<AssetCreator<IW5Xenon::AssetVehicle>> CreateRawLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone);
    std::unique_ptr<AssetCreator<IW5Xenon::AssetVehicle>> CreateGdtLoaderIW5Xenon(MemoryManager& memory, IGdtQueryable& gdt, Zone& zone);
} // namespace vehicle
