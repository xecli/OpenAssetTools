#include "LoaderFxIW5Xenon.h"

#include "Game/IW5Xenon/Fx/FxRecordIW5Xenon.h"
#include "Game/IW5Xenon/Fx/JsonFxIW5Xenon.h"
#include "Utils/Logging/Log.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <limits>
#include <nlohmann/json.hpp>
#include <unordered_set>

using namespace IW5Xenon;

namespace
{
    // What an effect's elements name: the assets it holds (materials, models, lights) and the effects it names
    class EffectReferences
    {
    public:
        std::vector<XAssetInfoGeneric*> dependencies;
        std::vector<std::string> effects;
    };

    class FxLoader final : public AssetCreator<AssetFx>
    {
    public:
        FxLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto file = m_search_path.Open(GetFxJsonFileName(assetName));
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            JsonFxEffect jEffect;
            try
            {
                const auto jRoot = nlohmann::json::parse(*file.m_stream);
                if (jRoot.value("_type", "") != "fx" || jRoot.value("_version", 0) != 1)
                {
                    con::error("Effect \"{}\": the file is not an effect of version 1", assetName);
                    return AssetCreationResult::Failure();
                }
                jRoot.get_to(jEffect);
            }
            catch (const nlohmann::json::exception& e)
            {
                con::error("Effect \"{}\": the file is not valid: {}", assetName, e.what());
                return AssetCreationResult::Failure();
            }

            // An effect an element names is loaded with it, unless it is being created (an effect naming itself, or one
            // of the effects naming it).
            const auto creating = m_creating.emplace(assetName).second;
            EffectReferences names;
            auto* effect = m_memory.Alloc<FxEffectDef>();
            AssetRegistration<AssetFx> registration(assetName, effect);
            std::string error;
            const auto ok = CreateEffect(assetName, jEffect, *effect, registration, context, names, error);
            if (!ok)
            {
                if (creating)
                    m_creating.erase(assetName);
                con::error("Effect \"{}\": {}", assetName, error);
                return AssetCreationResult::Failure();
            }
            for (const auto& name : names.effects)
            {
                if (m_creating.contains(name))
                    registration.AddIndirectAssetReference(IndirectAssetReference(ASSET_TYPE_FX, name));
                else
                    registration.AddIndirectAssetReference(context.LoadIndirectAssetReference<AssetFx>(name));
            }
            if (creating)
                m_creating.erase(assetName);

            // The assets the effect holds, in the order its elements name them (which orders the script strings their
            // models add to the zone, as the game's loader does)
            auto* info = context.AddAsset(std::move(registration));
            info->m_dependencies = std::move(names.dependencies);
            return AssetCreationResult::Success(info);
        }

    private:
        template<typename T>
        bool LoadAsset(const std::optional<std::string>& name,
                       T*& slot,
                       GenericAssetRegistration& registration,
                       AssetCreationContext& context,
                       EffectReferences& names,
                       std::string& error)
        {
            slot = nullptr;
            if (!name || name->empty())
                return true;
            using Asset_t =
                std::conditional_t<std::is_same_v<T, Material>, AssetMaterial, std::conditional_t<std::is_same_v<T, XModel>, AssetXModel, AssetLightDef>>;
            auto* dependency = context.LoadDependency<Asset_t>(*name);
            if (!dependency)
            {
                error = std::format("cannot load the visual \"{}\"", *name);
                return false;
            }
            registration.AddDependency(dependency);
            if (std::ranges::find(names.dependencies, dependency) == names.dependencies.end())
                names.dependencies.emplace_back(dependency);
            slot = dependency->Asset();
            return true;
        }

