#include "ClipCollisionDumperIW5Xenon.h"

#include "Game/IW5Xenon/World/ClipCollisionFileIW5Xenon.h"

#include <format>

using namespace IW5Xenon;

namespace
{
    constexpr std::int64_t ABSENT = -1;
    constexpr std::int64_t OWN = -2;

    nlohmann::ordered_json Pool(const std::int64_t index)
    {
        return nlohmann::ordered_json{
            {"pool", index}
        };
    }
} // namespace

ClipCollisionDumper::ClipCollisionDumper(WorldBlobWriter& blobs)
    : m_blobs(blobs)
{
}

void ClipCollisionDumper::SetWorldPlanes(std::string gfxWorldName, const void* planes, const size_t count)
{
    m_world_planes_name = std::move(gfxWorldName);
    m_pools[PLANES].Add(planes, CLIPMAP_PLANE_WIRE_SIZE, count);
}

void ClipCollisionDumper::FindWorldPlanes(const Zone& zone, const std::vector<const ClipInfo*>& infos, std::vector<const void*> planes)
{
    for (const auto* info : infos)
    {
        if (!info)
            continue;
        planes.push_back(info->planes);
        for (size_t i = 0u; info->brushsides && i < info->numBrushSides; i++)
            planes.push_back(info->brushsides[i].plane);
        for (size_t i = 0u; info->brushes && i < info->numBrushes; i++)
            if (info->brushes[i].sides)
                planes.push_back(info->brushes[i].sides->plane);
    }
    for (const auto* world : zone.m_pools.PoolAssets<AssetGfxWorld>())
    {
        const auto& buffer = world->Asset()->planes;
        if (!buffer.data || !buffer.bytes)
            continue;
        for (const auto* plane : planes)
        {
            const auto* p = static_cast<const std::uint8_t*>(plane);
            if (p && p >= buffer.data && p < buffer.data + buffer.bytes)
            {
                SetWorldPlanes(world->m_name, buffer.data, buffer.bytes / CLIPMAP_PLANE_WIRE_SIZE);
                return;
            }
        }
    }
}

std::int64_t ClipCollisionDumper::Decide(const Kind kind, const void* data, const size_t elementSize, const size_t count)
{
    if (!data || !count)
        return ABSENT;
    if (const auto index = m_pools[kind].Index(data); index && *index >= 0)
        return *index;
    m_pools[kind].Add(data, elementSize, count);
    return OWN;
}

std::int64_t ClipCollisionDumper::AddInfo(const ClipInfo* info)
{
    if (!info)
        return -1;
    if (const auto found = m_info_indices.find(info); found != m_info_indices.end())
        return found->second;
    if (m_planes_closed)
        throw WorldDumpError("a ClipInfo is added after plane indices were taken");

    InfoState state{info, {}, {}};
    state.alias[PLANES] = Decide(PLANES, info->planes, CLIPMAP_PLANE_WIRE_SIZE, info->planeCount > 0 ? static_cast<size_t>(info->planeCount) : 0u);
    state.alias[MATERIALS] = Decide(MATERIALS, info->materials, sizeof(ClipMapMaterial), info->numMaterials);
    state.alias[SIDES] = Decide(SIDES, info->brushsides, sizeof(ClipMapBrushSide), info->numBrushSides);
    state.alias[EDGES] = Decide(EDGES, info->brushEdges, 1u, info->numBrushEdges);
    state.alias[NODES] = Decide(NODES, info->leafbrushNodes, sizeof(ClipMapLeafBrushNode), info->leafbrushNodesCount);
    if (state.alias[NODES] == OWN)
    {
        // Each node's leaf brushes: the node's own (following it in the fastfile) or a pointer into leaf brushes before.
        for (size_t i = 0u; i < info->leafbrushNodesCount; i++)
        {
            const auto& node = info->leafbrushNodes[i];
            if (node.leafBrushCount <= 0 || !node.leafBrushes)
            {
                state.childSources.push_back(ABSENT);
                continue;
            }
            if (const auto index = m_pools[LEAF_BRUSHES].Index(node.leafBrushes); index && *index >= 0)
            {
                state.childSources.push_back(*index);
                continue;
            }
            m_pools[LEAF_BRUSHES].Add(node.leafBrushes, 2u, static_cast<size_t>(node.leafBrushCount));
            state.childSources.push_back(OWN);
        }
    }
    state.alias[LEAF_BRUSHES] = Decide(LEAF_BRUSHES, info->leafbrushes, 2u, info->numLeafBrushes);
    state.alias[BRUSHES] = Decide(BRUSHES, info->brushes, sizeof(ClipMapBrush), info->numBrushes);
    state.alias[BOUNDS] = Decide(BOUNDS, info->brushBounds, sizeof(ClipMapBounds), info->numBrushes);
    state.alias[CONTENTS] = Decide(CONTENTS, info->brushContents, 4u, info->numBrushes);

    const auto index = static_cast<std::int64_t>(m_infos.size());
    m_infos.emplace_back(std::move(state));
    m_info_indices.emplace(info, index);
    return index;
}

