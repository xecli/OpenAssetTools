#include "ClipMapDumperIW5Xenon.h"

#include "ClipCollisionDumperIW5Xenon.h"
#include "Game/IW5Xenon/World/ClipCollisionFileIW5Xenon.h"
#include "Game/IW5Xenon/World/MapTriggersFileIW5Xenon.h"
#include "Utils/Logging/Log.h"
#include "WorldDumpIW5Xenon.h"

#include <vector>

using namespace IW5Xenon;

namespace IW5Xenon
{
    // The trigger arrays of map entities with their counts.
    nlohmann::ordered_json DumpMapTriggers(const IW5::MapTriggers& triggers, WorldBlobWriter& blobs)
    {
        nlohmann::ordered_json j;
        j["count"] = triggers.count;
        j["hullCount"] = triggers.hullCount;
        j["slabCount"] = triggers.slabCount;
        if (triggers.models && triggers.count)
        {
            std::vector<std::uint8_t> bytes(triggers.count * MAP_TRIGGER_MODEL_SIZE);
            for (size_t i = 0u; i < triggers.count; i++)
                MapTriggerModelToBe(&bytes[i * MAP_TRIGGER_MODEL_SIZE], triggers.models[i]);
            j["models"] = blobs.Add(bytes);
        }
        if (triggers.hulls && triggers.hullCount)
        {
            std::vector<std::uint8_t> bytes(triggers.hullCount * MAP_TRIGGER_HULL_SIZE);
            for (size_t i = 0u; i < triggers.hullCount; i++)
                MapTriggerHullToBe(&bytes[i * MAP_TRIGGER_HULL_SIZE], triggers.hulls[i]);
            j["hulls"] = blobs.Add(bytes);
        }
        if (triggers.slabs && triggers.slabCount)
        {
            std::vector<std::uint8_t> bytes(triggers.slabCount * MAP_TRIGGER_SLAB_SIZE);
            for (size_t i = 0u; i < triggers.slabCount; i++)
                MapTriggerSlabToBe(&bytes[i * MAP_TRIGGER_SLAB_SIZE], triggers.slabs[i]);
            j["slabs"] = blobs.Add(bytes);
        }
        return j;
    }
} // namespace IW5Xenon

namespace
{
    constexpr size_t CLIPMAP_ROOT_POINTERS[]{
        0x00u, 0x0Cu, 0x14u, 0x1Cu, 0x24u, 0x2Cu, 0x34u, 0x3Cu, 0x40u, 0x44u, 0x48u, 0x50u, 0x58u, 0x60u, 0x68u, 0x70u, 0x74u, 0x7Cu,
        0x84u, 0x8Cu, 0x94u, 0x98u, 0x9Cu, 0xA8u, 0xB0u, 0xB8u, 0xC0u, 0xC8u, 0xCCu, 0xD0u, 0xD4u, 0xD8u, 0xDCu, 0xE0u, 0xE4u,
    };

    template<typename T, size_t N> nlohmann::ordered_json Records(WorldBlobWriter& blobs, const T* data, const size_t count, const size_t (&pointers)[N])
    {
        constexpr auto stride = sizeof(T{}.source);
        std::vector<std::uint8_t> bytes(count * stride);
        for (size_t i = 0u; i < count; i++)
        {
            std::memcpy(&bytes[i * stride], StoredBytes(data[i].source), stride);
            WorldZeroWords(&bytes[i * stride], pointers);
        }
        return blobs.Add(bytes);
    }

    template<typename T> nlohmann::ordered_json Records(WorldBlobWriter& blobs, const T* data, const size_t count)
    {
        constexpr auto stride = sizeof(T{}.source);
        std::vector<std::uint8_t> bytes(count * stride);
        for (size_t i = 0u; i < count; i++)
            std::memcpy(&bytes[i * stride], StoredBytes(data[i].source), stride);
        return blobs.Add(bytes);
    }

    nlohmann::ordered_json Floats(const float* values, const size_t count)
    {
        auto j = nlohmann::ordered_json::array();
        for (size_t i = 0u; i < count; i++)
            j.push_back(WorldFloatToJson(values[i]));
        return j;
    }