        bool CreateVisual(const std::optional<std::string>& name,
                          const unsigned type,
                          FxVisual& visual,
                          GenericAssetRegistration& registration,
                          AssetCreationContext& context,
                          EffectReferences& names,
                          std::string& error)
        {
            visual = {};
            switch (type)
            {
            case fx_record::ELEM_TYPE_OMNI_LIGHT:
                if (name)
                {
                    error = "an omni light has no visual";
                    return false;
                }
                return true;
            case fx_record::ELEM_TYPE_SOUND:
                if (name)
                {
                    visual.name = m_memory.Dup(name->c_str());
                    registration.AddIndirectAssetReference(context.LoadIndirectAssetReference<AssetSound>(*name));
                }
                return true;
            case fx_record::ELEM_TYPE_RUNNER:
                if (name)
                {
                    visual.name = m_memory.Dup(name->c_str());
                    names.effects.emplace_back(*name);
                }
                return true;
            case fx_record::ELEM_TYPE_MODEL:
                return LoadAsset(name, visual.model, registration, context, names, error);
            case fx_record::ELEM_TYPE_SPOT_LIGHT:
                return LoadAsset(name, visual.light, registration, context, names, error);
            default:
                return LoadAsset(name, visual.material, registration, context, names, error);
            }
        }

        bool CreateVisuals(const JsonFxElem& jElem,
                           const unsigned type,
                           FxElement& e,
                           GenericAssetRegistration& registration,
                           AssetCreationContext& context,
                           EffectReferences& names,
                           std::string& error)
        {
            const auto decal = type == fx_record::ELEM_TYPE_DECAL;
            if (decal ? jElem.visuals.has_value() : jElem.markVisuals.has_value())
            {
                error = decal ? "a decal names its visuals in markVisuals" : "only a decal has markVisuals";
                return false;
            }
            const auto listed = decal ? (jElem.markVisuals ? jElem.markVisuals->size() : 0u) : (jElem.visuals ? jElem.visuals->size() : 0u);
            const auto count = jElem.visualCount.value_or(static_cast<unsigned>(listed));
            if (count > std::numeric_limits<std::uint8_t>::max())
            {
                error = "too many visuals";
                return false;
            }
            e.visualCount = static_cast<std::uint8_t>(count);
            e.visuals = nullptr;
            e.visualSlots = 0u;

            if (!decal && count <= 1u)
            {
                // The one visual is in the element record
                if (listed > 1u)
                {
                    error = "more visuals than the visual count";
                    return false;
                }
                e.visualSlots = 1u;
                e.visuals = m_memory.Alloc<FxVisual>();
                return CreateVisual(listed ? (*jElem.visuals)[0] : std::nullopt, type, *e.visuals, registration, context, names, error);
            }
            if (listed == 0u)
                return true;
            if (listed != count)
            {
                error = "the visual count is not the number of visuals";
                return false;
            }
            e.visualSlots = count * (decal ? 2u : 1u);
            e.visuals = m_memory.Alloc<FxVisual>(e.visualSlots);
            for (size_t i = 0u; i < listed; i++)
            {
                if (decal)
                {
                    for (size_t m = 0u; m < 2u; m++)
                    {
                        if (!CreateVisual((*jElem.markVisuals)[i][m], 0u, e.visuals[i * 2u + m], registration, context, names, error))
                            return false;
                    }
                }
                else if (!CreateVisual((*jElem.visuals)[i], type, e.visuals[i], registration, context, names, error))
                    return false;
            }
            return true;
        }

