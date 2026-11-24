#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>
#include <vector>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

void ContentWriter::WriteAssetPtr_XModelSurfs(XModelSurfs* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<XModelSurfs*>(ResolveZoneAsset(ptr, ASSET_TYPE_XMODEL_SURFS, ptr->name));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_XModelSurfs(ptr);
    }
    m_stream->PopBlock();
}

// ============================================================
// XModelSurfs — name + surface array
// ============================================================

void ContentWriter::WriteSurfaceBuffer(uint8_t* data, size_t count, size_t stride, unsigned alignment)
{
    if (!data || count == 0)
        return;
    m_stream->Align(alignment);
    m_stream->Write<uint8_t>(data, count * stride);
}

void ContentWriter::WriteSurfaceChildren(XSurface& surface, ZoneOutputOffset surfOffset)
{
    size_t blendCount = 0;
    for (size_t i = 0; i < 4; ++i)
    {
        if (surface.blendCounts[i] > 0)
            blendCount += static_cast<size_t>(surface.blendCounts[i]) * (2 * i + 1);
    }

    if (surface.blends && blendCount > 0)
        WriteSharedBuffer(surface.blends, blendCount * 2, 2u, surfOffset.AtOffset(0x18));
    if (surface.vertices && surface.vertexCount > 0)
    {
        const auto align = surface.vertexStride == 32u ? 16u : surface.vertexStride == 24u ? 8u : 4u;
        const auto bytes = static_cast<size_t>(surface.vertexCount) * surface.vertexStride;
        WriteSharedBuffer(FirstEqualSurfaceBuffer(0u, surface.vertices, bytes), bytes, align, surfOffset.AtOffset(0x1C));
    }
    if (surface.rigidLists && surface.rigidCount > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(surfOffset.AtOffset(0x44));
        std::vector<ZoneOutputOffset> rigidOffsets;
        rigidOffsets.reserve(surface.rigidCount);
        for (size_t i = 0; i < surface.rigidCount; ++i)
        {
            const auto rfill = m_stream->WriteWithFill(12u);
            auto* rd = static_cast<uint8_t*>(rfill.Offset().Offset());
            std::memcpy(rd, surface.rigidLists[i].source, 12u);
            ZeroPtrs(rd, {8});
            rigidOffsets.push_back(rfill.Offset());
        }
        for (size_t i = 0; i < surface.rigidCount; ++i)
        {
            auto* tree = surface.rigidLists[i].tree;
            if (!tree)
                continue;
            m_stream->Align(4);
            m_stream->MarkFollowing(rigidOffsets[i].AtOffset(8));
            const auto tfill = m_stream->WriteWithFill(40u);
            auto* td = static_cast<uint8_t*>(tfill.Offset().Offset());
            std::memcpy(td, tree->source, 40u);
            ZeroPtrs(td, {0x1C, 0x24});
            if (tree->nodes && tree->nodeCount > 0)
            {
                m_stream->Align(16);
                m_stream->MarkFollowing(tfill.Offset().AtOffset(0x1C));
                m_stream->Write<uint8_t>(tree->nodes, tree->nodeCount * 16u);
            }
            if (tree->leaves && tree->leafCount > 0)
            {
                m_stream->Align(2);
                m_stream->MarkFollowing(tfill.Offset().AtOffset(0x24));
                m_stream->Write<uint8_t>(tree->leaves, tree->leafCount * 2u);
            }
        }
    }
    if (surface.triangles && surface.triangleCount > 0)
    {
        const auto bytes = static_cast<size_t>(surface.triangleCount) * 3u * 2u;
        WriteSharedBuffer(FirstEqualSurfaceBuffer(1u, surface.triangles, bytes), bytes, 16u, surfOffset.AtOffset(0x0C));
    }
}

// The buffer the zone stores for this content: an earlier vertex (kind 0) or triangle (kind 1) buffer with the same bytes,
// else this one. The game's linker stores equal buffers of these kinds once, also between surfaces of different models.
uint8_t* ContentWriter::FirstEqualSurfaceBuffer(const unsigned kind, uint8_t* data, const size_t bytes)
{
    if (!data || bytes == 0)
        return data;
    const auto [entry, added] = m_surface_buffers[kind].try_emplace(std::string_view(reinterpret_cast<const char*>(data), bytes), data);
    return entry->second;
}

void ContentWriter::WriteAsset_XModelSurfs(XModelSurfs* asset)
{
    const auto fill = m_stream->WriteWithFill(36u);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memcpy(d, asset->source, 36u);
    ZeroPtrs(d, {0, 4});

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    if (asset->surfaces && asset->count > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(4));
        std::vector<ZoneOutputOffset> surfOffsets;
        surfOffsets.reserve(asset->count);
        for (uint16_t i = 0; i < asset->count; ++i)
        {
            const auto sfill = m_stream->WriteWithFill(128u);
            auto* sd = static_cast<uint8_t*>(sfill.Offset().Offset());
            std::memcpy(sd, asset->surfaces[i].source, 128u);
            ZeroPtrs(sd, {0x0C, 0x18, 0x1C, 0x44});
            surfOffsets.push_back(sfill.Offset());
        }
        for (uint16_t i = 0; i < asset->count; ++i)
            WriteSurfaceChildren(asset->surfaces[i], surfOffsets[i]);
    }
    m_stream->PopBlock();
}
