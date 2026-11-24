#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"
#include "Writing/WritingException.h"

#include <cstddef>
#include <cstring>
#include <format>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

// ============================================================
// ClipMap — 256-byte root, inline ClipInfo, geometry, triggers
// ============================================================

// A plane pointer either aliases an already written plane array (world or clip
// planes) or, when it does not, carries its own 20-byte plane.
void ContentWriter::WriteClipMapPlaneRef(ClipMapPlane* plane, ZoneOutputOffset ptrWritten)
{
    if (!m_stream->ReusableShouldWrite(plane, ptrWritten))
        return;
    m_stream->Align(4);
    if (!m_clip_info_in_temp)
        m_stream->ReusableAddOffset(plane);
    MarkClipInfoFollowing(ptrWritten);
    m_stream->Write<uint8_t>(StoredBytes(plane->source), CLIPMAP_PLANE_WIRE_SIZE);
}

// TU24 0x821D9378 reads every array of a ClipInfo when its pointer is -1 and converts any other value as a block offset;
// it reserves no insert alias for them. In TEMP the stream marks a following pointer as an insert (-2), so a ClipInfo
// written in TEMP marks its arrays with -1 itself and does not register them for reuse: TEMP is given back once the
// record is loaded.
void ContentWriter::MarkClipInfoFollowing(ZoneOutputOffset ptrWritten)
{
    m_stream->MarkFollowing(ptrWritten);
    if (m_clip_info_in_temp)
        WriteBE32(static_cast<uint8_t*>(ptrWritten.Offset()), 0, 0xFFFFFFFFu);
}

// Retail model, surface and world buffers may point anywhere inside an earlier
// buffer of the same kind. Register every written buffer as a byte range and
// alias any pointer that falls inside one; the loader validates kind and stride.
// Returns the written copy, or null when the buffer was written before.
void* ContentWriter::WriteSharedBuffer(uint8_t* data, size_t bytes, unsigned alignment, ZoneOutputOffset ptrWritten)
{
    if (!data || bytes == 0)
        return nullptr;
    auto* tagged = reinterpret_cast<SharedBufferByte*>(data);
    if (!m_stream->ReusableShouldWrite(tagged, ptrWritten))
        return nullptr;
    m_stream->Align(alignment);
    m_stream->ReusableAddOffset(tagged, bytes);
    m_stream->MarkFollowing(ptrWritten);
    return m_stream->Write<uint8_t>(data, bytes).Offset();
}

// Every array of a ClipInfo is either written here or, when an earlier ClipInfo wrote the same array, an alias to it.
// Retail submodel and pInfo records share the arrays of the clipmap's inline ClipInfo this way; the game loads a
// ClipInfo that is reached through a pointer, with any array written after it, in TEMP, so a copy written there would not
// outlive the load, and a pointer into an array the ClipInfo writes itself has no stored form. The check runs before
// anything of the record is written.
void ContentWriter::RejectTempClipInfoSelfReferences(const ClipInfo& info, const char* clipMapName) const
{
    const auto ownPlanes = info.planes && info.planeCount > 0 && !m_stream->ReusableIsWritten(info.planes);
    const auto ownSides = info.brushsides && info.numBrushSides > 0 && !m_stream->ReusableIsWritten(info.brushsides);
    const auto ownEdges = info.brushEdges && info.numBrushEdges > 0 && !m_stream->ReusableIsWritten(info.brushEdges);
    const auto reject = [clipMapName](const char* what)
    {
        throw WritingException(std::format("ClipMap \"{}\": a ClipInfo written in TEMP has {}", clipMapName ? clipMapName : "", what));
    };
    const auto inside = [](const void* pointer, const void* array, const size_t bytes)
    {
        const auto* p = static_cast<const uint8_t*>(pointer);
        const auto* a = static_cast<const uint8_t*>(array);
        return p && a && p >= a && p < a + bytes;
    };
    const auto planeBytes = ownPlanes && info.planeCount > 0 ? static_cast<size_t>(info.planeCount) * sizeof(ClipMapPlane) : 0u;
    const auto sideBytes = ownSides ? static_cast<size_t>(info.numBrushSides) * sizeof(ClipMapBrushSide) : 0u;
    const auto edgeBytes = ownEdges ? static_cast<size_t>(info.numBrushEdges) : 0u;
    for (size_t i = 0; info.brushsides && i < info.numBrushSides; ++i)
        if (inside(info.brushsides[i].plane, info.planes, planeBytes))
            reject("a brush side that refers to the ClipInfo's own planes");
    for (size_t i = 0; info.brushes && i < info.numBrushes; ++i)
    {
        if (inside(info.brushes[i].sides, info.brushsides, sideBytes))
            reject("a brush that refers to the ClipInfo's own brush sides");
        if (inside(info.brushes[i].edge, info.brushEdges, edgeBytes))
            reject("a brush that refers to the ClipInfo's own brush edges");
    }
}

