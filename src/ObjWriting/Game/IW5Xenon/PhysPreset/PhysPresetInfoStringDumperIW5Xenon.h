#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace phys_preset
{
    class InfoStringDumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetPhysPreset>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetPhysPreset::Type>& asset) override;
    };
} // namespace phys_preset
