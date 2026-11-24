#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;

void ContentWriter::WriteAssetPtr_XModel(XModel* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<XModel*>(ResolveZoneAsset(ptr, ASSET_TYPE_XMODEL, ptr->name));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_XModel(ptr);
    }
    m_stream->PopBlock();
}

// ============================================================
// XModel — large wire with many arrays
// ============================================================

void ContentWriter::WriteAsset_XModel(XModel* asset)
{
    const AssetZoneScope zoneScope(*this, asset);
    const auto fill = m_stream->WriteWithFill(xmodel_record::RECORD_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    // Every pointer word is written as zero and filled in below. XModelLodInfo::surfs (+0x24 of each 40-byte LOD
    // record) is a runtime pointer: the game's XModel loader follows only modelSurfs (+0x08), and stock zones store zero
    // there.
    xmodel_record::WriteValues(*asset, d);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    const size_t nonRoots = asset->boneCount > asset->rootBoneCount ? asset->boneCount - asset->rootBoneCount : 0u;
    constexpr size_t strides[] = {2u, 1u, 8u, 12u, 1u, 32u};
    constexpr unsigned aligns[] = {2u, 1u, 2u, 4u, 1u, 4u};
    const size_t counts[] = {asset->boneCount, nonRoots, nonRoots, nonRoots, asset->boneCount, asset->boneCount};
    for (unsigned i = 0; i < 6; ++i)
    {
        if (!asset->boneData[i] || counts[i] == 0)
            continue;
        auto* written = WriteSharedBuffer(asset->boneData[i], counts[i] * strides[i], aligns[i], fill.Offset().AtOffset(0x24u + i * 4u));
        // The first buffer holds the bone names.
        if (i == 0)
            WriteZoneScriptStrings(written, counts[i]);
    }

    if (asset->materials && asset->surfaceCount > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x3Cu));
        const auto mfill = m_stream->WriteWithFill(4u * asset->surfaceCount);
        std::memset(mfill.Offset().Offset(), 0, 4u * asset->surfaceCount);
        for (uint8_t i = 0; i < asset->surfaceCount; ++i)
            WriteAssetPtr_Material(asset->materials[i], mfill.Offset().AtOffset(i * 4));
    }

    for (int l = 0; l < 4; ++l)
        WriteAssetPtr_XModelSurfs(asset->lodInfo[l].modelSurfs, fill.Offset().AtOffset(0x48u + l * 40u));

    if (asset->collisionSurfaces && asset->collisionCount > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0xE4u));
        m_stream->Write<uint8_t>(asset->collisionSurfaces, asset->collisionCount * 36u);
    }
    if (asset->boneInfo && asset->boneCount > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0xF0u));
        m_stream->Write<uint8_t>(asset->boneInfo, asset->boneCount * 28u);
    }
    if (asset->surfaceInfo && asset->surfaceCount > 0)
    {
        m_stream->Align(2);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x110u));
        m_stream->Write<uint8_t>(asset->surfaceInfo, asset->surfaceCount * 2u);
    }
    WriteAssetPtr_PhysPreset(asset->physPreset, fill.Offset().AtOffset(0x118u));
    WriteAssetPtr_PhysCollmap(asset->physCollmap, fill.Offset().AtOffset(0x11Cu));
    m_stream->PopBlock();

    // The model link callback (TU24 0x821F46A0) runs once the model is loaded and takes four bytes per surface, also
    // for a model without surfaces.
    CallbackAlloc(4u * asset->surfaceCount, 4u);
}
