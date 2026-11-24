#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace snd_driver_globals
{
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetSndDriverGlobals>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetSndDriverGlobals::Type>& asset) override;
    };
} // namespace snd_driver_globals
