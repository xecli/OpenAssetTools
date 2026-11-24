#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <memory>

namespace surface_fx
{
    // Creates the asset from surfacefx/<name>.json (Game/IW5Xenon/Fx/JsonSurfaceFxIW5Xenon.h).
    std::unique_ptr<AssetCreator<IW5Xenon::AssetSurfaceFx>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath);
} // namespace surface_fx
