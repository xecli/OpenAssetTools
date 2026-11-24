#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace font
{
    class JsonDumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetFont>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetFont::Type>& asset) override;
    };
} // namespace font
