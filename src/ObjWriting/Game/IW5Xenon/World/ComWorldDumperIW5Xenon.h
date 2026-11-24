#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace com_world
{
    // Writes comworld/<name>.json and its blobs (Game/IW5Xenon/World/WorldFileIW5Xenon.h).
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetComWorld>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetComWorld::Type>& asset) override;
    };
} // namespace com_world
