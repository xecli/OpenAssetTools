#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/ImageTypesIW5Xenon.h"

namespace IW5Xenon
{
    class Loader_Image final : public AssetLoaderIW5Xenon
    {
    public:
        static bool IsStreamed(const Image& image);
        Loader_Image(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<Image>* Load(Image** asset);

    private:
        void LoadPointer(Image** asset);
        void LoadInline(Image** asset);
        void LoadPixels(Image& asset);
        void AssignStreamRecords(Image& image);
        XAssetInfo<Image>* Link(Image** asset);

        XAssetInfo<Image>* m_asset_info;
    };
} // namespace IW5Xenon
