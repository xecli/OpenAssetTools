#include "xmodelsurfs_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <cassert>
#include <cstring>
#include <limits>
using namespace IW5Xenon;

namespace
{
    std::uint16_t U16(const std::uint8_t* p)
    {
        return (std::uint16_t(p[0]) << 8u) | p[1];
    }

    std::uint32_t U32(const std::uint8_t* p)
    {
        return (std::uint32_t(U16(p)) << 16u) | U16(p + 2u);
    }

    template<typename T> T* Pointer(const std::uint8_t* p)
    {
        return reinterpret_cast<T*>(std::uintptr_t(U32(p)));
    }

    [[noreturn]] void Reject(const char* message)
    {
        throw InvalidAssetLengthException(ASSET_TYPE_XMODEL_SURFS, message, -1);
    }

    size_t Bytes(size_t count, size_t width)
    {
        if (count > std::numeric_limits<size_t>::max() / width)
            Reject("surface array overflow");
        return count * width;
    }
} // namespace

Loader_XModelSurfs::Loader_XModelSurfs(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_XMODEL_SURFS, zone, stream, context)
{
}

XAssetInfo<XModelSurfs>* Loader_XModelSurfs::Load(XModelSurfs** asset)
{
    assert(asset);
    XAssetInfo<XModelSurfs>* info = nullptr;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto kind = GetZonePointerType(*asset);
        if (kind == ZonePointerType::FOLLOWING || kind == ZonePointerType::INSERT)
        {
            const auto inserted = kind == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : std::uintptr_t{0u};
            const auto* loaded = LoadInline();
            auto* copy = m_memory.Alloc<XModelSurfs>();
            std::memcpy(copy, loaded, sizeof(*copy));
            info = static_cast<XAssetInfo<XModelSurfs>*>(LinkAsset(copy->name, copy, {}, {}, {}));
            *asset = info->Asset();
            if (kind == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_XMODEL_SURFS, *asset);
        }
    }
    m_stream.PopBlock();
    return info;
}

XModelSurfs* Loader_XModelSurfs::LoadInline()
{
    auto* value = m_stream.AllocOutOfBlock<XModelSurfs>(4u);
    const auto fill = m_stream.LoadWithFill(36u);
    std::memcpy(value->source, fill.BlockBuffer(0u), 36u);
    value->name = Pointer<const char>(value->source);
    value->surfaces = Pointer<XSurface>(value->source + 4u);
    value->count = U16(value->source + 8u);
    m_stream.AddPointerLookup(&value->name, fill.BlockBuffer(0u));
    m_stream.AddPointerLookup(&value->surfaces, fill.BlockBuffer(4u));
    if (!value->name)
        Reject("XModelSurfs name");
    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &value->name;
    LoadXString(false);
    if (value->surfaces)
    {
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(Bytes(value->count, 128u));
        value->surfaces = m_memory.Alloc<XSurface>(value->count ? value->count : 1u);
        m_stream.AddPointerLookup(value->surfaces, roots.BlockBuffer(0u));
        for (size_t i = 0; i < value->count; ++i)
        {
            auto& surface = value->surfaces[i];
            const auto at = i * 128u;
            std::memcpy(surface.source, roots.BlockBuffer(at), 128u);
            surface.flags = surface.source[1];
            surface.vertexCount = U16(surface.source + 2u);
            surface.triangleCount = U16(surface.source + 4u);
            for (size_t j = 0; j < 4; ++j)
                surface.blendCounts[j] = static_cast<std::int16_t>(U16(surface.source + 0x10u + j * 2u));
            surface.vertexStride = (surface.flags & 0x20u) ? ((surface.flags & 0x18u) ? 20u : 24u) : 32u;
            surface.blends = Pointer<std::uint8_t>(surface.source + 0x18u);
            surface.vertices = Pointer<std::uint8_t>(surface.source + 0x1Cu);
            surface.triangles = Pointer<std::uint8_t>(surface.source + 0xCu);
            surface.rigidCount = U32(surface.source + 0x40u);
            surface.rigidLists = Pointer<SurfaceRigidList>(surface.source + 0x44u);
            m_stream.AddPointerLookup(&surface, roots.BlockBuffer(at));
            m_stream.AddPointerLookup(&surface.blends, roots.BlockBuffer(at + 0x18u));
            m_stream.AddPointerLookup(&surface.vertices, roots.BlockBuffer(at + 0x1Cu));
            m_stream.AddPointerLookup(&surface.triangles, roots.BlockBuffer(at + 0xCu));
            m_stream.AddPointerLookup(&surface.rigidLists, roots.BlockBuffer(at + 0x44u));
        }
        for (size_t i = 0; i < value->count; ++i)
            LoadChildren(value->surfaces[i]);
    }
    m_stream.PopBlock();
    return value;
}

