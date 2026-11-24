#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/TechniqueTypesIW5Xenon.h"

#include <vector>

namespace IW5Xenon
{
    class Loader_TechniqueSet final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_TechniqueSet(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<TechniqueSet>* Load(TechniqueSet** asset);

    private:
        void LoadPointer(TechniqueSet** asset);
        void LoadStructure(TechniqueSet& asset);
        void LoadBody(TechniqueSet& asset);
        void LoadTechnique(MaterialTechnique** technique);
        void LoadPasses(MaterialPass*& passes, std::uint16_t count);
        void LoadPassBody(MaterialPass& pass);
        void LoadArguments(ShaderArgument*& args, std::uint8_t perPrim, std::uint8_t perObj, std::uint8_t stable);
        void LoadLiteralArgument(ShaderArgument& argument);
        void LoadString(const char** value);
        XAssetInfo<TechniqueSet>* Link(TechniqueSet** asset);

        XAssetInfo<TechniqueSet>* m_asset_info;
        std::vector<XAssetInfoGeneric*> m_dependencies;
    };
} // namespace IW5Xenon
