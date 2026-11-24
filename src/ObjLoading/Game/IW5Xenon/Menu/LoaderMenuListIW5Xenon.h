#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <memory>

namespace menu
{
    std::unique_ptr<AssetCreator<IW5Xenon::AssetMenuList>> CreateMenuListLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath);
}
