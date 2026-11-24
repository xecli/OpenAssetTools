#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace IW5Xenon
{
    class Loader_SndDriverGlobals final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_SndDriverGlobals(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<SndDriverGlobals>* Load(SndDriverGlobals** asset);

    private:
        void LoadInline(SndDriverGlobals** asset);
        XAssetInfo<SndDriverGlobals>* m_asset_info;
    };
} // namespace IW5Xenon