        bool CreateExtended(const JsonFxElem& jElem, const unsigned type, FxElement& e, std::string& error)
        {
            e.trail = nullptr;
            e.extended = nullptr;
            e.extendedSize = 0u;
            const auto present =
                int(jElem.trail.has_value()) + int(jElem.sparkFountain.has_value()) + int(jElem.spotLight.has_value()) + int(jElem.extended.has_value());
            if (present > 1)
            {
                error = "an element has more than one of trail, sparkFountain, spotLight and extended";
                return false;
            }
            if ((jElem.trail && type != fx_record::ELEM_TYPE_TRAIL) || (jElem.sparkFountain && type != fx_record::ELEM_TYPE_SPARK_FOUNTAIN)
                || (jElem.spotLight && type != fx_record::ELEM_TYPE_SPOT_LIGHT)
                || (jElem.extended
                    && (type == fx_record::ELEM_TYPE_TRAIL || type == fx_record::ELEM_TYPE_SPARK_FOUNTAIN || type == fx_record::ELEM_TYPE_SPOT_LIGHT)))
            {
                error = std::format("the extended definition does not belong to a {} element", jElem.type);
                return false;
            }

            if (jElem.trail)
            {
                const auto& jTrail = *jElem.trail;
                auto* trail = m_memory.Alloc<FxTrail>();
                fx_record::WriteTrail(jTrail, trail->source);
                const auto vertexCount = jTrail.verts ? jTrail.verts->size() : static_cast<size_t>(static_cast<std::uint32_t>(jTrail.vertCount.value_or(0)));
                const auto indexCount = jTrail.inds ? jTrail.inds->size() : static_cast<size_t>(static_cast<std::uint32_t>(jTrail.indCount.value_or(0)));
                if ((jTrail.verts && jTrail.vertCount && static_cast<size_t>(*jTrail.vertCount) != vertexCount)
                    || (jTrail.inds && jTrail.indCount && static_cast<size_t>(*jTrail.indCount) != indexCount))
                {
                    error = "a trail count is not the number of its vertices or indices";
                    return false;
                }
                trail->vertexCount = static_cast<std::uint32_t>(vertexCount);
                trail->indexCount = static_cast<std::uint32_t>(indexCount);
                trail->source.vertCount.Set(trail->vertexCount);
                trail->source.indCount.Set(trail->indexCount);
                if (jTrail.verts)
                {
                    trail->vertices = m_memory.Alloc<std::uint8_t>(vertexCount * FX_TRAIL_VERTEX_SIZE + 1u);
                    for (size_t i = 0u; i < vertexCount; i++)
                        fx_record::WriteTrailVertex((*jTrail.verts)[i], StoredRecordAt<FxTrailVertexRecord>(trail->vertices, i));
                }
                if (jTrail.inds)
                {
                    trail->indices = m_memory.Alloc<std::uint8_t>(indexCount * 2u + 1u);
                    for (size_t i = 0u; i < indexCount; i++)
                    {
                        const auto index = (*jTrail.inds)[i];
                        if (index > std::numeric_limits<std::uint16_t>::max())
                        {
                            error = std::format("trail index {} does not fit in 16 bits", index);
                            return false;
                        }
                        trail->indices[i * 2u] = static_cast<std::uint8_t>(index >> 8u);
                        trail->indices[i * 2u + 1u] = static_cast<std::uint8_t>(index);
                    }
                }
                e.trail = trail;
            }
            else if (jElem.sparkFountain)
            {
                e.extendedSize = FX_SPARK_FOUNTAIN_DEF_SIZE;
                e.extended = m_memory.Alloc<std::uint8_t>(e.extendedSize);
                fx_record::WriteSparkFountain(*jElem.sparkFountain, StoredRecordAt<FxSparkFountainRecord>(e.extended, 0u));
            }
            else if (jElem.spotLight)
            {
                e.extendedSize = FX_SPOT_LIGHT_DEF_SIZE;
                e.extended = m_memory.Alloc<std::uint8_t>(e.extendedSize);
                fx_record::WriteSpotLight(*jElem.spotLight, StoredRecordAt<FxSpotLightRecord>(e.extended, 0u));
            }
            else if (jElem.extended)
            {
                if (*jElem.extended > std::numeric_limits<std::uint8_t>::max())
                {
                    error = "extended does not fit in a byte";
                    return false;
                }
                e.extendedSize = 1u;
                e.extended = m_memory.Alloc<std::uint8_t>(1u);
                e.extended[0] = static_cast<std::uint8_t>(*jElem.extended);
            }
            return true;
        }

        template<typename Sample>
        bool SampleCount(const std::optional<std::vector<Sample>>& samples, const std::optional<unsigned>& intervals, std::uint8_t& count, std::string& error)
        {
            const auto value = samples ? (samples->empty() ? 0u : samples->size() - 1u) : intervals.value_or(0u);
            if ((samples && samples->empty()) || value > std::numeric_limits<std::uint8_t>::max() || (samples && intervals && *intervals != value))
            {
                error = "a sample list does not have its interval count plus one samples";
                return false;
            }
            count = static_cast<std::uint8_t>(value);
            return true;
        }

