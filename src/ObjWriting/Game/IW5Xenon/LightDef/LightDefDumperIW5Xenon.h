#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace light_def
{
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetLightDef>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetLightDef::Type>& asset) override;
    };
} // namespace light_def
