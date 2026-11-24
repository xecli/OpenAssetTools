#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace fx
{
    class JsonDumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetFx>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetFx::Type>& asset) override;
    };
} // namespace fx
