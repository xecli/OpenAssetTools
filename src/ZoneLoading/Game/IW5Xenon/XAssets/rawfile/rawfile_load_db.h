#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace IW5Xenon
{
    class Loader_RawFile final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_RawFile(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<IW5::RawFile>* Load(IW5::RawFile** asset);

    private:
        void LoadStructure(IW5::RawFile& asset);
        void LoadBody(IW5::RawFile& asset);
        void LoadPointer(IW5::RawFile** asset);
        XAssetInfo<IW5::RawFile>* Link(IW5::RawFile** asset);

        XAssetInfo<IW5::RawFile>* m_asset_info;
    };
} // namespace IW5Xenon
