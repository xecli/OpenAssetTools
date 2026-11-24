#include "AddonMapEntsDumperIW5Xenon.h"

#include "Game/IW5Xenon/World/ClipCollisionDumperIW5Xenon.h"
#include "Game/IW5Xenon/World/ClipCollisionFileIW5Xenon.h"
#include "Game/IW5Xenon/World/WorldDumpIW5Xenon.h"
#include "Game/IW5Xenon/World/WorldFileIW5Xenon.h"
#include "Utils/Logging/Log.h"

#include <algorithm>

using namespace IW5Xenon;

namespace
{
    // The collision the game gives addon map entities without brushes: an empty ClipInfo with one empty leaf brush
    // node, and no triggers, submodels or brush models. Its loader creates it without a collision file.
    bool HasOnlyDefaultCollision(const AddonMapEnts& addonMapEnts)
    {
        const auto* info = addonMapEnts.info;
        if (!info || addonMapEnts.trigger.count || addonMapEnts.trigger.hullCount || addonMapEnts.trigger.slabCount || addonMapEnts.numSubModels
            || addonMapEnts.cmodels || addonMapEnts.models)
            return false;
        if (info->planeCount || info->numMaterials || info->numBrushSides || info->numBrushEdges || info->numLeafBrushes || info->numBrushes
            || info->leafbrushNodesCount != 1u || !info->leafbrushNodes || info->leafbrushNodes->leafBrushCount)
            return false;
        const auto* node = StoredBytes(info->leafbrushNodes->source);
        return std::ranges::all_of(node,
                                   node + sizeof(info->leafbrushNodes->source),
                                   [](const std::uint8_t b)
                                   {
                                       return b == 0u;
                                   });
    }

    // addonmapents/<name>.json: the brush collision of the entities (their triggers, ClipInfo records, submodels and
    // brush models).
    void DumpCollision(const AssetDumpingContext& context, const XAssetInfo<AssetAddonMapEnts::Type>& asset)
    {
        const auto& addon = *asset.Asset();
        auto j = WorldJsonHeader("addonmapents");
        WorldBlobWriter blobs;
        ClipCollisionDumper collision(blobs);

        std::vector<const ClipInfo*> infos{addon.info};
        for (size_t i = 0u; addon.cmodels && i < addon.numSubModels; i++)
            infos.push_back(addon.cmodels[i].info);
        collision.FindWorldPlanes(context.m_zone, infos, {});
        const auto info = collision.AddInfo(addon.info);
        std::vector<std::int64_t> modelInfos;
        for (size_t i = 0u; addon.cmodels && i < addon.numSubModels; i++)
            modelInfos.push_back(collision.AddInfo(addon.cmodels[i].info));

        j["trigger"] = DumpMapTriggers(addon.trigger, blobs);
        if (info >= 0)
            j["info"] = info;
        j["numSubModels"] = addon.numSubModels;
        if (addon.cmodels)
        {
            std::vector<std::uint8_t> records(addon.numSubModels * CLIPMAP_MODEL_WIRE_SIZE);
            for (size_t i = 0u; i < addon.numSubModels; i++)
            {
                std::memcpy(&records[i * CLIPMAP_MODEL_WIRE_SIZE], StoredBytes(addon.cmodels[i].source), CLIPMAP_MODEL_WIRE_SIZE);
                WorldZeroWords(&records[i * CLIPMAP_MODEL_WIRE_SIZE], CLIP_MODEL_POINTER_WORDS);
            }
            j["cmodels"]["records"] = blobs.Add(records);
            j["cmodels"]["infos"] = blobs.Add(WorldIndexBytes(modelInfos));
        }
        if (addon.models)
            j["models"] = blobs.Add(addon.models, addon.numSubModels * GFX_BRUSH_MODEL_WIRE_SIZE);
        collision.Write(j);
        WriteWorldFiles(context, ADDON_COLLISION_FOLDER, asset.m_name, j, blobs);
    }
} // namespace

namespace addon_map_ents
{
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetAddonMapEnts::Type>& asset)
    {
        const auto* addonMapEnts = asset.Asset();
        if (addonMapEnts->entityString)
        {
            if (const auto assetFile = context.OpenAssetFile(asset.m_name))
                assetFile->write(addonMapEnts->entityString, std::max(addonMapEnts->numEntityChars - 1, 0));
        }

        if (HasOnlyDefaultCollision(*addonMapEnts))
            return;
        try
        {
            DumpCollision(context, asset);
        }
        catch (const WorldDumpError& e)
        {
            con::error("Addon map entities \"{}\": the collision cannot be dumped: {}", asset.m_name, e.what());
        }
    }
} // namespace addon_map_ents
