#include "physcollmap_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <cassert>
#include <cstring>
#include <limits>

using namespace IW5Xenon;

namespace
{
    template<typename T> T* Pointer(const StoredPointer& word)
    {
        return reinterpret_cast<T*>(std::uintptr_t(word.Get()));
    }

    size_t Bytes(size_t count, size_t width)
    {
        if (count > std::numeric_limits<size_t>::max() / width)
            throw InvalidAssetLengthException(ASSET_TYPE_PHYSCOLLMAP, "physics array size", -1);
        return count * width;
    }
} // namespace

Loader_PhysCollmap::Loader_PhysCollmap(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_PHYSCOLLMAP, zone, stream, context)
{
}

XAssetInfo<PhysCollmap>* Loader_PhysCollmap::Load(PhysCollmap** asset)
{
    assert(asset);
    XAssetInfo<PhysCollmap>* info = nullptr;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto kind = GetZonePointerType(*asset);
        if (kind == ZonePointerType::FOLLOWING || kind == ZonePointerType::INSERT)
        {
            const auto inserted = kind == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : std::uintptr_t{0u};
            auto* value = LoadInline();
            auto* copy = m_memory.Alloc<PhysCollmap>();
            std::memcpy(copy, value, sizeof(*copy));
            info = static_cast<XAssetInfo<PhysCollmap>*>(LinkAsset(copy->name, copy, {}, {}, {}));
            *asset = info->Asset();
            if (kind == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_PHYSCOLLMAP, *asset);
        }
    }
    m_stream.PopBlock();
    return info;
}

PhysCollmap* Loader_PhysCollmap::LoadInline()
{
    auto* value = m_stream.AllocOutOfBlock<PhysCollmap>(4u);
    const auto fill = m_stream.LoadWithFill(72u);
    std::memcpy(StoredBytes(value->source), fill.BlockBuffer(0u), 72u);
    value->name = Pointer<const char>(value->source.name);
    value->count = value->source.count.Get();
    value->geoms = Pointer<PhysGeomInfo>(value->source.geoms);
    m_stream.AddPointerLookup(&value->name, fill.BlockBuffer(0u));
    m_stream.AddPointerLookup(&value->geoms, fill.BlockBuffer(8u));
    if (!value->name)
        throw InvalidAssetLengthException(ASSET_TYPE_PHYSCOLLMAP, "PhysCollmap name", 0);
    if (value->count > 0x7FFFFFFFu)
        throw InvalidAssetLengthException(ASSET_TYPE_PHYSCOLLMAP, "PhysCollmap count", -1);
    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &value->name;
    LoadXString(false);
    if (value->geoms)
    {
        Bytes(value->count, sizeof(PhysGeomInfo));
        // Check/read the entire wire array before allocating expanded host roots.
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(Bytes(value->count, 68u));
        value->geoms = m_memory.Alloc<PhysGeomInfo>(value->count ? value->count : 1u);
        m_stream.AddPointerLookup(value->geoms, roots.BlockBuffer(0u));
        for (size_t i = 0; i < value->count; ++i)
        {
            auto& geom = value->geoms[i];
            std::memcpy(StoredBytes(geom.source), roots.BlockBuffer(i * 68u), 68u);
            geom.brush = Pointer<PhysicsBrush>(geom.source.brushWrapper);
            m_stream.AddPointerLookup(&geom.brush, roots.BlockBuffer(i * 68u));
        }
        for (size_t i = 0; i < value->count; ++i)
            if (value->geoms[i].brush)
                value->geoms[i].brush = LoadBrush();
    }
    m_stream.PopBlock();
    return value;
}

