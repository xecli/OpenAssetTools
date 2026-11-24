#include "LoaderClipMapIW5Xenon.h"

#include "ClipCollisionLoaderIW5Xenon.h"
#include "Game/IW5Xenon/World/ClipCollisionFileIW5Xenon.h"
#include "Game/IW5Xenon/World/MapTriggersFileIW5Xenon.h"
#include "Maps/MapEntsCommon.h"
#include "WorldLoadIW5Xenon.h"

using namespace IW5Xenon;

namespace IW5Xenon
{
    // The trigger arrays of map entities with their counts (DumpMapTriggers).
    void LoadMapTriggers(const nlohmann::json& j, IW5::MapTriggers& triggers, WorldFile& file, MemoryManager& memory)
    {
        triggers = {};
        if (j.is_null())
            return;
        triggers.count = WorldNumber<std::uint32_t>(j, "count");
        triggers.hullCount = WorldNumber<std::uint32_t>(j, "hullCount");
        triggers.slabCount = WorldNumber<std::uint32_t>(j, "slabCount");
        const auto records = [&](const char* name, const size_t stride, const size_t count) -> const std::uint8_t*
        {
            const auto& jRef = WorldMember(j, name);
            if (jRef.is_null())
                return nullptr;
            const auto bytes = file.Get(jRef, name, stride);
            if (bytes.second / stride != count)
                throw WorldFileError(std::format("trigger {} has {} records, the count is {}", name, bytes.second / stride, count));
            return bytes.first;
        };
        if (const auto* p = records("models", MAP_TRIGGER_MODEL_SIZE, triggers.count))
        {
            triggers.models = memory.Alloc<IW5::TriggerModel>(triggers.count ? triggers.count : 1u);
            for (size_t i = 0u; i < triggers.count; i++)
                MapTriggerModelFromBe(triggers.models[i], p + i * MAP_TRIGGER_MODEL_SIZE);
        }
        if (const auto* p = records("hulls", MAP_TRIGGER_HULL_SIZE, triggers.hullCount))
        {
            triggers.hulls = memory.Alloc<IW5::TriggerHull>(triggers.hullCount ? triggers.hullCount : 1u);
            for (size_t i = 0u; i < triggers.hullCount; i++)
                MapTriggerHullFromBe(triggers.hulls[i], p + i * MAP_TRIGGER_HULL_SIZE);
        }
        if (const auto* p = records("slabs", MAP_TRIGGER_SLAB_SIZE, triggers.slabCount))
        {
            triggers.slabs = memory.Alloc<IW5::TriggerSlab>(triggers.slabCount ? triggers.slabCount : 1u);
            for (size_t i = 0u; i < triggers.slabCount; i++)
                MapTriggerSlabFromBe(triggers.slabs[i], p + i * MAP_TRIGGER_SLAB_SIZE);
        }
    }
} // namespace IW5Xenon

namespace
{
    constexpr size_t CLIPMAP_ROOT_POINTERS[]{
        0x00u, 0x0Cu, 0x14u, 0x1Cu, 0x24u, 0x2Cu, 0x34u, 0x3Cu, 0x40u, 0x44u, 0x48u, 0x50u, 0x58u, 0x60u, 0x68u, 0x70u, 0x74u, 0x7Cu,
        0x84u, 0x8Cu, 0x94u, 0x98u, 0x9Cu, 0xA8u, 0xB0u, 0xB8u, 0xC0u, 0xC8u, 0xCCu, 0xD0u, 0xD4u, 0xD8u, 0xDCu, 0xE0u, 0xE4u,
    };

    void ReadBounds(IW5::Bounds& bounds, const ClipMapBoundsWire& record)
    {
        for (size_t i = 0u; i < 3u; i++)
        {
            bounds.midPoint.v[i] = record.midPoint[i].Get();
            bounds.halfSize.v[i] = record.halfSize[i].Get();
        }
    }

    class ClipMapBuilder
    {
    public:
        ClipMapBuilder(MemoryManager& memory,
                       ISearchPath& searchPath,
                       WorldFile& file,
                       ClipMap& map,
                       GenericAssetRegistration& registration,
                       AssetCreationContext& context)
            : m_memory(memory),
              m_search_path(searchPath),
              m_file(file),
              m_map(map),
              m_registration(registration),
              m_context(context),
              m_json(file.Json()),
              m_collision(memory, file, context)
        {
        }

