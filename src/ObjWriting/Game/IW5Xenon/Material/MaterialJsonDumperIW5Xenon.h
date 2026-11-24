#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace material
{
    class JsonDumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetMaterial>
    {
    public:
        void Dump(AssetDumpingContext& context) override;

    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetMaterial::Type>& asset) override;
    };
} // namespace material
