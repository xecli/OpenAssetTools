#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <memory>

namespace image
{
    std::unique_ptr<AssetCreator<IW5Xenon::AssetImage>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath);
} // namespace image