        void Build()
        {
            auto& map = m_map;
            const auto root = m_file.Get(WorldMember(m_json, "record"), "the root record");
            if (root.second != CLIPMAP_ROOT_WIRE_SIZE)
                throw WorldFileError(std::format("the root record is not {} bytes", CLIPMAP_ROOT_WIRE_SIZE));
            std::memcpy(StoredBytes(map.source), root.first, CLIPMAP_ROOT_WIRE_SIZE);
            WorldZeroWords(StoredBytes(map.source), CLIPMAP_ROOT_POINTERS);
            const auto& s = map.source;
            map.isInUse = s.isInUse.Get();
            map.numStaticModels = s.numStaticModels.Get();
            map.numNodes = s.numNodes.Get();
            map.numLeafs = s.numLeafs.Get();
            map.vertCount = s.vertCount.Get();
            map.triCount = s.triCount.Get();
            map.borderCount = s.borderCount.Get();
            map.partitionCount = s.partitionCount.Get();
            map.aabbTreeCount = s.aabbTreeCount.Get();
            map.numSubModels = s.numSubModels.Get();
            map.stageCount = s.stageCount;
            map.smodelNodeCount = s.smodelNodeCount.Get();
            map.dynEntCount[0] = s.dynEntCount[0].Get();
            map.dynEntCount[1] = s.dynEntCount[1].Get();
            map.checksum = s.checksum.Get();

            // The ClipInfo records; the clipmap's own is stored in its root.
            m_collision.Load(m_json, &map.info);
            if (WorldArray(m_json, "infos").empty())
                throw WorldFileError("\"infos\" does not hold the clipmap's ClipInfo");
            map.source.info = map.info.source;
            map.pInfo = m_collision.Info(WorldNumber<std::int64_t>(m_json, "pInfo", -1));

            if (const auto& jModels = WorldMember(m_json, "staticModels"); !jModels.is_null())
            {
                const auto* records = Records(jModels, CLIPMAP_STATIC_MODEL_WIRE_SIZE, map.numStaticModels, "the static models");
                const auto& jNames = Names(jModels, "models", map.numStaticModels);
                map.staticModelList = m_memory.Alloc<ClipMapStaticModel>(map.numStaticModels ? map.numStaticModels : 1u);
                for (size_t i = 0u; i < map.numStaticModels; i++)
                {
                    auto& model = map.staticModelList[i];
                    std::memcpy(StoredBytes(model.source), records + i * CLIPMAP_STATIC_MODEL_WIRE_SIZE, CLIPMAP_STATIC_MODEL_WIRE_SIZE);
                    WorldZeroWords(StoredBytes(model.source), CLIP_STATIC_MODEL_POINTER_WORDS);
                    model.xmodel = WorldDependency<AssetXModel>(m_context, m_registration, jNames[i], "model");
                }
            }
            if (const auto& jNodes = WorldMember(m_json, "nodes"); !jNodes.is_null())
            {
                const auto* records = Records(jNodes, CLIPMAP_NODE_WIRE_SIZE, map.numNodes, "the nodes");
                const auto planes = m_file.Get(WorldMember(jNodes, "planes"), "the node planes", 4u);
                if (planes.second / 4u != map.numNodes)
                    throw WorldFileError("the node planes do not have one entry per node");
                map.nodes = m_memory.Alloc<ClipMapNode>(map.numNodes ? map.numNodes : 1u);
                for (size_t i = 0u; i < map.numNodes; i++)
                {
                    auto& node = map.nodes[i];
                    std::memcpy(StoredBytes(node.source), records + i * CLIPMAP_NODE_WIRE_SIZE, CLIPMAP_NODE_WIRE_SIZE);
                    WorldZeroWords(StoredBytes(node.source), CLIP_NODE_POINTER_WORDS);
                    node.plane = m_collision.Plane(WorldIndexAt(planes.first, i));
                    node.children[0] = node.source.children[0].Get();
                    node.children[1] = node.source.children[1].Get();
                }
            }
            if (const auto& jLeafs = WorldMember(m_json, "leafs"); !jLeafs.is_null())
            {
                const auto* records = RecordsOf(jLeafs, CLIPMAP_LEAF_WIRE_SIZE, map.numLeafs, "the leafs");
                map.leafs = m_memory.Alloc<ClipMapLeaf>(map.numLeafs ? map.numLeafs : 1u);
                for (size_t i = 0u; i < map.numLeafs; i++)
                {
                    auto& leaf = map.leafs[i];
                    std::memcpy(StoredBytes(leaf.source), records + i * CLIPMAP_LEAF_WIRE_SIZE, CLIPMAP_LEAF_WIRE_SIZE);
                    leaf.firstCollAabbIndex = leaf.source.firstCollAabbIndex.Get();
                    leaf.collAabbCount = leaf.source.collAabbCount.Get();
                    leaf.brushContents = leaf.source.brushContents.Get();
                    leaf.terrainContents = leaf.source.terrainContents.Get();
                    ReadBounds(leaf.bounds, leaf.source.bounds);
                    leaf.leafBrushNode = leaf.source.leafBrushNode.Get();
                }
            }
            if (const auto& jVerts = WorldMember(m_json, "verts"); !jVerts.is_null())
            {
                const auto* bytes = RecordsOf(jVerts, 12u, map.vertCount, "the vertices");
                map.verts = static_cast<float (*)[3]>(m_memory.AllocRaw(std::max<size_t>(map.vertCount, 1u) * 12u));
                for (size_t i = 0u; i < map.vertCount; i++)
                    for (size_t k = 0u; k < 3u; k++)
                        map.verts[i][k] = MapFloatFromBe(bytes + i * 12u + k * 4u);
            }
            const auto triIndexCount = map.triCount > 0 ? static_cast<size_t>(map.triCount) * 3u : 0u;
            if (const auto& jIndices = WorldMember(m_json, "triIndices"); !jIndices.is_null())
            {
                const auto* bytes = RecordsOf(jIndices, 2u, triIndexCount, "the triangle indices");
                map.triIndices = m_memory.Alloc<std::uint16_t>(std::max<size_t>(triIndexCount, 1u));
                for (size_t i = 0u; i < triIndexCount; i++)
                    map.triIndices[i] = WorldReadBe16(bytes + i * 2u);
            }
            if (const auto& jWalkable = WorldMember(m_json, "triEdgeIsWalkable"); !jWalkable.is_null())
            {
                size_t size;
                map.triEdgeIsWalkable = m_file.Copy(m_memory, jWalkable, size, "the walkable triangle edges");
                if (size != (triIndexCount + 31u) / 32u * 4u)
                    throw WorldFileError("the walkable triangle edges do not hold one bit per triangle edge in whole words");
            }
            const auto borderCount = map.borderCount > 0 ? static_cast<size_t>(map.borderCount) : 0u;
            if (const auto& jBorders = WorldMember(m_json, "borders"); !jBorders.is_null())
            {
                const auto* records = RecordsOf(jBorders, CLIPMAP_COLLISION_BORDER_WIRE_SIZE, borderCount, "the borders");
                map.borders = m_memory.Alloc<ClipMapCollisionBorder>(borderCount ? borderCount : 1u);
                for (size_t i = 0u; i < borderCount; i++)
                    Border(map.borders[i], records + i * CLIPMAP_COLLISION_BORDER_WIRE_SIZE);
            }
            if (const auto& jPartitions = WorldMember(m_json, "partitions"); !jPartitions.is_null())
                Partitions(jPartitions, borderCount);
            const auto aabbCount = map.aabbTreeCount > 0 ? static_cast<size_t>(map.aabbTreeCount) : 0u;
            if (const auto& jTrees = WorldMember(m_json, "aabbTrees"); !jTrees.is_null())
            {
                const auto* records = RecordsOf(jTrees, CLIPMAP_COLLISION_AABB_TREE_WIRE_SIZE, aabbCount, "the AABB trees");
                map.aabbTrees = m_memory.Alloc<ClipMapCollisionAabbTree>(aabbCount ? aabbCount : 1u);
                for (size_t i = 0u; i < aabbCount; i++)
                {
                    auto& tree = map.aabbTrees[i];
                    std::memcpy(StoredBytes(tree.source), records + i * CLIPMAP_COLLISION_AABB_TREE_WIRE_SIZE, CLIPMAP_COLLISION_AABB_TREE_WIRE_SIZE);
                    for (size_t k = 0u; k < 3u; k++)
                    {
                        tree.midPoint[k] = tree.source.midPoint[k].Get();
                        tree.halfSize[k] = tree.source.halfSize[k].Get();
                    }
                    tree.materialIndex = tree.source.materialIndex.Get();
                    tree.childCount = tree.source.childCount.Get();
                    tree.index = tree.source.index.Get();
                }
            }
            if (const auto& jModels = WorldMember(m_json, "cmodels"); !jModels.is_null())
                map.cmodels = LoadClipModels(jModels, map.numSubModels, m_file, m_memory, m_collision);
            if (const auto& jNodes = WorldMember(m_json, "smodelNodes"); !jNodes.is_null())
            {
                const auto* records = RecordsOf(jNodes, CLIPMAP_SMODEL_AABB_NODE_WIRE_SIZE, map.smodelNodeCount, "the static model nodes");
                map.smodelNodes = m_memory.Alloc<ClipMapSModelAabbNode>(map.smodelNodeCount ? map.smodelNodeCount : 1u);
                for (size_t i = 0u; i < map.smodelNodeCount; i++)
                {
                    auto& node = map.smodelNodes[i];
                    std::memcpy(StoredBytes(node.source), records + i * CLIPMAP_SMODEL_AABB_NODE_WIRE_SIZE, CLIPMAP_SMODEL_AABB_NODE_WIRE_SIZE);
                    ReadBounds(node.bounds, node.source.bounds);
                    node.firstChild = node.source.firstChild.Get();
                    node.childCount = node.source.childCount.Get();
                }
            }
            if (const auto& jMapEnts = WorldMember(m_json, "mapEnts"); !jMapEnts.is_null())
                map.mapEnts = MapEnts(jMapEnts);
            if (const auto& jStages = WorldArray(m_json, "stages"); !jStages.is_null())
                Stages(jStages);
            StageTrigger(WorldMember(m_json, "stageTrigger"));
            const auto& jDynEnts = WorldArray(m_json, "dynEnts");
            for (size_t list = 0u; list < 2u; list++)
            {
                if (jDynEnts.is_array() && list < jDynEnts.size() && !jDynEnts[list].is_null())
                    DynEnts(jDynEnts[list], list);
            }
        }

