#pragma once

#include "Asset/IAssetCreator.h"
#include "Gdt/IGdtQueryable.h"
#include "InfoString/InfoString.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/Logging/Log.h"

#include <functional>
#include <memory>
#include <string>

namespace IW5Xenon
{
    // Creates an asset from its info string.
    using InfoStringAssetCreator =
        std::function<AssetCreationResult(const std::string& assetName, const InfoString& infoString, AssetCreationContext& context)>;

    // Reads an asset from its raw info string file, like the IW5 raw loaders.
    template<AssetDefinition Asset_t> class RawInfoStringLoader final : public AssetCreator<Asset_t>
    {
    public:
        RawInfoStringLoader(ISearchPath& searchPath, std::string (*fileNameForAsset)(const std::string&), const char* prefix, InfoStringAssetCreator creator)
            : m_search_path(searchPath),
              m_file_name_for_asset(fileNameForAsset),
              m_prefix(prefix),
              m_creator(std::move(creator))
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto fileName = m_file_name_for_asset(assetName);
            const auto file = m_search_path.Open(fileName);
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            InfoString infoString;
            if (!infoString.FromStream(m_prefix, *file.m_stream))
            {
                con::error("Could not parse as info string file: \"{}\"", fileName);
                return AssetCreationResult::Failure();
            }

            return m_creator(assetName, infoString, context);
        }

    private:
        ISearchPath& m_search_path;
        std::string (*m_file_name_for_asset)(const std::string&);
        const char* m_prefix;
        InfoStringAssetCreator m_creator;
    };

    // Reads an asset from its GDT entry, like the IW5 GDT loaders.
    template<AssetDefinition Asset_t> class GdtInfoStringLoader final : public AssetCreator<Asset_t>
    {
    public:
        GdtInfoStringLoader(IGdtQueryable& gdt, const char* gdfFileName, InfoStringAssetCreator creator)
            : m_gdt(gdt),
              m_gdf_file_name(gdfFileName),
              m_creator(std::move(creator))
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto* gdtEntry = m_gdt.GetGdtEntryByGdfAndName(m_gdf_file_name, assetName);
            if (gdtEntry == nullptr)
                return AssetCreationResult::NoAction();

            InfoString infoString;
            if (!infoString.FromGdtProperties(*gdtEntry))
            {
                con::error("Failed to read {} gdt entry: \"{}\"", m_gdf_file_name, assetName);
                return AssetCreationResult::Failure();
            }

            return m_creator(assetName, infoString, context);
        }

    private:
        IGdtQueryable& m_gdt;
        const char* m_gdf_file_name;
        InfoStringAssetCreator m_creator;
    };
} // namespace IW5Xenon
