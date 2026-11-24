#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace xanim
{
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetXAnim>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetXAnim::Type>& asset) override;
    };
} // namespace xanim
