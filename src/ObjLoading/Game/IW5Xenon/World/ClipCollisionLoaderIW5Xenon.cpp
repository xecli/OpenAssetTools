#include "ClipCollisionLoaderIW5Xenon.h"

#include "Game/IW5Xenon/World/ClipCollisionFileIW5Xenon.h"

#include <format>

using namespace IW5Xenon;

namespace
{
    constexpr std::int64_t ABSENT = -1;
    constexpr std::int64_t OWN = -2;

    const char* const KIND_MEMBERS[]{
        "planes", "materials", "brushSides", "brushEdges", "leafbrushNodes", "leafbrushes", "brushes", "brushBounds", "brushContents"};
} // namespace

ClipCollisionLoader::ClipCollisionLoader(MemoryManager& memory, WorldFile& file, AssetCreationContext& context)
    : m_memory(memory),
      m_file(file),
      m_context(context)
{
}

void* ClipCollisionLoader::Resolve(const Kind kind, const std::int64_t index, const char* what) const
{
    void* pointer;
    if (!m_pools[kind].Resolve(index, pointer))
        throw WorldFileError(std::format("{} index {} is outside its arrays", what, index));
    return pointer;
}

ClipInfo* ClipCollisionLoader::Info(const std::int64_t index) const
{
    if (index == -1)
        return nullptr;
    if (index < 0 || static_cast<size_t>(index) >= m_infos.size())
        throw WorldFileError(std::format("ClipInfo index {} is outside \"infos\"", index));
    return m_infos[static_cast<size_t>(index)];
}

ClipMapPlane* ClipCollisionLoader::Plane(const std::int64_t index) const
{
    return static_cast<ClipMapPlane*>(Resolve(PLANES, index, "a plane"));
}