    class ClipMapDumper
    {
    public:
        ClipMapDumper(const AssetDumpingContext& context, const ClipMap& map)
            : m_context(context),
              m_map(map),
              m_collision(m_blobs)
        {
        }

        nlohmann::ordered_json Dump()
        {
            const auto& map = m_map;
            auto j = WorldJsonHeader("clipmap");

            std::vector<std::uint8_t> root(StoredBytes(map.source), StoredBytes(map.source) + CLIPMAP_ROOT_WIRE_SIZE);
            WorldZeroWords(root.data(), CLIPMAP_ROOT_POINTERS);
            j["record"] = m_blobs.Add(root);

            FindWorldPlanes();
            m_collision.AddInfo(&map.info);
            const auto pInfo = m_collision.AddInfo(map.pInfo);
            std::vector<std::int64_t> modelInfos;
            for (size_t i = 0u; map.cmodels && i < map.numSubModels; i++)
                modelInfos.push_back(m_collision.AddInfo(map.cmodels[i].info));
            if (pInfo >= 0)
                j["pInfo"] = pInfo;

            if (map.staticModelList && map.numStaticModels)
            {
                auto& jModels = j["staticModels"];
                jModels["records"] = Records(m_blobs, map.staticModelList, map.numStaticModels, CLIP_STATIC_MODEL_POINTER_WORDS);
                jModels["models"] = nlohmann::ordered_json::array();
                for (size_t i = 0u; i < map.numStaticModels; i++)
                    jModels["models"].push_back(WorldAsset<AssetXModel>(map.staticModelList[i].xmodel));
            }
            if (map.nodes && map.numNodes)
            {
                std::vector<std::int64_t> planes(map.numNodes);
                for (size_t i = 0u; i < map.numNodes; i++)
                    planes[i] = m_collision.PlaneIndex(map.nodes[i].plane);
                j["nodes"]["records"] = Records(m_blobs, map.nodes, map.numNodes, CLIP_NODE_POINTER_WORDS);
                j["nodes"]["planes"] = m_blobs.Add(WorldIndexBytes(planes));
            }
            if (map.leafs && map.numLeafs)
                j["leafs"] = Records(m_blobs, map.leafs, map.numLeafs);
            if (map.verts && map.vertCount)
            {
                std::vector<std::uint8_t> bytes(map.vertCount * 12u);
                for (size_t i = 0u; i < map.vertCount; i++)
                    for (size_t k = 0u; k < 3u; k++)
                        MapFloatToBe(&bytes[i * 12u + k * 4u], map.verts[i][k]);
                j["verts"] = m_blobs.Add(bytes);
            }
            const auto triIndexCount = map.triCount > 0 ? static_cast<size_t>(map.triCount) * 3u : 0u;
            if (map.triIndices && triIndexCount)
            {
                std::vector<std::uint8_t> bytes(triIndexCount * 2u);
                for (size_t i = 0u; i < triIndexCount; i++)
                    WorldWriteBe16(&bytes[i * 2u], map.triIndices[i]);
                j["triIndices"] = m_blobs.Add(bytes);
            }
            if (map.triEdgeIsWalkable && triIndexCount)
                j["triEdgeIsWalkable"] = m_blobs.Add(map.triEdgeIsWalkable, (triIndexCount + 31u) / 32u * 4u);
            const auto borderCount = map.borderCount > 0 ? static_cast<size_t>(map.borderCount) : 0u;
            if (map.borders && borderCount)
                j["borders"] = Records(m_blobs, map.borders, borderCount);
            const auto partitionCount = map.partitionCount > 0 ? static_cast<size_t>(map.partitionCount) : 0u;
            if (map.partitions && partitionCount)
                j["partitions"] = Partitions(partitionCount, borderCount);
            const auto aabbCount = map.aabbTreeCount > 0 ? static_cast<size_t>(map.aabbTreeCount) : 0u;
            if (map.aabbTrees && aabbCount)
                j["aabbTrees"] = Records(m_blobs, map.aabbTrees, aabbCount);
            if (map.cmodels && map.numSubModels)
            {
                j["cmodels"]["records"] = Records(m_blobs, map.cmodels, map.numSubModels, CLIP_MODEL_POINTER_WORDS);
                j["cmodels"]["infos"] = m_blobs.Add(WorldIndexBytes(modelInfos));
            }
            if (map.smodelNodes && map.smodelNodeCount)
                j["smodelNodes"] = Records(m_blobs, map.smodelNodes, map.smodelNodeCount);
            if (map.mapEnts)
                j["mapEnts"] = MapEnts(*map.mapEnts);
            if (map.stages && map.stageCount)
                j["stages"] = Stages();
            j["stageTrigger"] = StageTrigger();
            for (size_t list = 0u; list < 2u; list++)
            {
                if (map.dynEntDefList[list] && map.dynEntCount[list])
                    j["dynEnts"][list] = DynEnts(map.dynEntDefList[list], map.dynEntCount[list]);
                else
                    j["dynEnts"][list] = nullptr;
            }
            m_collision.Write(j);
            return j;
        }

