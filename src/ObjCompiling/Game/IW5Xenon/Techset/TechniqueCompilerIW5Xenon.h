#pragma once

#include "Asset/IAssetCreator.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <memory>

namespace techset
{
    // Compiles an Xbox 360 technique from its techniques/<name>.tech file. The file lists each pass's shaders, vertex
    // declaration and shader arguments as the game stores them; the vertex shader programs are read from shader_bin.
    std::unique_ptr<ISubAssetCreator> CreateTechniqueCompilerIW5Xenon(MemoryManager& memory, ISearchPath& searchPath);
} // namespace techset