void ClipCollisionLoader::CreateInfo(const nlohmann::json& jInfo, ClipInfo& info, Pending& pending)
{
    if (!jInfo.is_object())
        throw WorldFileError("a ClipInfo is not an object");
    auto& record = info.source;
    info.planeCount = WorldNumber<std::int32_t>(jInfo, "planeCount");
    info.numMaterials = WorldNumber<std::uint32_t>(jInfo, "numMaterials");
    info.numBrushSides = WorldNumber<std::uint32_t>(jInfo, "numBrushSides");
    info.numBrushEdges = WorldNumber<std::uint32_t>(jInfo, "numBrushEdges");
    info.leafbrushNodesCount = WorldNumber<std::uint32_t>(jInfo, "leafbrushNodesCount");
    info.numLeafBrushes = WorldNumber<std::uint32_t>(jInfo, "numLeafBrushes");
    info.numBrushes = WorldNumber<std::uint16_t>(jInfo, "numBrushes");
    record.planeCount.Set(info.planeCount);
    record.numMaterials.Set(info.numMaterials);
    record.numBrushSides.Set(info.numBrushSides);
    record.numBrushEdges.Set(info.numBrushEdges);
    record.leafbrushNodesCount.Set(info.leafbrushNodesCount);
    record.numLeafBrushes.Set(info.numLeafBrushes);
    record.numBrushes.Set(info.numBrushes);
    if (!WorldMember(jInfo, "pad").is_null())
        WorldRecord(jInfo, "pad", record.pad32, sizeof(record.pad32));

    pending = {&info, &jInfo, {}, nullptr, nullptr, nullptr, nullptr};
    // Each array is absent, its own (created and added to its pool here) or a pool index resolved once every array exists.
    const auto kindOf = [&](const Kind kind) -> std::int64_t
    {
        const auto& j = WorldMember(jInfo, KIND_MEMBERS[kind]);
        if (j.is_null())
            return ABSENT;
        if (j.is_object() && j.contains("pool"))
        {
            const auto index = WorldNumber<std::int64_t>(j, "pool");
            if (index < 0)
                throw WorldFileError(std::format("\"{}\" has a negative pool index", KIND_MEMBERS[kind]));
            return index;
        }
        return OWN;
    };
    const auto count = [](const size_t size, const size_t stride, const size_t expected, const char* what)
    {
        if (size / stride != expected)
            throw WorldFileError(std::format("{} has {} records, the ClipInfo gives {}", what, size / stride, expected));
    };
    for (size_t kind = 0u; kind < KIND_COUNT; kind++)
        pending.alias[kind] = kindOf(static_cast<Kind>(kind));

    const auto planeCount = info.planeCount > 0 ? static_cast<size_t>(info.planeCount) : 0u;
    if (pending.alias[PLANES] == OWN)
    {
        size_t size;
        info.planes = reinterpret_cast<ClipMapPlane*>(m_file.Copy(m_memory, jInfo["planes"], size, "the planes", CLIPMAP_PLANE_WIRE_SIZE));
        count(size, CLIPMAP_PLANE_WIRE_SIZE, planeCount, "the planes");
        m_pools[PLANES].Add(info.planes, CLIPMAP_PLANE_WIRE_SIZE, planeCount);
    }
    if (pending.alias[MATERIALS] == OWN)
    {
        const auto& jMaterials = jInfo["materials"];
        if (!jMaterials.is_array() || jMaterials.size() != info.numMaterials)
            throw WorldFileError("\"materials\" is not an array of numMaterials materials");
        info.materials = m_memory.Alloc<ClipMapMaterial>(info.numMaterials ? info.numMaterials : 1u);
        for (size_t i = 0u; i < info.numMaterials; i++)
        {
            auto& material = info.materials[i];
            material.name = WorldString(m_memory, jMaterials[i], "name");
            material.surfaceFlags = WorldNumber<std::int32_t>(jMaterials[i], "surfaceFlags");
            material.contents = WorldNumber<std::int32_t>(jMaterials[i], "contents");
            material.source.surfaceFlags.Set(material.surfaceFlags);
            material.source.contents.Set(material.contents);
        }
        m_pools[MATERIALS].Add(info.materials, sizeof(ClipMapMaterial), info.numMaterials);
    }
    if (pending.alias[SIDES] == OWN)
    {
        const auto& jSides = jInfo["brushSides"];
        const auto records = m_file.Get(WorldMember(jSides, "records"), "the brush sides", CLIPMAP_BRUSH_SIDE_WIRE_SIZE);
        count(records.second, CLIPMAP_BRUSH_SIDE_WIRE_SIZE, info.numBrushSides, "the brush sides");
        const auto planes = m_file.Get(WorldMember(jSides, "planes"), "the brush side planes", 4u);
        count(planes.second, 4u, info.numBrushSides, "the brush side planes");
        info.brushsides = m_memory.Alloc<ClipMapBrushSide>(info.numBrushSides ? info.numBrushSides : 1u);
        for (size_t i = 0u; i < info.numBrushSides; i++)
        {
            auto& side = info.brushsides[i];
            std::memcpy(StoredBytes(side.source), records.first + i * CLIPMAP_BRUSH_SIDE_WIRE_SIZE, CLIPMAP_BRUSH_SIDE_WIRE_SIZE);
            WorldZeroWords(StoredBytes(side.source), CLIP_BRUSH_SIDE_POINTER_WORDS);
            side.materialNum = side.source.materialNum.Get();
            side.firstAdjacentSideOffset = side.source.firstAdjacentSideOffset;
            side.edgeCount = side.source.edgeCount;
        }
        pending.sidePlanes = planes.first;
        m_pools[SIDES].Add(info.brushsides, sizeof(ClipMapBrushSide), info.numBrushSides);
    }
    if (pending.alias[EDGES] == OWN)
    {
        size_t size;
        info.brushEdges = m_file.Copy(m_memory, jInfo["brushEdges"], size, "the brush edges");
        count(size, 1u, info.numBrushEdges, "the brush edges");
        m_pools[EDGES].Add(info.brushEdges, 1u, info.numBrushEdges);
    }
    if (pending.alias[NODES] == OWN)
    {
        const auto& jNodes = jInfo["leafbrushNodes"];
        const auto records = m_file.Get(WorldMember(jNodes, "records"), "the leaf brush nodes", CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE);
        count(records.second, CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE, info.leafbrushNodesCount, "the leaf brush nodes");
        const auto sources = m_file.Get(WorldMember(jNodes, "leafBrushes"), "the leaf brush sources of the nodes", 4u);
        count(sources.second, 4u, info.leafbrushNodesCount, "the leaf brush sources of the nodes");
        size_t childBytes;
        auto* children = m_file.Copy(m_memory, WorldMember(jNodes, "children"), childBytes, "the leaf brushes of the nodes", 2u);
        info.leafbrushNodes = m_memory.Alloc<ClipMapLeafBrushNode>(info.leafbrushNodesCount ? info.leafbrushNodesCount : 1u);
        size_t offset = 0u;
        for (size_t i = 0u; i < info.leafbrushNodesCount; i++)
        {
            auto& node = info.leafbrushNodes[i];
            std::memcpy(StoredBytes(node.source), records.first + i * CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE, CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE);
            node.leafBrushCount = node.source.leafBrushCount.Get();
            if (node.leafBrushCount > 0)
                node.source.data.leaf.brushes.Set(0u);
            if (WorldIndexAt(sources.first, i) == OWN)
            {
                if (node.leafBrushCount <= 0)
                    throw WorldFileError("a leaf brush node without leaf brushes has its own leaf brushes");
                const auto bytes = static_cast<size_t>(node.leafBrushCount) * 2u;
                if (bytes > childBytes - offset)
                    throw WorldFileError("the leaf brushes of the nodes end before the nodes' counts");
                node.leafBrushes = reinterpret_cast<std::uint16_t*>(children + offset);
                offset += bytes;
            }
        }
        if (offset != childBytes)
            throw WorldFileError("the leaf brushes of the nodes have more entries than the nodes give");
        // The nodes' own leaf brushes stay in the form the fastfile stores them.
        m_pools[LEAF_BRUSHES].Add(children, 2u, childBytes / 2u);
        pending.childSources = sources.first;
        m_pools[NODES].Add(info.leafbrushNodes, sizeof(ClipMapLeafBrushNode), info.leafbrushNodesCount);
    }
    if (pending.alias[LEAF_BRUSHES] == OWN)
    {
        const auto bytes = m_file.Get(jInfo["leafbrushes"], "the leaf brushes", 2u);
        count(bytes.second, 2u, info.numLeafBrushes, "the leaf brushes");
        info.leafbrushes = m_memory.Alloc<std::uint16_t>(info.numLeafBrushes ? info.numLeafBrushes : 1u);
        for (size_t i = 0u; i < info.numLeafBrushes; i++)
            info.leafbrushes[i] = WorldReadBe16(bytes.first + i * 2u);
        m_pools[LEAF_BRUSHES].Add(info.leafbrushes, 2u, info.numLeafBrushes);
    }
    if (pending.alias[BRUSHES] == OWN)
    {
        const auto& jBrushes = jInfo["brushes"];
        const auto records = m_file.Get(WorldMember(jBrushes, "records"), "the brushes", CLIPMAP_BRUSH_WIRE_SIZE);
        count(records.second, CLIPMAP_BRUSH_WIRE_SIZE, info.numBrushes, "the brushes");
        const auto sides = m_file.Get(WorldMember(jBrushes, "sides"), "the brush sides of the brushes", 4u);
        count(sides.second, 4u, info.numBrushes, "the brush sides of the brushes");
        const auto edges = m_file.Get(WorldMember(jBrushes, "edges"), "the brush edges of the brushes", 4u);
        count(edges.second, 4u, info.numBrushes, "the brush edges of the brushes");
        info.brushes = m_memory.Alloc<ClipMapBrush>(info.numBrushes ? info.numBrushes : 1u);
        for (size_t i = 0u; i < info.numBrushes; i++)
        {
            auto& brush = info.brushes[i];
            const auto* r = records.first + i * CLIPMAP_BRUSH_WIRE_SIZE;
            std::memcpy(StoredBytes(brush.source), r, CLIPMAP_BRUSH_WIRE_SIZE);
            WorldZeroWords(StoredBytes(brush.source), CLIP_BRUSH_POINTER_WORDS);
            brush.numSides = brush.source.numSides.Get();
            brush.glassPieceIndex = brush.source.glassPieceIndex.Get();
            for (size_t row = 0u; row < 2u; row++)
                for (size_t column = 0u; column < 3u; column++)
                {
                    brush.axialMaterialNum[row][column] = brush.source.axialMaterialNum[row][column].Get();
                    brush.firstAdjacentSideOffsets[row][column] = brush.source.firstAdjacentSideOffsets[row][column];
                    brush.edgeCount[row][column] = brush.source.edgeCount[row][column];
                }
        }
        pending.brushSides = sides.first;
        pending.brushEdges = edges.first;
        m_pools[BRUSHES].Add(info.brushes, sizeof(ClipMapBrush), info.numBrushes);
    }
    if (pending.alias[BOUNDS] == OWN)
    {
        size_t size;
        info.brushBounds = reinterpret_cast<ClipMapBounds*>(m_file.Copy(m_memory, jInfo["brushBounds"], size, "the brush bounds", CLIPMAP_BOUNDS_STRIDE));
        count(size, CLIPMAP_BOUNDS_STRIDE, info.numBrushes, "the brush bounds");
        m_pools[BOUNDS].Add(info.brushBounds, sizeof(ClipMapBounds), info.numBrushes);
    }
    if (pending.alias[CONTENTS] == OWN)
    {
        const auto bytes = m_file.Get(jInfo["brushContents"], "the brush contents", 4u);
        count(bytes.second, 4u, info.numBrushes, "the brush contents");
        info.brushContents = m_memory.Alloc<std::int32_t>(info.numBrushes ? info.numBrushes : 1u);
        for (size_t i = 0u; i < info.numBrushes; i++)
            info.brushContents[i] = static_cast<std::int32_t>(WorldReadBe32(bytes.first + i * 4u));
        m_pools[CONTENTS].Add(info.brushContents, 4u, info.numBrushes);
    }
}

