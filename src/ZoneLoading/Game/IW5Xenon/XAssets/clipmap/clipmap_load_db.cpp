#include "clipmap_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/fx/fx_load_db.h"
#include "Game/IW5Xenon/XAssets/mapents/mapents_load_db.h"
#include "Game/IW5Xenon/XAssets/physpreset/physpreset_load_db.h"
#include "Game/IW5Xenon/XAssets/xmodel/xmodel_load_db.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <limits>
#include <type_traits>

using namespace IW5Xenon;

namespace
{
    std::uint32_t U32(const std::uint8_t* p)
    {
        return (std::uint32_t(p[0]) << 24u) | (std::uint32_t(p[1]) << 16u) | (std::uint32_t(p[2]) << 8u) | p[3];
    }

    std::uint16_t U16(const std::uint8_t* p)
    {
        return static_cast<std::uint16_t>((std::uint16_t(p[0]) << 8u) | p[1]);
    }

    float F32(const std::uint8_t* p)
    {
        const auto bits = U32(p);
        float result;
        std::memcpy(&result, &bits, sizeof(result));
        return result;
    }

    void Bounds(IW5::Bounds& bounds, const ClipMapBoundsWire& record)
    {
        for (std::size_t i = 0; i < 3u; ++i)
        {
            bounds.midPoint.v[i] = record.midPoint[i].Get();
            bounds.halfSize.v[i] = record.halfSize[i].Get();
        }
    }

    template<typename T> T* Pointer(const std::uint32_t value)
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(value));
    }

    [[noreturn]] void Reject(const char* message)
    {
        throw InvalidAssetLengthException(ASSET_TYPE_CLIPMAP, message, -1);
    }

    std::size_t Bytes(const std::size_t count, const std::size_t stride)
    {
        if (stride != 0u && count > std::numeric_limits<std::size_t>::max() / stride)
            Reject("ClipMap array overflow");
        return count * stride;
    }

    void CopySource(std::uint8_t* destination, const std::uint8_t* source, const std::size_t size)
    {
        std::memcpy(destination, source, size);
    }

    bool InlineSelector(const std::uint32_t selector)
    {
        return selector == 0xFFFFFFFFu || selector == 0xFFFFFFFEu;
    }

    bool FollowingSelector(const std::uint32_t selector)
    {
        return selector == 0xFFFFFFFFu;
    }

    void ReadModel(ClipMapModel& model, const std::uint8_t* wire)
    {
        model = {};
        std::memcpy(StoredBytes(model.source), wire, CLIPMAP_MODEL_WIRE_SIZE);
        Bounds(model.bounds, model.source.bounds);
        model.radius = model.source.radius.Get();
        model.info = Pointer<ClipInfo>(model.source.info.Get());
        model.leaf.firstCollAabbIndex = model.source.leaf.firstCollAabbIndex.Get();
        model.leaf.collAabbCount = model.source.leaf.collAabbCount.Get();
        model.leaf.brushContents = model.source.leaf.brushContents.Get();
        model.leaf.terrainContents = model.source.leaf.terrainContents.Get();
        Bounds(model.leaf.bounds, model.source.leaf.bounds);
        model.leaf.leafBrushNode = model.source.leaf.leafBrushNode.Get();
    }

} // namespace

Loader_ClipMap::Loader_ClipMap(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_CLIPMAP, zone, stream, context)
{
}

XAssetInfo<ClipMap>* Loader_ClipMap::Load(ClipMap** asset)
{
    assert(asset);
    m_dependencies.clear();
    XAssetInfo<ClipMap>* result = nullptr;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);

    if (*asset)
    {
        const auto kind = GetZonePointerType(*asset);
        if (kind == ZonePointerType::FOLLOWING || kind == ZonePointerType::INSERT)
        {
            const auto inserted = kind == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : std::uintptr_t{0u};
            auto* loaded = LoadInline();
            auto* copy = m_memory.Alloc<ClipMap>();
            std::memcpy(copy, loaded, sizeof(*copy));
            result = static_cast<XAssetInfo<ClipMap>*>(LinkAsset(copy->name, copy, std::move(m_dependencies), {}, {}));
            *asset = result->Asset();
            if (kind == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            result = FindAssetInfoByPointer(m_zone, ASSET_TYPE_CLIPMAP, *asset);
        }
    }

    m_stream.PopBlock();
    return result;
}

void Loader_ClipMap::AddDependency(XAssetInfoGeneric* info)
{
    if (info && std::find(m_dependencies.begin(), m_dependencies.end(), info) == m_dependencies.end())
        m_dependencies.push_back(info);
}

void* Loader_ClipMap::ResolveAlias(const std::uint32_t selector)
{
    if (!selector)
        return nullptr;
    const auto lookup = m_stream.ConvertOffsetToPointerLookup(Pointer<void>(selector));
    if (lookup.HasLookup())
        return *static_cast<void**>(lookup.Expect());
    return m_stream.ConvertOffsetToPointerNative(Pointer<void>(selector));
}

ClipMapPlane* Loader_ClipMap::ResolvePlaneAlias(const std::uint32_t selector)
{
    const auto* blockAddress = static_cast<const std::uint8_t*>(m_stream.ConvertOffsetToPointerNative(Pointer<void>(selector)));
    for (const auto& [planes, count] : m_plane_arrays)
    {
        if (blockAddress >= planes && blockAddress < planes + count * CLIPMAP_PLANE_WIRE_SIZE)
            return reinterpret_cast<ClipMapPlane*>(const_cast<std::uint8_t*>(blockAddress));
    }
    return static_cast<ClipMapPlane*>(m_stream.ConvertOffsetToPointerLookup(Pointer<void>(selector)).Expect());
}

ClipMapBrushSide* Loader_ClipMap::ResolveSideAlias(const std::uint32_t selector, ClipInfo& info)
{
    // A brush side alias points into the brushsides array. When that array was loaded by this asset the host element
    // is found from the block address; otherwise the owning loader registered it.
    const auto* blockAddress = static_cast<const std::uint8_t*>(m_stream.ConvertOffsetToPointerNative(Pointer<void>(selector)));
    if (m_side_wire && blockAddress >= m_side_wire && blockAddress < m_side_wire + m_side_count * CLIPMAP_BRUSH_SIDE_WIRE_SIZE)
    {
        const auto byteOffset = static_cast<std::size_t>(blockAddress - m_side_wire);
        if (byteOffset % CLIPMAP_BRUSH_SIDE_WIRE_SIZE)
            throw InvalidAssetLengthException(ASSET_TYPE_CLIPMAP, "brush side alias alignment", static_cast<std::int32_t>(byteOffset));
        return &info.brushsides[byteOffset / CLIPMAP_BRUSH_SIDE_WIRE_SIZE];
    }
    return static_cast<ClipMapBrushSide*>(m_stream.ConvertOffsetToPointerLookup(Pointer<void>(selector)).Expect());
}

void Loader_ClipMap::BindClipInfoPointers(ClipInfo& info, const std::uint8_t* wire)
{
    m_stream.AddPointerLookup(&info.planes, wire + offsetof(ClipInfoWire, planes));
    m_stream.AddPointerLookup(&info.materials, wire + offsetof(ClipInfoWire, materials));
    m_stream.AddPointerLookup(&info.brushsides, wire + offsetof(ClipInfoWire, brushsides));
    m_stream.AddPointerLookup(&info.brushEdges, wire + offsetof(ClipInfoWire, brushEdges));
    m_stream.AddPointerLookup(&info.leafbrushNodes, wire + offsetof(ClipInfoWire, leafbrushNodes));
    m_stream.AddPointerLookup(&info.leafbrushes, wire + offsetof(ClipInfoWire, leafbrushes));
    m_stream.AddPointerLookup(&info.brushes, wire + offsetof(ClipInfoWire, brushes));
    m_stream.AddPointerLookup(&info.brushBounds, wire + offsetof(ClipInfoWire, brushBounds));
    m_stream.AddPointerLookup(&info.brushContents, wire + offsetof(ClipInfoWire, brushContents));
}

