#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <memory>

namespace techset
{
    // Loads an Xbox 360 pixel shader from its dumped program files, shader_bin/ps_<name>.cached.bin and
    // shader_bin/ps_<name>.physical.bin. The programs are precompiled Xenon microcode and are stored unchanged.
    std::unique_ptr<AssetCreator<IW5Xenon::AssetPixelShader>> CreatePixelShaderLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath);

    // Reads both parts of a Xbox 360 shader program. Returns false and leaves the program empty when neither part
    // exists; sets failure when a part cannot be read or is too large to be stored.
    bool LoadShaderProgramIW5Xenon(MemoryManager& memory,
                                   ISearchPath& searchPath,
                                   const std::string& cachedFileName,
                                   const std::string& physicalFileName,
                                   IW5Xenon::ShaderLoadDef& program,
                                   bool& failure);
} // namespace techset
