#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/VehicleTypesIW5Xenon.h"

namespace IW5Xenon
{
    class Loader_Vehicle final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_Vehicle(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<Vehicle>* Load(Vehicle** asset);

    private:
        void LoadInline(Vehicle** asset);
        XAssetInfo<Vehicle>* m_asset_info;
    };
} // namespace IW5Xenon