std::int64_t ClipCollisionDumper::PlaneIndex(const ClipMapPlane* plane)
{
    if (!m_planes_closed)
    {
        m_planes_closed = true;
        m_plane_arrays_total = m_pools[PLANES].Total();
    }
    if (!plane)
        return -1;
    const auto index = m_pools[PLANES].Index(plane);
    if (index && *index >= 0)
        return *index;
    if (const auto found = m_own_plane_indices.find(plane); found != m_own_plane_indices.end())
        return found->second;
    const auto ownIndex = static_cast<std::int64_t>(m_plane_arrays_total + m_own_planes.size());
    m_own_planes.push_back(plane);
    m_own_plane_indices.emplace(plane, ownIndex);
    return ownIndex;
}

std::int64_t ClipCollisionDumper::SideIndex(const ClipMapBrushSide* side)
{
    if (!side)
        return -1;
    if (const auto index = m_pools[SIDES].Index(side); index && *index >= 0)
        return *index;
    m_own_sides.push_back(side);
    return -2 - static_cast<std::int64_t>(m_own_sides.size() - 1u);
}

std::int64_t ClipCollisionDumper::EdgeIndex(const std::uint8_t* edge)
{
    if (!edge)
        return -1;
    if (const auto index = m_pools[EDGES].Index(edge); index && *index >= 0)
        return *index;
    m_own_edges.push_back(*edge);
    return -2 - static_cast<std::int64_t>(m_own_edges.size() - 1u);
}

nlohmann::ordered_json ClipCollisionDumper::SideRecords(const ClipMapBrushSide* sides, const size_t count, nlohmann::ordered_json& jPlanes)
{
    std::vector<std::uint8_t> records(count * CLIPMAP_BRUSH_SIDE_WIRE_SIZE);
    std::vector<std::int64_t> planes(count);
    for (size_t i = 0u; i < count; i++)
    {
        std::memcpy(&records[i * CLIPMAP_BRUSH_SIDE_WIRE_SIZE], StoredBytes(sides[i].source), CLIPMAP_BRUSH_SIDE_WIRE_SIZE);
        WorldZeroWords(&records[i * CLIPMAP_BRUSH_SIDE_WIRE_SIZE], CLIP_BRUSH_SIDE_POINTER_WORDS);
        planes[i] = PlaneIndex(sides[i].plane);
    }
    jPlanes = m_blobs.Add(WorldIndexBytes(planes));
    return m_blobs.Add(records);
}

