#pragma once

#include "Asset/IAssetCreator.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <memory>

namespace techset
{
    // Compiles an Xbox 360 technique set from its techsets/<name>.techset file, in the same format as IW5 PC.
    std::unique_ptr<IAssetCreator> CreateTechsetCompilerIW5Xenon(MemoryManager& memory, ISearchPath& searchPath);
} // namespace techset
