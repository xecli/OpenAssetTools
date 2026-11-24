#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/FontTypesIW5Xenon.h"

namespace IW5Xenon
{
    class Loader_Font final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_Font(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<Font>* Load(Font** asset);

    private:
        void LoadInline(Font** asset);
        void LoadGlyphs(Glyph*& glyphs, size_t count);
        XAssetInfo<Font>* m_asset_info;
    };
} // namespace IW5Xenon
