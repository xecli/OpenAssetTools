#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace glass_world
{
    // Writes glassworld/<name>.json and its blobs (Game/IW5Xenon/World/WorldFileIW5Xenon.h).
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetGlassWorld>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetGlassWorld::Type>& asset) override;
    };
} // namespace glass_world