        [[nodiscard]] const WorldBlobWriter& Blobs() const
        {
            return m_blobs;
        }

    private:
        // A clipmap's planes can be the planes of a GfxWorld of the zone.
        void FindWorldPlanes()
        {
            std::vector<const ClipInfo*> infos{&m_map.info, m_map.pInfo};
            for (size_t i = 0u; m_map.cmodels && i < m_map.numSubModels; i++)
                infos.push_back(m_map.cmodels[i].info);
            std::vector<const void*> planes;
            for (size_t i = 0u; m_map.nodes && i < m_map.numNodes; i++)
                planes.push_back(m_map.nodes[i].plane);
            m_collision.FindWorldPlanes(m_context.m_zone, infos, std::move(planes));
        }

        nlohmann::ordered_json Partitions(const size_t count, const size_t borderCount)
        {
            const auto& map = m_map;
            WorldPointerPool borders;
            borders.Add(map.borders, sizeof(ClipMapCollisionBorder), borderCount);
            std::vector<std::int64_t> indices(count);
            std::vector<const ClipMapCollisionBorder*> own;
            for (size_t i = 0u; i < count; i++)
            {
                const auto* border = map.partitions[i].borders;
                const auto index = borders.Index(border, true);
                if (index)
                    indices[i] = *index;
                else
                {
                    indices[i] = -2 - static_cast<std::int64_t>(own.size());
                    own.push_back(border);
                }
            }
            nlohmann::ordered_json j;
            j["records"] = Records(m_blobs, map.partitions, count, CLIP_PARTITION_POINTER_WORDS);
            j["borders"] = m_blobs.Add(WorldIndexBytes(indices));
            if (!own.empty())
            {
                std::vector<std::uint8_t> bytes(own.size() * CLIPMAP_COLLISION_BORDER_WIRE_SIZE);
                for (size_t i = 0u; i < own.size(); i++)
                    std::memcpy(&bytes[i * CLIPMAP_COLLISION_BORDER_WIRE_SIZE], StoredBytes(own[i]->source), CLIPMAP_COLLISION_BORDER_WIRE_SIZE);
                j["ownBorders"] = m_blobs.Add(bytes);
            }
            return j;
        }

