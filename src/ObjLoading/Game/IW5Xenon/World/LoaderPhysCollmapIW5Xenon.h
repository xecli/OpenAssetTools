#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <memory>

namespace phys_collmap
{
    // Creates the asset from physcollmap/<name>.json (Game/IW5Xenon/World/WorldFileIW5Xenon.h).
    std::unique_ptr<AssetCreator<IW5Xenon::AssetPhysCollMap>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath);
} // namespace phys_collmap
