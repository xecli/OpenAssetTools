#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace weapon
{
    // Dumps weapons as IW5 info strings (and their accuracy graphs) through the IW5 weapon dumper.
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetWeapon>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetWeapon::Type>& asset) override;
    };
} // namespace weapon