void ContentWriter::WriteClipInfo(const ClipInfo& info, ZoneOutputOffset wireOff)
{
    // planes (ptr at wireOff+4)
    if (info.planes && info.planeCount > 0)
    {
        const auto count = static_cast<size_t>(info.planeCount);
        if (m_stream->ReusableShouldWrite(info.planes, wireOff.AtOffset(offsetof(ClipInfoWire, planes))))
        {
            m_stream->Align(4);
            if (!m_clip_info_in_temp)
                m_stream->ReusableAddOffset(info.planes, count);
            MarkClipInfoFollowing(wireOff.AtOffset(offsetof(ClipInfoWire, planes)));
            const auto pfill = m_stream->WriteWithFill(count * CLIPMAP_PLANE_WIRE_SIZE);
            auto* pd = static_cast<uint8_t*>(pfill.Offset().Offset());
            for (size_t i = 0; i < count; ++i)
                std::memcpy(pd + i * CLIPMAP_PLANE_WIRE_SIZE, StoredBytes(info.planes[i].source), CLIPMAP_PLANE_WIRE_SIZE);
        }
    }

    // materials (ptr at wireOff+0x0C, each 12 bytes with name string)
    if (info.materials && info.numMaterials > 0 && m_stream->ReusableShouldWrite(info.materials, wireOff.AtOffset(offsetof(ClipInfoWire, materials))))
    {
        m_stream->Align(4);
        if (!m_clip_info_in_temp)
            m_stream->ReusableAddOffset(info.materials);
        MarkClipInfoFollowing(wireOff.AtOffset(offsetof(ClipInfoWire, materials)));
        const auto mfill = m_stream->WriteWithFill(info.numMaterials * CLIPMAP_MATERIAL_WIRE_SIZE);
        auto* md = static_cast<uint8_t*>(mfill.Offset().Offset());
        for (size_t i = 0; i < info.numMaterials; ++i)
        {
            std::memcpy(md + i * CLIPMAP_MATERIAL_WIRE_SIZE, StoredBytes(info.materials[i].source), CLIPMAP_MATERIAL_WIRE_SIZE);
            WriteBE32(md + i * CLIPMAP_MATERIAL_WIRE_SIZE, offsetof(ClipMapMaterialWire, name), 0u);
        }
        for (size_t i = 0; i < info.numMaterials; ++i)
        {
            if (m_clip_info_in_temp)
            {
                if (!info.materials[i].name)
                    continue;
                m_stream->Align(1);
                m_stream->WriteNullTerminated(info.materials[i].name);
                MarkClipInfoFollowing(mfill.Offset().AtOffset(i * CLIPMAP_MATERIAL_WIRE_SIZE));
                continue;
            }
            varXString = &info.materials[i].name;
            varXStringWritten = mfill.Offset().AtOffset(i * CLIPMAP_MATERIAL_WIRE_SIZE);
            WriteXString(false);
        }
    }

    // brushsides (ptr at wireOff+0x14, each 8 bytes with per-side plane)
    if (info.brushsides && info.numBrushSides > 0 && m_stream->ReusableShouldWrite(info.brushsides, wireOff.AtOffset(offsetof(ClipInfoWire, brushsides))))
    {
        m_stream->Align(4);
        if (!m_clip_info_in_temp)
            m_stream->ReusableAddOffset(info.brushsides, CLIPMAP_BRUSH_SIDE_WIRE_SIZE, info.numBrushSides);
        MarkClipInfoFollowing(wireOff.AtOffset(offsetof(ClipInfoWire, brushsides)));
        const auto sfill = m_stream->WriteWithFill(info.numBrushSides * CLIPMAP_BRUSH_SIDE_WIRE_SIZE);
        auto* sd = static_cast<uint8_t*>(sfill.Offset().Offset());
        for (size_t i = 0; i < info.numBrushSides; ++i)
        {
            std::memcpy(sd + i * CLIPMAP_BRUSH_SIDE_WIRE_SIZE, StoredBytes(info.brushsides[i].source), CLIPMAP_BRUSH_SIDE_WIRE_SIZE);
            WriteBE32(sd + i * CLIPMAP_BRUSH_SIDE_WIRE_SIZE, offsetof(ClipMapBrushSideWire, plane), 0u);
        }
        for (size_t i = 0; i < info.numBrushSides; ++i)
        {
            if (info.brushsides[i].plane)
                WriteClipMapPlaneRef(info.brushsides[i].plane, sfill.Offset().AtOffset(i * CLIPMAP_BRUSH_SIDE_WIRE_SIZE));
        }
    }

    // brushEdges (ptr at wireOff+0x1C)
    if (info.brushEdges && info.numBrushEdges > 0 && m_stream->ReusableShouldWrite(info.brushEdges, wireOff.AtOffset(offsetof(ClipInfoWire, brushEdges))))
    {
        if (!m_clip_info_in_temp)
            m_stream->ReusableAddOffset(info.brushEdges, info.numBrushEdges);
        MarkClipInfoFollowing(wireOff.AtOffset(offsetof(ClipInfoWire, brushEdges)));
        m_stream->Write<uint8_t>(info.brushEdges, info.numBrushEdges);
    }

    // leafbrushNodes (ptr at wireOff+0x24, per-node leafBrushes at offset 8)
    if (info.leafbrushNodes && info.leafbrushNodesCount > 0
        && m_stream->ReusableShouldWrite(info.leafbrushNodes, wireOff.AtOffset(offsetof(ClipInfoWire, leafbrushNodes))))
    {
        m_stream->Align(4);
        if (!m_clip_info_in_temp)
            m_stream->ReusableAddOffset(info.leafbrushNodes);
        MarkClipInfoFollowing(wireOff.AtOffset(offsetof(ClipInfoWire, leafbrushNodes)));
        const auto nfill = m_stream->WriteWithFill(info.leafbrushNodesCount * CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE);
        auto* nd = static_cast<uint8_t*>(nfill.Offset().Offset());
        for (size_t i = 0; i < info.leafbrushNodesCount; ++i)
        {
            std::memcpy(nd + i * CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE, StoredBytes(info.leafbrushNodes[i].source), CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE);
            // Offset 8 holds the leaf brushes pointer of a leaf; a node with children keeps its split distance there.
            if (info.leafbrushNodes[i].leafBrushCount > 0)
                WriteBE32(
                    nd + i * CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE, offsetof(ClipMapLeafBrushNodeWire, data) + offsetof(ClipMapLeafBrushNodeLeafWire, brushes), 0u);
        }
        for (size_t i = 0; i < info.leafbrushNodesCount; ++i)
        {
            const auto& node = info.leafbrushNodes[i];
            if (node.leafBrushCount > 0 && node.leafBrushes)
            {
                m_stream->Align(2);
                if (!m_clip_info_in_temp)
                    m_stream->ReusableAddOffset(node.leafBrushes, static_cast<size_t>(node.leafBrushCount));
                MarkClipInfoFollowing(nfill.Offset().AtOffset(i * CLIPMAP_LEAF_BRUSH_NODE_WIRE_SIZE + 8));
                m_stream->Write<uint8_t>(reinterpret_cast<uint8_t*>(node.leafBrushes), static_cast<size_t>(node.leafBrushCount) * 2u);
            }
        }
    }

    // leafbrushes (ptr at wireOff+0x2C, host-endian uint16)
    if (info.leafbrushes && info.numLeafBrushes > 0)
    {
        // Retail leafbrushes alias the leaf-brush node children (raw big-endian block
        // memory); only an inline array was converted to host order by the loader.
        if (m_stream->ReusableShouldWrite(info.leafbrushes, wireOff.AtOffset(offsetof(ClipInfoWire, leafbrushes))))
        {
            m_stream->Align(2);
            MarkClipInfoFollowing(wireOff.AtOffset(offsetof(ClipInfoWire, leafbrushes)));
            const auto lbfill = m_stream->WriteWithFill(info.numLeafBrushes * 2u);
            auto* lbd = static_cast<uint8_t*>(lbfill.Offset().Offset());
            for (size_t i = 0; i < info.numLeafBrushes; ++i)
                WriteBE16(lbd, i * 2u, info.leafbrushes[i]);
        }
    }

    // brushes (ptr at wireOff+0x34, alignment 128, per-brush sides/edge)
    if (info.brushes && info.numBrushes > 0 && m_stream->ReusableShouldWrite(info.brushes, wireOff.AtOffset(offsetof(ClipInfoWire, brushes))))
    {
        m_stream->Align(CLIPMAP_BRUSH_ARRAY_ALIGNMENT);
        if (!m_clip_info_in_temp)
            m_stream->ReusableAddOffset(info.brushes);
        MarkClipInfoFollowing(wireOff.AtOffset(offsetof(ClipInfoWire, brushes)));
        const size_t brushArrayBytes = static_cast<size_t>(info.numBrushes) * CLIPMAP_BRUSH_WIRE_SIZE;
        const auto bfill = m_stream->WriteWithFill(brushArrayBytes);
        auto* bd = static_cast<uint8_t*>(bfill.Offset().Offset());
        for (size_t i = 0; i < info.numBrushes; ++i)
        {
            std::memcpy(bd + i * CLIPMAP_BRUSH_WIRE_SIZE, StoredBytes(info.brushes[i].source), CLIPMAP_BRUSH_WIRE_SIZE);
            WriteBE32(bd + i * CLIPMAP_BRUSH_WIRE_SIZE, offsetof(ClipMapBrushWire, sides), 0u);
            WriteBE32(bd + i * CLIPMAP_BRUSH_WIRE_SIZE, offsetof(ClipMapBrushWire, baseAdjacentSide), 0u);
        }
        for (size_t i = 0; i < info.numBrushes; ++i)
        {
            const auto& brush = info.brushes[i];
            // A brush's sides and edges are runs inside the brushsides/brushEdges
            // arrays; alias them so the game reads numSides sides and all edges.
            if (brush.sides && m_stream->ReusableShouldWrite(brush.sides, bfill.Offset().AtOffset(i * CLIPMAP_BRUSH_WIRE_SIZE + 4)))
            {
                m_stream->Align(4);
                MarkClipInfoFollowing(bfill.Offset().AtOffset(i * CLIPMAP_BRUSH_WIRE_SIZE + 4));
                const auto sidefill = m_stream->WriteWithFill(CLIPMAP_BRUSH_SIDE_WIRE_SIZE);
                auto* ssd = static_cast<uint8_t*>(sidefill.Offset().Offset());
                std::memcpy(ssd, StoredBytes(brush.sides->source), CLIPMAP_BRUSH_SIDE_WIRE_SIZE);
                WriteBE32(ssd, offsetof(ClipMapBrushSideWire, plane), 0u);
                if (brush.sides->plane)
                    WriteClipMapPlaneRef(brush.sides->plane, sidefill.Offset());
            }
            if (brush.edge && m_stream->ReusableShouldWrite(brush.edge, bfill.Offset().AtOffset(i * CLIPMAP_BRUSH_WIRE_SIZE + 8)))
            {
                MarkClipInfoFollowing(bfill.Offset().AtOffset(i * CLIPMAP_BRUSH_WIRE_SIZE + 8));
                m_stream->Write<uint8_t>(brush.edge, 1);
            }
        }
    }

    // brushBounds (ptr at wireOff+0x38, alignment 128)
    if (info.brushBounds && info.numBrushes > 0 && m_stream->ReusableShouldWrite(info.brushBounds, wireOff.AtOffset(offsetof(ClipInfoWire, brushBounds))))
    {
        m_stream->Align(CLIPMAP_BOUNDS_ARRAY_ALIGNMENT);
        if (!m_clip_info_in_temp)
            m_stream->ReusableAddOffset(info.brushBounds);
        MarkClipInfoFollowing(wireOff.AtOffset(offsetof(ClipInfoWire, brushBounds)));
        const size_t boundsBytes = static_cast<size_t>(info.numBrushes) * CLIPMAP_BOUNDS_STRIDE;
        const auto bbfill = m_stream->WriteWithFill(boundsBytes);
        auto* bbd = static_cast<uint8_t*>(bbfill.Offset().Offset());
        for (size_t i = 0; i < info.numBrushes; ++i)
            std::memcpy(bbd + i * CLIPMAP_BOUNDS_STRIDE, StoredBytes(info.brushBounds[i].source), CLIPMAP_BOUNDS_STRIDE);
    }

    // brushContents (ptr at wireOff+0x3C, host-endian int32)
    if (info.brushContents && info.numBrushes > 0 && m_stream->ReusableShouldWrite(info.brushContents, wireOff.AtOffset(offsetof(ClipInfoWire, brushContents))))
    {
        m_stream->Align(4);
        if (!m_clip_info_in_temp)
            m_stream->ReusableAddOffset(info.brushContents);
        MarkClipInfoFollowing(wireOff.AtOffset(offsetof(ClipInfoWire, brushContents)));
        const auto bcfill = m_stream->WriteWithFill(static_cast<size_t>(info.numBrushes) * 4u);
        auto* bcd = static_cast<uint8_t*>(bcfill.Offset().Offset());
        for (size_t i = 0; i < info.numBrushes; ++i)
            WriteBE32S(bcd, i * 4u, info.brushContents[i]);
    }
}