        bool CreateElem(const JsonFxElem& jElem,
                        const bool looping,
                        FxElement& e,
                        GenericAssetRegistration& registration,
                        AssetCreationContext& context,
                        EffectReferences& names,
                        std::string& error)
        {
            e.source = {};
            if (!fx_record::WriteElem(jElem, looping, e.source, error))
                return false;
            const auto type = static_cast<unsigned>(e.source.elemType);
            e.type = static_cast<std::uint8_t>(type);

            if (!SampleCount(jElem.velSamples, jElem.velIntervalCount, e.velocityCount, error)
                || !SampleCount(jElem.visSamples, jElem.visStateIntervalCount, e.stateCount, error))
                return false;
            e.velocity = nullptr;
            if (jElem.velSamples)
            {
                e.velocity = m_memory.Alloc<std::uint8_t>(jElem.velSamples->size() * FX_VEL_SAMPLE_SIZE);
                for (size_t i = 0u; i < jElem.velSamples->size(); i++)
                    fx_record::WriteVelSample((*jElem.velSamples)[i], StoredRecordAt<FxVelStateSampleRecord>(e.velocity, i));
            }
            e.states = nullptr;
            if (jElem.visSamples)
            {
                e.states = m_memory.Alloc<std::uint8_t>(jElem.visSamples->size() * FX_VIS_SAMPLE_SIZE);
                for (size_t i = 0u; i < jElem.visSamples->size(); i++)
                {
                    if (!fx_record::WriteVisSample((*jElem.visSamples)[i], StoredRecordAt<FxVisStateSampleRecord>(e.states, i), error))
                        return false;
                }
            }

            if (!CreateVisuals(jElem, type, e, registration, context, names, error))
                return false;

            const std::optional<std::string>* effectNames[]{&jElem.effectOnImpact, &jElem.effectOnDeath, &jElem.effectEmitted};
            for (size_t i = 0u; i < 3u; i++)
            {
                e.effectNames[i] = nullptr;
                if (*effectNames[i])
                {
                    e.effectNames[i] = m_memory.Dup((*effectNames[i])->c_str());
                    names.effects.emplace_back(**effectNames[i]);
                }
            }

            if (!CreateExtended(jElem, type, e, error))
                return false;

            e.source.visualCount = e.visualCount;
            e.source.velIntervalCount = e.velocityCount;
            e.source.visStateIntervalCount = e.stateCount;
            return true;
        }

        bool CreateEffect(const std::string& assetName,
                          const JsonFxEffect& jEffect,
                          FxEffectDef& effect,
                          GenericAssetRegistration& registration,
                          AssetCreationContext& context,
                          EffectReferences& names,
                          std::string& error)
        {
            effect.source = {};
            effect.name = m_memory.Dup(assetName.c_str());
            fx_record::WriteEffect(jEffect, effect.source);
            effect.source.totalSize.Set(jEffect.totalSize.value_or(fx_record::TotalSize(assetName, jEffect)));

            const std::vector<JsonFxElem>* lists[]{&jEffect.looping, &jEffect.oneShot, &jEffect.emission};
            const auto listed = jEffect.looping.size() + jEffect.oneShot.size() + jEffect.emission.size();
            if (jEffect.elemDefCounts && listed)
            {
                error = "elemDefCounts is only for an effect without elements";
                return false;
            }
            effect.elementCount = 0u;
            for (size_t i = 0u; i < 3u; i++)
            {
                const auto count =
                    jEffect.elemDefCounts ? static_cast<std::uint32_t>((*jEffect.elemDefCounts)[i]) : static_cast<std::uint32_t>(lists[i]->size());
                effect.counts[i] = count;
                effect.elementCount += count;
                effect.source.elemDefCounts[i].Set(count);
            }

            effect.elements = nullptr;
            if (!listed)
                return true;
            effect.elements = m_memory.Alloc<FxElement>(listed);
            size_t index = 0u;
            for (size_t i = 0u; i < 3u; i++)
            {
                for (const auto& jElem : *lists[i])
                {
                    if (!CreateElem(jElem, i == 0u, effect.elements[index], registration, context, names, error))
                    {
                        error = std::format("element {}: {}", index, error);
                        return false;
                    }
                    index++;
                }
            }
            return true;
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
        std::unordered_set<std::string> m_creating;
    };
} // namespace

namespace fx
{
    std::unique_ptr<AssetCreator<AssetFx>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<FxLoader>(memory, searchPath);
    }
} // namespace fx