void Loader_ClipMap::BindStageTriggerPointers(ClipMapTriggers& triggers, const std::uint8_t* wire)
{
    m_stream.AddPointerLookup(&triggers.models, wire + offsetof(ClipMapTriggersWire, models));
    m_stream.AddPointerLookup(&triggers.hulls, wire + offsetof(ClipMapTriggersWire, hulls));
    m_stream.AddPointerLookup(&triggers.slabs, wire + offsetof(ClipMapTriggersWire, slabs));
}

ClipMap* Loader_ClipMap::LoadInline()
{
    auto* value = m_stream.AllocOutOfBlock<ClipMap>(4u);
    *value = {};
    const auto root = m_stream.LoadWithFill(CLIPMAP_ROOT_WIRE_SIZE);
    CopySource(StoredBytes(value->source), static_cast<const std::uint8_t*>(root.BlockBuffer(0u)), CLIPMAP_ROOT_WIRE_SIZE);
    const auto& s = value->source;

    value->name = Pointer<const char>(s.name.Get());
    value->isInUse = s.isInUse.Get();
    value->numStaticModels = s.numStaticModels.Get();
    value->numNodes = s.numNodes.Get();
    value->numLeafs = s.numLeafs.Get();
    value->vertCount = s.vertCount.Get();
    value->triCount = s.triCount.Get();
    value->borderCount = s.borderCount.Get();
    value->partitionCount = s.partitionCount.Get();
    value->aabbTreeCount = s.aabbTreeCount.Get();
    value->numSubModels = s.numSubModels.Get();
    value->stageCount = s.stageCount;
    value->smodelNodeCount = s.smodelNodeCount.Get();
    value->dynEntCount[0] = s.dynEntCount[0].Get();
    value->dynEntCount[1] = s.dynEntCount[1].Get();
    value->checksum = s.checksum.Get();

    const auto bind = [&](void* destination, const std::size_t offset)
    {
        m_stream.AddPointerLookup(destination, root.BlockBuffer(offset));
    };
    bind(&value->name, offsetof(ClipMapWire, name));
    bind(&value->pInfo, offsetof(ClipMapWire, pInfo));
    bind(&value->staticModelList, offsetof(ClipMapWire, staticModelList));
    bind(&value->nodes, offsetof(ClipMapWire, nodes));
    bind(&value->leafs, offsetof(ClipMapWire, leafs));
    bind(&value->verts, offsetof(ClipMapWire, verts));
    bind(&value->triIndices, offsetof(ClipMapWire, triIndices));
    bind(&value->triEdgeIsWalkable, offsetof(ClipMapWire, triEdgeIsWalkable));
    bind(&value->borders, offsetof(ClipMapWire, borders));
    bind(&value->partitions, offsetof(ClipMapWire, partitions));
    bind(&value->aabbTrees, offsetof(ClipMapWire, aabbTrees));
    bind(&value->cmodels, offsetof(ClipMapWire, cmodels));
    bind(&value->mapEnts, offsetof(ClipMapWire, mapEnts));
    bind(&value->stages, offsetof(ClipMapWire, stages));
    bind(&value->smodelNodes, offsetof(ClipMapWire, smodelNodes));
    bind(&value->dynEntDefList[0], offsetof(ClipMapWire, dynEntDefList) + 0u);
    bind(&value->dynEntDefList[1], offsetof(ClipMapWire, dynEntDefList) + 4u);
    bind(&value->dynEntPoseList[0], offsetof(ClipMapWire, dynEntPoseList) + 0u);
    bind(&value->dynEntPoseList[1], offsetof(ClipMapWire, dynEntPoseList) + 4u);
    bind(&value->dynEntClientList[0], offsetof(ClipMapWire, dynEntClientList) + 0u);
    bind(&value->dynEntClientList[1], offsetof(ClipMapWire, dynEntClientList) + 4u);
    bind(&value->dynEntCollList[0], offsetof(ClipMapWire, dynEntCollList) + 0u);
    bind(&value->dynEntCollList[1], offsetof(ClipMapWire, dynEntCollList) + 4u);
    BindClipInfoPointers(value->info, static_cast<const std::uint8_t*>(root.BlockBuffer(offsetof(ClipMapWire, info))));
    BindStageTriggerPointers(value->stageTrigger, static_cast<const std::uint8_t*>(root.BlockBuffer(offsetof(ClipMapWire, stageTrigger))));

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &value->name;
    LoadXString(false);

    LoadClipInfo(value->info, s.info);
    const auto pInfoSelector = s.pInfo.Get();
    if (pInfoSelector)
    {
        if (pInfoSelector == 0xFFFFFFFFu || pInfoSelector == 0xFFFFFFFEu)
        {
            m_stream.PushBlock(XFILE_BLOCK_TEMP);
            const auto inserted = pInfoSelector == 0xFFFFFFFEu ? m_stream.InsertPointerAliasLookup() : std::uintptr_t{0u};
            value->pInfo = m_stream.AllocOutOfBlock<ClipInfo>(4u);
            const auto pRoot = m_stream.LoadWithFill(CLIPINFO_WIRE_SIZE);
            CopySource(StoredBytes(value->pInfo->source), static_cast<const std::uint8_t*>(pRoot.BlockBuffer(0u)), CLIPINFO_WIRE_SIZE);
            m_stream.AddPointerLookup(&value->pInfo, root.BlockBuffer(offsetof(ClipMapWire, pInfo)));
            BindClipInfoPointers(*value->pInfo, static_cast<const std::uint8_t*>(pRoot.BlockBuffer(0u)));
            // TU24 0x821DAA10 loads the record and its arrays (0x821D9378) in TEMP; no other block is pushed.
            LoadClipInfo(*value->pInfo, value->pInfo->source);
            KeepTempClipInfo(*value->pInfo);
            m_stream.PopBlock();
            if (inserted)
                m_stream.SetInsertedPointerAliasLookup(inserted, value->pInfo);
        }
        else
            value->pInfo = m_stream.ConvertOffsetToAliasLookup(Pointer<ClipInfo>(pInfoSelector));
    }

    const auto staticModels = s.staticModelList.Get();
    if (staticModels)
    {
        const auto bytes = Bytes(value->numStaticModels, CLIPMAP_STATIC_MODEL_WIRE_SIZE);
        m_stream.Alloc(4u);
        const auto fill = m_stream.LoadWithFill(bytes);
        const auto* wire = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
        value->staticModelList = reinterpret_cast<ClipMapStaticModel*>(const_cast<std::uint8_t*>(wire));
        m_stream.AddPointerLookup(&value->staticModelList, wire);
        if (value->numStaticModels)
            value->staticModelList = m_memory.Alloc<ClipMapStaticModel>(value->numStaticModels);
        for (std::size_t i = 0; i < value->numStaticModels; ++i)
        {
            auto& model = value->staticModelList[i];
            model = {};
            CopySource(StoredBytes(model.source), wire + i * CLIPMAP_STATIC_MODEL_WIRE_SIZE, CLIPMAP_STATIC_MODEL_WIRE_SIZE);
            model.xmodel = Pointer<XModel>(model.source.xmodel.Get());
            m_stream.AddPointerLookup(&model.xmodel, wire + i * CLIPMAP_STATIC_MODEL_WIRE_SIZE);
            Loader_XModel loader(m_zone, m_stream, m_context);
            AddDependency(loader.Load(&model.xmodel));
        }
    }

    LoadGeometryArrays(*value, s);
    const auto cmodelSelector = s.cmodels.Get();
    if (cmodelSelector)
    {
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(Bytes(value->numSubModels, CLIPMAP_MODEL_WIRE_SIZE));
        const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
        value->cmodels = reinterpret_cast<ClipMapModel*>(const_cast<std::uint8_t*>(wire));
        m_stream.AddPointerLookup(&value->cmodels, wire);
        if (value->numSubModels)
        {
            value->cmodels = m_memory.Alloc<ClipMapModel>(value->numSubModels);
            for (std::size_t i = 0; i < value->numSubModels; ++i)
            {
                auto& model = value->cmodels[i];
                ReadModel(model, wire + i * CLIPMAP_MODEL_WIRE_SIZE);
                const auto infoSelector = model.source.info.Get();
                m_stream.AddPointerLookup(&model.info, wire + i * CLIPMAP_MODEL_WIRE_SIZE + offsetof(ClipMapModelWire, info));
                if (infoSelector && InlineSelector(infoSelector))
                {
                    m_stream.PushBlock(XFILE_BLOCK_TEMP);
                    const auto inserted = infoSelector == 0xFFFFFFFEu ? m_stream.InsertPointerAliasLookup() : std::uintptr_t{0u};
                    model.info = m_stream.AllocOutOfBlock<ClipInfo>(4u);
                    const auto infoRoot = m_stream.LoadWithFill(CLIPINFO_WIRE_SIZE);
                    std::memcpy(StoredBytes(model.info->source), infoRoot.BlockBuffer(0u), CLIPINFO_WIRE_SIZE);
                    BindClipInfoPointers(*model.info, static_cast<const std::uint8_t*>(infoRoot.BlockBuffer(0u)));
                    // TU24 0x821D9E70: as for pInfo, the record and its arrays stay in TEMP.
                    LoadClipInfo(*model.info, model.info->source);
                    KeepTempClipInfo(*model.info);
                    m_stream.PopBlock();
                    if (inserted)
                        m_stream.SetInsertedPointerAliasLookup(inserted, model.info);
                }
                else if (infoSelector)
                    model.info = m_stream.ConvertOffsetToAliasLookup(model.info);
            }
        }
    }

    const auto smodelNodes = s.smodelNodes.Get();
    if (smodelNodes)
    {
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(Bytes(value->smodelNodeCount, CLIPMAP_SMODEL_AABB_NODE_WIRE_SIZE));
        const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
        value->smodelNodes = reinterpret_cast<ClipMapSModelAabbNode*>(const_cast<std::uint8_t*>(wire));
        m_stream.AddPointerLookup(&value->smodelNodes, wire);
        if (value->smodelNodeCount)
        {
            value->smodelNodes = m_memory.Alloc<ClipMapSModelAabbNode>(value->smodelNodeCount);
            for (std::size_t i = 0; i < value->smodelNodeCount; ++i)
            {
                auto& node = value->smodelNodes[i];
                std::memcpy(StoredBytes(node.source), wire + i * CLIPMAP_SMODEL_AABB_NODE_WIRE_SIZE, CLIPMAP_SMODEL_AABB_NODE_WIRE_SIZE);
                Bounds(node.bounds, node.source.bounds);
                node.firstChild = node.source.firstChild.Get();
                node.childCount = node.source.childCount.Get();
            }
        }
    }
    LoadMapEnts(value->mapEnts, s.mapEnts.Get());
    LoadStages(*value, s);
    LoadDynEntities(*value, s);
    LoadRuntimeArrays(*value, s);
    m_stream.PopBlock();
    return value;
}

