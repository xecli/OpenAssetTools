#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace gfx_world
{
    // Writes gfxworld/<name>.json and its blobs (Game/IW5Xenon/World/WorldFileIW5Xenon.h).
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetGfxWorld>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetGfxWorld::Type>& asset) override;
    };
} // namespace gfx_world
