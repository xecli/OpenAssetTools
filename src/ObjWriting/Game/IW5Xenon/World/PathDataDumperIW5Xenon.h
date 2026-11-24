#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace path_data
{
    // Writes pathdata/<name>.json and its .bin (Game/IW5Xenon/World/WorldFileIW5Xenon.h).
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetPathData>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetPathData::Type>& asset) override;
    };
} // namespace path_data