void ClipCollisionLoader::ResolveInfo(Pending& pending)
{
    auto& info = *pending.info;
    if (pending.alias[PLANES] >= 0)
        info.planes = static_cast<ClipMapPlane*>(Resolve(PLANES, pending.alias[PLANES], "\"planes\""));
    if (pending.alias[MATERIALS] >= 0)
        info.materials = static_cast<ClipMapMaterial*>(Resolve(MATERIALS, pending.alias[MATERIALS], "\"materials\""));
    if (pending.alias[SIDES] >= 0)
        info.brushsides = static_cast<ClipMapBrushSide*>(Resolve(SIDES, pending.alias[SIDES], "\"brushSides\""));
    if (pending.alias[EDGES] >= 0)
        info.brushEdges = static_cast<std::uint8_t*>(Resolve(EDGES, pending.alias[EDGES], "\"brushEdges\""));
    if (pending.alias[NODES] >= 0)
        info.leafbrushNodes = static_cast<ClipMapLeafBrushNode*>(Resolve(NODES, pending.alias[NODES], "\"leafbrushNodes\""));
    if (pending.alias[LEAF_BRUSHES] >= 0)
        info.leafbrushes = static_cast<std::uint16_t*>(Resolve(LEAF_BRUSHES, pending.alias[LEAF_BRUSHES], "\"leafbrushes\""));
    if (pending.alias[BRUSHES] >= 0)
        info.brushes = static_cast<ClipMapBrush*>(Resolve(BRUSHES, pending.alias[BRUSHES], "\"brushes\""));
    if (pending.alias[BOUNDS] >= 0)
        info.brushBounds = static_cast<ClipMapBounds*>(Resolve(BOUNDS, pending.alias[BOUNDS], "\"brushBounds\""));
    if (pending.alias[CONTENTS] >= 0)
        info.brushContents = static_cast<std::int32_t*>(Resolve(CONTENTS, pending.alias[CONTENTS], "\"brushContents\""));

    for (size_t i = 0u; pending.sidePlanes && i < info.numBrushSides; i++)
        info.brushsides[i].plane = Plane(WorldIndexAt(pending.sidePlanes, i));
    for (size_t i = 0u; pending.childSources && i < info.leafbrushNodesCount; i++)
    {
        const auto source = WorldIndexAt(pending.childSources, i);
        if (source >= 0)
        {
            if (info.leafbrushNodes[i].leafBrushCount <= 0)
                throw WorldFileError("a leaf brush node without leaf brushes points to leaf brushes");
            info.leafbrushNodes[i].leafBrushes = static_cast<std::uint16_t*>(Resolve(LEAF_BRUSHES, source, "a node's leaf brushes"));
        }
        else if (source != ABSENT && source != OWN)
            throw WorldFileError("a node's leaf brush source is not -1, -2 or a pool index");
    }
    for (size_t i = 0u; pending.brushSides && i < info.numBrushes; i++)
    {
        auto& brush = info.brushes[i];
        const auto side = WorldIndexAt(pending.brushSides, i);
        if (side <= OWN)
        {
            const auto own = static_cast<size_t>(OWN - side);
            if (own >= m_own_side_count)
                throw WorldFileError("a brush's own side is outside \"ownSides\"");
            brush.sides = &m_own_sides[own];
        }
        else
            brush.sides = static_cast<ClipMapBrushSide*>(Resolve(SIDES, side, "a brush's side"));
        const auto edge = WorldIndexAt(pending.brushEdges, i);
        if (edge <= OWN)
        {
            const auto own = static_cast<size_t>(OWN - edge);
            if (own >= m_own_edge_count)
                throw WorldFileError("a brush's own edge is outside \"ownEdges\"");
            brush.edge = &m_own_edges[own];
        }
        else
            brush.edge = static_cast<std::uint8_t*>(Resolve(EDGES, edge, "a brush's edge"));
    }
}