        static ClipMapModel*
            LoadClipModels(const nlohmann::json& jModels, const size_t count, WorldFile& file, MemoryManager& memory, const ClipCollisionLoader& collision)
        {
            const auto records = file.Get(WorldMember(jModels, "records"), "the submodels", CLIPMAP_MODEL_WIRE_SIZE);
            if (records.second / CLIPMAP_MODEL_WIRE_SIZE != count)
                throw WorldFileError(std::format("the submodels have {} records, the count is {}", records.second / CLIPMAP_MODEL_WIRE_SIZE, count));
            const auto infos = file.Get(WorldMember(jModels, "infos"), "the submodel ClipInfos", 4u);
            if (infos.second / 4u != count)
                throw WorldFileError("the submodel ClipInfos do not have one entry per submodel");
            auto* models = memory.Alloc<ClipMapModel>(count ? count : 1u);
            for (size_t i = 0u; i < count; i++)
            {
                auto& model = models[i];
                std::memcpy(StoredBytes(model.source), records.first + i * CLIPMAP_MODEL_WIRE_SIZE, CLIPMAP_MODEL_WIRE_SIZE);
                WorldZeroWords(StoredBytes(model.source), CLIP_MODEL_POINTER_WORDS);
                ReadBounds(model.bounds, model.source.bounds);
                model.radius = model.source.radius.Get();
                model.info = collision.Info(WorldIndexAt(infos.first, i));
                model.leaf.firstCollAabbIndex = model.source.leaf.firstCollAabbIndex.Get();
                model.leaf.collAabbCount = model.source.leaf.collAabbCount.Get();
                model.leaf.brushContents = model.source.leaf.brushContents.Get();
                model.leaf.terrainContents = model.source.leaf.terrainContents.Get();
                ReadBounds(model.leaf.bounds, model.source.leaf.bounds);
                model.leaf.leafBrushNode = model.source.leaf.leafBrushNode.Get();
            }
            return models;
        }