// A ClipInfo referenced by pointer lives in TEMP together with its arrays (TU24 0x821DAA10 and
// 0x821D9E70 push no other block). The writer must reserve the insert-block alias slot for the
// record (ReusableAddOffset does this in TEMP) because the loader's InsertPointerAliasLookup always
// consumes one; shared infos become aliases. Its arrays are marked as in MarkClipInfoFollowing.
void ContentWriter::WriteTempClipInfo(ClipInfo* info, ZoneOutputOffset ptrWritten, const char* clipMapName)
{
    if (!info)
        return;
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(info, ptrWritten))
    {
        RejectTempClipInfoSelfReferences(*info, clipMapName);
        m_stream->Align(4);
        m_stream->ReusableAddOffset(info);
        m_stream->MarkFollowing(ptrWritten);
        const auto cifill = m_stream->WriteWithFill(CLIPINFO_WIRE_SIZE);
        auto* cid = static_cast<uint8_t*>(cifill.Offset().Offset());
        std::memcpy(cid, StoredBytes(info->source), CLIPINFO_WIRE_SIZE);
        ZeroPtrs(cid,
                 {offsetof(ClipInfoWire, planes),
                  offsetof(ClipInfoWire, materials),
                  offsetof(ClipInfoWire, brushsides),
                  offsetof(ClipInfoWire, brushEdges),
                  offsetof(ClipInfoWire, leafbrushNodes),
                  offsetof(ClipInfoWire, leafbrushes),
                  offsetof(ClipInfoWire, brushes),
                  offsetof(ClipInfoWire, brushBounds),
                  offsetof(ClipInfoWire, brushContents)});
        m_clip_info_in_temp = true;
        WriteClipInfo(*info, cifill.Offset());
        m_clip_info_in_temp = false;
    }
    m_stream->PopBlock();
}