void Loader_ClipMap::LoadGeometryArrays(ClipMap& map, const ClipMapWire& s)
{
    const auto nodes = s.nodes.Get();
    if (nodes)
    {
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(Bytes(map.numNodes, CLIPMAP_NODE_WIRE_SIZE));
        const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
        map.nodes = reinterpret_cast<ClipMapNode*>(const_cast<std::uint8_t*>(wire));
        m_stream.AddPointerLookup(&map.nodes, wire);
        if (map.numNodes)
        {
            map.nodes = m_memory.Alloc<ClipMapNode>(map.numNodes);
            for (std::size_t i = 0; i < map.numNodes; ++i)
            {
                auto& value = map.nodes[i];
                std::memcpy(StoredBytes(value.source), wire + i * CLIPMAP_NODE_WIRE_SIZE, CLIPMAP_NODE_WIRE_SIZE);
                const auto plane = value.source.plane.Get();
                value.plane = nullptr;
                if (FollowingSelector(plane))
                {
                    auto* source = m_stream.Alloc<std::uint8_t>(4u);
                    m_stream.Load(source, CLIPMAP_PLANE_WIRE_SIZE);
                    value.plane = m_memory.Alloc<ClipMapPlane>();
                    CopySource(StoredBytes(value.plane->source), source, CLIPMAP_PLANE_WIRE_SIZE);
                    m_stream.AddPointerLookup(&value.plane, source);
                }
                else if (plane)
                    value.plane = ResolvePlaneAlias(plane);
                value.children[0] = value.source.children[0].Get();
                value.children[1] = value.source.children[1].Get();
                m_stream.AddPointerLookup(&value.plane, wire + i * CLIPMAP_NODE_WIRE_SIZE);
            }
        }
    }

    const auto leafs = s.leafs.Get();
    if (leafs)
    {
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(Bytes(map.numLeafs, CLIPMAP_LEAF_WIRE_SIZE));
        const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
        map.leafs = reinterpret_cast<ClipMapLeaf*>(const_cast<std::uint8_t*>(wire));
        m_stream.AddPointerLookup(&map.leafs, wire);
        if (map.numLeafs)
        {
            map.leafs = m_memory.Alloc<ClipMapLeaf>(map.numLeafs);
            for (std::size_t i = 0; i < map.numLeafs; ++i)
            {
                auto& value = map.leafs[i];
                std::memcpy(StoredBytes(value.source), wire + i * CLIPMAP_LEAF_WIRE_SIZE, CLIPMAP_LEAF_WIRE_SIZE);
                value.firstCollAabbIndex = value.source.firstCollAabbIndex.Get();
                value.collAabbCount = value.source.collAabbCount.Get();
                value.brushContents = value.source.brushContents.Get();
                value.terrainContents = value.source.terrainContents.Get();
                Bounds(value.bounds, value.source.bounds);
                value.leafBrushNode = value.source.leafBrushNode.Get();
            }
        }
    }

    const auto verts = s.verts.Get();
    if (verts)
    {
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(Bytes(map.vertCount, 12u));
        const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
        map.verts = reinterpret_cast<float (*)[3]>(const_cast<std::uint8_t*>(wire));
        m_stream.AddPointerLookup(&map.verts, wire);
        if (map.vertCount)
        {
            map.verts = static_cast<float (*)[3]>(m_memory.AllocRaw(Bytes(map.vertCount, 12u)));
            for (std::size_t i = 0; i < map.vertCount; ++i)
                for (std::size_t j = 0; j < 3u; ++j)
                    map.verts[i][j] = F32(wire + i * 12u + j * 4u);
        }
    }

    const auto triCount = map.triCount > 0 ? static_cast<std::size_t>(map.triCount) * 3u : 0u;
    const auto triIndices = s.triIndices.Get();
    if (triIndices)
    {
        m_stream.Alloc(2u);
        const auto roots = m_stream.LoadWithFill(Bytes(triCount, 2u));
        const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
        map.triIndices = reinterpret_cast<std::uint16_t*>(const_cast<std::uint8_t*>(wire));
        m_stream.AddPointerLookup(&map.triIndices, wire);
        if (triCount)
        {
            map.triIndices = m_memory.Alloc<std::uint16_t>(triCount);
            for (std::size_t i = 0; i < triCount; ++i)
                map.triIndices[i] = U16(wire + i * 2u);
        }
    }

    const auto edgeBytes = map.triCount > 0 ? ((static_cast<std::size_t>(map.triCount) * 3u + 31u) / 32u) * 4u : 0u;
    const auto edgeBits = s.triEdgeIsWalkable.Get();
    if (edgeBits)
    {
        map.triEdgeIsWalkable = m_stream.Alloc<std::uint8_t>(1u);
        m_stream.Load(map.triEdgeIsWalkable, edgeBytes);
        m_stream.AddPointerLookup(&map.triEdgeIsWalkable, map.triEdgeIsWalkable);
    }

    const auto borders = s.borders.Get();
    const auto borderCount = map.borderCount > 0 ? static_cast<std::size_t>(map.borderCount) : 0u;
    if (borders)
    {
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(Bytes(borderCount, CLIPMAP_COLLISION_BORDER_WIRE_SIZE));
        const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
        map.borders = reinterpret_cast<ClipMapCollisionBorder*>(const_cast<std::uint8_t*>(wire));
        m_stream.AddPointerLookup(&map.borders, wire);
        m_border_wire = wire;
        m_border_count = borderCount;
        if (borderCount)
        {
            map.borders = m_memory.Alloc<ClipMapCollisionBorder>(borderCount);
            for (std::size_t i = 0; i < borderCount; ++i)
            {
                auto& value = map.borders[i];
                std::memcpy(StoredBytes(value.source), wire + i * CLIPMAP_COLLISION_BORDER_WIRE_SIZE, CLIPMAP_COLLISION_BORDER_WIRE_SIZE);
                for (std::size_t j = 0; j < 3u; ++j)
                    value.distEq[j] = value.source.distEq[j].Get();
                value.zBase = value.source.zBase.Get();
                value.zSlope = value.source.zSlope.Get();
                value.start = value.source.start.Get();
                value.length = value.source.length.Get();
            }
        }
    }

    const auto partitions = s.partitions.Get();
    const auto partitionCount = map.partitionCount > 0 ? static_cast<std::size_t>(map.partitionCount) : 0u;
    if (partitions)
    {
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(Bytes(partitionCount, CLIPMAP_COLLISION_PARTITION_WIRE_SIZE));
        const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
        map.partitions = reinterpret_cast<ClipMapCollisionPartition*>(const_cast<std::uint8_t*>(wire));
        m_stream.AddPointerLookup(&map.partitions, wire);
        if (partitionCount)
        {
            map.partitions = m_memory.Alloc<ClipMapCollisionPartition>(partitionCount);
            for (std::size_t i = 0; i < partitionCount; ++i)
            {
                auto& value = map.partitions[i];
                std::memcpy(StoredBytes(value.source), wire + i * CLIPMAP_COLLISION_PARTITION_WIRE_SIZE, CLIPMAP_COLLISION_PARTITION_WIRE_SIZE);
                value.triCount = value.source.triCount;
                value.borderCount = value.source.borderCount;
                value.firstVertSegment = value.source.firstVertSegment;
                value.firstTri = value.source.firstTri.Get();
                const auto selector = value.source.borders.Get();
                value.borders = nullptr;
                if (FollowingSelector(selector))
                {
                    auto* source = m_stream.Alloc<std::uint8_t>(4u);
                    m_stream.Load(source, CLIPMAP_COLLISION_BORDER_WIRE_SIZE);
                    value.borders = m_memory.Alloc<ClipMapCollisionBorder>();
                    CopySource(StoredBytes(value.borders->source), source, CLIPMAP_COLLISION_BORDER_WIRE_SIZE);
                    m_stream.AddPointerLookup(&value.borders, source);
                }
                else if (selector)
                {
                    // A partition's borders are a run inside the borders array: map the block
                    // address onto the host array element, like brush sides. A partition without
                    // borders may point one past the last border; it keeps that end position.
                    const auto* blockAddress = static_cast<const std::uint8_t*>(m_stream.ConvertOffsetToPointerNative(Pointer<void>(selector)));
                    if (!m_border_wire || !map.borders || blockAddress < m_border_wire
                        || blockAddress > m_border_wire + m_border_count * CLIPMAP_COLLISION_BORDER_WIRE_SIZE)
                        Reject("collision border alias outside the border array");
                    const auto byteOffset = static_cast<std::size_t>(blockAddress - m_border_wire);
                    if (byteOffset % CLIPMAP_COLLISION_BORDER_WIRE_SIZE)
                        throw InvalidAssetLengthException(ASSET_TYPE_CLIPMAP, "collision border alias alignment", static_cast<std::int32_t>(byteOffset));
                    value.borders = map.borders + byteOffset / CLIPMAP_COLLISION_BORDER_WIRE_SIZE;
                }
                m_stream.AddPointerLookup(&value.borders, wire + i * CLIPMAP_COLLISION_PARTITION_WIRE_SIZE + 8u);
            }
        }
    }

    const auto aabbTrees = s.aabbTrees.Get();
    const auto aabbCount = map.aabbTreeCount > 0 ? static_cast<std::size_t>(map.aabbTreeCount) : 0u;
    if (aabbTrees)
    {
        m_stream.Alloc(16u);
        const auto roots = m_stream.LoadWithFill(Bytes(aabbCount, CLIPMAP_COLLISION_AABB_TREE_WIRE_SIZE));
        const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
        map.aabbTrees = reinterpret_cast<ClipMapCollisionAabbTree*>(const_cast<std::uint8_t*>(wire));
        m_stream.AddPointerLookup(&map.aabbTrees, wire);
        if (aabbCount)
        {
            map.aabbTrees = m_memory.Alloc<ClipMapCollisionAabbTree>(aabbCount);
            for (std::size_t i = 0; i < aabbCount; ++i)
            {
                auto& value = map.aabbTrees[i];
                std::memcpy(StoredBytes(value.source), wire + i * CLIPMAP_COLLISION_AABB_TREE_WIRE_SIZE, CLIPMAP_COLLISION_AABB_TREE_WIRE_SIZE);
                for (std::size_t j = 0; j < 3u; ++j)
                {
                    value.midPoint[j] = value.source.midPoint[j].Get();
                    value.halfSize[j] = value.source.halfSize[j].Get();
                }
                value.materialIndex = value.source.materialIndex.Get();
                value.childCount = value.source.childCount.Get();
                value.index = value.source.index.Get();
            }
        }
    }
}

