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

// ============================================================
// FxWorld — name + source[116] + glass definitions + buffers
// ============================================================

void ContentWriter::WriteAsset_FxWorld(FxWorld* asset)
{
    constexpr size_t FXWORLD_ROOT = sizeof(FxWorldRecord);
    constexpr size_t GLASS_SYS = offsetof(FxWorldRecord, glassSys);
    // Runs of buffer pointers in the glass system: nine run-time buffers, then three initial ones.
    constexpr size_t RUNTIME_BUFFERS = GLASS_SYS + offsetof(FxGlassSystemRecord, piecePlaces);
    constexpr size_t INITIAL_BUFFERS = GLASS_SYS + offsetof(FxGlassSystemRecord, lightingHandles);
    constexpr size_t GLASS_DEFS = GLASS_SYS + offsetof(FxGlassSystemRecord, defs);
    const auto fill = m_stream->WriteWithFill(FXWORLD_ROOT);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memcpy(d, StoredBytes(asset->source), FXWORLD_ROOT);
    ZeroPtrs(d, {offsetof(FxWorldRecord, name), GLASS_DEFS});
    for (size_t i = 0; i < 9; ++i)
        WriteBE32(d, RUNTIME_BUFFERS + i * sizeof(StoredPointer), 0u);
    for (size_t i = 0; i < 3; ++i)
        WriteBE32(d, INITIAL_BUFFERS + i * sizeof(StoredPointer), 0u);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    if (asset->definitions && asset->definitionCount > 0)
    {
        constexpr size_t GLASSDEF_WIRE = sizeof(FxGlassDefRecord);
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(GLASS_DEFS));
        // Loader order: all definition roots, then per definition physics, material, shattered.
        const auto gfill = m_stream->WriteWithFill(static_cast<size_t>(asset->definitionCount) * GLASSDEF_WIRE);
        auto* gd = static_cast<uint8_t*>(gfill.Offset().Offset());
        for (uint32_t i = 0; i < asset->definitionCount; ++i)
        {
            std::memcpy(gd + i * GLASSDEF_WIRE, StoredBytes(asset->definitions[i].source), GLASSDEF_WIRE);
            ZeroPtrs(gd + i * GLASSDEF_WIRE,
                     {offsetof(FxGlassDefRecord, material), offsetof(FxGlassDefRecord, materialShattered), offsetof(FxGlassDefRecord, physPreset)});
        }
        for (uint32_t i = 0; i < asset->definitionCount; ++i)
        {
            const auto def = gfill.Offset().AtOffset(i * GLASSDEF_WIRE);
            WriteAssetPtr_PhysPreset(asset->definitions[i].physics, def.AtOffset(offsetof(FxGlassDefRecord, physPreset)));
            WriteAssetPtr_Material(asset->definitions[i].material, def.AtOffset(offsetof(FxGlassDefRecord, material)));
            WriteAssetPtr_Material(asset->definitions[i].shatteredMaterial, def.AtOffset(offsetof(FxGlassDefRecord, materialShattered)));
        }
    }

    for (int b = 0; b < 9; ++b)
    {
        m_stream->PushBlock(XFILE_BLOCK_RUNTIME);
        if (asset->runtime[b].data && asset->runtime[b].size > 0)
        {
            const unsigned align = (b == 6 || b == 8) ? 16u : 4u;
            m_stream->Align(align);
            m_stream->MarkFollowing(fill.Offset().AtOffset(RUNTIME_BUFFERS + b * sizeof(StoredPointer)));
            m_stream->Write<uint8_t>(asset->runtime[b].data, asset->runtime[b].size);
        }
        m_stream->PopBlock();
    }
    for (int b = 0; b < 3; ++b)
    {
        if (asset->initial[b].data && asset->initial[b].size > 0)
        {
            const unsigned align = (b == 0) ? 2u : 4u;
            m_stream->Align(align);
            m_stream->MarkFollowing(fill.Offset().AtOffset(INITIAL_BUFFERS + b * sizeof(StoredPointer)));
            m_stream->Write<uint8_t>(asset->initial[b].data, asset->initial[b].size);
        }
    }
    m_stream->PopBlock();
}