    private:
        const std::uint8_t* Records(const nlohmann::json& jArray, const size_t stride, const size_t count, const char* what)
        {
            return RecordsOf(WorldMember(jArray, "records"), stride, count, what);
        }

        const std::uint8_t* RecordsOf(const nlohmann::json& jRef, const size_t stride, const size_t count, const char* what)
        {
            const auto bytes = m_file.Get(jRef, what, stride);
            if (bytes.second / stride != count)
                throw WorldFileError(std::format("{} have {} records, the count is {}", what, bytes.second / stride, count));
            return bytes.first;
        }

        static const nlohmann::json& Names(const nlohmann::json& jArray, const char* name, const size_t count)
        {
            const auto& jNames = WorldArray(jArray, name);
            if (count && (!jNames.is_array() || jNames.size() != count))
                throw WorldFileError(std::format("\"{}\" does not name one asset per record", name));
            return jNames;
        }

        static void Border(ClipMapCollisionBorder& border, const std::uint8_t* record)
        {
            std::memcpy(StoredBytes(border.source), record, CLIPMAP_COLLISION_BORDER_WIRE_SIZE);
            for (size_t k = 0u; k < 3u; k++)
                border.distEq[k] = border.source.distEq[k].Get();
            border.zBase = border.source.zBase.Get();
            border.zSlope = border.source.zSlope.Get();
            border.start = border.source.start.Get();
            border.length = border.source.length.Get();
        }

