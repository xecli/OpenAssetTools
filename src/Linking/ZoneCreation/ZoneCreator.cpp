#include "ZoneCreator.h"

#include "Gdt/GdtLookup.h"
#include "IObjCompiler.h"
#include "IObjLoader.h"
#include "Localize/LocalizeCommon.h"
#include "SearchPath/OutputPathFilesystem.h"
#include "Utils/Logging/Log.h"

#include <algorithm>
#include <cassert>
#include <charconv>
#include <unordered_set>
#include <vector>

namespace
{
    std::unique_ptr<Zone> CreateZone(const ZoneCreationContext& context, const GameId gameId)
    {
        auto zone = std::make_unique<Zone>(context.m_definition->m_name, 0, gameId, gameId == GameId::IW5XENON ? GamePlatform::XBOX : GamePlatform::PC);

        // Optional ">language,<name>" property (names as LocalizeCommon spells them). Writers
        // whose format records the zone's language use it when the assets do not imply one.
        const auto language = context.m_definition->m_properties.m_properties.find("language");
        if (language != context.m_definition->m_properties.m_properties.end())
        {
            auto parsed = GameLanguage::LANGUAGE_NONE;
            for (auto value = static_cast<int>(GameLanguage::LANGUAGE_ENGLISH); value <= static_cast<int>(GameLanguage::LANGUAGE_FULL_JAPANESE); ++value)
            {
                if (LocalizeCommon::GetNameOfLanguage(static_cast<GameLanguage>(value)) == language->second)
                {
                    parsed = static_cast<GameLanguage>(value);
                    break;
                }
            }
            if (parsed == GameLanguage::LANGUAGE_NONE)
            {
                con::error("Zone \"{}\" has unknown language \"{}\"", context.m_definition->m_name, language->second);
                return nullptr;
            }
            zone->m_language = parsed;
        }

        // Optional ">build_time,<FILETIME as hexadecimal>" property, for formats whose header records when the zone was
        // built.
        const auto buildTime = context.m_definition->m_properties.m_properties.find("build_time");
        if (buildTime != context.m_definition->m_properties.m_properties.end())
        {
            const auto& text = buildTime->second;
            std::uint64_t value = 0u;
            const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value, 16);
            if (text.empty() || error != std::errc() || end != text.data() + text.size())
            {
                con::error("Zone \"{}\" has an invalid build time \"{}\"", context.m_definition->m_name, text);
                return nullptr;
            }
            zone->m_build_time = value;
        }
        return zone;
    }

    std::vector<Gdt*> CreateGdtList(const ZoneCreationContext& context)
    {
        std::vector<Gdt*> gdtList;
        gdtList.reserve(context.m_gdt_files.size());
        for (const auto& gdt : context.m_gdt_files)
            gdtList.push_back(gdt.get());

        return gdtList;
    }

    void IgnoreReferencesFromAssets(ZoneCreationContext& context)
    {
        for (const auto& assetEntry : context.m_definition->m_assets)
        {
            if (!assetEntry.m_is_reference)
                continue;

            context.m_ignored_assets.m_entries.emplace_back(assetEntry.m_asset_type, assetEntry.m_asset_name, assetEntry.m_is_reference);
        }
    }

    // An asset created because another names it (a sound a weapon names) is not held by any asset, so it is not written
    // within one: it is listed after the others unless the definition lists it.
    void ListNamedAssets(Zone& zone, const AssetCreationContext& context)
    {
        std::unordered_set<const XAssetInfoGeneric*> listed(zone.m_listed_assets.begin(), zone.m_listed_assets.end());
        for (auto* asset : context.NamedAssets())
        {
            if (listed.emplace(asset).second)
                zone.m_listed_assets.emplace_back(asset);
        }
    }
} // namespace

namespace zone_creator
{
    void InitLookup(const ZoneCreationContext& context, GdtLookup& lookup)
    {
        std::vector<const Gdt*> gdtFiles;
        gdtFiles.reserve(context.m_gdt_files.size());

        for (const auto& gdt : context.m_gdt_files)
        {
            gdtFiles.emplace_back(gdt.get());
        }

        lookup.Initialize(gdtFiles);
    }

    std::unique_ptr<Zone> CreateZoneForDefinition(GameId gameId, ZoneCreationContext& context)
    {
        auto zone = CreateZone(context, gameId);
        if (!zone)
            return nullptr;

        IgnoreReferencesFromAssets(context);
        IgnoredAssetLookup ignoredAssetLookup(context.m_ignored_assets);

        GdtLookup lookup;
        InitLookup(context, lookup);

        const auto* objCompiler = IObjCompiler::GetObjCompilerForGame(gameId);
        const auto* objLoader = IObjLoader::GetObjLoaderForGame(gameId);

        AssetCreatorCollection creatorCollection(*zone);
        ZoneDefinitionContext zoneDefinitionContext(*context.m_definition);
        AssetCreationContext creationContext(*zone, &creatorCollection, &ignoredAssetLookup);

        OutputPathFilesystem outDir(context.m_out_dir);
        OutputPathFilesystem cacheDir(context.m_cache_dir);
        objCompiler->ConfigureCreatorCollection(
            creatorCollection, *zone, zoneDefinitionContext, *context.m_asset_search_path, lookup, creationContext, outDir, cacheDir);
        objLoader->ConfigureCreatorCollection(creatorCollection, *zone, *context.m_asset_search_path, lookup);

        // The zone lists the assets of its definition in definition order. An entry that was created earlier as the
        // dependency of another one is listed where the definition names it.
        std::unordered_set<const XAssetInfoGeneric*> listed;
        auto& listedAssets = zone->m_listed_assets;
        for (const auto& assetEntry : context.m_definition->m_assets)
        {
            const auto listedBefore = listedAssets.size();
            auto* createdAsset = creationContext.LoadDependencyGeneric(assetEntry.m_asset_type, assetEntry.m_asset_name);

            if (!createdAsset)
                return nullptr;

            // An asset the entry's creator added besides the entry and that the entry holds, directly or through its
            // dependencies (a menu of a menu list, the image of a font's material), is written within the entry.
            std::unordered_set<const XAssetInfoGeneric*> held;
            std::vector<const XAssetInfoGeneric*> pending(createdAsset->m_dependencies.begin(), createdAsset->m_dependencies.end());
            while (!pending.empty())
            {
                const auto* dependency = pending.back();
                pending.pop_back();
                if (dependency && held.emplace(dependency).second)
                    pending.insert(pending.end(), dependency->m_dependencies.begin(), dependency->m_dependencies.end());
            }
            const auto added = std::ranges::remove_if(listedAssets.begin() + static_cast<std::ptrdiff_t>(listedBefore),
                                                      listedAssets.end(),
                                                      [&](const XAssetInfoGeneric* asset)
                                                      {
                                                          return asset != createdAsset && held.contains(asset);
                                                      });
            listedAssets.erase(added.begin(), added.end());

            std::vector<XAssetInfoGeneric*> newlyListed;
            for (auto i = listedBefore; i < listedAssets.size(); ++i)
            {
                if (listed.emplace(listedAssets[i]).second)
                    newlyListed.emplace_back(listedAssets[i]);
            }
            listedAssets.resize(listedBefore);
            listedAssets.insert(listedAssets.end(), newlyListed.begin(), newlyListed.end());
            if (listed.emplace(createdAsset).second)
                listedAssets.emplace_back(createdAsset);

            ++zoneDefinitionContext.m_asset_index_in_definition;
        }

        creatorCollection.FinalizeZone(creationContext);

        ListNamedAssets(*zone, creationContext);

        return zone;
    }
} // namespace zone_creator
