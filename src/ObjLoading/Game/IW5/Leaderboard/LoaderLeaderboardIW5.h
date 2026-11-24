#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5/IW5.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <istream>
#include <memory>

namespace leaderboard
{
    // Reads a leaderboard JSON file into leaderboardDef, whose name must already be set.
    bool LoadJsonIW5(std::istream& stream, MemoryManager& memory, IW5::LeaderboardDef& leaderboardDef);

    std::unique_ptr<AssetCreator<IW5::AssetLeaderboard>> CreateLoaderIW5(MemoryManager& memory, ISearchPath& searchPath);
} // namespace leaderboard