        void Partitions(const nlohmann::json& jPartitions, const size_t borderCount)
        {
            auto& map = m_map;
            const auto count = map.partitionCount > 0 ? static_cast<size_t>(map.partitionCount) : 0u;
            const auto* records = Records(jPartitions, CLIPMAP_COLLISION_PARTITION_WIRE_SIZE, count, "the partitions");
            const auto borders = m_file.Get(WorldMember(jPartitions, "borders"), "the partition borders", 4u);
            if (borders.second / 4u != count)
                throw WorldFileError("the partition borders do not have one entry per partition");
            ClipMapCollisionBorder* own = nullptr;
            size_t ownCount = 0u;
            if (const auto& jOwn = WorldMember(jPartitions, "ownBorders"); !jOwn.is_null())
            {
                const auto bytes = m_file.Get(jOwn, "the partitions' own borders", CLIPMAP_COLLISION_BORDER_WIRE_SIZE);
                ownCount = bytes.second / CLIPMAP_COLLISION_BORDER_WIRE_SIZE;
                own = m_memory.Alloc<ClipMapCollisionBorder>(ownCount ? ownCount : 1u);
                for (size_t i = 0u; i < ownCount; i++)
                    Border(own[i], bytes.first + i * CLIPMAP_COLLISION_BORDER_WIRE_SIZE);
            }
            map.partitions = m_memory.Alloc<ClipMapCollisionPartition>(count ? count : 1u);
            for (size_t i = 0u; i < count; i++)
            {
                auto& partition = map.partitions[i];
                std::memcpy(StoredBytes(partition.source), records + i * CLIPMAP_COLLISION_PARTITION_WIRE_SIZE, CLIPMAP_COLLISION_PARTITION_WIRE_SIZE);
                WorldZeroWords(StoredBytes(partition.source), CLIP_PARTITION_POINTER_WORDS);
                partition.triCount = partition.source.triCount;
                partition.borderCount = partition.source.borderCount;
                partition.firstVertSegment = partition.source.firstVertSegment;
                partition.firstTri = partition.source.firstTri.Get();
                const auto index = WorldIndexAt(borders.first, i);
                if (index == -1)
                    partition.borders = nullptr;
                else if (index >= 0)
                {
                    // A partition without borders may point at the end of the border array.
                    if (!map.borders || static_cast<size_t>(index) > borderCount)
                        throw WorldFileError("a partition's borders are outside the border array");
                    partition.borders = map.borders + index;
                }
                else
                {
                    const auto ownIndex = static_cast<size_t>(-2 - index);
                    if (ownIndex >= ownCount)
                        throw WorldFileError("a partition's own border is outside \"ownBorders\"");
                    partition.borders = &own[ownIndex];
                }
            }
        }

