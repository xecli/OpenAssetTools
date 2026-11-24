#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <memory>

namespace xmodel
{
    std::unique_ptr<AssetCreator<IW5Xenon::AssetXModel>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone);
} // namespace xmodel