void Loader_ClipMap::LoadClipInfoInBlock(ClipInfo*& info, const std::uint32_t selector)
{
    // TU24 0x821D9378 run without a block push: the 64-byte record is aligned to four in the
    // current block and its arrays follow it.
    info = nullptr;
    if (!selector)
        return;
    if (!FollowingSelector(selector))
    {
        if (InlineSelector(selector))
            Reject("ClipInfo insert selector outside TEMP");
        info = static_cast<ClipInfo*>(ResolveAlias(selector));
        return;
    }

    m_stream.Alloc(4u);
    const auto root = m_stream.LoadWithFill(CLIPINFO_WIRE_SIZE);
    const auto* wire = static_cast<const std::uint8_t*>(root.BlockBuffer(0u));
    ClipInfoWire source;
    CopySource(StoredBytes(source), wire, CLIPINFO_WIRE_SIZE);
    info = m_memory.Alloc<ClipInfo>();
    // Later references to this record are pointer offsets to its first byte.
    m_stream.AddPointerLookup(&info, wire);
    BindClipInfoPointers(*info, wire);
    LoadClipInfo(*info, source);
}

ClipMapModel* Loader_ClipMap::LoadModelsInBlock(const std::uint32_t count)
{
    // TU24 0x821DA0F0: every 72-byte record first, then each record's ClipInfo in order.
    m_stream.Alloc(4u);
    const auto roots = m_stream.LoadWithFill(Bytes(count, CLIPMAP_MODEL_WIRE_SIZE));
    const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
    auto* models = m_memory.Alloc<ClipMapModel>(count ? count : 1u);
    for (std::uint32_t i = 0u; i < count; ++i)
    {
        ReadModel(models[i], wire + i * CLIPMAP_MODEL_WIRE_SIZE);
        m_stream.AddPointerLookup(&models[i].info, wire + i * CLIPMAP_MODEL_WIRE_SIZE + offsetof(ClipMapModelWire, info));
    }
    for (std::uint32_t i = 0u; i < count; ++i)
        LoadClipInfoInBlock(models[i].info, models[i].source.info.Get());
    return models;
}