// Outside TEMP (AddonMapEnts) a ClipInfo record follows in the current block and a shared record
// becomes a pointer offset; there is no insert alias slot. Mirrors Loader_ClipMap::LoadClipInfoInBlock.
void ContentWriter::WriteBlockClipInfo(ClipInfo* info, ZoneOutputOffset ptrWritten)
{
    if (!info || !m_stream->ReusableShouldWrite(info, ptrWritten))
        return;
    m_stream->Align(4);
    m_stream->ReusableAddOffset(info);
    m_stream->MarkFollowing(ptrWritten);
    const auto cifill = m_stream->WriteWithFill(CLIPINFO_WIRE_SIZE);
    auto* cid = static_cast<uint8_t*>(cifill.Offset().Offset());
    std::memcpy(cid, StoredBytes(info->source), CLIPINFO_WIRE_SIZE);
    ZeroPtrs(cid,
             {offsetof(ClipInfoWire, planes),
              offsetof(ClipInfoWire, materials),
              offsetof(ClipInfoWire, brushsides),
              offsetof(ClipInfoWire, brushEdges),
              offsetof(ClipInfoWire, leafbrushNodes),
              offsetof(ClipInfoWire, leafbrushes),
              offsetof(ClipInfoWire, brushes),
              offsetof(ClipInfoWire, brushBounds),
              offsetof(ClipInfoWire, brushContents)});
    WriteClipInfo(*info, cifill.Offset());
}

