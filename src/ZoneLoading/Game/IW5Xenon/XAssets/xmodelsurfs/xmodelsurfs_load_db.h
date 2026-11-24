#pragma once
#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/SurfaceTypesIW5Xenon.h"

namespace IW5Xenon
{
    class Loader_XModelSurfs final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_XModelSurfs(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<XModelSurfs>* Load(XModelSurfs** asset);

    private:
        XModelSurfs* LoadInline();
        void LoadChildren(XSurface& surface);
        void LoadTree(SurfaceCollisionTree*& tree);
        void LoadBuffer(std::uint8_t*& value, size_t count, size_t stride, unsigned alignment, SurfaceBufferKind kind, bool followingOnly = true);
    };
} // namespace IW5Xenon
