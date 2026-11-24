#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace vehicle_track
{
    // Writes vehicletrack/<name>.json (Game/IW5Xenon/World/WorldFileIW5Xenon.h).
    class DumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetVehicleTrack>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetVehicleTrack::Type>& asset) override;
    };
} // namespace vehicle_track
