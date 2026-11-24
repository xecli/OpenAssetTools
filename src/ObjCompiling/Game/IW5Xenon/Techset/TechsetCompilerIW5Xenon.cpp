#include "TechsetCompilerIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Techset/TechsetConstantsIW5Xenon.h"
#include "Techset/CommonTechsetLoader.h"
#include "Techset/TechsetCommon.h"
#include "TechsetNamesZoneStateIW5Xenon.h"

#include <algorithm>
#include <utility>

using namespace IW5Xenon;

namespace
{
    // The world vertex format follows from the technique set name, as on IW5 PC: lit world technique sets name their
    // texture ("c") and normal ("n") layers. The Xbox 360 build names lit technique sets "l_..." and has formats with
    // up to five textures.
    std::uint8_t GetWorldVertexFormat(const std::string& name)
    {
        if (!name.starts_with("l_") && !name.contains("_l_") && !name.contains("lit_"))
            return 0u;

        size_t texCount = 0u, normalCount = 0u;
        techset::CountWorldVertFormatParameters(name, texCount, normalCount);

        // 0 and 1 are treated equally
        texCount = std::max(texCount, 1uz);
        normalCount = std::max(normalCount, 1uz);

        // MaterialWorldVertexFormat: TEX_1_NRM_1, TEX_2_NRM_1, TEX_2_NRM_2, TEX_3_NRM_1, ... TEX_5_NRM_3.
        constexpr std::pair<size_t, size_t> FORMATS[]{
            {1u, 1u},
            {2u, 1u},
            {2u, 2u},
            {3u, 1u},
            {3u, 2u},
            {3u, 3u},
            {4u, 1u},
            {4u, 2u},
            {4u, 3u},
            {5u, 1u},
            {5u, 2u},
            {5u, 3u},
        };
        for (auto format = 0u; format < std::extent_v<decltype(FORMATS)>; format++)
        {
            if (FORMATS[format].first == texCount && FORMATS[format].second == normalCount)
                return static_cast<std::uint8_t>(format);
        }

        return 0u;
    }

    class TechsetCompilerIW5Xenon final : public AssetCreator<AssetTechniqueSet>
    {
    public:
        TechsetCompilerIW5Xenon(ISearchPath& searchPath, MemoryManager& memory)
            : m_search_path(searchPath),
              m_memory(memory)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            bool failure = false;
            const auto commonTechset = techset::LoadCommonTechset(assetName, commonTechniqueTypeNames, m_search_path, failure);
            if (!commonTechset)
                return failure ? AssetCreationResult::Failure() : AssetCreationResult::NoAction();

            auto* techset = m_memory.Alloc<TechniqueSet>();
            techset->name = context.GetZoneAssetCreationState<techset::TechsetNamesZoneStateIW5Xenon>().GetName(commonTechset->m_name);
            techset->worldVertFormat = GetWorldVertexFormat(commonTechset->m_name);

            for (auto techniqueIndex = 0u; techniqueIndex < std::extent_v<decltype(TechniqueSet::techniques)>; techniqueIndex++)
            {
                const auto& techniqueName = commonTechset->m_technique_names[techniqueIndex];
                if (techniqueName.empty())
                    continue;

                auto* technique = context.LoadSubAsset<SubAssetTechnique>(techniqueName);
                if (!technique)
                    return AssetCreationResult::Failure();

                techset->techniques[techniqueIndex] = technique->Asset();
            }

            return AssetCreationResult::Success(context.AddAsset(AssetRegistration<AssetTechniqueSet>(assetName, techset)));
        }

    private:
        ISearchPath& m_search_path;
        MemoryManager& m_memory;
    };
} // namespace

namespace techset
{
    std::unique_ptr<IAssetCreator> CreateTechsetCompilerIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<TechsetCompilerIW5Xenon>(searchPath, memory);
    }
} // namespace techset
