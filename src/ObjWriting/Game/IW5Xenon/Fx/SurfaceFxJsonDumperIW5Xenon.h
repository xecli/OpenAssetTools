#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace surface_fx
{
    // Writes surfacefx/<name>.json (Game/IW5Xenon/Fx/JsonSurfaceFxIW5Xenon.h).
    class JsonDumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetSurfaceFx>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetSurfaceFx::Type>& asset) override;
    };
} // namespace surface_fx
