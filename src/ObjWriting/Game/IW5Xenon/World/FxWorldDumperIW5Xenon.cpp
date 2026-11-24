#include "FxWorldDumperIW5Xenon.h"

#include "Game/IW5Xenon/World/FxWorldFileIW5Xenon.h"
#include "Utils/Logging/Log.h"
#include "WorldDumpIW5Xenon.h"

using namespace IW5Xenon;

namespace fx_world
{
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetFxWorld::Type>& asset)
    {
        const auto& world = *asset.Asset();
        const auto& glassSys = world.source.glassSys;
        auto j = WorldJsonHeader("fxworld");
        WorldBlobWriter blobs;

        VisitFxWorldU32Members(glassSys,
                               [&j](const char* name, const auto& field)
                               {
                                   j[name] = static_cast<std::uint32_t>(field.Get());
                               });
        j["needToCompactData"] = glassSys.needToCompactData;
        j["initCount"] = glassSys.initCount;
        if (glassSys.pad66[0] || glassSys.pad66[1])
            j["pad"] = WorldHex(glassSys.pad66, 2u);
        j["effectChanceAccum"] = WorldFloatToJson(glassSys.effectChanceAccum.Get());
        j["lastPieceDeletionTime"] = glassSys.lastPieceDeletionTime.Get();

        if (world.definitions)
        {
            auto& jDefs = j["definitions"] = nlohmann::ordered_json::array();
            for (size_t i = 0u; i < world.definitionCount; i++)
            {
                const auto& def = world.definitions[i];
                auto record = def.source;
                record.material.Set(0u);
                record.materialShattered.Set(0u);
                record.physPreset.Set(0u);
                nlohmann::ordered_json jDef;
                jDef["record"] = WorldHex(StoredBytes(record), sizeof(record));
                jDef["material"] = WorldAsset<AssetMaterial>(def.material);
                jDef["shatteredMaterial"] = WorldAsset<AssetMaterial>(def.shatteredMaterial);
                jDef["physPreset"] = WorldAsset<AssetPhysPreset>(def.physics);
                jDefs.push_back(std::move(jDef));
            }
        }
        else if (world.definitionCount)
            j["defCount"] = world.definitionCount;

        // A runtime buffer is written when it is present with a non-zero size, which then is the size the game computes;
        // one that is missing although its size is not zero is named.
        const auto runtimeSizes = GetFxWorldRuntimeSizes(glassSys);
        for (size_t i = 0u; i < FXWORLD_RUNTIME_COUNT; i++)
        {
            const auto present = world.runtime[i].data && world.runtime[i].size;
            if (present && world.runtime[i].size != runtimeSizes[i])
                con::warn(
                    "FxWorld \"{}\": runtime buffer {} has {} bytes, not {}", asset.m_name, FXWORLD_RUNTIME_NAMES[i], world.runtime[i].size, runtimeSizes[i]);
            if (!present && runtimeSizes[i])
                j["absentRuntime"].push_back(FXWORLD_RUNTIME_NAMES[i]);
        }
        for (size_t i = 0u; i < FXWORLD_INITIAL_COUNT; i++)
        {
            if (world.initial[i].data)
                j[FXWORLD_INITIAL_NAMES[i]] = blobs.Add(world.initial[i].data, world.initial[i].size);
        }
        WriteWorldFiles(context, FXWORLD_FOLDER, asset.m_name, j, blobs);
    }
} // namespace fx_world