nlohmann::ordered_json ClipCollisionDumper::InfoJson(const InfoState& state)
{
    const auto& info = *state.info;
    nlohmann::ordered_json j;
    j["planeCount"] = info.planeCount;
    j["numMaterials"] = info.numMaterials;
    j["numBrushSides"] = info.numBrushSides;
    j["numBrushEdges"] = info.numBrushEdges;
    j["leafbrushNodesCount"] = info.leafbrushNodesCount;
    j["numLeafBrushes"] = info.numLeafBrushes;
    j["numBrushes"] = info.numBrushes;
    if (info.source.pad32[0] || info.source.pad32[1])
        j["pad"] = WorldHex(info.source.pad32, sizeof(info.source.pad32));

    const auto array = [&](const Kind kind, const char* name, auto&& own)
    {
        if (state.alias[kind] == ABSENT)
            return;
        if (state.alias[kind] >= 0)
            j[name] = Pool(state.alias[kind]);
        else
            j[name] = own();
    };

    array(PLANES,
          "planes",
          [&]
          {
              return m_blobs.Add(info.planes, static_cast<size_t>(info.planeCount) * CLIPMAP_PLANE_WIRE_SIZE);
          });
    array(MATERIALS,
          "materials",
          [&]
          {
              auto jMaterials = nlohmann::ordered_json::array();
              for (size_t i = 0u; i < info.numMaterials; i++)
              {
                  const auto& material = info.materials[i];
                  nlohmann::ordered_json jMaterial;
                  jMaterial["name"] = material.name ? nlohmann::ordered_json(material.name) : nlohmann::ordered_json();
                  jMaterial["surfaceFlags"] = material.source.surfaceFlags.Get();
                  jMaterial["contents"] = material.source.contents.Get();
                  jMaterials.push_back(std::move(jMaterial));
              }
              return jMaterials;
          });
    array(SIDES,
          "brushSides",
          [&]
          {
              nlohmann::ordered_json jSides;
              nlohmann::ordered_json jPlanes;
              jSides["records"] = SideRecords(info.brushsides, info.numBrushSides, jPlanes);
              jSides["planes"] = std::move(jPlanes);
              return jSides;
          });
    array(EDGES,
          "brushEdges",
          [&]
          {
              return m_blobs.Add(info.brushEdges, info.numBrushEdges);
          });
    array(NODES,
          "leafbrushNodes",
          [&]
          {
              std::vector<std::uint8_t> records(info.leafbrushNodesCount * CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE), children;
              for (size_t i = 0u; i < info.leafbrushNodesCount; i++)
              {
                  const auto& node = info.leafbrushNodes[i];
                  auto* record = &records[i * CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE];
                  std::memcpy(record, StoredBytes(node.source), CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE);
                  // A leaf holds its leaf brushes pointer there; a node with children its split distance.
                  if (node.leafBrushCount > 0)
                      std::memset(record + CLIP_LEAF_BRUSH_NODE_LEAF_BRUSHES, 0, 4u);
                  if (state.childSources[i] == OWN)
                  {
                      const auto* bytes = reinterpret_cast<const std::uint8_t*>(node.leafBrushes);
                      children.insert(children.end(), bytes, bytes + static_cast<size_t>(node.leafBrushCount) * 2u);
                  }
              }
              nlohmann::ordered_json jNodes;
              jNodes["records"] = m_blobs.Add(records);
              jNodes["leafBrushes"] = m_blobs.Add(WorldIndexBytes(state.childSources));
              jNodes["children"] = m_blobs.Add(children);
              return jNodes;
          });
    array(LEAF_BRUSHES,
          "leafbrushes",
          [&]
          {
              std::vector<std::uint8_t> bytes(info.numLeafBrushes * 2u);
              for (size_t i = 0u; i < info.numLeafBrushes; i++)
                  WorldWriteBe16(&bytes[i * 2u], info.leafbrushes[i]);
              return m_blobs.Add(bytes);
          });
    array(BRUSHES,
          "brushes",
          [&]
          {
              std::vector<std::uint8_t> records(info.numBrushes * CLIPMAP_BRUSH_WIRE_SIZE);
              std::vector<std::int64_t> sides(info.numBrushes), edges(info.numBrushes);
              for (size_t i = 0u; i < info.numBrushes; i++)
              {
                  const auto& brush = info.brushes[i];
                  std::memcpy(&records[i * CLIPMAP_BRUSH_WIRE_SIZE], StoredBytes(brush.source), CLIPMAP_BRUSH_WIRE_SIZE);
                  WorldZeroWords(&records[i * CLIPMAP_BRUSH_WIRE_SIZE], CLIP_BRUSH_POINTER_WORDS);
                  sides[i] = SideIndex(brush.sides);
                  edges[i] = EdgeIndex(brush.edge);
              }
              nlohmann::ordered_json jBrushes;
              jBrushes["records"] = m_blobs.Add(records);
              jBrushes["sides"] = m_blobs.Add(WorldIndexBytes(sides));
              jBrushes["edges"] = m_blobs.Add(WorldIndexBytes(edges));
              return jBrushes;
          });
    array(BOUNDS,
          "brushBounds",
          [&]
          {
              return m_blobs.Add(info.brushBounds, info.numBrushes * CLIPMAP_BOUNDS_STRIDE);
          });
    array(CONTENTS,
          "brushContents",
          [&]
          {
              std::vector<std::uint8_t> bytes(info.numBrushes * 4u);
              for (size_t i = 0u; i < info.numBrushes; i++)
                  WorldWriteBe32(&bytes[i * 4u], static_cast<std::uint32_t>(info.brushContents[i]));
              return m_blobs.Add(bytes);
          });
    return j;
}

void ClipCollisionDumper::Write(nlohmann::ordered_json& j)
{
    PlaneIndex(nullptr);
    if (!m_world_planes_name.empty())
        j["worldPlanes"] = m_world_planes_name;

    auto jInfos = nlohmann::ordered_json::array();
    for (const auto& state : m_infos)
        jInfos.push_back(InfoJson(state));
    j["infos"] = std::move(jInfos);

    // Sides first: their planes can add planes of their own.
    if (!m_own_sides.empty())
    {
        std::vector<const ClipMapBrushSide*> sides(m_own_sides);
        std::vector<std::uint8_t> records(sides.size() * CLIPMAP_BRUSH_SIDE_WIRE_SIZE);
        std::vector<std::int64_t> planes(sides.size());
        for (size_t i = 0u; i < sides.size(); i++)
        {
            std::memcpy(&records[i * CLIPMAP_BRUSH_SIDE_WIRE_SIZE], StoredBytes(sides[i]->source), CLIPMAP_BRUSH_SIDE_WIRE_SIZE);
            WorldZeroWords(&records[i * CLIPMAP_BRUSH_SIDE_WIRE_SIZE], CLIP_BRUSH_SIDE_POINTER_WORDS);
            planes[i] = PlaneIndex(sides[i]->plane);
        }
        j["ownSides"]["records"] = m_blobs.Add(records);
        j["ownSides"]["planes"] = m_blobs.Add(WorldIndexBytes(planes));
    }
    if (!m_own_planes.empty())
    {
        std::vector<std::uint8_t> records(m_own_planes.size() * CLIPMAP_PLANE_WIRE_SIZE);
        for (size_t i = 0u; i < m_own_planes.size(); i++)
            std::memcpy(&records[i * CLIPMAP_PLANE_WIRE_SIZE], StoredBytes(m_own_planes[i]->source), CLIPMAP_PLANE_WIRE_SIZE);
        j["ownPlanes"] = m_blobs.Add(records);
    }
    if (!m_own_edges.empty())
        j["ownEdges"] = m_blobs.Add(m_own_edges);
}