        nlohmann::ordered_json MapEnts(const IW5::MapEnts& mapEnts)
        {
            nlohmann::ordered_json j;
            j["name"] = WorldAssetName(mapEnts.name);
            // The entity text is the .ents file the map entities dumper writes.
            j["numEntityChars"] = mapEnts.numEntityChars;
            if (!mapEnts.entityString)
                j["noEntityString"] = true;
            j["trigger"] = DumpMapTriggers(mapEnts.trigger, m_blobs);
            const auto& client = mapEnts.clientTrigger;
            auto& jClient = j["clientTrigger"];
            jClient["trigger"] = DumpMapTriggers(client.trigger, m_blobs);
            jClient["numClientTriggerNodes"] = client.numClientTriggerNodes;
            jClient["triggerStringLength"] = client.triggerStringLength;
            if (client.clientTriggerAabbTree && client.numClientTriggerNodes)
            {
                std::vector<std::uint8_t> bytes(client.numClientTriggerNodes * MAP_CLIENT_TRIGGER_NODE_SIZE);
                for (size_t i = 0u; i < client.numClientTriggerNodes; i++)
                    MapClientNodeToBe(&bytes[i * MAP_CLIENT_TRIGGER_NODE_SIZE], client.clientTriggerAabbTree[i]);
                jClient["aabbTree"] = m_blobs.Add(bytes);
            }
            if (client.triggerString && client.triggerStringLength)
                jClient["triggerString"] = m_blobs.Add(client.triggerString, client.triggerStringLength);
            const auto count = client.trigger.count;
            if (client.triggerStringOffsets && count)
            {
                std::vector<std::uint8_t> bytes(count * 2u);
                for (size_t i = 0u; i < count; i++)
                    WorldWriteBe16(&bytes[i * 2u], client.triggerStringOffsets[i]);
                jClient["triggerStringOffsets"] = m_blobs.Add(bytes);
            }
            if (client.triggerType && count)
                jClient["triggerType"] = m_blobs.Add(client.triggerType, count);
            if (client.origins && count)
            {
                std::vector<std::uint8_t> bytes(count * 12u);
                for (size_t i = 0u; i < count; i++)
                    for (size_t k = 0u; k < 3u; k++)
                        MapFloatToBe(&bytes[i * 12u + k * 4u], client.origins[i].v[k]);
                jClient["origins"] = m_blobs.Add(bytes);
            }
            if (client.scriptDelay && count)
            {
                std::vector<std::uint8_t> bytes(count * 4u);
                for (size_t i = 0u; i < count; i++)
                    MapFloatToBe(&bytes[i * 4u], client.scriptDelay[i]);
                jClient["scriptDelay"] = m_blobs.Add(bytes);
            }
            if (client.audioTriggers && count)
            {
                std::vector<std::uint8_t> bytes(count * 2u);
                for (size_t i = 0u; i < count; i++)
                    WorldWriteBe16(&bytes[i * 2u], static_cast<std::uint16_t>(client.audioTriggers[i]));
                jClient["audioTriggers"] = m_blobs.Add(bytes);
            }
            return j;
        }

        nlohmann::ordered_json Stages() const
        {
            auto j = nlohmann::ordered_json::array();
            for (size_t i = 0u; i < m_map.stageCount; i++)
            {
                const auto& stage = m_map.stages[i];
                const auto& s = stage.source;
                nlohmann::ordered_json jStage;
                jStage["name"] = WorldName(stage.name);
                jStage["origin"] = {WorldFloatToJson(s.origin[0].Get()), WorldFloatToJson(s.origin[1].Get()), WorldFloatToJson(s.origin[2].Get())};
                jStage["triggerIndex"] = s.triggerIndex.Get();
                jStage["sunPrimaryLightIndex"] = s.sunPrimaryLightIndex;
                if (s.pad13)
                    jStage["pad"] = s.pad13;
                j.push_back(std::move(jStage));
            }
            return j;
        }

