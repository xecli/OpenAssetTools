#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace addon_map_ents
{
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetAddonMapEnts>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetAddonMapEnts::Type>& asset) override;
    };
} // namespace addon_map_ents
