#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace IW5Xenon
{
    class Loader_PhysPreset final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_PhysPreset(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<IW5::PhysPreset>* Load(IW5::PhysPreset** asset);

    private:
        void LoadPointer(IW5::PhysPreset** asset);
        void LoadStructure(IW5::PhysPreset& asset);
        void LoadBody(IW5::PhysPreset& asset);
        XAssetInfo<IW5::PhysPreset>* Link(IW5::PhysPreset** asset);

        XAssetInfo<IW5::PhysPreset>* m_asset_info;
    };
} // namespace IW5Xenon
