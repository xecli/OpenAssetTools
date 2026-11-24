#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/AudioTypesIW5Xenon.h"

namespace IW5Xenon
{
    class Loader_LoadedSound final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_LoadedSound(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<LoadedSound>* Load(LoadedSound** asset);

    private:
        void LoadInline(LoadedSound** asset);
        XAssetInfo<LoadedSound>* m_asset_info;
    };
} // namespace IW5Xenon
