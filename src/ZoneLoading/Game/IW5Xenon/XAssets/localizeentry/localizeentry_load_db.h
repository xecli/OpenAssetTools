#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"

namespace IW5Xenon
{
    class Loader_LocalizeEntry final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_LocalizeEntry(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<IW5::LocalizeEntry>* Load(IW5::LocalizeEntry** asset);

    private:
        void LoadStructure(IW5::LocalizeEntry& asset);
        void LoadBody(IW5::LocalizeEntry& asset);
        void LoadPointer(IW5::LocalizeEntry** asset);
        XAssetInfo<IW5::LocalizeEntry>* Link(IW5::LocalizeEntry** asset);

        XAssetInfo<IW5::LocalizeEntry>* m_asset_info;
    };
} // namespace IW5Xenon
