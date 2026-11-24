#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace map_ents
{
    // Xbox 360 zones store the map entities inside the clipmap instead of as an asset of their own,
    // so the entity string is dumped from the clipmap that carries it.
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetClipMap>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetClipMap::Type>& asset) override;
    };
} // namespace map_ents