void Loader_ClipMap::LoadClipInfo(ClipInfo& info, const ClipInfoWire& wire)
{
    // The wire record may be info.source itself (a ClipInfo loaded into TEMP through clipMap_t::pInfo or a
    // submodel), so take a copy before the record is cleared.
    const auto s = wire;

    info = {};
    info.source = s;
    info.planeCount = s.planeCount.Get();
    info.numMaterials = s.numMaterials.Get();
    info.numBrushSides = s.numBrushSides.Get();
    info.numBrushEdges = s.numBrushEdges.Get();
    info.leafbrushNodesCount = s.leafbrushNodesCount.Get();
    info.numLeafBrushes = s.numLeafBrushes.Get();
    info.numBrushes = s.numBrushes.Get();

    // TU24 0x821D9378: an array is read when its pointer is -1; any other non-null value is a block offset.

    const auto raw = [&](std::uint32_t selector, std::size_t count, std::size_t stride, unsigned alignment) -> std::uint8_t*
    {
        if (!selector || !count)
            return nullptr;
        if (!FollowingSelector(selector))
            return static_cast<std::uint8_t*>(m_stream.ConvertOffsetToPointerNative(Pointer<void>(selector)));
        auto* destination = m_stream.Alloc<std::uint8_t>(alignment);
        m_stream.Load(destination, Bytes(count, stride));
        return destination;
    };

    info.planes =
        reinterpret_cast<ClipMapPlane*>(raw(s.planes.Get(), info.planeCount > 0 ? static_cast<std::size_t>(info.planeCount) : 0u, CLIPMAP_PLANE_WIRE_SIZE, 4u));
    if (FollowingSelector(s.planes.Get()) && info.planes)
    {
        m_plane_arrays.emplace_back(reinterpret_cast<const std::uint8_t*>(info.planes), info.planeCount > 0 ? static_cast<std::size_t>(info.planeCount) : 0u);
    }
    const auto materialSelector = s.materials.Get();
    if (materialSelector && info.numMaterials)
    {
        if (!FollowingSelector(materialSelector))
            info.materials = static_cast<ClipMapMaterial*>(ResolveAlias(materialSelector));
        else
        {
            m_stream.Alloc(4u);
            const auto roots = m_stream.LoadWithFill(Bytes(info.numMaterials, CLIPMAP_MATERIAL_WIRE_SIZE));
            info.materials = m_memory.Alloc<ClipMapMaterial>(info.numMaterials);
            const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
            m_stream.AddPointerLookup(&info.materials, wire);
            for (std::size_t i = 0; i < info.numMaterials; ++i)
            {
                auto& material = info.materials[i];
                std::memcpy(StoredBytes(material.source), wire + i * CLIPMAP_MATERIAL_WIRE_SIZE, CLIPMAP_MATERIAL_WIRE_SIZE);
                material.name = Pointer<const char>(material.source.name.Get());
                material.surfaceFlags = material.source.surfaceFlags.Get();
                material.contents = material.source.contents.Get();
                m_stream.AddPointerLookup(&material.name, wire + i * CLIPMAP_MATERIAL_WIRE_SIZE);
                varXString = &material.name;
                LoadXString(false);
            }
        }
    }
    const auto brushSideSelector = s.brushsides.Get();
    if (brushSideSelector && info.numBrushSides)
    {
        if (!FollowingSelector(brushSideSelector))
        {
            info.brushsides = static_cast<ClipMapBrushSide*>(ResolveAlias(brushSideSelector));
        }
        else
        {
            m_stream.Alloc(4u);
            const auto roots = m_stream.LoadWithFill(Bytes(info.numBrushSides, CLIPMAP_BRUSH_SIDE_WIRE_SIZE));
            info.brushsides = m_memory.Alloc<ClipMapBrushSide>(info.numBrushSides);
            const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
            m_stream.AddPointerLookup(&info.brushsides, wire);
            m_side_wire = wire;
            m_side_count = info.numBrushSides;
            for (std::size_t i = 0; i < info.numBrushSides; ++i)
            {
                auto& value = info.brushsides[i];
                std::memcpy(StoredBytes(value.source), wire + i * 8u, 8u);
                const auto plane = value.source.plane.Get();
                value.plane = nullptr;
                if (FollowingSelector(plane))
                {
                    auto* source = m_stream.Alloc<std::uint8_t>(4u);
                    m_stream.Load(source, CLIPMAP_PLANE_WIRE_SIZE);
                    value.plane = m_memory.Alloc<ClipMapPlane>();
                    CopySource(StoredBytes(value.plane->source), source, CLIPMAP_PLANE_WIRE_SIZE);
                    m_stream.AddPointerLookup(&value.plane, source);
                }
                else if (plane)
                    value.plane = ResolvePlaneAlias(plane);
                value.materialNum = value.source.materialNum.Get();
                value.firstAdjacentSideOffset = value.source.firstAdjacentSideOffset;
                value.edgeCount = value.source.edgeCount;
                m_stream.AddPointerLookup(&value.plane, wire + i * 8u);
            }
        }
    }
    info.brushEdges = raw(s.brushEdges.Get(), info.numBrushEdges, 1u, 1u);

    if (s.leafbrushNodes.Get())
    {
        const auto selector = s.leafbrushNodes.Get();
        if (!FollowingSelector(selector))
            info.leafbrushNodes = static_cast<ClipMapLeafBrushNode*>(ResolveAlias(selector));
        else
        {
            m_stream.Alloc(4u);
            const auto roots = m_stream.LoadWithFill(Bytes(info.leafbrushNodesCount, CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE));
            const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
            m_stream.AddPointerLookup(&info.leafbrushNodes, wire);
            info.leafbrushNodes = reinterpret_cast<ClipMapLeafBrushNode*>(const_cast<std::uint8_t*>(wire));
            if (info.leafbrushNodesCount)
                info.leafbrushNodes = m_memory.Alloc<ClipMapLeafBrushNode>(info.leafbrushNodesCount);
            for (std::size_t i = 0; i < info.leafbrushNodesCount; ++i)
            {
                std::memcpy(StoredBytes(info.leafbrushNodes[i].source), wire + i * CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE, CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE);
                const auto& nodeSource = info.leafbrushNodes[i].source;
                const auto count = nodeSource.leafBrushCount.Get();
                const auto childSelector = nodeSource.data.leaf.brushes.Get();
                info.leafbrushNodes[i].leafBrushCount = count;
                info.leafbrushNodes[i].leafBrushes = nullptr;
                if (count > 0 && FollowingSelector(childSelector))
                {
                    auto* child = m_stream.Alloc<std::uint16_t>(2u);
                    m_stream.Load(child, static_cast<std::size_t>(count));
                    info.leafbrushNodes[i].leafBrushes = child;
                    m_stream.AddPointerLookup(&info.leafbrushNodes[i].leafBrushes, child);
                }
                else if (count > 0 && childSelector)
                    info.leafbrushNodes[i].leafBrushes = static_cast<std::uint16_t*>(ResolveAlias(childSelector));
            }
        }
    }
    const auto leafBrushes = s.leafbrushes.Get();
    if (leafBrushes && info.numLeafBrushes)
    {
        if (!FollowingSelector(leafBrushes))
            info.leafbrushes = static_cast<std::uint16_t*>(ResolveAlias(leafBrushes));
        else
        {
            m_stream.Alloc(2u);
            const auto roots = m_stream.LoadWithFill(Bytes(info.numLeafBrushes, 2u));
            info.leafbrushes = m_memory.Alloc<std::uint16_t>(info.numLeafBrushes);
            const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
            m_stream.AddPointerLookup(&info.leafbrushes, wire);
            for (std::size_t i = 0; i < info.numLeafBrushes; ++i)
                info.leafbrushes[i] = U16(wire + i * 2u);
        }
    }
    const auto brushSelector = s.brushes.Get();
    const std::uint8_t* inlineBrushWire = nullptr;
    if (brushSelector)
    {
        if (!FollowingSelector(brushSelector))
            info.brushes = static_cast<ClipMapBrush*>(ResolveAlias(brushSelector));
        else
        {
            auto* wire = m_stream.Alloc<std::uint8_t>(CLIPMAP_BRUSH_ARRAY_ALIGNMENT);
            m_stream.Load(wire, Bytes(info.numBrushes, CLIPMAP_BRUSH_WIRE_SIZE));
            inlineBrushWire = wire;
            info.brushes = reinterpret_cast<ClipMapBrush*>(wire);
            m_stream.AddPointerLookup(&info.brushes, wire);
            if (info.numBrushes)
                info.brushes = m_memory.Alloc<ClipMapBrush>(info.numBrushes);
            for (std::size_t i = 0; i < info.numBrushes; ++i)
            {
                auto& brush = info.brushes[i];
                CopySource(StoredBytes(brush.source), wire + i * CLIPMAP_BRUSH_WIRE_SIZE, CLIPMAP_BRUSH_WIRE_SIZE);
                const auto& root = brush.source;
                brush.numSides = root.numSides.Get();
                brush.glassPieceIndex = root.glassPieceIndex.Get();
                for (std::size_t row = 0; row < 2u; ++row)
                    for (std::size_t column = 0; column < 3u; ++column)
                    {
                        brush.axialMaterialNum[row][column] = root.axialMaterialNum[row][column].Get();
                        brush.firstAdjacentSideOffsets[row][column] = root.firstAdjacentSideOffsets[row][column];
                        brush.edgeCount[row][column] = root.edgeCount[row][column];
                    }
                const auto sides = root.sides.Get();
                brush.sides = nullptr;
                if (FollowingSelector(sides))
                {
                    auto* sideWire = m_stream.Alloc<std::uint8_t>(4u);
                    m_stream.Load(sideWire, CLIPMAP_BRUSH_SIDE_WIRE_SIZE);
                    brush.sides = m_memory.Alloc<ClipMapBrushSide>();
                    CopySource(StoredBytes(brush.sides->source), sideWire, CLIPMAP_BRUSH_SIDE_WIRE_SIZE);
                    const auto plane = brush.sides->source.plane.Get();
                    brush.sides->plane = nullptr;
                    if (FollowingSelector(plane))
                    {
                        auto* planeWire = m_stream.Alloc<std::uint8_t>(4u);
                        m_stream.Load(planeWire, CLIPMAP_PLANE_WIRE_SIZE);
                        brush.sides->plane = m_memory.Alloc<ClipMapPlane>();
                        CopySource(StoredBytes(brush.sides->plane->source), planeWire, CLIPMAP_PLANE_WIRE_SIZE);
                        m_stream.AddPointerLookup(&brush.sides->plane, planeWire);
                    }
                    else if (plane)
                        brush.sides->plane = ResolvePlaneAlias(plane);
                    brush.sides->materialNum = brush.sides->source.materialNum.Get();
                    brush.sides->firstAdjacentSideOffset = brush.sides->source.firstAdjacentSideOffset;
                    brush.sides->edgeCount = brush.sides->source.edgeCount;
                    m_stream.AddPointerLookup(&brush.sides, sideWire);
                }
                else if (sides)
                    brush.sides = ResolveSideAlias(sides, info);
                const auto edge = root.baseAdjacentSide.Get();
                brush.edge = nullptr;
                if (FollowingSelector(edge))
                {
                    brush.edge = m_stream.Alloc<std::uint8_t>(1u);
                    m_stream.Load(brush.edge, 1u);
                    m_stream.AddPointerLookup(&brush.edge, brush.edge);
                }
                else if (edge)
                    brush.edge = static_cast<std::uint8_t*>(m_stream.ConvertOffsetToPointerNative(Pointer<void>(edge)));
            }
        }
    }
    info.brushBounds = reinterpret_cast<ClipMapBounds*>(raw(s.brushBounds.Get(), info.numBrushes, CLIPMAP_BOUNDS_STRIDE, CLIPMAP_BOUNDS_ARRAY_ALIGNMENT));
    const auto brushContents = s.brushContents.Get();
    if (brushContents && info.numBrushes)
    {
        if (!FollowingSelector(brushContents))
            info.brushContents = static_cast<std::int32_t*>(ResolveAlias(brushContents));
        else
        {
            m_stream.Alloc(4u);
            const auto roots = m_stream.LoadWithFill(Bytes(info.numBrushes, 4u));
            info.brushContents = m_memory.Alloc<std::int32_t>(info.numBrushes);
            const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
            m_stream.AddPointerLookup(&info.brushContents, wire);
            for (std::size_t i = 0; i < info.numBrushes; ++i)
                info.brushContents[i] = static_cast<std::int32_t>(U32(wire + i * 4u));
        }
    }
    if (info.planes && FollowingSelector(s.planes.Get()))
        m_stream.AddPointerLookup(&info.planes, info.planes);
    if (info.brushEdges && FollowingSelector(s.brushEdges.Get()))
        m_stream.AddPointerLookup(&info.brushEdges, info.brushEdges);
    if (info.brushes && FollowingSelector(s.brushes.Get()))
        m_stream.AddPointerLookup(&info.brushes, inlineBrushWire);
    if (info.brushBounds && FollowingSelector(s.brushBounds.Get()))
        m_stream.AddPointerLookup(&info.brushBounds, info.brushBounds);
}

