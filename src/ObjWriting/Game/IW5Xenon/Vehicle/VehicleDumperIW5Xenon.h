#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace vehicle
{
    // Dumps vehicles as IW5 info strings through the IW5 vehicle dumper.
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetVehicle>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetVehicle::Type>& asset) override;
    };
} // namespace vehicle
