#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;

// TU24 SurfaceFxTable: name, then 6 entries of SURF_TYPE_COUNT effect pointers
// (aligned to four), the effects after the whole table. Mirrors Loader_SurfaceFxTable.
void ContentWriter::WriteAsset_SurfaceFxTable(SurfaceFxTable* asset)
{
    constexpr size_t TABLE_COUNT = 6u;
    constexpr size_t PTRS_PER_ENTRY = static_cast<size_t>(IW5::SURF_TYPE_COUNT);
    const auto fill = m_stream->WriteWithFill(8u);
    std::memset(fill.Offset().Offset(), 0, 8u);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    if (asset->table)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(4));
        const auto efill = m_stream->WriteWithFill(TABLE_COUNT * PTRS_PER_ENTRY * 4u);
        std::memset(efill.Offset().Offset(), 0, TABLE_COUNT * PTRS_PER_ENTRY * 4u);
        for (size_t i = 0; i < TABLE_COUNT; ++i)
            for (size_t p = 0; p < PTRS_PER_ENTRY; ++p)
                WriteAssetPtr_FxEffectDef(asset->table[i].surfaceEffect[p], efill.Offset().AtOffset((i * PTRS_PER_ENTRY + p) * 4u));
    }
    m_stream->PopBlock();
}
