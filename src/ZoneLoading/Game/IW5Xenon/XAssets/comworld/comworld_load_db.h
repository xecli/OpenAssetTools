#pragma once
#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/WorldTypesIW5Xenon.h"

namespace IW5Xenon
{
    class Loader_ComWorld final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_ComWorld(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<ComWorld>* Load(ComWorld** asset);

    private:
        ComWorld* LoadInline();
    };
} // namespace IW5Xenon
