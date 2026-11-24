#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace IW5Xenon
{
    // TU24 LeaderboardDef: the 32-bit layout matches the PC build (32-byte root, 40-byte columns), stored big-endian.
    class Loader_LeaderboardDef final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_LeaderboardDef(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<IW5::LeaderboardDef>* Load(IW5::LeaderboardDef** asset);

    private:
        void LoadInline(IW5::LeaderboardDef** asset);
        XAssetInfo<IW5::LeaderboardDef>* m_asset_info;
    };
} // namespace IW5Xenon
