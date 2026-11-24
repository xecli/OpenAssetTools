#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace script
{
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetScript>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetScript::Type>& asset) override;
    };
} // namespace script
