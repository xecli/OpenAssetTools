#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"
#include "Zone/Zone.h"

#include <memory>

namespace sound
{
    // Creates a sound alias list from its table (soundaliases/<name>.csv), as the sound alias dumper writes it.
    std::unique_ptr<AssetCreator<IW5Xenon::AssetSound>> CreateAliasLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone);
} // namespace sound
