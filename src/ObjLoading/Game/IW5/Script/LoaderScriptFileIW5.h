#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5/IW5.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <cstdint>
#include <istream>
#include <memory>
#include <string>

namespace script
{
    // Reads a .gscbin file of the given length into scriptFile. A game whose scripts may have no compressed source or no
    // bytecode allows empty buffers.
    bool LoadGscBinIW5(
        const std::string& assetName, std::istream& stream, int64_t length, MemoryManager& memory, IW5::ScriptFile& scriptFile, bool allowEmptyBuffers);

    std::unique_ptr<AssetCreator<IW5::AssetScript>> CreateLoaderIW5(MemoryManager& memory, ISearchPath& searchPath);
} // namespace script
