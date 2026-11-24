#pragma once

#include "Game/IW5/IW5.h"
#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Loading/AssetLoader.h"

namespace IW5Xenon
{
    class Loader_MenuList final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_MenuList(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<IW5::MenuList>* Load(IW5::MenuList** pAsset);

    private:
        void LoadInline(IW5::MenuList** pAsset);
        XAssetInfo<IW5::MenuList>* m_asset_info;
    };
} // namespace IW5Xenon
