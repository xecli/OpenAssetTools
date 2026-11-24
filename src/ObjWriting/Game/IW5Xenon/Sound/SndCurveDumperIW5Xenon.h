#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace sound_curve
{
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetSoundCurve>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetSoundCurve::Type>& asset) override;
    };
} // namespace sound_curve
