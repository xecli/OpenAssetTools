#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

// ============================================================
// Remaining complex types — throw until implemented
// ============================================================

void ContentWriter::WriteAsset_GfxWorld(GfxWorld* asset)
{
    constexpr size_t GFXWORLD_ROOT = sizeof(GfxWorldRecord);
    const auto fill = m_stream->WriteWithFill(GFXWORLD_ROOT);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memcpy(d, &asset->record, GFXWORLD_ROOT);

    ZeroPtrs(d, {0x00, 0x04, 0x18, 0x38, 0x3C, 0x40, 0x44, 0x48, 0x4C});
    ZeroPtrs(d, {0x54, 0x58, 0x5C, 0x64, 0x68, 0x70, 0x74, 0x78, 0x7C, 0x80, 0x88, 0xB0, 0xD8});
    ZeroPtrs(d, {0x118, 0x120, 0x128, 0x130, 0x138, 0x15C, 0x164, 0x168, 0x200});
    for (size_t i = 0; i < 8u; ++i)
        WriteBE32(d, 0x204 + i * 4, 0u);
    ZeroPtrs(d, {0x224, 0x228});
    for (size_t i = 0; i < 6u; ++i)
        WriteBE32(d, 0x25C + i * 4, 0u);
    ZeroPtrs(d, {0x274, 0x278, 0x27C, 0x280, 0x284, 0x288, 0x28C});
    constexpr unsigned dynPtrOff[8] = {0x10, 0x14, 0x18, 0x24, 0x1C, 0x28, 0x20, 0x2C};
    for (size_t i = 0; i < 8u; ++i)
        WriteBE32(d, 0x294 + dynPtrOff[i], 0u);
    WriteBE32(d, 0x2CC, 0u);

    auto writeBuffer = [&](const GfxWorldBuffer& buf, ZoneOutputOffset ptrWritten, unsigned alignment)
    {
        if (buf.data && buf.bytes > 0)
        {
            m_stream->Align(alignment);
            m_stream->MarkFollowing(ptrWritten);
            m_stream->Write<uint8_t>(buf.data, buf.bytes);
        }
    };
    auto writeRuntimeBuffer = [&](const GfxWorldBuffer& buf, ZoneOutputOffset ptrWritten, unsigned alignment)
    {
        m_stream->PushBlock(XFILE_BLOCK_RUNTIME);
        writeBuffer(buf, ptrWritten, alignment);
        m_stream->PopBlock();
    };

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);

    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);
    varXString = &asset->baseName;
    varXStringWritten = fill.Offset().AtOffset(4);
    WriteXString(false);

    // ---- Geometry ----
    if (asset->skies.data && asset->skies.count > 0)
    {
        const auto skyCount = asset->skies.count;
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x18));
        const auto skiesFill = m_stream->WriteWithFill(skyCount * 16u);
        auto* sd = static_cast<uint8_t*>(skiesFill.Offset().Offset());
        for (uint32_t i = 0; i < skyCount; ++i)
        {
            std::memcpy(sd + i * 16u, &asset->skies.data[i].record, 16u);
            ZeroPtrs(sd + i * 16u, {4, 8});
        }
        for (uint32_t i = 0; i < skyCount; ++i)
        {
            writeBuffer(asset->skies.data[i].surfaceIndices, skiesFill.Offset().AtOffset(i * 16u + 4), 4);
            WriteAssetPtr_Image(asset->skies.data[i].image, skiesFill.Offset().AtOffset(i * 16u + 8));
        }
    }

    // World planes are shared with the clipmap (ClipInfo planes, node and brush-side
    // planes alias into them), so register them as ClipMapPlane elements.
    if (asset->planes.data && asset->planes.bytes > 0)
    {
        auto* planes = reinterpret_cast<ClipMapPlane*>(asset->planes.data);
        if (m_stream->ReusableShouldWrite(planes, fill.Offset().AtOffset(0x38)))
        {
            m_stream->Align(4);
            m_stream->ReusableAddOffset(planes, asset->planes.bytes / CLIPMAP_PLANE_WIRE_SIZE);
            m_stream->MarkFollowing(fill.Offset().AtOffset(0x38));
            m_stream->Write<uint8_t>(asset->planes.data, asset->planes.bytes);
        }
    }
    writeBuffer(asset->nodes, fill.Offset().AtOffset(0x3C), 2);
    writeRuntimeBuffer(asset->runtimeSceneBits, fill.Offset().AtOffset(0x40), 4);
    writeBuffer(asset->cellTreeCounts, fill.Offset().AtOffset(0x44), 4);

    if (asset->cellTrees.data && asset->cellTrees.count > 0)
    {
        const auto cellCount = asset->cellTrees.count;
        m_stream->Align(128);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x48));
        const auto ctFill = m_stream->WriteWithFill(cellCount * 4u);
        auto* ctd = static_cast<uint8_t*>(ctFill.Offset().Offset());
        for (uint32_t i = 0; i < cellCount; ++i)
        {
            std::memcpy(ctd + i * 4u, &asset->cellTrees.data[i].record, 4u);
            WriteBE32(ctd, i * 4u, 0u);
        }
        for (uint32_t i = 0; i < cellCount; ++i)
        {
            auto& ct = asset->cellTrees.data[i];
            if (!ct.trees.data || ct.trees.count == 0)
                continue;
            m_stream->Align(4);
            m_stream->MarkFollowing(ctFill.Offset().AtOffset(i * 4u));
            const auto treeCount = ct.trees.count;
            const auto treesFill = m_stream->WriteWithFill(treeCount * 40u);
            auto* td = static_cast<uint8_t*>(treesFill.Offset().Offset());
            for (uint32_t j = 0; j < treeCount; ++j)
            {
                std::memcpy(td + j * 40u, &ct.trees.data[j].record, 40u);
                WriteBE32(td, j * 40u + 0x20, 0u);
            }
            for (uint32_t j = 0; j < treeCount; ++j)
            {
                auto& tree = ct.trees.data[j];
                if (tree.modelIndices.data && tree.modelIndices.bytes > 0)
                {
                    WriteSharedBuffer(tree.modelIndices.data, tree.modelIndices.bytes, 2u, treesFill.Offset().AtOffset(j * 40u + 0x20));
                }
            }
        }
    }

    if (asset->cells.data && asset->cells.count > 0)
    {
        const auto cellCount = asset->cells.count;
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x4C));
        const auto cellsFill = m_stream->WriteWithFill(cellCount * 48u);
        auto* cd = static_cast<uint8_t*>(cellsFill.Offset().Offset());
        for (uint32_t i = 0; i < cellCount; ++i)
        {
            std::memcpy(cd + i * 48u, &asset->cells.data[i].record, 48u);
            ZeroPtrs(cd + i * 48u, {0x1C, 0x24, 0x2C});
        }
        for (uint32_t i = 0; i < cellCount; ++i)
        {
            auto& cell = asset->cells.data[i];
            if (cell.portals.data && cell.portals.count > 0)
            {
                const auto portalCount = cell.portals.count;
                m_stream->Align(4);
                m_stream->MarkFollowing(cellsFill.Offset().AtOffset(i * 48u + 0x1C));
                const auto portalsFill = m_stream->WriteWithFill(portalCount * 60u);
                auto* pd = static_cast<uint8_t*>(portalsFill.Offset().Offset());
                for (uint32_t j = 0; j < portalCount; ++j)
                {
                    std::memcpy(pd + j * 60u, &cell.portals.data[j].record, 60u);
                    WriteBE32(pd, j * 60u + 0x1C, 0u);
                }
                for (uint32_t j = 0; j < portalCount; ++j)
                    writeBuffer(cell.portals.data[j].vertices, portalsFill.Offset().AtOffset(j * 60u + 0x1C), 4);
            }
            for (size_t j = 0; j < 2u; ++j)
                writeBuffer(cell.probeIndices[j], cellsFill.Offset().AtOffset(i * 48u + 0x24 + j * 8u), 1);
        }
    }

    // ---- Draw ----
    auto& draw = asset->draw;
    if (draw.reflectionImages.data && draw.reflectionImages.count > 0)
    {
        const auto refCount = draw.reflectionImages.count;
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x54));
        const auto refFill = m_stream->WriteWithFill(refCount * 4u);
        auto* rd = static_cast<uint8_t*>(refFill.Offset().Offset());
        for (uint32_t i = 0; i < refCount; ++i)
        {
            std::memcpy(rd + i * 4u, &draw.reflectionImages.data[i].record, 4u);
            WriteBE32(rd, i * 4u, 0u);
        }
        for (uint32_t i = 0; i < refCount; ++i)
            WriteAssetPtr_Image(draw.reflectionImages.data[i].image, refFill.Offset().AtOffset(i * 4u));
    }
    writeBuffer(draw.reflectionOrigins, fill.Offset().AtOffset(0x58), 4);
    writeRuntimeBuffer(draw.runtimeTextures[0], fill.Offset().AtOffset(0x5C), 4);
    writeBuffer(draw.probeReferenceOrigins, fill.Offset().AtOffset(0x64), 4);
    writeBuffer(draw.probeReferences, fill.Offset().AtOffset(0x68), 1);

    if (draw.lightmaps.data && draw.lightmaps.count > 0)
    {
        const auto lmCount = draw.lightmaps.count;
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x70));
        const auto lmFill = m_stream->WriteWithFill(lmCount * 8u);
        auto* ld = static_cast<uint8_t*>(lmFill.Offset().Offset());
        for (uint32_t i = 0; i < lmCount; ++i)
        {
            std::memcpy(ld + i * 8u, &draw.lightmaps.data[i].record, 8u);
            ZeroPtrs(ld + i * 8u, {0, 4});
        }
        for (uint32_t i = 0; i < lmCount; ++i)
            for (size_t j = 0; j < 2u; ++j)
                WriteAssetPtr_Image(draw.lightmaps.data[i].images[j], lmFill.Offset().AtOffset(i * 8u + j * 4u));
    }
    for (size_t i = 0; i < 2u; ++i)
        writeRuntimeBuffer(draw.runtimeTextures[i + 1], fill.Offset().AtOffset(0x74 + i * 4), 4);
    for (size_t i = 0; i < 2u; ++i)
        WriteAssetPtr_Image(draw.additionalImages[i], fill.Offset().AtOffset(0x7C + i * 4));
    writeBuffer(draw.vertices, fill.Offset().AtOffset(0x88), 4);
    writeBuffer(draw.vertexLayers, fill.Offset().AtOffset(0xB0), 1);
    writeBuffer(draw.indices, fill.Offset().AtOffset(0xD8), 2);

    // ---- Lighting ----
    auto& grid = asset->lightGrid;
    writeBuffer(grid.rowStarts, fill.Offset().AtOffset(0x118), 2);
    writeBuffer(grid.rawRows, fill.Offset().AtOffset(0x120), 1);
    writeBuffer(grid.entries, fill.Offset().AtOffset(0x128), 4);
    writeBuffer(grid.colors, fill.Offset().AtOffset(0x130), 4);
    writeBuffer(asset->brushModels, fill.Offset().AtOffset(0x138), 4);

    if (asset->materialMemory.data && asset->materialMemory.count > 0)
    {
        const auto mmCount = asset->materialMemory.count;
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x15C));
        const auto mmFill = m_stream->WriteWithFill(mmCount * 8u);
        auto* md = static_cast<uint8_t*>(mmFill.Offset().Offset());
        for (uint32_t i = 0; i < mmCount; ++i)
        {
            std::memcpy(md + i * 8u, &asset->materialMemory.data[i].record, 8u);
            WriteBE32(md, i * 8u, 0u);
        }
        for (uint32_t i = 0; i < mmCount; ++i)
            WriteAssetPtr_Material(asset->materialMemory.data[i].material, mmFill.Offset().AtOffset(i * 8u));
    }
    for (size_t i = 0; i < 2u; ++i)
        WriteAssetPtr_Material(asset->sunMaterials[i], fill.Offset().AtOffset(0x164 + i * 4));
    WriteAssetPtr_Image(asset->outdoorImage, fill.Offset().AtOffset(0x200));

    for (size_t i = 0; i < 8u; ++i)
        writeRuntimeBuffer(asset->runtimeLighting[i], fill.Offset().AtOffset(0x204 + i * 4), i == 7u ? 1u : 4u);

    if (asset->shadows.data && asset->shadows.count > 0)
    {
        const auto shadowCount = asset->shadows.count;
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x224));
        const auto shadowsFill = m_stream->WriteWithFill(shadowCount * 12u);
        auto* shd = static_cast<uint8_t*>(shadowsFill.Offset().Offset());
        for (uint32_t i = 0; i < shadowCount; ++i)
        {
            std::memcpy(shd + i * 12u, &asset->shadows.data[i].record, 12u);
            ZeroPtrs(shd + i * 12u, {4, 8});
        }
        for (uint32_t i = 0; i < shadowCount; ++i)
            for (size_t j = 0; j < 2u; ++j)
                writeBuffer(asset->shadows.data[i].indices[j], shadowsFill.Offset().AtOffset(i * 12u + 4 + j * 4u), 2);
    }

    if (asset->lightRegions.data && asset->lightRegions.count > 0)
    {
        const auto regionCount = asset->lightRegions.count;
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x228));
        const auto regionsFill = m_stream->WriteWithFill(regionCount * 8u);
        auto* rrd = static_cast<uint8_t*>(regionsFill.Offset().Offset());
        for (uint32_t i = 0; i < regionCount; ++i)
        {
            std::memcpy(rrd + i * 8u, &asset->lightRegions.data[i].record, 8u);
            WriteBE32(rrd, i * 8u + 4, 0u);
        }
        for (uint32_t i = 0; i < regionCount; ++i)
        {
            auto& region = asset->lightRegions.data[i];
            if (!region.hulls.data || region.hulls.count == 0)
                continue;
            const auto hullCount = region.hulls.count;
            m_stream->Align(4);
            m_stream->MarkFollowing(regionsFill.Offset().AtOffset(i * 8u + 4));
            const auto hullsFill = m_stream->WriteWithFill(hullCount * 80u);
            auto* hd = static_cast<uint8_t*>(hullsFill.Offset().Offset());
            for (uint32_t j = 0; j < hullCount; ++j)
            {
                std::memcpy(hd + j * 80u, &region.hulls.data[j].record, 80u);
                WriteBE32(hd, j * 80u + 0x4C, 0u);
            }
            for (uint32_t j = 0; j < hullCount; ++j)
                writeBuffer(region.hulls.data[j].axes, hullsFill.Offset().AtOffset(j * 80u + 0x4C), 4);
        }
    }

    // ---- Visibility ----
    auto& stat = asset->staticVisibility;
    for (size_t i = 0; i < 6u; ++i)
        writeRuntimeBuffer(stat.runtimeVisibility[i], fill.Offset().AtOffset(0x25C + i * 4), 1);
    writeBuffer(stat.sortedSurfaceIndices, fill.Offset().AtOffset(0x274), 2);
    writeBuffer(stat.modelInstances, fill.Offset().AtOffset(0x278), 4);

    if (stat.surfaces.data && stat.surfaces.count > 0)
    {
        const auto surfCount = stat.surfaces.count;
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x27C));
        const auto surfFill = m_stream->WriteWithFill(surfCount * 24u);
        auto* sfd = static_cast<uint8_t*>(surfFill.Offset().Offset());
        for (uint32_t i = 0; i < surfCount; ++i)
        {
            std::memcpy(sfd + i * 24u, &stat.surfaces.data[i].record, 24u);
            WriteBE32(sfd, i * 24u + 0x10, 0u);
        }
        for (uint32_t i = 0; i < surfCount; ++i)
            WriteAssetPtr_Material(stat.surfaces.data[i].material, surfFill.Offset().AtOffset(i * 24u + 0x10));
    }
    writeBuffer(stat.surfaceBounds, fill.Offset().AtOffset(0x280), 4);

    if (stat.models.data && stat.models.count > 0)
    {
        const auto modelCount = stat.models.count;
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x284));
        const auto modelsFill = m_stream->WriteWithFill(modelCount * 44u);
        auto* mdd = static_cast<uint8_t*>(modelsFill.Offset().Offset());
        for (uint32_t i = 0; i < modelCount; ++i)
        {
            std::memcpy(mdd + i * 44u, &stat.models.data[i].record, 44u);
            WriteBE32(mdd, i * 44u + 0x1C, 0u);
        }
        for (uint32_t i = 0; i < modelCount; ++i)
            WriteAssetPtr_XModel(stat.models.data[i].model, modelsFill.Offset().AtOffset(i * 44u + 0x1C));
    }
    writeRuntimeBuffer(stat.runtimeSurfaceMaterials, fill.Offset().AtOffset(0x288), 8);
    writeRuntimeBuffer(stat.runtimeSurfaceBits, fill.Offset().AtOffset(0x28C), 128);

    auto& dyn = asset->dynamicVisibility;
    constexpr unsigned dynRootOff[8] = {0x2A4, 0x2A8, 0x2AC, 0x2B8, 0x2B0, 0x2BC, 0x2B4, 0x2C0};
    constexpr unsigned dynAlign[8] = {4, 4, 16, 16, 16, 16, 16, 16};
    for (size_t i = 0; i < 8u; ++i)
        writeRuntimeBuffer(dyn.runtime[i], fill.Offset().AtOffset(dynRootOff[i]), dynAlign[i]);

    writeBuffer(asset->heroLights, fill.Offset().AtOffset(0x2CC), 4);

    m_stream->PopBlock();
}