        // Each array of the stage trigger is its own records or points into a trigger array of the map entities.
        nlohmann::ordered_json StageTrigger()
        {
            const auto& triggers = m_map.stageTrigger;
            const auto* mapEnts = m_map.mapEnts;
            nlohmann::ordered_json j;
            const auto array = [&](const char* name, const void* data, const size_t count, const size_t stride, auto&& mapEntsArray, auto&& own)
            {
                if (!data || !count)
                    return;
                if (mapEnts)
                {
                    const std::pair<const char*, const IW5::MapTriggers*> sources[]{
                        {"trigger",       &mapEnts->trigger              },
                        {"clientTrigger", &mapEnts->clientTrigger.trigger},
                    };
                    for (const auto& [sourceName, source] : sources)
                    {
                        const auto [sourceData, sourceCount] = mapEntsArray(*source);
                        WorldPointerPool pool;
                        pool.Add(sourceData, stride, sourceCount);
                        if (const auto index = pool.Index(data); index && *index >= 0)
                        {
                            j[name] = {
                                {"mapEnts", sourceName},
                                {"index",   *index    }
                            };
                            return;
                        }
                    }
                }
                j[name] = own();
            };
            array(
                "models",
                triggers.models,
                triggers.count,
                sizeof(IW5::TriggerModel),
                [](const IW5::MapTriggers& t)
                {
                    return std::make_pair(static_cast<const void*>(t.models), static_cast<size_t>(t.count));
                },
                [&]
                {
                    return Records(m_blobs, triggers.models, triggers.count);
                });
            array(
                "hulls",
                triggers.hulls,
                triggers.hullCount,
                sizeof(IW5::TriggerHull),
                [](const IW5::MapTriggers& t)
                {
                    return std::make_pair(static_cast<const void*>(t.hulls), static_cast<size_t>(t.hullCount));
                },
                [&]
                {
                    return Records(m_blobs, triggers.hulls, triggers.hullCount);
                });
            array(
                "slabs",
                triggers.slabs,
                triggers.slabCount,
                sizeof(IW5::TriggerSlab),
                [](const IW5::MapTriggers& t)
                {
                    return std::make_pair(static_cast<const void*>(t.slabs), static_cast<size_t>(t.slabCount));
                },
                [&]
                {
                    return Records(m_blobs, triggers.slabs, triggers.slabCount);
                });
            return j;
        }

        nlohmann::ordered_json DynEnts(const ClipMapDynEntityDef* defs, const size_t count)
        {
            nlohmann::ordered_json j;
            j["records"] = Records(m_blobs, defs, count, CLIP_DYN_ENTITY_POINTER_WORDS);
            auto jModels = nlohmann::ordered_json::array();
            auto jFx = nlohmann::ordered_json::array();
            auto jPhys = nlohmann::ordered_json::array();
            auto jHinges = nlohmann::ordered_json::array();
            for (size_t i = 0u; i < count; i++)
            {
                const auto& def = defs[i];
                jModels.push_back(WorldAsset<AssetXModel>(def.xModel));
                jFx.push_back(WorldAsset<AssetFx>(def.destroyFx));
                jPhys.push_back(WorldAsset<AssetPhysPreset>(def.physPreset));
                if (!def.hinge)
                {
                    jHinges.push_back(nullptr);
                    continue;
                }
                nlohmann::ordered_json jHinge;
                jHinge["axisOrigin"] = Floats(def.hinge->axisOrigin, 3u);
                jHinge["axisDir"] = Floats(def.hinge->axisDir, 3u);
                jHinge["isLimited"] = def.hinge->isLimited;
                jHinge["angleMin"] = WorldFloatToJson(def.hinge->angleMin);
                jHinge["angleMax"] = WorldFloatToJson(def.hinge->angleMax);
                jHinge["momentOfInertia"] = WorldFloatToJson(def.hinge->momentOfInertia);
                jHinge["friction"] = WorldFloatToJson(def.hinge->friction);
                jHinges.push_back(std::move(jHinge));
            }
            j["models"] = std::move(jModels);
            j["destroyFx"] = std::move(jFx);
            j["physPresets"] = std::move(jPhys);
            j["hinges"] = std::move(jHinges);
            return j;
        }

        const AssetDumpingContext& m_context;
        const ClipMap& m_map;
        WorldBlobWriter m_blobs;
        ClipCollisionDumper m_collision;
    };
} // namespace

namespace clip_map
{
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetClipMap::Type>& asset)
    {
        try
        {
            ClipMapDumper dumper(context, *asset.Asset());
            const auto j = dumper.Dump();
            WriteWorldFiles(context, CLIPMAP_FOLDER, asset.m_name, j, dumper.Blobs());
        }
        catch (const WorldDumpError& e)
        {
            con::error("ClipMap \"{}\" cannot be dumped: {}", asset.m_name, e.what());
        }
    }
} // namespace clip_map