PhysicsBrush* Loader_PhysCollmap::LoadBrush()
{
    auto* value = m_stream.AllocOutOfBlock<PhysicsBrush>(4u);
    const auto fill = m_stream.LoadWithFill(68u);
    std::memcpy(StoredBytes(value->source), fill.BlockBuffer(0u), 68u);
    value->sideCount = value->source.numSides.Get();
    value->adjacencyByteCount = value->source.totalEdgeCount.Get();
    value->sides = Pointer<PhysicsBrushSide>(value->source.sides);
    value->adjacency = Pointer<std::uint8_t>(value->source.baseAdjacentSide);
    value->planes = Pointer<PhysicsPlane>(value->source.planes);
    m_stream.AddPointerLookup(value, fill.BlockBuffer(0u));
    m_stream.AddPointerLookup(&value->sides, fill.BlockBuffer(0x1Cu));
    m_stream.AddPointerLookup(&value->adjacency, fill.BlockBuffer(0x20u));
    m_stream.AddPointerLookup(&value->planes, fill.BlockBuffer(0x40u));
    if (value->sides)
    {
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(Bytes(value->sideCount, 8u));
        value->sides = m_memory.Alloc<PhysicsBrushSide>(value->sideCount ? value->sideCount : 1u);
        m_stream.AddPointerLookup(value->sides, roots.BlockBuffer(0u));
        for (size_t i = 0; i < value->sideCount; ++i)
        {
            auto& side = value->sides[i];
            std::memcpy(StoredBytes(side.source), roots.BlockBuffer(i * 8u), 8u);
            side.plane = Pointer<PhysicsPlane>(side.source.plane);
            m_stream.AddPointerLookup(&side.plane, roots.BlockBuffer(i * 8u));
        }
        for (size_t i = 0; i < value->sideCount; ++i)
            LoadPlanes(value->sides[i].plane, 1u);
    }
    if (value->adjacency)
    {
        value->adjacency = m_stream.Alloc<std::uint8_t>(1u);
        m_stream.Load(value->adjacency, value->adjacencyByteCount);
    }
    LoadPlanes(value->planes, value->sideCount);
    return value;
}

void Loader_PhysCollmap::LoadPlanes(PhysicsPlane*& planes, const size_t count)
{
    if (!planes)
        return;
    auto* pools = &m_context;
    if (GetZonePointerType(planes) != ZonePointerType::FOLLOWING)
    {
        auto* resolved = static_cast<PhysicsPlane*>(m_stream.ConvertOffsetToPointerLookup(planes).Expect());
        const auto found = pools->m_physics_plane_extents.find(resolved);
        if (found == pools->m_physics_plane_extents.end())
            throw InvalidAssetLengthException(ASSET_TYPE_PHYSCOLLMAP, "physics plane alias extent", -1);
        // Retail brushes may assemble an array from adjacent planes loaded
        // individually for their sides. Validate each typed plane, rather
        // than requiring the alias to stay in one original allocation.
        const auto address = reinterpret_cast<std::uintptr_t>(resolved);
        for (size_t i = 0; i < count; ++i)
        {
            const auto offset = Bytes(i, sizeof(PhysicsPlane));
            if (offset > std::numeric_limits<std::uintptr_t>::max() - address)
                throw InvalidAssetLengthException(ASSET_TYPE_PHYSCOLLMAP, "physics plane alias extent", -1);
            const auto element = pools->m_physics_plane_extents.find(reinterpret_cast<PhysicsPlane*>(address + offset));
            if (element == pools->m_physics_plane_extents.end() || element->second == 0u)
                throw InvalidAssetLengthException(ASSET_TYPE_PHYSCOLLMAP, "physics plane alias extent", -1);
        }
        planes = resolved;
        return;
    }
    Bytes(count, sizeof(PhysicsPlane));
    planes = m_stream.Alloc<PhysicsPlane>(4u);
    m_stream.Load(planes, count);
    m_stream.AddPointerLookup(planes, planes);
    pools->m_physics_plane_extents[planes] = count;
    for (size_t i = 0; i < count; ++i)
    {
        m_stream.AddPointerLookup(planes + i, planes + i);
        pools->m_physics_plane_extents[planes + i] = count - i;
    }
}
