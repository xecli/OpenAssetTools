#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace menu
{
    class MenuDumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetMenu>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetMenu::Type>& asset) override;
    };
} // namespace menu