        IW5::MapEnts* MapEnts(const nlohmann::json& j)
        {
            auto* mapEnts = m_memory.Alloc<IW5::MapEnts>();
            mapEnts->name = WorldString(m_memory, j, "name");
            if (!mapEnts->name)
                throw WorldFileError("the map entities have no name");
            // The entity text is the .ents file of the map entities, as the map entities dumper writes it.
            if (const auto& jNone = WorldMember(j, "noEntityString"); !(jNone.is_boolean() && jNone.get<bool>()))
            {
                const auto file = m_search_path.Open(map_ents::GetEntsFileNameForAssetName(mapEnts->name));
                if (!file.IsOpen())
                    throw WorldFileError(std::format("the entity text \"{}\" is missing", map_ents::GetEntsFileNameForAssetName(mapEnts->name)));
                const auto length = static_cast<size_t>(file.m_length);
                mapEnts->numEntityChars = WorldNumber<std::int32_t>(j, "numEntityChars", static_cast<std::int32_t>(length + 1u));
                if (mapEnts->numEntityChars < 0 || static_cast<size_t>(mapEnts->numEntityChars) < length)
                    throw WorldFileError("numEntityChars is smaller than the entity text");
                auto* text = m_memory.Alloc<char>(std::max<size_t>(static_cast<size_t>(mapEnts->numEntityChars), 1u));
                file.m_stream->read(text, static_cast<std::streamsize>(length));
                if (file.m_stream->gcount() != static_cast<std::streamsize>(length))
                    throw WorldFileError("the entity text cannot be read");
                mapEnts->entityString = text;
            }
            else
                mapEnts->numEntityChars = WorldNumber<std::int32_t>(j, "numEntityChars");

            LoadMapTriggers(WorldMember(j, "trigger"), mapEnts->trigger, m_file, m_memory);
            const auto& jClient = WorldMember(j, "clientTrigger");
            auto& client = mapEnts->clientTrigger;
            LoadMapTriggers(WorldMember(jClient, "trigger"), client.trigger, m_file, m_memory);
            client.numClientTriggerNodes = WorldNumber<std::uint16_t>(jClient, "numClientTriggerNodes");
            client.triggerStringLength = WorldNumber<std::uint32_t>(jClient, "triggerStringLength");
            const auto count = client.trigger.count;
            const auto bytes = [&](const char* name, const size_t stride, const size_t expected) -> const std::uint8_t*
            {
                const auto& jRef = WorldMember(jClient, name);
                if (jRef.is_null())
                    return nullptr;
                const auto data = m_file.Get(jRef, name, stride);
                if (data.second / stride != expected)
                    throw WorldFileError(std::format("client trigger {} has {} entries, the counts give {}", name, data.second / stride, expected));
                return data.first;
            };
            if (const auto* p = bytes("aabbTree", MAP_CLIENT_TRIGGER_NODE_SIZE, client.numClientTriggerNodes))
            {
                client.clientTriggerAabbTree = m_memory.Alloc<IW5::ClientTriggerAabbNode>(std::max<size_t>(client.numClientTriggerNodes, 1u));
                for (size_t i = 0u; i < client.numClientTriggerNodes; i++)
                    MapClientNodeFromBe(client.clientTriggerAabbTree[i], p + i * MAP_CLIENT_TRIGGER_NODE_SIZE);
            }
            if (const auto* p = bytes("triggerString", 1u, client.triggerStringLength))
            {
                client.triggerString = m_memory.Alloc<char>(std::max<size_t>(client.triggerStringLength, 1u));
                std::memcpy(client.triggerString, p, client.triggerStringLength);
            }
            if (const auto* p = bytes("triggerStringOffsets", 2u, count))
            {
                client.triggerStringOffsets = m_memory.Alloc<std::uint16_t>(std::max<size_t>(count, 1u));
                for (size_t i = 0u; i < count; i++)
                    client.triggerStringOffsets[i] = WorldReadBe16(p + i * 2u);
            }
            if (const auto* p = bytes("triggerType", 1u, count))
            {
                client.triggerType = m_memory.Alloc<unsigned char>(std::max<size_t>(count, 1u));
                std::memcpy(client.triggerType, p, count);
            }
            if (const auto* p = bytes("origins", 12u, count))
            {
                client.origins = m_memory.Alloc<IW5::vec3_t>(std::max<size_t>(count, 1u));
                for (size_t i = 0u; i < count; i++)
                    for (size_t k = 0u; k < 3u; k++)
                        client.origins[i].v[k] = MapFloatFromBe(p + i * 12u + k * 4u);
            }
            if (const auto* p = bytes("scriptDelay", 4u, count))
            {
                client.scriptDelay = m_memory.Alloc<float>(std::max<size_t>(count, 1u));
                for (size_t i = 0u; i < count; i++)
                    client.scriptDelay[i] = MapFloatFromBe(p + i * 4u);
            }
            if (const auto* p = bytes("audioTriggers", 2u, count))
            {
                client.audioTriggers = m_memory.Alloc<short>(std::max<size_t>(count, 1u));
                for (size_t i = 0u; i < count; i++)
                    client.audioTriggers[i] = static_cast<short>(WorldReadBe16(p + i * 2u));
            }
            return mapEnts;
        }

        void Stages(const nlohmann::json& jStages)
        {
            auto& map = m_map;
            if (jStages.size() != map.stageCount)
                throw WorldFileError(std::format("\"stages\" has {} stages, the count is {}", jStages.size(), map.stageCount));
            map.stages = m_memory.Alloc<ClipMapStage>(std::max<size_t>(map.stageCount, 1u));
            for (size_t i = 0u; i < map.stageCount; i++)
            {
                const auto& jStage = jStages[i];
                auto& stage = map.stages[i];
                auto& record = stage.source;
                stage.name = WorldString(m_memory, jStage, "name");
                const auto& jOrigin = WorldMember(jStage, "origin");
                if (!jOrigin.is_null())
                {
                    if (!jOrigin.is_array() || jOrigin.size() != 3u)
                        throw WorldFileError("a stage origin is not three numbers");
                    for (size_t k = 0u; k < 3u; k++)
                    {
                        if (!WorldFloatFromJson(jOrigin[k], stage.origin[k]))
                            throw WorldFileError("a stage origin is not three numbers");
                        record.origin[k].Set(stage.origin[k]);
                    }
                }
                stage.triggerIndex = WorldNumber<std::uint16_t>(jStage, "triggerIndex");
                stage.sunPrimaryLightIndex = WorldNumber<std::uint8_t>(jStage, "sunPrimaryLightIndex");
                record.triggerIndex.Set(stage.triggerIndex);
                record.sunPrimaryLightIndex = stage.sunPrimaryLightIndex;
                record.pad13 = WorldNumber<std::uint8_t>(jStage, "pad");
            }
        }

