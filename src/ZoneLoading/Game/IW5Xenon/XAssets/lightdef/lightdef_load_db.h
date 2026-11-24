#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/LightDefTypesIW5Xenon.h"

namespace IW5Xenon
{
    class Loader_LightDef final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_LightDef(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<LightDef>* Load(LightDef** asset);

    private:
        void LoadInline(LightDef** asset);
        XAssetInfo<LightDef>* m_asset_info;
    };
} // namespace IW5Xenon
