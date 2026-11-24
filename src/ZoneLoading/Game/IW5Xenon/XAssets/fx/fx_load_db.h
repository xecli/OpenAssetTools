#pragma once
#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/FxTypesIW5Xenon.h"

namespace IW5Xenon
{
    class Loader_FxEffectDef final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_FxEffectDef(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<FxEffectDef>* Load(FxEffectDef** asset);

    private:
        FxEffectDef* LoadInline();
        void LoadElement(FxElement& element, const void* wire);
        void LoadVisual(FxVisual& visual, std::uint32_t selector, const void* wire, unsigned type);
        void LoadName(const char*& name, asset_type_t type);
        void LoadBuffer(std::uint8_t*& pointer, size_t bytes, unsigned alignment);
        void AddDependency(XAssetInfoGeneric* info);
        std::vector<XAssetInfoGeneric*> m_dependencies;
        std::vector<IndirectAssetReference> m_names;
    };
} // namespace IW5Xenon
