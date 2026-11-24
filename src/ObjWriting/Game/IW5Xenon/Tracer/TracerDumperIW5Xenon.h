#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace tracer
{
    // Dumps tracers as IW5 info strings through the IW5 tracer dumper.
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetTracer>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetTracer::Type>& asset) override;
    };
} // namespace tracer
