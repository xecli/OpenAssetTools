#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <memory>

namespace xmodel
{
    // Creates an IW5 Xbox 360 model from its IW5 model JSON and the glTF files of its LODs, as IW5 PC builds a model,
    // with the console vertex layout and the surfaces of each LOD as an XModelSurfs named <model>_lod<n>.
    std::unique_ptr<AssetCreator<IW5Xenon::AssetXModel>> CreateGltfLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone);
} // namespace xmodel
