#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace IW5Xenon
{
    class Loader_TracerDef final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_TracerDef(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<TracerDef>* Load(TracerDef** asset);

    private:
        void LoadInline(TracerDef** asset);

        XAssetInfo<TracerDef>* m_asset_info;
    };
} // namespace IW5Xenon