// A ClipInfo loaded through a pointer lives in TEMP with its arrays, and TEMP is reused by the next record once it has been
// loaded. Arrays that this record read inline and that still point into block memory are copied to zone memory; arrays
// that are offsets into other blocks keep pointing there. Pointer lookups refer to the pointer fields, so they follow.
void Loader_ClipMap::KeepTempClipInfo(ClipInfo& info)
{
    const auto& s = info.source;
    const auto keep = [this](auto*& pointer, const std::size_t bytes)
    {
        if (!pointer || !bytes)
            return;
        auto* copy = m_memory.Alloc<std::uint8_t>(bytes);
        std::memcpy(copy, pointer, bytes);
        pointer = reinterpret_cast<std::remove_reference_t<decltype(pointer)>>(copy);
    };

    if (FollowingSelector(s.planes.Get()) && info.planes)
    {
        const auto* oldPlanes = reinterpret_cast<const std::uint8_t*>(info.planes);
        const auto planeBytes = Bytes(info.planeCount > 0 ? static_cast<std::size_t>(info.planeCount) : 0u, CLIPMAP_PLANE_WIRE_SIZE);
        keep(info.planes, planeBytes);
        const auto relocate = [&](ClipMapPlane*& plane)
        {
            const auto* p = reinterpret_cast<const std::uint8_t*>(plane);
            if (p && p >= oldPlanes && p < oldPlanes + planeBytes)
                plane = reinterpret_cast<ClipMapPlane*>(reinterpret_cast<std::uint8_t*>(info.planes) + (p - oldPlanes));
        };
        for (std::size_t i = 0; info.brushsides && i < info.numBrushSides; ++i)
            relocate(info.brushsides[i].plane);
        for (std::size_t i = 0; info.brushes && i < info.numBrushes; ++i)
            if (info.brushes[i].sides)
                relocate(info.brushes[i].sides->plane);
        // Later plane aliases cannot point into a record TEMP has given back.
        std::erase_if(m_plane_arrays,
                      [oldPlanes](const auto& planes)
                      {
                          return planes.first == oldPlanes;
                      });
    }
    if (FollowingSelector(s.brushsides.Get()) && m_side_wire)
    {
        m_side_wire = nullptr;
        m_side_count = 0u;
    }
    if (FollowingSelector(s.materials.Get()))
        for (std::size_t i = 0; info.materials && i < info.numMaterials; ++i)
            if (info.materials[i].name && FollowingSelector(info.materials[i].source.name.Get()))
                info.materials[i].name = m_memory.Dup(info.materials[i].name);
    if (FollowingSelector(s.brushEdges.Get()) && info.brushEdges)
    {
        const auto* oldEdges = info.brushEdges;
        keep(info.brushEdges, info.numBrushEdges);
        for (std::size_t i = 0; info.brushes && i < info.numBrushes; ++i)
        {
            auto*& edge = info.brushes[i].edge;
            if (edge && edge >= oldEdges && edge < oldEdges + info.numBrushEdges)
                edge = info.brushEdges + (edge - oldEdges);
        }
    }
    if (FollowingSelector(s.leafbrushNodes.Get()))
        for (std::size_t i = 0; info.leafbrushNodes && i < info.leafbrushNodesCount; ++i)
        {
            auto& node = info.leafbrushNodes[i];
            if (node.leafBrushCount > 0 && FollowingSelector(node.source.data.leaf.brushes.Get()))
                keep(node.leafBrushes, static_cast<std::size_t>(node.leafBrushCount) * 2u);
        }
    if (FollowingSelector(s.brushes.Get()))
        for (std::size_t i = 0; info.brushes && i < info.numBrushes; ++i)
            if (FollowingSelector(info.brushes[i].source.baseAdjacentSide.Get()))
                keep(info.brushes[i].edge, 1u);
    if (FollowingSelector(s.brushBounds.Get()))
        keep(info.brushBounds, Bytes(info.numBrushes, CLIPMAP_BOUNDS_STRIDE));
}