void ContentWriter::WriteClipMapStageTrigger(const ClipMapTriggers& triggers, ZoneOutputOffset wireOff)
{
    if (triggers.models && triggers.count > 0
        && m_stream->ReusableShouldWrite(reinterpret_cast<IW5::TriggerModel*>(triggers.models), wireOff.AtOffset(offsetof(ClipMapTriggersWire, models))))
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(wireOff.AtOffset(offsetof(ClipMapTriggersWire, models)));
        const auto fill = m_stream->WriteWithFill(triggers.count * CLIPMAP_TRIGGER_MODEL_WIRE_SIZE);
        auto* td = static_cast<uint8_t*>(fill.Offset().Offset());
        for (size_t i = 0; i < triggers.count; ++i)
            std::memcpy(td + i * CLIPMAP_TRIGGER_MODEL_WIRE_SIZE, StoredBytes(triggers.models[i].source), CLIPMAP_TRIGGER_MODEL_WIRE_SIZE);
    }
    if (triggers.hulls && triggers.hullCount > 0
        && m_stream->ReusableShouldWrite(reinterpret_cast<IW5::TriggerHull*>(triggers.hulls), wireOff.AtOffset(offsetof(ClipMapTriggersWire, hulls))))
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(wireOff.AtOffset(offsetof(ClipMapTriggersWire, hulls)));
        const auto fill = m_stream->WriteWithFill(triggers.hullCount * CLIPMAP_TRIGGER_HULL_WIRE_SIZE);
        auto* td = static_cast<uint8_t*>(fill.Offset().Offset());
        for (size_t i = 0; i < triggers.hullCount; ++i)
            std::memcpy(td + i * CLIPMAP_TRIGGER_HULL_WIRE_SIZE, StoredBytes(triggers.hulls[i].source), CLIPMAP_TRIGGER_HULL_WIRE_SIZE);
    }
    if (triggers.slabs && triggers.slabCount > 0
        && m_stream->ReusableShouldWrite(reinterpret_cast<IW5::TriggerSlab*>(triggers.slabs), wireOff.AtOffset(offsetof(ClipMapTriggersWire, slabs))))
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(wireOff.AtOffset(offsetof(ClipMapTriggersWire, slabs)));
        const auto fill = m_stream->WriteWithFill(triggers.slabCount * CLIPMAP_TRIGGER_SLAB_WIRE_SIZE);
        auto* td = static_cast<uint8_t*>(fill.Offset().Offset());
        for (size_t i = 0; i < triggers.slabCount; ++i)
            std::memcpy(td + i * CLIPMAP_TRIGGER_SLAB_WIRE_SIZE, StoredBytes(triggers.slabs[i].source), CLIPMAP_TRIGGER_SLAB_WIRE_SIZE);
    }
}

