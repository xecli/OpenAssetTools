#include "FxJsonDumperIW5Xenon.h"

#include "Game/IW5Xenon/Fx/FxRecordIW5Xenon.h"
#include "Game/IW5Xenon/Fx/JsonFxIW5Xenon.h"

#include <iomanip>
#include <nlohmann/json.hpp>

using namespace IW5Xenon;

namespace
{
    std::optional<std::string> AssetName(const char* name)
    {
        if (!name)
            return std::nullopt;
        if (name[0] == ',')
            return std::string(&name[1]);
        return std::string(name);
    }

    std::optional<std::string> VisualName(const FxVisual& visual, const unsigned type)
    {
        switch (type)
        {
        case fx_record::ELEM_TYPE_OMNI_LIGHT:
            return std::nullopt;
        case fx_record::ELEM_TYPE_SOUND:
        case fx_record::ELEM_TYPE_RUNNER:
            return AssetName(visual.name);
        case fx_record::ELEM_TYPE_MODEL:
            return visual.model ? AssetName(visual.model->name) : std::nullopt;
        case fx_record::ELEM_TYPE_SPOT_LIGHT:
            return visual.light ? AssetName(visual.light->name) : std::nullopt;
        default:
            return visual.material ? AssetName(visual.material->name) : std::nullopt;
        }
    }

    void DumpVisuals(const FxElement& e, JsonFxElem& jElem)
    {
        unsigned visuals = 0u;
        if (e.type != fx_record::ELEM_TYPE_DECAL && e.visualCount <= 1u)
        {
            // The element's one visual is in the record itself
            if (e.visuals && e.type != fx_record::ELEM_TYPE_OMNI_LIGHT)
            {
                if (auto name = VisualName(*e.visuals, e.type))
                {
                    jElem.visuals.emplace().emplace_back(std::move(name));
                    visuals = 1u;
                }
            }
        }
        else if (e.visuals)
        {
            if (e.type == fx_record::ELEM_TYPE_DECAL)
            {
                auto& marks = jElem.markVisuals.emplace();
                for (size_t i = 0u; i + 1u < e.visualSlots; i += 2u)
                    marks.push_back({VisualName(e.visuals[i], 0u), VisualName(e.visuals[i + 1u], 0u)});
                visuals = static_cast<unsigned>(marks.size());
            }
            else
            {
                auto& names = jElem.visuals.emplace();
                for (size_t i = 0u; i < e.visualSlots; i++)
                    names.emplace_back(VisualName(e.visuals[i], e.type));
                visuals = static_cast<unsigned>(names.size());
            }
        }
        if (visuals != e.visualCount)
            jElem.visualCount = e.visualCount;
    }

    void DumpExtended(const FxElement& e, JsonFxElem& jElem)
    {
        if (e.type == fx_record::ELEM_TYPE_TRAIL)
        {
            if (!e.trail)
                return;
            const auto& t = *e.trail;
            auto& jTrail = jElem.trail.emplace();
            fx_record::ReadTrail(t.source, jTrail);
            if (t.vertices)
            {
                auto& verts = jTrail.verts.emplace(t.vertexCount);
                for (size_t i = 0u; i < t.vertexCount; i++)
                    fx_record::ReadTrailVertex(StoredRecordAt<FxTrailVertexRecord>(t.vertices, i), verts[i]);
            }
            else if (t.vertexCount)
                jTrail.vertCount = static_cast<std::int32_t>(t.vertexCount);
            if (t.indices)
            {
                auto& inds = jTrail.inds.emplace(t.indexCount);
                for (size_t i = 0u; i < t.indexCount; i++)
                    inds[i] = static_cast<unsigned>((t.indices[i * 2u] << 8u) | t.indices[i * 2u + 1u]);
            }
            else if (t.indexCount)
                jTrail.indCount = static_cast<std::int32_t>(t.indexCount);
            return;
        }
        if (!e.extended)
            return;
        if (e.extendedSize == FX_SPARK_FOUNTAIN_DEF_SIZE)
            fx_record::ReadSparkFountain(StoredRecordAt<FxSparkFountainRecord>(e.extended, 0u), jElem.sparkFountain.emplace());
        else if (e.extendedSize == FX_SPOT_LIGHT_DEF_SIZE)
            fx_record::ReadSpotLight(StoredRecordAt<FxSpotLightRecord>(e.extended, 0u), jElem.spotLight.emplace());
        else
            jElem.extended = e.extended[0];
    }

    JsonFxElem DumpElem(const FxElement& e, const bool looping)
    {
        JsonFxElem jElem;
        fx_record::ReadElem(e.source, looping, jElem);

        if (e.velocity)
        {
            auto& samples = jElem.velSamples.emplace(static_cast<size_t>(e.velocityCount) + 1u);
            for (size_t i = 0u; i < samples.size(); i++)
                fx_record::ReadVelSample(StoredRecordAt<FxVelStateSampleRecord>(e.velocity, i), samples[i]);
        }
        else if (e.velocityCount)
            jElem.velIntervalCount = e.velocityCount;

        if (e.states)
        {
            auto& samples = jElem.visSamples.emplace(static_cast<size_t>(e.stateCount) + 1u);
            for (size_t i = 0u; i < samples.size(); i++)
                fx_record::ReadVisSample(StoredRecordAt<FxVisStateSampleRecord>(e.states, i), samples[i]);
        }
        else if (e.stateCount)
            jElem.visStateIntervalCount = e.stateCount;

        DumpVisuals(e, jElem);
        jElem.effectOnImpact = AssetName(e.effectNames[0]);
        jElem.effectOnDeath = AssetName(e.effectNames[1]);
        jElem.effectEmitted = AssetName(e.effectNames[2]);
        DumpExtended(e, jElem);
        return jElem;
    }
} // namespace

namespace fx
{
    void JsonDumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetFx::Type>& asset)
    {
        const auto& effect = *asset.Asset();
        const auto assetFile = context.OpenAssetFile(GetFxJsonFileName(asset.m_name));
        if (!assetFile)
            return;

        JsonFxEffect jEffect;
        fx_record::ReadEffect(effect.source, jEffect);
        if (effect.elements)
        {
            for (size_t i = 0u; i < effect.elementCount; i++)
            {
                const auto looping = i < effect.counts[0];
                auto& list = looping ? jEffect.looping : i < effect.counts[0] + effect.counts[1] ? jEffect.oneShot : jEffect.emission;
                list.emplace_back(DumpElem(effect.elements[i], looping));
            }
        }
        else if (effect.elementCount)
        {
            jEffect.elemDefCounts = std::array{
                static_cast<std::int32_t>(effect.counts[0]), static_cast<std::int32_t>(effect.counts[1]), static_cast<std::int32_t>(effect.counts[2])};
        }

        const auto totalSize = effect.source.totalSize.Get();
        if (totalSize != fx_record::TotalSize(asset.m_name, jEffect))
            jEffect.totalSize = totalSize;

        nlohmann::ordered_json jRoot;
        jRoot["_type"] = "fx";
        jRoot["_version"] = 1;
        jRoot["_game"] = "iw5xenon";
        for (const auto& [key, value] : nlohmann::ordered_json(jEffect).items())
            jRoot[key] = value;
        *assetFile << std::setw(4) << jRoot << "\n";
    }
} // namespace fx
