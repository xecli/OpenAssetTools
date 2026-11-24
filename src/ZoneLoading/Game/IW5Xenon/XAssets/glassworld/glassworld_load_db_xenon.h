#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/GlassWorldTypesIW5Xenon.h"

namespace IW5Xenon
{
    class Loader_GlassWorld final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_GlassWorld(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<GlassWorld>* Load(GlassWorld** asset);

    private:
        GlassWorld* LoadInline();
    };
} // namespace IW5Xenon
