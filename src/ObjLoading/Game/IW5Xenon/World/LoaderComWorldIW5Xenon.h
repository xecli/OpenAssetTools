#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <memory>

namespace com_world
{
    // Creates the asset from comworld/<name>.json and its blobs (Game/IW5Xenon/World/WorldFileIW5Xenon.h).
    std::unique_ptr<AssetCreator<IW5Xenon::AssetComWorld>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath);
} // namespace com_world
