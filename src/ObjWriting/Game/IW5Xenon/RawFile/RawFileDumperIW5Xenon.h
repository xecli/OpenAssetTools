#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace raw_file
{
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetRawFile>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetRawFile::Type>& asset) override;
    };
} // namespace raw_file
