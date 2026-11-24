#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstddef>
#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

void ContentWriter::WriteAssetPtr_PhysCollmap(PhysCollmap* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<PhysCollmap*>(ResolveZoneAsset(ptr, ASSET_TYPE_PHYSCOLLMAP, ptr->name));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_PhysCollmap(ptr);
    }
    m_stream->PopBlock();
}

// ============================================================
// PhysCollmap — name + count + geoms with nested brush data
// ============================================================

void ContentWriter::WriteAsset_PhysCollmap(PhysCollmap* asset)
{
    const auto fill = m_stream->WriteWithFill(sizeof(PhysCollmapRecord));
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memcpy(d, StoredBytes(asset->source), sizeof(PhysCollmapRecord));
    ZeroPtrs(d, {offsetof(PhysCollmapRecord, name), offsetof(PhysCollmapRecord, geoms)});

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    // Loader order: all geom roots, then each geom's brush. Each brush: root,
    // all side records, one plane per side, adjacency, then the planes array.
    if (asset->geoms && asset->count > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(offsetof(PhysCollmapRecord, geoms)));
        const auto gfill = m_stream->WriteWithFill(static_cast<size_t>(asset->count) * sizeof(PhysGeomInfoRecord));
        auto* gd = static_cast<uint8_t*>(gfill.Offset().Offset());
        for (uint32_t i = 0; i < asset->count; ++i)
        {
            std::memcpy(gd + i * sizeof(PhysGeomInfoRecord), StoredBytes(asset->geoms[i].source), sizeof(PhysGeomInfoRecord));
            WriteBE32(gd + i * sizeof(PhysGeomInfoRecord), offsetof(PhysGeomInfoRecord, brushWrapper), 0u);
        }
        for (uint32_t i = 0; i < asset->count; ++i)
        {
            auto* brush = asset->geoms[i].brush;
            if (!brush)
                continue;
            m_stream->Align(4);
            m_stream->MarkFollowing(gfill.Offset().AtOffset(i * sizeof(PhysGeomInfoRecord)));
            const auto bfill = m_stream->WriteWithFill(sizeof(PhysicsBrushRecord));
            auto* bd = static_cast<uint8_t*>(bfill.Offset().Offset());
            std::memcpy(bd, StoredBytes(brush->source), sizeof(PhysicsBrushRecord));
            ZeroPtrs(bd, {offsetof(PhysicsBrushRecord, sides), offsetof(PhysicsBrushRecord, baseAdjacentSide), offsetof(PhysicsBrushRecord, planes)});
            if (brush->sides)
            {
                m_stream->Align(4);
                m_stream->MarkFollowing(bfill.Offset().AtOffset(offsetof(PhysicsBrushRecord, sides)));
                const auto sfill = m_stream->WriteWithFill(static_cast<size_t>(brush->sideCount) * sizeof(PhysicsBrushSideRecord));
                auto* sd = static_cast<uint8_t*>(sfill.Offset().Offset());
                for (uint16_t s = 0; s < brush->sideCount; ++s)
                {
                    std::memcpy(sd + s * sizeof(PhysicsBrushSideRecord), StoredBytes(brush->sides[s].source), sizeof(PhysicsBrushSideRecord));
                    WriteBE32(sd + s * sizeof(PhysicsBrushSideRecord), offsetof(PhysicsBrushSideRecord, plane), 0u);
                }
                // A side's plane may be one written earlier (another brush's side or planes array): it is aliased.
                for (uint16_t s = 0; s < brush->sideCount; ++s)
                {
                    auto* plane = brush->sides[s].plane;
                    if (!plane || !m_stream->ReusableShouldWrite(plane, sfill.Offset().AtOffset(s * sizeof(PhysicsBrushSideRecord))))
                        continue;
                    m_stream->Align(4);
                    m_stream->ReusableAddOffset(plane);
                    m_stream->MarkFollowing(sfill.Offset().AtOffset(s * sizeof(PhysicsBrushSideRecord)));
                    m_stream->Write<uint8_t>(StoredBytes(plane->source), sizeof(PhysicsPlane));
                }
            }
            if (brush->adjacency && brush->adjacencyByteCount > 0)
            {
                m_stream->MarkFollowing(bfill.Offset().AtOffset(offsetof(PhysicsBrushRecord, baseAdjacentSide)));
                m_stream->Write<uint8_t>(brush->adjacency, brush->adjacencyByteCount);
            }
            // The planes array may start at planes written before, such as the brush's own side planes.
            if (brush->planes && m_stream->ReusableShouldWrite(brush->planes, bfill.Offset().AtOffset(offsetof(PhysicsBrushRecord, planes))))
            {
                m_stream->Align(4);
                m_stream->ReusableAddOffset(brush->planes, brush->sideCount);
                m_stream->MarkFollowing(bfill.Offset().AtOffset(offsetof(PhysicsBrushRecord, planes)));
                m_stream->Write<uint8_t>(reinterpret_cast<uint8_t*>(brush->planes), static_cast<size_t>(brush->sideCount) * sizeof(PhysicsPlane));
            }
        }
    }
    m_stream->PopBlock();
}
