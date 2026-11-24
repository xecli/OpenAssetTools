#pragma once
#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/ModelTypesIW5Xenon.h"

namespace IW5Xenon
{
    class Loader_XModel final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_XModel(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<XModel>* Load(XModel** asset);

    private:
        XModel* LoadInline(std::vector<XAssetInfoGeneric*>& dependencies);
        void LoadBuffer(std::uint8_t*& pointer, size_t count, size_t stride, unsigned alignment, unsigned kind, bool followingOnly);
    };
} // namespace IW5Xenon
