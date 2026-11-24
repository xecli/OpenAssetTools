#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace IW5Xenon
{
    // TU24 FxImpactTable: name + 15 FxImpactEntry records of (SURF_TYPE_COUNT + FX_FLESHTYPE_COUNT) FxEffectDef
    // references each. Same layout as the PC build, 32-bit big-endian.
    class Loader_FxImpactTable final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_FxImpactTable(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<FxImpactTable>* Load(FxImpactTable** asset);

    private:
        void LoadInline(FxImpactTable** asset);
        XAssetInfo<FxImpactTable>* m_asset_info;
    };
} // namespace IW5Xenon
