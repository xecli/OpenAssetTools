#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Gdt/IGdtQueryable.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <memory>

namespace phys_preset
{
    std::unique_ptr<AssetCreator<IW5Xenon::AssetPhysPreset>> CreateRawLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone);
    std::unique_ptr<AssetCreator<IW5Xenon::AssetPhysPreset>> CreateGdtLoaderIW5Xenon(MemoryManager& memory, IGdtQueryable& gdt, Zone& zone);
} // namespace phys_preset
