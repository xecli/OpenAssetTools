#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/MaterialTypesIW5Xenon.h"

#include <vector>

namespace IW5Xenon
{
    class Loader_Material final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_Material(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<Material>* Load(Material** asset);

    private:
        void LoadPointer(Material** asset);
        void LoadInline(Material** asset);
        void LoadBody(Material& asset);
        void LoadTextures(MaterialTextureDef*& value, std::uint8_t count);
        void LoadTexture(MaterialTextureDef& value);
        void LoadWater(Water*& value);
        void LoadWaterArray(std::uint8_t*& value, std::uint32_t width, std::uint32_t height);
        void LoadConstants(MaterialConstantDef*& value, std::uint8_t count);
        void LoadStates(MaterialStateBits*& value, std::uint8_t count);
        void LoadSubMaterialNames(const char**& value, std::uint8_t count);
        void CollectDependencies(const Material& asset);
        XAssetInfo<Material>* Link(Material** asset);

        XAssetInfo<Material>* m_asset_info;
        std::vector<XAssetInfoGeneric*> m_dependencies;
    };
} // namespace IW5Xenon