        void StageTrigger(const nlohmann::json& j)
        {
            auto& triggers = m_map.stageTrigger;
            triggers.source = m_map.source.stageTrigger;
            triggers.count = triggers.source.count.Get();
            triggers.hullCount = triggers.source.hullCount.Get();
            triggers.slabCount = triggers.source.slabCount.Get();
            const auto array = [&](const char* name, const size_t count, const size_t stride, auto mapEntsArray, auto& destination, auto&& own)
            {
                const auto& jArray = WorldMember(j, name);
                if (jArray.is_null())
                    return;
                if (jArray.contains("mapEnts"))
                {
                    const auto source = WorldMember(jArray, "mapEnts");
                    if (!m_map.mapEnts || !source.is_string())
                        throw WorldFileError(std::format("stage trigger {} points into missing map entities", name));
                    const auto& triggerSource = source == "clientTrigger" ? m_map.mapEnts->clientTrigger.trigger : m_map.mapEnts->trigger;
                    const auto [data, sourceCount] = mapEntsArray(triggerSource);
                    const auto index = WorldNumber<std::uint32_t>(jArray, "index");
                    if (!data || index >= sourceCount)
                        throw WorldFileError(std::format("stage trigger {} points outside the map entities' triggers", name));
                    destination = reinterpret_cast<std::remove_reference_t<decltype(destination)>>(static_cast<std::uint8_t*>(data) + index * stride);
                    return;
                }
                destination = own(RecordsOf(jArray,
                                            stride == sizeof(IW5::TriggerModel)  ? CLIPMAP_TRIGGER_MODEL_WIRE_SIZE
                                            : stride == sizeof(IW5::TriggerHull) ? CLIPMAP_TRIGGER_HULL_WIRE_SIZE
                                                                                 : CLIPMAP_TRIGGER_SLAB_WIRE_SIZE,
                                            count,
                                            name));
            };
            array(
                "models",
                triggers.count,
                sizeof(IW5::TriggerModel),
                [](const IW5::MapTriggers& t)
                {
                    return std::make_pair(static_cast<void*>(t.models), static_cast<size_t>(t.count));
                },
                triggers.models,
                [&](const std::uint8_t* records)
                {
                    auto* models = m_memory.Alloc<ClipMapTriggerModel>(std::max<size_t>(triggers.count, 1u));
                    for (size_t i = 0u; i < triggers.count; i++)
                    {
                        auto& model = models[i];
                        std::memcpy(StoredBytes(model.source), records + i * CLIPMAP_TRIGGER_MODEL_WIRE_SIZE, CLIPMAP_TRIGGER_MODEL_WIRE_SIZE);
                        model.contents = model.source.contents.Get();
                        model.hullCount = model.source.hullCount.Get();
                        model.firstHull = model.source.firstHull.Get();
                    }
                    return models;
                });
            array(
                "hulls",
                triggers.hullCount,
                sizeof(IW5::TriggerHull),
                [](const IW5::MapTriggers& t)
                {
                    return std::make_pair(static_cast<void*>(t.hulls), static_cast<size_t>(t.hullCount));
                },
                triggers.hulls,
                [&](const std::uint8_t* records)
                {
                    auto* hulls = m_memory.Alloc<ClipMapTriggerHull>(std::max<size_t>(triggers.hullCount, 1u));
                    for (size_t i = 0u; i < triggers.hullCount; i++)
                    {
                        auto& hull = hulls[i];
                        std::memcpy(StoredBytes(hull.source), records + i * CLIPMAP_TRIGGER_HULL_WIRE_SIZE, CLIPMAP_TRIGGER_HULL_WIRE_SIZE);
                        ReadBounds(hull.bounds, hull.source.bounds);
                        hull.contents = hull.source.contents.Get();
                        hull.slabCount = hull.source.slabCount.Get();
                        hull.firstSlab = hull.source.firstSlab.Get();
                    }
                    return hulls;
                });
            array(
                "slabs",
                triggers.slabCount,
                sizeof(IW5::TriggerSlab),
                [](const IW5::MapTriggers& t)
                {
                    return std::make_pair(static_cast<void*>(t.slabs), static_cast<size_t>(t.slabCount));
                },
                triggers.slabs,
                [&](const std::uint8_t* records)
                {
                    auto* slabs = m_memory.Alloc<ClipMapTriggerSlab>(std::max<size_t>(triggers.slabCount, 1u));
                    for (size_t i = 0u; i < triggers.slabCount; i++)
                    {
                        auto& slab = slabs[i];
                        std::memcpy(StoredBytes(slab.source), records + i * CLIPMAP_TRIGGER_SLAB_WIRE_SIZE, CLIPMAP_TRIGGER_SLAB_WIRE_SIZE);
                        for (size_t k = 0u; k < 3u; k++)
                            slab.dir[k] = slab.source.dir[k].Get();
                        slab.midPoint = slab.source.midPoint.Get();
                        slab.halfSize = slab.source.halfSize.Get();
                    }
                    return slabs;
                });
        }

