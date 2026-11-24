#pragma once
#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/GfxWorldTypesIW5Xenon.h"

namespace IW5Xenon
{
    class Loader_GfxWorld final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_GfxWorld(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<GfxWorld>* Load(GfxWorld** asset);

    private:
        GfxWorld* LoadInline();
        void LoadGeometry(GfxWorld& world);
        void LoadDraw(GfxWorldDraw& draw);
        void LoadLighting(GfxWorld& world);
        void LoadVisibility(GfxWorld& world);
        void LoadBuffer(GfxWorldBuffer& buffer, std::uint32_t selector, std::uint64_t bytes, unsigned alignment);
        void LoadRuntime(GfxWorldBuffer& buffer, std::uint32_t selector, std::uint64_t bytes, unsigned alignment);
        void LoadPlanes(GfxWorldBuffer& buffer, std::uint32_t selector, std::uint32_t count);
        void LoadModelIndices(GfxWorldBuffer& buffer, std::uint32_t selector, std::uint16_t count);
        template<typename T>
        const std::uint8_t* LoadArray(GfxWorldArray<T>& array, std::uint32_t selector, std::uint32_t count, unsigned alignment, bool registerRootLookup = true);
        void LoadImage(Image*& image, std::uint32_t selector, const void* wire);
        void LoadMaterial(Material*& material, std::uint32_t selector, const void* wire);
        void LoadModel(XModel*& model, std::uint32_t selector, const void* wire);
        void AddDependency(XAssetInfoGeneric* info);
        std::vector<XAssetInfoGeneric*> m_dependencies;
    };
} // namespace IW5Xenon
