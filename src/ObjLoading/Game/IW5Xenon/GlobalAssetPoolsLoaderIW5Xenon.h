#pragma once

#include "Asset/IAssetCreator.h"
#include "Pool/GlobalAssetPool.h"
#include "Utils/Logging/Log.h"

#include <algorithm>
#include <cstring>
#include <unordered_set>
#include <vector>

// Adopts an asset from a loaded IW5 Xenon zone into the zone being linked.
// The asset keeps its data, including script string indices into its source
// zone's table. Every script string the asset and the assets written within it
// use is added to the new zone's table by value, so the new zone holds only the
// script strings of its own assets, and the zone writer writes the asset's
// indices through its source zone's table into the new one.
template<AssetDefinition Asset_t> class GlobalAssetPoolsLoaderIW5Xenon : public AssetCreator<Asset_t>
{
public:
    explicit GlobalAssetPoolsLoaderIW5Xenon(Zone& zone)
        : m_zone(zone)
    {
    }

    AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
    {
        auto* existingAsset = GameGlobalAssetPools::GetGlobalPoolsForGame(m_zone.m_game_id)->GetAsset<Asset_t>(assetName);

        if (!existingAsset)
            return AssetCreationResult::NoAction();

        std::vector<scr_string_t> scriptStrings;
        if (!AdoptScriptStrings(*existingAsset, scriptStrings))
            return AssetCreationResult::Failure();

        AssetRegistration<Asset_t> registration(assetName, existingAsset->Asset());
        for (const auto scriptString : scriptStrings)
            registration.AddScriptString(scriptString);

        // The assets it uses are the new zone's own where the new zone has them (loaded from their files, for example):
        // the zone writer then writes those for it, so data they share with other assets of the new zone stays shared.
        for (const auto* dependency : existingAsset->m_dependencies)
        {
            if (!dependency || dependency->IsReference() || dependency->m_zone == &m_zone)
                continue;
            if (auto* own = context.LoadDependencyGeneric(dependency->m_type, dependency->m_name, false))
                registration.AddDependency(own);
        }

        auto* newAsset = context.AddAsset(std::move(registration));
        newAsset->m_zone = existingAsset->m_zone;

        return AssetCreationResult::Success(newAsset);
    }

private:
    // Collects the indices in the new zone's table of the script strings the asset uses. The assets it depends on are
    // written within it unless the new zone holds them itself (an xmodel's bone names inside a weapon), so their script
    // strings are taken as well. They are added sorted by value, so the new zone's table does not depend on how the
    // source zone numbers its script strings.
    bool AdoptScriptStrings(const XAssetInfoGeneric& asset, std::vector<scr_string_t>& scriptStrings)
    {
        const auto* source = asset.m_zone;
        if (!source || source == &m_zone)
        {
            scriptStrings = asset.m_used_script_strings;
            return true;
        }

        std::vector<const char*> values;
        std::unordered_set<const XAssetInfoGeneric*> visited;
        std::vector<const XAssetInfoGeneric*> pending{&asset};
        while (!pending.empty())
        {
            const auto* current = pending.back();
            pending.pop_back();
            if (!current || !current->m_zone || current->m_zone == &m_zone || !visited.emplace(current).second)
                continue;

            const auto& sourceStrings = current->m_zone->m_script_strings;
            for (const auto index : current->m_used_script_strings)
            {
                if (index >= sourceStrings.Count())
                {
                    con::error(R"(Asset "{}" uses script string {}, which its zone "{}" does not have)", current->m_name, index, current->m_zone->m_name);
                    return false;
                }
                values.emplace_back(sourceStrings.CValue(index));
            }

            for (const auto* dependency : current->m_dependencies)
                pending.emplace_back(dependency);
        }

        std::ranges::sort(values,
                          [](const char* a, const char* b)
                          {
                              if (!a || !b)
                                  return !a && b;
                              return std::strcmp(a, b) < 0;
                          });
        values.erase(std::unique(values.begin(), values.end(), SameScriptString), values.end());

        auto& target = m_zone.m_script_strings;
        for (const auto* value : values)
        {
            // The null string keeps its place in the new zone's table.
            if (!value && target.Count() > 0u && !target.CValue(0u))
                scriptStrings.push_back(0u);
            else
                scriptStrings.push_back(target.AddOrGetScriptString(value));
        }
        return true;
    }

    static bool SameScriptString(const char* a, const char* b)
    {
        return a == b || (a && b && std::strcmp(a, b) == 0);
    }

    Zone& m_zone;
};
