#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace IW5Xenon
{
    // TU24 SurfaceFxTable: name + 6 SurfaceFxEntry records of SURF_TYPE_COUNT FxEffectDef
    // references each. Same layout as the PC build, 32-bit big-endian.
    class Loader_SurfaceFxTable final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_SurfaceFxTable(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<SurfaceFxTable>* Load(SurfaceFxTable** asset);

    private:
        void LoadInline(SurfaceFxTable** asset);
        XAssetInfo<SurfaceFxTable>* m_asset_info;
    };
} // namespace IW5Xenon