void Loader_XModelSurfs::LoadBuffer(std::uint8_t*& value, size_t count, size_t stride, unsigned alignment, SurfaceBufferKind kind, bool followingOnly)
{
    if (!value)
        return;
    const auto bytes = Bytes(count, stride);
    auto& ranges = m_context.m_surface_buffer_extents;
    if (followingOnly && GetZonePointerType(value) != ZonePointerType::FOLLOWING)
    {
        auto* resolved = m_stream.ConvertOffsetToPointerNative(value);
        const auto address = reinterpret_cast<std::uintptr_t>(resolved);
        auto found = ranges.upper_bound(address);
        if (found == ranges.begin())
            Reject("surface buffer alias type");
        --found;
        const auto delta = address - found->first;
        const auto& extent = found->second;
        if (extent.kind != kind || extent.stride != stride || delta > extent.bytes || delta % stride || bytes > extent.bytes - delta)
            Reject("surface buffer alias extent");
        value = resolved;
        return;
    }
    value = m_stream.Alloc<std::uint8_t>(alignment);
    m_stream.Load(value, bytes);
    ranges[reinterpret_cast<std::uintptr_t>(value)] = {bytes, stride, kind};
}

void Loader_XModelSurfs::LoadChildren(XSurface& surface)
{
    size_t blendCount = 0u;
    for (size_t i = 0; i < 4u; ++i)
    {
        if (surface.blendCounts[i] < 0)
            Reject("negative surface blend count");
        blendCount += static_cast<size_t>(surface.blendCounts[i]) * (2u * i + 1u);
    }
    LoadBuffer(surface.blends, blendCount, 2u, 2u, SurfaceBufferKind::Blend);
    const auto align = surface.vertexStride == 32u ? 16u : surface.vertexStride == 24u ? 8u : 4u;
    LoadBuffer(surface.vertices, surface.vertexCount, surface.vertexStride, align, SurfaceBufferKind::Vertex);
    if (surface.rigidLists)
    {
        auto& extents = m_context.m_surface_rigid_extents;
        if (GetZonePointerType(surface.rigidLists) != ZonePointerType::FOLLOWING)
        {
            auto* resolved = static_cast<SurfaceRigidList*>(m_stream.ConvertOffsetToPointerLookup(surface.rigidLists).Expect());
            const auto found = extents.find(resolved);
            if (found == extents.end() || surface.rigidCount > found->second)
                Reject("rigid list alias extent");
            surface.rigidLists = resolved;
        }
        else
        {
            Bytes(surface.rigidCount, sizeof(SurfaceRigidList));
            m_stream.Alloc(4u);
            const auto roots = m_stream.LoadWithFill(Bytes(surface.rigidCount, 12u));
            surface.rigidLists = m_memory.Alloc<SurfaceRigidList>(surface.rigidCount ? surface.rigidCount : 1u);
            m_stream.AddPointerLookup(surface.rigidLists, roots.BlockBuffer(0u));
            extents[surface.rigidLists] = surface.rigidCount;
            for (size_t i = 0; i < surface.rigidCount; ++i)
            {
                auto& list = surface.rigidLists[i];
                std::memcpy(list.source, roots.BlockBuffer(i * 12u), 12u);
                list.tree = Pointer<SurfaceCollisionTree>(list.source + 8u);
                m_stream.AddPointerLookup(&list, roots.BlockBuffer(i * 12u));
                m_stream.AddPointerLookup(&list.tree, roots.BlockBuffer(i * 12u + 8u));
                extents[&list] = surface.rigidCount - i;
            }
            for (size_t i = 0; i < surface.rigidCount; ++i)
                LoadTree(surface.rigidLists[i].tree);
        }
    }
    LoadBuffer(surface.triangles, size_t(surface.triangleCount) * 3u, 2u, 16u, SurfaceBufferKind::Triangle);
}

void Loader_XModelSurfs::LoadTree(SurfaceCollisionTree*& tree)
{
    if (!tree)
        return;
    auto& known = m_context.m_surface_trees;
    if (GetZonePointerType(tree) != ZonePointerType::FOLLOWING)
    {
        auto* resolved = static_cast<SurfaceCollisionTree*>(m_stream.ConvertOffsetToPointerLookup(tree).Expect());
        if (!known.contains(resolved))
            Reject("surface tree alias type");
        tree = resolved;
        return;
    }
    tree = m_stream.AllocOutOfBlock<SurfaceCollisionTree>(4u);
    const auto fill = m_stream.LoadWithFill(40u);
    std::memcpy(tree->source, fill.BlockBuffer(0u), 40u);
    tree->nodeCount = U32(tree->source + 0x18u);
    tree->nodes = Pointer<std::uint8_t>(tree->source + 0x1Cu);
    tree->leafCount = U32(tree->source + 0x20u);
    tree->leaves = Pointer<std::uint8_t>(tree->source + 0x24u);
    m_stream.AddPointerLookup(tree, fill.BlockBuffer(0u));
    m_stream.AddPointerLookup(&tree->nodes, fill.BlockBuffer(0x1Cu));
    m_stream.AddPointerLookup(&tree->leaves, fill.BlockBuffer(0x24u));
    LoadBuffer(tree->nodes, tree->nodeCount, 16u, 16u, SurfaceBufferKind::TreeNode, false);
    LoadBuffer(tree->leaves, tree->leafCount, 2u, 2u, SurfaceBufferKind::TreeLeaf, false);
    known.insert(tree);
}