void ClipCollisionLoader::Load(const nlohmann::json& j, ClipInfo* firstInfo)
{
    if (const auto& jWorld = WorldMember(j, "worldPlanes"); !jWorld.is_null())
    {
        if (!jWorld.is_string())
            throw WorldFileError("\"worldPlanes\" is not a GfxWorld name");
        const auto& name = jWorld.get_ref<const std::string&>();
        auto* world = m_context.LoadDependency<AssetGfxWorld>(name);
        if (!world)
            throw WorldFileError(std::format("cannot load GfxWorld \"{}\" for its planes", name));
        const auto& planes = world->Asset()->planes;
        m_pools[PLANES].Add(planes.data, CLIPMAP_PLANE_WIRE_SIZE, planes.data ? planes.bytes / CLIPMAP_PLANE_WIRE_SIZE : 0u);
    }

    const auto& jInfos = WorldArray(j, "infos");
    std::vector<Pending> pending(jInfos.is_array() ? jInfos.size() : 0u);
    for (size_t i = 0u; i < pending.size(); i++)
    {
        auto* info = i == 0u && firstInfo ? firstInfo : m_memory.Alloc<ClipInfo>();
        m_infos.push_back(info);
        CreateInfo(jInfos[i], *info, pending[i]);
    }

    // Planes that are no array's element come after every array.
    if (const auto& jPlanes = WorldMember(j, "ownPlanes"); !jPlanes.is_null())
    {
        size_t size;
        auto* planes = m_file.Copy(m_memory, jPlanes, size, "\"ownPlanes\"", CLIPMAP_PLANE_WIRE_SIZE);
        m_pools[PLANES].Add(planes, CLIPMAP_PLANE_WIRE_SIZE, size / CLIPMAP_PLANE_WIRE_SIZE);
    }
    if (const auto& jSides = WorldMember(j, "ownSides"); !jSides.is_null())
    {
        const auto records = m_file.Get(WorldMember(jSides, "records"), "\"ownSides\"", CLIPMAP_BRUSH_SIDE_WIRE_SIZE);
        const auto planes = m_file.Get(WorldMember(jSides, "planes"), "the planes of \"ownSides\"", 4u);
        m_own_side_count = records.second / CLIPMAP_BRUSH_SIDE_WIRE_SIZE;
        if (planes.second / 4u != m_own_side_count)
            throw WorldFileError("\"ownSides\" does not have one plane per side");
        m_own_sides = m_memory.Alloc<ClipMapBrushSide>(m_own_side_count ? m_own_side_count : 1u);
        for (size_t i = 0u; i < m_own_side_count; i++)
        {
            auto& side = m_own_sides[i];
            std::memcpy(StoredBytes(side.source), records.first + i * CLIPMAP_BRUSH_SIDE_WIRE_SIZE, CLIPMAP_BRUSH_SIDE_WIRE_SIZE);
            WorldZeroWords(StoredBytes(side.source), CLIP_BRUSH_SIDE_POINTER_WORDS);
            side.materialNum = side.source.materialNum.Get();
            side.firstAdjacentSideOffset = side.source.firstAdjacentSideOffset;
            side.edgeCount = side.source.edgeCount;
            side.plane = Plane(WorldIndexAt(planes.first, i));
        }
    }
    if (const auto& jEdges = WorldMember(j, "ownEdges"); !jEdges.is_null())
        m_own_edges = m_file.Copy(m_memory, jEdges, m_own_edge_count, "\"ownEdges\"");

    for (auto& p : pending)
        ResolveInfo(p);
}