void ContentWriter::WriteAsset_ClipMap(ClipMap* asset)
{
    const auto fill = m_stream->WriteWithFill(CLIPMAP_ROOT_WIRE_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memcpy(d, StoredBytes(asset->source), CLIPMAP_ROOT_WIRE_SIZE);

    ZeroPtrs(d,
             {
                 CLIPMAP_NAME_OFFSET,
                 CLIPMAP_INFO_OFFSET + offsetof(ClipInfoWire, planes),
                 CLIPMAP_INFO_OFFSET + offsetof(ClipInfoWire, materials),
                 CLIPMAP_INFO_OFFSET + offsetof(ClipInfoWire, brushsides),
                 CLIPMAP_INFO_OFFSET + offsetof(ClipInfoWire, brushEdges),
                 CLIPMAP_INFO_OFFSET + offsetof(ClipInfoWire, leafbrushNodes),
                 CLIPMAP_INFO_OFFSET + offsetof(ClipInfoWire, leafbrushes),
                 CLIPMAP_INFO_OFFSET + offsetof(ClipInfoWire, brushes),
                 CLIPMAP_INFO_OFFSET + offsetof(ClipInfoWire, brushBounds),
                 CLIPMAP_INFO_OFFSET + offsetof(ClipInfoWire, brushContents),
                 CLIPMAP_PINFO_OFFSET,
                 CLIPMAP_STATIC_MODEL_LIST_OFFSET,
                 CLIPMAP_NODES_OFFSET,
                 CLIPMAP_LEAFS_OFFSET,
                 CLIPMAP_VERTS_OFFSET,
                 CLIPMAP_TRI_INDICES_OFFSET,
                 CLIPMAP_TRI_EDGE_IS_WALKABLE_OFFSET,
                 CLIPMAP_BORDERS_OFFSET,
                 CLIPMAP_PARTITIONS_OFFSET,
                 CLIPMAP_AABB_TREES_OFFSET,
                 CLIPMAP_CMODELS_OFFSET,
                 CLIPMAP_MAP_ENTS_OFFSET,
                 CLIPMAP_STAGES_OFFSET,
                 CLIPMAP_STAGE_TRIGGER_OFFSET + offsetof(ClipMapTriggersWire, models),
                 CLIPMAP_STAGE_TRIGGER_OFFSET + offsetof(ClipMapTriggersWire, hulls),
                 CLIPMAP_STAGE_TRIGGER_OFFSET + offsetof(ClipMapTriggersWire, slabs),
                 CLIPMAP_SMODEL_NODES_OFFSET,
             });
    for (size_t list = 0; list < 2; ++list)
    {
        WriteBE32(d, CLIPMAP_DYN_ENT_DEF_LIST_OFFSET + list * 4, 0u);
        WriteBE32(d, CLIPMAP_DYN_ENT_POSE_LIST_OFFSET + list * 4, 0u);
        WriteBE32(d, CLIPMAP_DYN_ENT_CLIENT_LIST_OFFSET + list * 4, 0u);
        WriteBE32(d, CLIPMAP_DYN_ENT_COLL_LIST_OFFSET + list * 4, 0u);
    }

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);

    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    WriteClipInfo(asset->info, fill.Offset().AtOffset(CLIPMAP_INFO_OFFSET));

    if (asset->pInfo)
    {
        WriteTempClipInfo(asset->pInfo, fill.Offset().AtOffset(CLIPMAP_PINFO_OFFSET), asset->name);
    }

    if (asset->staticModelList && asset->numStaticModels > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(CLIPMAP_STATIC_MODEL_LIST_OFFSET));
        const size_t smBytes = static_cast<size_t>(asset->numStaticModels) * CLIPMAP_STATIC_MODEL_WIRE_SIZE;
        const auto smfill = m_stream->WriteWithFill(smBytes);
        auto* smd = static_cast<uint8_t*>(smfill.Offset().Offset());
        for (uint32_t i = 0; i < asset->numStaticModels; ++i)
        {
            std::memcpy(smd + i * CLIPMAP_STATIC_MODEL_WIRE_SIZE, StoredBytes(asset->staticModelList[i].source), CLIPMAP_STATIC_MODEL_WIRE_SIZE);
            WriteBE32(smd + i * CLIPMAP_STATIC_MODEL_WIRE_SIZE, offsetof(ClipMapStaticModelWire, xmodel), 0u);
        }
        for (uint32_t i = 0; i < asset->numStaticModels; ++i)
            WriteAssetPtr_XModel(asset->staticModelList[i].xmodel, smfill.Offset().AtOffset(i * CLIPMAP_STATIC_MODEL_WIRE_SIZE));
    }

    // Geometry: nodes (per-node plane follows the array)
    if (asset->nodes && asset->numNodes > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(CLIPMAP_NODES_OFFSET));
        const size_t nodeBytes = static_cast<size_t>(asset->numNodes) * CLIPMAP_NODE_WIRE_SIZE;
        const auto nfill = m_stream->WriteWithFill(nodeBytes);
        auto* nd = static_cast<uint8_t*>(nfill.Offset().Offset());
        for (uint32_t i = 0; i < asset->numNodes; ++i)
        {
            std::memcpy(nd + i * CLIPMAP_NODE_WIRE_SIZE, StoredBytes(asset->nodes[i].source), CLIPMAP_NODE_WIRE_SIZE);
            WriteBE32(nd + i * CLIPMAP_NODE_WIRE_SIZE, offsetof(ClipMapNodeWire, plane), 0u);
        }
        for (uint32_t i = 0; i < asset->numNodes; ++i)
        {
            if (asset->nodes[i].plane)
                WriteClipMapPlaneRef(asset->nodes[i].plane, nfill.Offset().AtOffset(i * CLIPMAP_NODE_WIRE_SIZE));
        }
    }

    // Leafs
    if (asset->leafs && asset->numLeafs > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(CLIPMAP_LEAFS_OFFSET));
        const size_t leafBytes = static_cast<size_t>(asset->numLeafs) * CLIPMAP_LEAF_WIRE_SIZE;
        const auto lfill = m_stream->WriteWithFill(leafBytes);
        auto* ld = static_cast<uint8_t*>(lfill.Offset().Offset());
        for (uint32_t i = 0; i < asset->numLeafs; ++i)
            std::memcpy(ld + i * CLIPMAP_LEAF_WIRE_SIZE, StoredBytes(asset->leafs[i].source), CLIPMAP_LEAF_WIRE_SIZE);
    }

    // Verts (host-endian floats → BE)
    if (asset->verts && asset->vertCount > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(CLIPMAP_VERTS_OFFSET));
        const auto vfill = m_stream->WriteWithFill(static_cast<size_t>(asset->vertCount) * 12u);
        auto* vd = static_cast<uint8_t*>(vfill.Offset().Offset());
        for (uint32_t i = 0; i < asset->vertCount; ++i)
            for (size_t j = 0; j < 3; ++j)
                WriteBEFloat(vd, static_cast<size_t>(i) * 12u + j * 4u, asset->verts[i][j]);
    }

    // triIndices (host-endian uint16 → BE)
    const size_t triCount3 = asset->triCount > 0 ? static_cast<size_t>(asset->triCount) * 3u : 0u;
    if (asset->triIndices && triCount3 > 0)
    {
        m_stream->Align(2);
        m_stream->MarkFollowing(fill.Offset().AtOffset(CLIPMAP_TRI_INDICES_OFFSET));
        const auto tfill = m_stream->WriteWithFill(triCount3 * 2u);
        auto* td = static_cast<uint8_t*>(tfill.Offset().Offset());
        for (size_t i = 0; i < triCount3; ++i)
            WriteBE16(td, i * 2u, asset->triIndices[i]);
    }

    // triEdgeIsWalkable (raw byte array)
    const size_t edgeBytes = asset->triCount > 0 ? ((static_cast<size_t>(asset->triCount) * 3u + 31u) / 32u) * 4u : 0u;
    if (asset->triEdgeIsWalkable && edgeBytes > 0)
    {
        m_stream->Align(1);
        m_stream->MarkFollowing(fill.Offset().AtOffset(CLIPMAP_TRI_EDGE_IS_WALKABLE_OFFSET));
        m_stream->Write<uint8_t>(asset->triEdgeIsWalkable, edgeBytes);
    }

    // Borders
    const size_t borderCount = asset->borderCount > 0 ? static_cast<size_t>(asset->borderCount) : 0u;
    if (asset->borders && borderCount > 0)
    {
        m_stream->Align(4);
        // One slot past the end too: a partition without borders may point at the end of the array.
        m_stream->ReusableAddOffset(asset->borders, CLIPMAP_COLLISION_BORDER_WIRE_SIZE, borderCount + 1u);
        m_stream->MarkFollowing(fill.Offset().AtOffset(CLIPMAP_BORDERS_OFFSET));
        const auto borfill = m_stream->WriteWithFill(borderCount * CLIPMAP_COLLISION_BORDER_WIRE_SIZE);
        auto* bord = static_cast<uint8_t*>(borfill.Offset().Offset());
        for (size_t i = 0; i < borderCount; ++i)
            std::memcpy(bord + i * CLIPMAP_COLLISION_BORDER_WIRE_SIZE, StoredBytes(asset->borders[i].source), CLIPMAP_COLLISION_BORDER_WIRE_SIZE);
    }

    // Partitions (each aliases its run of borders)
    const size_t partitionCount = asset->partitionCount > 0 ? static_cast<size_t>(asset->partitionCount) : 0u;
    if (asset->partitions && partitionCount > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(CLIPMAP_PARTITIONS_OFFSET));
        const auto parfill = m_stream->WriteWithFill(partitionCount * CLIPMAP_COLLISION_PARTITION_WIRE_SIZE);
        auto* pard = static_cast<uint8_t*>(parfill.Offset().Offset());
        for (size_t i = 0; i < partitionCount; ++i)
        {
            std::memcpy(pard + i * CLIPMAP_COLLISION_PARTITION_WIRE_SIZE, StoredBytes(asset->partitions[i].source), CLIPMAP_COLLISION_PARTITION_WIRE_SIZE);
            WriteBE32(pard + i * CLIPMAP_COLLISION_PARTITION_WIRE_SIZE, offsetof(ClipMapCollisionPartitionWire, borders), 0u);
        }
        for (size_t i = 0; i < partitionCount; ++i)
        {
            if (asset->partitions[i].borders
                && m_stream->ReusableShouldWrite(asset->partitions[i].borders, parfill.Offset().AtOffset(i * CLIPMAP_COLLISION_PARTITION_WIRE_SIZE + 8)))
            {
                m_stream->Align(4);
                m_stream->MarkFollowing(parfill.Offset().AtOffset(i * CLIPMAP_COLLISION_PARTITION_WIRE_SIZE + 8));
                m_stream->Write<uint8_t>(StoredBytes(asset->partitions[i].borders->source), CLIPMAP_COLLISION_BORDER_WIRE_SIZE);
            }
        }
    }

    // AABB Trees (alignment 16)
    const size_t aabbCount = asset->aabbTreeCount > 0 ? static_cast<size_t>(asset->aabbTreeCount) : 0u;
    if (asset->aabbTrees && aabbCount > 0)
    {
        m_stream->Align(16);
        m_stream->MarkFollowing(fill.Offset().AtOffset(CLIPMAP_AABB_TREES_OFFSET));
        const auto afill = m_stream->WriteWithFill(aabbCount * CLIPMAP_COLLISION_AABB_TREE_WIRE_SIZE);
        auto* ad = static_cast<uint8_t*>(afill.Offset().Offset());
        for (size_t i = 0; i < aabbCount; ++i)
            std::memcpy(ad + i * CLIPMAP_COLLISION_AABB_TREE_WIRE_SIZE, StoredBytes(asset->aabbTrees[i].source), CLIPMAP_COLLISION_AABB_TREE_WIRE_SIZE);
    }

    // cmodels (per-cmodel inline ClipInfo)
    if (asset->cmodels && asset->numSubModels > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(CLIPMAP_CMODELS_OFFSET));
        const auto cmfill = m_stream->WriteWithFill(static_cast<size_t>(asset->numSubModels) * CLIPMAP_MODEL_WIRE_SIZE);
        auto* cmd = static_cast<uint8_t*>(cmfill.Offset().Offset());
        for (uint32_t i = 0; i < asset->numSubModels; ++i)
        {
            std::memcpy(cmd + i * CLIPMAP_MODEL_WIRE_SIZE, StoredBytes(asset->cmodels[i].source), CLIPMAP_MODEL_WIRE_SIZE);
            WriteBE32(cmd + i * CLIPMAP_MODEL_WIRE_SIZE, offsetof(ClipMapModelWire, info), 0u);
        }
        for (uint32_t i = 0; i < asset->numSubModels; ++i)
        {
            if (asset->cmodels[i].info)
            {
                WriteTempClipInfo(asset->cmodels[i].info, cmfill.Offset().AtOffset(i * CLIPMAP_MODEL_WIRE_SIZE + 28), asset->name);
            }
        }
    }

    // smodelNodes
    if (asset->smodelNodes && asset->smodelNodeCount > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(CLIPMAP_SMODEL_NODES_OFFSET));
        const size_t snBytes = static_cast<size_t>(asset->smodelNodeCount) * CLIPMAP_SMODEL_AABB_NODE_WIRE_SIZE;
        const auto snfill = m_stream->WriteWithFill(snBytes);
        auto* snd = static_cast<uint8_t*>(snfill.Offset().Offset());
        for (uint16_t i = 0; i < asset->smodelNodeCount; ++i)
            std::memcpy(snd + i * CLIPMAP_SMODEL_AABB_NODE_WIRE_SIZE, StoredBytes(asset->smodelNodes[i].source), CLIPMAP_SMODEL_AABB_NODE_WIRE_SIZE);
    }

    // MapEnts (embedded asset)
    WriteAssetPtr_MapEnts(asset->mapEnts, fill.Offset().AtOffset(CLIPMAP_MAP_ENTS_OFFSET));

    // Stages (per-stage name string)
    if (asset->stages && asset->stageCount > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(CLIPMAP_STAGES_OFFSET));
        const auto stfill = m_stream->WriteWithFill(static_cast<size_t>(asset->stageCount) * CLIPMAP_STAGE_WIRE_SIZE);
        auto* stw = static_cast<uint8_t*>(stfill.Offset().Offset());
        for (uint8_t i = 0; i < asset->stageCount; ++i)
        {
            std::memcpy(stw + i * CLIPMAP_STAGE_WIRE_SIZE, StoredBytes(asset->stages[i].source), CLIPMAP_STAGE_WIRE_SIZE);
            WriteBE32(stw + i * CLIPMAP_STAGE_WIRE_SIZE, offsetof(ClipMapStageWire, name), 0u);
        }
        for (uint8_t i = 0; i < asset->stageCount; ++i)
        {
            if (asset->stages[i].name)
            {
                varXString = &asset->stages[i].name;
                varXStringWritten = stfill.Offset().AtOffset(i * CLIPMAP_STAGE_WIRE_SIZE);
                WriteXString(false);
            }
        }
    }

    WriteClipMapStageTrigger(asset->stageTrigger, fill.Offset().AtOffset(CLIPMAP_STAGE_TRIGGER_OFFSET));

    // Dynamic entities (per-element asset deps + hinge)
    for (size_t list = 0; list < 2; ++list)
    {
        const auto count = asset->dynEntCount[list];
        if (!asset->dynEntDefList[list] || count == 0)
            continue;
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(CLIPMAP_DYN_ENT_DEF_LIST_OFFSET + list * 4));
        const auto defill = m_stream->WriteWithFill(static_cast<size_t>(count) * CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE);
        auto* ded = static_cast<uint8_t*>(defill.Offset().Offset());
        for (uint16_t i = 0; i < count; ++i)
        {
            std::memcpy(ded + i * CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE, StoredBytes(asset->dynEntDefList[list][i].source), CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE);
            WriteBE32(ded + i * CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE, offsetof(ClipMapDynEntityDefWire, xModel), 0u);
            WriteBE32(ded + i * CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE, offsetof(ClipMapDynEntityDefWire, destroyFx), 0u);
            WriteBE32(ded + i * CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE, offsetof(ClipMapDynEntityDefWire, physPreset), 0u);
            WriteBE32(ded + i * CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE, offsetof(ClipMapDynEntityDefWire, hinge), 0u);
        }
        for (uint16_t i = 0; i < count; ++i)
        {
            const auto& def = asset->dynEntDefList[list][i];
            WriteAssetPtr_XModel(def.xModel, defill.Offset().AtOffset(static_cast<size_t>(i) * CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE + 0x20));
            WriteAssetPtr_FxEffectDef(def.destroyFx, defill.Offset().AtOffset(static_cast<size_t>(i) * CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE + 0x28));
            WriteAssetPtr_PhysPreset(def.physPreset, defill.Offset().AtOffset(static_cast<size_t>(i) * CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE + 0x2C));
            if (def.hinge)
            {
                m_stream->Align(4);
                m_stream->MarkFollowing(defill.Offset().AtOffset(static_cast<size_t>(i) * CLIPMAP_DYN_ENTITY_DEF_WIRE_SIZE + 0x34));
                const auto hfill = m_stream->WriteWithFill(0x2Cu);
                auto* hd = static_cast<uint8_t*>(hfill.Offset().Offset());
                for (size_t j = 0; j < 3; ++j)
                {
                    WriteBEFloat(hd, j * 4, def.hinge->axisOrigin[j]);
                    WriteBEFloat(hd, 12 + j * 4, def.hinge->axisDir[j]);
                }
                hd[24] = def.hinge->isLimited ? 1u : 0u;
                hd[25] = 0u;
                hd[26] = 0u;
                hd[27] = 0u;
                WriteBEFloat(hd, 28, def.hinge->angleMin);
                WriteBEFloat(hd, 32, def.hinge->angleMax);
                WriteBEFloat(hd, 36, def.hinge->momentOfInertia);
                WriteBEFloat(hd, 40, def.hinge->friction);
            }
        }
    }

    // Runtime arrays (zero-filled, one push/pop per array)
    auto writeRuntimeBlock = [&](size_t rootOffset, uint16_t count, size_t stride)
    {
        if (count == 0)
            return;
        m_stream->PushBlock(XFILE_BLOCK_RUNTIME);
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(rootOffset));
        // RUNTIME blocks carry no file bytes; only the block position advances.
        m_stream->IncBlockPos(static_cast<size_t>(count) * stride);
        m_stream->PopBlock();
    };
    writeRuntimeBlock(CLIPMAP_DYN_ENT_POSE_LIST_OFFSET, asset->dynEntCount[0], CLIPMAP_DYN_ENTITY_POSE_WIRE_SIZE);
    writeRuntimeBlock(CLIPMAP_DYN_ENT_POSE_LIST_OFFSET + 4, asset->dynEntCount[1], CLIPMAP_DYN_ENTITY_POSE_WIRE_SIZE);
    writeRuntimeBlock(CLIPMAP_DYN_ENT_CLIENT_LIST_OFFSET, asset->dynEntCount[0], CLIPMAP_DYN_ENTITY_CLIENT_WIRE_SIZE);
    writeRuntimeBlock(CLIPMAP_DYN_ENT_CLIENT_LIST_OFFSET + 4, asset->dynEntCount[1], CLIPMAP_DYN_ENTITY_CLIENT_WIRE_SIZE);
    writeRuntimeBlock(CLIPMAP_DYN_ENT_COLL_LIST_OFFSET, asset->dynEntCount[0], CLIPMAP_DYN_ENTITY_COLL_WIRE_SIZE);
    writeRuntimeBlock(CLIPMAP_DYN_ENT_COLL_LIST_OFFSET + 4, asset->dynEntCount[1], CLIPMAP_DYN_ENTITY_COLL_WIRE_SIZE);

    m_stream->PopBlock();
}
