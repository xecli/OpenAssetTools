#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace structured_data_def
{
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetStructuredDataDefSet>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetStructuredDataDefSet::Type>& asset) override;
    };
} // namespace structured_data_def
