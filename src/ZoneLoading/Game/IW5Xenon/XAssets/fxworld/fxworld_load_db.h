#pragma once
#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/FxWorldTypesIW5Xenon.h"

namespace IW5Xenon
{
    class Loader_FxWorld final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_FxWorld(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<FxWorld>* Load(FxWorld** asset);

    private:
        FxWorld* LoadInline();
        void AddDependency(XAssetInfoGeneric* info);
        void LoadBuffer(GlassBuffer& buffer, std::uint32_t selector, std::uint64_t bytes, unsigned alignment);
        std::vector<XAssetInfoGeneric*> m_dependencies;
    };
} // namespace IW5Xenon