void Loader_ClipMap::LoadMapEnts(IW5::MapEnts*& mapEnts, const std::uint32_t selector)
{
    Loader_MapEnts loader(m_zone, m_stream, m_context);
    loader.LoadEmbedded(mapEnts, selector);
}

void Loader_ClipMap::LoadStageTrigger(ClipMapTriggers& triggers, const ClipMapTriggersWire& s)
{
    triggers = {};
    triggers.source = s;
    triggers.count = s.count.Get();
    triggers.hullCount = s.hullCount.Get();
    triggers.slabCount = s.slabCount.Get();
    const auto load = [&](std::uint32_t selector, std::uint32_t count, std::size_t stride) -> const std::uint8_t*
    {
        if (!selector)
            return nullptr;
        if (!FollowingSelector(selector))
            return static_cast<const std::uint8_t*>(ResolveAlias(selector));
        auto* destination = m_stream.Alloc<std::uint8_t>(4u);
        m_stream.Load(destination, Bytes(count, stride));
        return destination;
    };
    const auto models = s.models.Get();
    if (models)
    {
        const auto wire = load(models, triggers.count, CLIPMAP_TRIGGER_MODEL_WIRE_SIZE);
        if (!FollowingSelector(models))
            triggers.models = static_cast<ClipMapTriggerModel*>(ResolveAlias(models));
        else
        {
            m_stream.AddPointerLookup(&triggers.models, wire);
            triggers.models = reinterpret_cast<ClipMapTriggerModel*>(const_cast<std::uint8_t*>(wire));
            if (triggers.count)
                triggers.models = m_memory.Alloc<ClipMapTriggerModel>(triggers.count);
            for (std::size_t i = 0; i < triggers.count; ++i)
            {
                auto& value = triggers.models[i];
                std::memcpy(StoredBytes(value.source), wire + i * 8u, 8u);
                value.contents = value.source.contents.Get();
                value.hullCount = value.source.hullCount.Get();
                value.firstHull = value.source.firstHull.Get();
            }
        }
    }
    const auto hulls = s.hulls.Get();
    if (hulls)
    {
        const auto wire = load(hulls, triggers.hullCount, CLIPMAP_TRIGGER_HULL_WIRE_SIZE);
        if (!FollowingSelector(hulls))
            triggers.hulls = static_cast<ClipMapTriggerHull*>(ResolveAlias(hulls));
        else
        {
            m_stream.AddPointerLookup(&triggers.hulls, wire);
            triggers.hulls = reinterpret_cast<ClipMapTriggerHull*>(const_cast<std::uint8_t*>(wire));
            if (triggers.hullCount)
                triggers.hulls = m_memory.Alloc<ClipMapTriggerHull>(triggers.hullCount);
            for (std::size_t i = 0; i < triggers.hullCount; ++i)
            {
                auto& value = triggers.hulls[i];
                std::memcpy(StoredBytes(value.source), wire + i * 32u, 32u);
                Bounds(value.bounds, value.source.bounds);
                value.contents = value.source.contents.Get();
                value.slabCount = value.source.slabCount.Get();
                value.firstSlab = value.source.firstSlab.Get();
            }
        }
    }
    const auto slabs = s.slabs.Get();
    if (slabs)
    {
        const auto wire = load(slabs, triggers.slabCount, CLIPMAP_TRIGGER_SLAB_WIRE_SIZE);
        if (!FollowingSelector(slabs))
            triggers.slabs = static_cast<ClipMapTriggerSlab*>(ResolveAlias(slabs));
        else
        {
            m_stream.AddPointerLookup(&triggers.slabs, wire);
            triggers.slabs = reinterpret_cast<ClipMapTriggerSlab*>(const_cast<std::uint8_t*>(wire));
            if (triggers.slabCount)
                triggers.slabs = m_memory.Alloc<ClipMapTriggerSlab>(triggers.slabCount);
            for (std::size_t i = 0; i < triggers.slabCount; ++i)
            {
                auto& value = triggers.slabs[i];
                std::memcpy(StoredBytes(value.source), wire + i * 20u, 20u);
                for (std::size_t j = 0; j < 3u; ++j)
                    value.dir[j] = value.source.dir[j].Get();
                value.midPoint = value.source.midPoint.Get();
                value.halfSize = value.source.halfSize.Get();
            }
        }
    }
}

