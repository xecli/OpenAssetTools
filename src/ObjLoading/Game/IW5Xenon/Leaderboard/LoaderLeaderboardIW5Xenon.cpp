#include "LoaderLeaderboardIW5Xenon.h"

#include "Game/IW5/Leaderboard/LoaderLeaderboardIW5.h"
#include "Leaderboard/LeaderboardCommon.h"
#include "Utils/Logging/Log.h"

using namespace IW5Xenon;

namespace
{
    // The Xbox 360 build stores IW5::LeaderboardDef, so the leaderboard JSON is read like the PC one.
    class LeaderboardLoader final : public AssetCreator<AssetLeaderboard>
    {
    public:
        LeaderboardLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto file = m_search_path.Open(leaderboard::GetJsonFileNameForAsset(assetName));
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            auto* leaderboardDef = m_memory.Alloc<IW5::LeaderboardDef>();
            leaderboardDef->name = m_memory.Dup(assetName.c_str());

            if (!leaderboard::LoadJsonIW5(*file.m_stream, m_memory, *leaderboardDef))
            {
                con::error("Failed to load leaderboard \"{}\"", assetName);
                return AssetCreationResult::Failure();
            }

            // The game's linker gives every column a stat name, an empty one when the column has none (all 1,285
            // columns of the stock leaderboards); the JSON leaves an empty stat name out.
            for (auto i = 0; leaderboardDef->columns && i < leaderboardDef->columnCount; i++)
            {
                if (!leaderboardDef->columns[i].statName)
                    leaderboardDef->columns[i].statName = "";
            }

            return AssetCreationResult::Success(context.AddAsset<AssetLeaderboard>(assetName, leaderboardDef));
        }

    private:
        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace leaderboard
{
    std::unique_ptr<AssetCreator<AssetLeaderboard>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<LeaderboardLoader>(memory, searchPath);
    }
} // namespace leaderboard
