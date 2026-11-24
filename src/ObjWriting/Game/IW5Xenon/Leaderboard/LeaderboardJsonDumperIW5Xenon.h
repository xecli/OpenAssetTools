#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace leaderboard
{
    class JsonDumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetLeaderboard>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetLeaderboard::Type>& asset) override;
    };
} // namespace leaderboard
