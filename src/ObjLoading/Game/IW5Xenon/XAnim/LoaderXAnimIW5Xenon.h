#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"
#include "XAnim/XAnimCommon.h"

#include <memory>
#include <optional>
#include <string>

namespace xanim
{
    std::unique_ptr<AssetCreator<IW5Xenon::AssetXAnim>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone);

    // Fills console parts (except the name) from an animation read from a file: the IW5 PC streams with the
    // rotations packed. Returns an error message on failure.
    std::optional<std::string> ConvertCommonXAnimIW5Xenon(IW5Xenon::XAnimParts& parts,
                                                          CommonXAnimParts& commonParts,
                                                          MemoryManager& memory,
                                                          ZoneScriptStrings& scriptStrings,
                                                          std::vector<scr_string_t>& usedScriptStrings);
} // namespace xanim
