#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace impact_fx
{
    class JsonDumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetImpactFx>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetImpactFx::Type>& asset) override;
    };
} // namespace impact_fx
