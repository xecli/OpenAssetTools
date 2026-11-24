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
// GlassWorld — name + GlassData pointer + source[8]
// ============================================================

void ContentWriter::WriteAsset_GlassWorld(GlassWorld* asset)
{
    constexpr size_t GLASSWORLD_WIRE = sizeof(GlassWorldRecord);
    const auto fill = m_stream->WriteWithFill(GLASSWORLD_WIRE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memcpy(d, StoredBytes(asset->source), GLASSWORLD_WIRE);
    ZeroPtrs(d, {offsetof(GlassWorldRecord, name), offsetof(GlassWorldRecord, g_glassData)});

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    if (asset->g_glassData)
    {
        constexpr size_t GLASSDATA_WIRE = sizeof(GlassDataRecord);
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(offsetof(GlassWorldRecord, g_glassData)));
        const auto gfill = m_stream->WriteWithFill(GLASSDATA_WIRE);
        auto* gd = static_cast<uint8_t*>(gfill.Offset().Offset());
        std::memcpy(gd, StoredBytes(asset->g_glassData->source), GLASSDATA_WIRE);
        ZeroPtrs(gd, {offsetof(GlassDataRecord, glassPieces), offsetof(GlassDataRecord, glassNames)});

        // An array may be present with no elements: its pointer still follows.
        if (asset->g_glassData->glassPieces)
        {
            m_stream->Align(4);
            m_stream->MarkFollowing(gfill.Offset().AtOffset(offsetof(GlassDataRecord, glassPieces)));
        }
        if (asset->g_glassData->glassPieces && asset->g_glassData->pieceCount > 0)
        {
            constexpr size_t PIECE_WIRE = sizeof(GlassPieceRecord);
            const size_t totalPieceBytes = asset->g_glassData->pieceCount * PIECE_WIRE;
            const auto piecesFill = m_stream->WriteWithFill(totalPieceBytes);
            auto* pd = static_cast<uint8_t*>(piecesFill.Offset().Offset());
            for (uint32_t i = 0; i < asset->g_glassData->pieceCount; ++i)
                std::memcpy(pd + i * PIECE_WIRE, StoredBytes(asset->g_glassData->glassPieces[i].source), PIECE_WIRE);
        }

        if (asset->g_glassData->glassNames)
        {
            m_stream->Align(4);
            m_stream->MarkFollowing(gfill.Offset().AtOffset(offsetof(GlassDataRecord, glassNames)));
        }
        if (asset->g_glassData->glassNames && asset->g_glassData->glassNameCount > 0)
        {
            constexpr size_t NAME_WIRE = sizeof(GlassNameRecord);
            const size_t totalNameBytes = asset->g_glassData->glassNameCount * NAME_WIRE;
            const auto namesFill = m_stream->WriteWithFill(totalNameBytes);
            auto* nd = static_cast<uint8_t*>(namesFill.Offset().Offset());
            for (uint32_t i = 0; i < asset->g_glassData->glassNameCount; ++i)
            {
                std::memcpy(nd + i * NAME_WIRE, StoredBytes(asset->g_glassData->glassNames[i].source), NAME_WIRE);
                ZeroPtrs(nd + i * NAME_WIRE, {offsetof(GlassNameRecord, nameStr), offsetof(GlassNameRecord, pieceIndices)});
            }
            for (uint32_t i = 0; i < asset->g_glassData->glassNameCount; ++i)
            {
                const auto& gn = asset->g_glassData->glassNames[i];
                varXString = const_cast<const char**>(&gn.nameStr);
                varXStringWritten = namesFill.Offset().AtOffset(i * NAME_WIRE);
                WriteXString(false);

                if (gn.pieceIndices && gn.pieceCount > 0)
                {
                    m_stream->Align(2);
                    m_stream->MarkFollowing(namesFill.Offset().AtOffset(i * NAME_WIRE + offsetof(GlassNameRecord, pieceIndices)));
                    for (uint16_t p = 0; p < gn.pieceCount; ++p)
                    {
                        const auto pifill = m_stream->WriteWithFill(2u);
                        WriteBE16(pifill.Offset().Offset(), 0, gn.pieceIndices[p]);
                    }
                }
            }
        }
    }
    m_stream->PopBlock();
}
