#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace IW5Xenon
{
    class Loader_StringTable final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_StringTable(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<IW5::StringTable>* Load(IW5::StringTable** asset);

    private:
        void LoadInline(IW5::StringTable** asset);
        XAssetInfo<IW5::StringTable>* m_asset_info;
    };
} // namespace IW5Xenon
