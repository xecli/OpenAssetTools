#pragma once
#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/PhysicsTypesIW5Xenon.h"

namespace IW5Xenon
{
    class Loader_PhysCollmap final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_PhysCollmap(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<PhysCollmap>* Load(PhysCollmap** asset);

    private:
        PhysCollmap* LoadInline();
        PhysicsBrush* LoadBrush();
        void LoadPlanes(PhysicsPlane*& planes, size_t count);
    };
} // namespace IW5Xenon