void Loader_ClipMap::LoadStages(ClipMap& map, const ClipMapWire& s)
{
    const auto selector = s.stages.Get();
    if (selector)
    {
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(Bytes(map.stageCount, CLIPMAP_STAGE_WIRE_SIZE));
        const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
        map.stages = reinterpret_cast<ClipMapStage*>(const_cast<std::uint8_t*>(wire));
        m_stream.AddPointerLookup(&map.stages, wire);
        if (map.stageCount)
        {
            map.stages = m_memory.Alloc<ClipMapStage>(map.stageCount);
            for (std::size_t i = 0; i < map.stageCount; ++i)
            {
                auto& stage = map.stages[i];
                std::memcpy(StoredBytes(stage.source), wire + i * CLIPMAP_STAGE_WIRE_SIZE, CLIPMAP_STAGE_WIRE_SIZE);
                stage.name = Pointer<const char>(stage.source.name.Get());
                stage.origin[0] = stage.source.origin[0].Get();
                stage.origin[1] = stage.source.origin[1].Get();
                stage.origin[2] = stage.source.origin[2].Get();
                stage.triggerIndex = stage.source.triggerIndex.Get();
                stage.sunPrimaryLightIndex = stage.source.sunPrimaryLightIndex;
                m_stream.AddPointerLookup(&stage.name, wire + i * CLIPMAP_STAGE_WIRE_SIZE);
                if (stage.name)
                {
                    if (FollowingSelector(stage.source.name.Get()))
                    {
                        varXString = &stage.name;
                        LoadXString(false);
                    }
                    else
                        stage.name = m_stream.ConvertOffsetToAliasLookup(stage.name);
                }
            }
        }
    }
    LoadStageTrigger(map.stageTrigger, s.stageTrigger);
}

void Loader_ClipMap::LoadDynDependency(ClipMapDynEntityDef& def, const std::uint8_t* wire)
{
    const auto xmodel = def.source.xModel.Get();
    def.xModel = Pointer<XModel>(xmodel);
    m_stream.AddPointerLookup(&def.xModel, wire + offsetof(ClipMapDynEntityDefWire, xModel));
    if (xmodel)
    {
        Loader_XModel loader(m_zone, m_stream, m_context);
        AddDependency(loader.Load(&def.xModel));
    }

    const auto fx = def.source.destroyFx.Get();
    def.destroyFx = Pointer<FxEffectDef>(fx);
    m_stream.AddPointerLookup(&def.destroyFx, wire + offsetof(ClipMapDynEntityDefWire, destroyFx));
    if (fx)
    {
        Loader_FxEffectDef loader(m_zone, m_stream, m_context);
        AddDependency(loader.Load(&def.destroyFx));
    }

    const auto phys = def.source.physPreset.Get();
    def.physPreset = Pointer<IW5::PhysPreset>(phys);
    m_stream.AddPointerLookup(&def.physPreset, wire + offsetof(ClipMapDynEntityDefWire, physPreset));
    if (phys)
    {
        Loader_PhysPreset loader(m_zone, m_stream, m_context);
        AddDependency(loader.Load(&def.physPreset));
    }

    const auto hinge = def.source.hinge.Get();
    def.hinge = nullptr;
    m_stream.AddPointerLookup(&def.hinge, wire + offsetof(ClipMapDynEntityDefWire, hinge));
    if (hinge == 0xFFFFFFFFu)
    {
        auto* destination = m_stream.Alloc<std::uint8_t>(4u);
        m_stream.Load(destination, 0x2Cu);
        def.hinge = m_memory.Alloc<IW5::DynEntityHingeDef>();
        for (std::size_t i = 0; i < 3u; ++i)
        {
            def.hinge->axisOrigin[i] = F32(destination + i * 4u);
            def.hinge->axisDir[i] = F32(destination + 12u + i * 4u);
        }
        def.hinge->isLimited = destination[24u] != 0u;
        def.hinge->angleMin = F32(destination + 28u);
        def.hinge->angleMax = F32(destination + 32u);
        def.hinge->momentOfInertia = F32(destination + 36u);
        def.hinge->friction = F32(destination + 40u);
    }
    else if (hinge)
        def.hinge = static_cast<IW5::DynEntityHingeDef*>(ResolveAlias(hinge));
}

void Loader_ClipMap::LoadDynEntities(ClipMap& map, const ClipMapWire& s)
{
    for (std::size_t list = 0; list < 2u; ++list)
    {
        const auto selector = s.dynEntDefList[list].Get();
        const auto count = map.dynEntCount[list];
        if (!selector)
            continue;
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(Bytes(count, CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE));
        const auto* wire = static_cast<const std::uint8_t*>(roots.BlockBuffer(0u));
        map.dynEntDefList[list] = reinterpret_cast<ClipMapDynEntityDef*>(const_cast<std::uint8_t*>(wire));
        m_stream.AddPointerLookup(&map.dynEntDefList[list], wire);
        if (count)
            map.dynEntDefList[list] = m_memory.Alloc<ClipMapDynEntityDef>(count);
        for (std::size_t i = 0; i < count; ++i)
        {
            auto& def = map.dynEntDefList[list][i];
            std::memcpy(StoredBytes(def.source), wire + i * CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE, CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE);
            def.type = static_cast<IW5::DynEntityType>(def.source.type.Get());
            for (std::size_t j = 0; j < 4u; ++j)
                def.pose.quat[j] = def.source.pose.quat[j].Get();
            for (std::size_t j = 0; j < 3u; ++j)
                def.pose.origin[j] = def.source.pose.origin[j].Get();
            def.brushModel = def.source.brushModel.Get();
            def.physicsBrushModel = def.source.physicsBrushModel.Get();
            def.health = def.source.health.Get();
            for (std::size_t j = 0; j < 3u; ++j)
            {
                def.mass.centerOfMass[j] = def.source.mass.centerOfMass[j].Get();
                def.mass.momentsOfInertia[j] = def.source.mass.momentsOfInertia[j].Get();
                def.mass.productsOfInertia[j] = def.source.mass.productsOfInertia[j].Get();
            }
            def.contents = def.source.contents.Get();
            LoadDynDependency(def, wire + i * CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE);
        }
    }
}

void Loader_ClipMap::LoadRuntimeArrays(ClipMap& map, const ClipMapWire& s)
{
    const auto runtime = [&](auto*& destination, std::uint32_t selector, std::size_t count, std::size_t stride, unsigned alignment)
    {
        using Element = std::remove_pointer_t<std::remove_reference_t<decltype(destination)>>;
        if (!selector)
        {
            destination = nullptr;
            return;
        }
        m_stream.PushBlock(XFILE_BLOCK_RUNTIME);
        destination = m_stream.Alloc<Element>(alignment);
        // Runtime blocks are zero-filled by ZoneInputStream::LoadDataFromBlock;
        // this advances only the destination block offset and never reads the
        // serialized source stream.
        m_stream.Load(reinterpret_cast<std::uint8_t*>(destination), Bytes(count, stride));
        m_stream.AddPointerLookup(&destination, destination);
        m_stream.PopBlock();
    };
    runtime(map.dynEntPoseList[0], s.dynEntPoseList[0].Get(), map.dynEntCount[0], CLIPMAP_DYN_ENTITY_POSE_WIRE_SIZE, 4u);
    runtime(map.dynEntPoseList[1], s.dynEntPoseList[1].Get(), map.dynEntCount[1], CLIPMAP_DYN_ENTITY_POSE_WIRE_SIZE, 4u);
    runtime(map.dynEntClientList[0], s.dynEntClientList[0].Get(), map.dynEntCount[0], CLIPMAP_DYN_ENTITY_CLIENT_WIRE_SIZE, 4u);
    runtime(map.dynEntClientList[1], s.dynEntClientList[1].Get(), map.dynEntCount[1], CLIPMAP_DYN_ENTITY_CLIENT_WIRE_SIZE, 4u);
    runtime(map.dynEntCollList[0], s.dynEntCollList[0].Get(), map.dynEntCount[0], CLIPMAP_DYN_ENTITY_COLL_WIRE_SIZE, 4u);
    runtime(map.dynEntCollList[1], s.dynEntCollList[1].Get(), map.dynEntCount[1], CLIPMAP_DYN_ENTITY_COLL_WIRE_SIZE, 4u);
}
