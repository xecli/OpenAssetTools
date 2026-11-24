#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace string_table
{
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetStringTable>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetStringTable::Type>& asset) override;
    };
} // namespace string_table
