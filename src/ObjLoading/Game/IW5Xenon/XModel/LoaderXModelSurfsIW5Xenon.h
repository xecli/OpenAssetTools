#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <memory>

namespace xmodel_surfs
{
    std::unique_ptr<AssetCreator<IW5Xenon::AssetXModelSurfs>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath);

    // Creates the surfaces named by xmodelsurfs/<name>.json, {"_type": "xmodelsurfs", "_version": 1, "model": <model>}: the
    // surfaces of a LOD of that model, built when the model is (from its JSON and glTF files). A zone may list the
    // surfaces before the model.
    std::unique_ptr<AssetCreator<IW5Xenon::AssetXModelSurfs>> CreateJsonLoaderIW5Xenon(ISearchPath& searchPath, Zone& zone);
} // namespace xmodel_surfs