        void DynEnts(const nlohmann::json& j, const size_t list)
        {
            auto& map = m_map;
            const auto count = map.dynEntCount[list];
            const auto* records = Records(j, CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE, count, "the dynamic entities");
            const auto& jModels = Names(j, "models", count);
            const auto& jFx = Names(j, "destroyFx", count);
            const auto& jPhys = Names(j, "physPresets", count);
            const auto& jHinges = Names(j, "hinges", count);
            map.dynEntDefList[list] = m_memory.Alloc<ClipMapDynEntityDef>(std::max<size_t>(count, 1u));
            for (size_t i = 0u; i < count; i++)
            {
                auto& def = map.dynEntDefList[list][i];
                std::memcpy(StoredBytes(def.source), records + i * CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE, CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE);
                WorldZeroWords(StoredBytes(def.source), CLIP_DYN_ENTITY_POINTER_WORDS);
                const auto& s = def.source;
                def.type = static_cast<IW5::DynEntityType>(s.type.Get());
                for (size_t k = 0u; k < 4u; k++)
                    def.pose.quat[k] = s.pose.quat[k].Get();
                for (size_t k = 0u; k < 3u; k++)
                    def.pose.origin[k] = s.pose.origin[k].Get();
                def.brushModel = s.brushModel.Get();
                def.physicsBrushModel = s.physicsBrushModel.Get();
                def.health = s.health.Get();
                for (size_t k = 0u; k < 3u; k++)
                {
                    def.mass.centerOfMass[k] = s.mass.centerOfMass[k].Get();
                    def.mass.momentsOfInertia[k] = s.mass.momentsOfInertia[k].Get();
                    def.mass.productsOfInertia[k] = s.mass.productsOfInertia[k].Get();
                }
                def.contents = s.contents.Get();
                // In the order the game loads them.
                def.xModel = WorldDependency<AssetXModel>(m_context, m_registration, jModels[i], "model");
                def.destroyFx = WorldDependency<AssetFx>(m_context, m_registration, jFx[i], "effect");
                def.physPreset = WorldDependency<AssetPhysPreset>(m_context, m_registration, jPhys[i], "physics preset");
                const auto& jHinge = jHinges[i];
                if (jHinge.is_null())
                    continue;
                def.hinge = m_memory.Alloc<IW5::DynEntityHingeDef>();
                const auto vec3 = [&](const char* name, float (&value)[3])
                {
                    const auto& jValue = WorldMember(jHinge, name);
                    if (!jValue.is_array() || jValue.size() != 3u)
                        throw WorldFileError(std::format("hinge {} is not three numbers", name));
                    for (size_t k = 0u; k < 3u; k++)
                        if (!WorldFloatFromJson(jValue[k], value[k]))
                            throw WorldFileError(std::format("hinge {} is not three numbers", name));
                };
                vec3("axisOrigin", def.hinge->axisOrigin);
                vec3("axisDir", def.hinge->axisDir);
                def.hinge->isLimited = WorldMember(jHinge, "isLimited").is_boolean() && WorldMember(jHinge, "isLimited").get<bool>();
                def.hinge->angleMin = WorldFloat(jHinge, "angleMin");
                def.hinge->angleMax = WorldFloat(jHinge, "angleMax");
                def.hinge->momentOfInertia = WorldFloat(jHinge, "momentOfInertia");
                def.hinge->friction = WorldFloat(jHinge, "friction");
            }
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
        WorldFile& m_file;
        ClipMap& m_map;
        GenericAssetRegistration& m_registration;
        AssetCreationContext& m_context;
        const nlohmann::json& m_json;
        ClipCollisionLoader m_collision;
    };

    class ClipMapLoader final : public AssetCreator<AssetClipMap>
    {
    public:
        ClipMapLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            return CreateWorldAsset(m_search_path,
                                    CLIPMAP_FOLDER,
                                    "clipmap",
                                    "ClipMap",
                                    assetName,
                                    [&](WorldFile& file)
                                    {
                                        auto* map = m_memory.Alloc<ClipMap>();
                                        map->name = m_memory.Dup(assetName.c_str());
                                        AssetRegistration<AssetClipMap> registration(assetName, map);
                                        ClipMapBuilder(m_memory, m_search_path, file, *map, registration, context).Build();
                                        return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
                                    });
        }

    private:
        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace clip_map
{
    std::unique_ptr<AssetCreator<AssetClipMap>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<ClipMapLoader>(memory, searchPath);
    }
} // namespace clip_map
