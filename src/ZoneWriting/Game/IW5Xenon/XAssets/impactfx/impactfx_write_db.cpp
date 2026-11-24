#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;

namespace
{
    constexpr size_t FX_IMPACT_ENTRY_SIZE = (static_cast<size_t>(IW5::SURF_TYPE_COUNT) + static_cast<size_t>(IW5::FX_FLESHTYPE_COUNT)) * 4u;
} // namespace

// ============================================================
// FxImpactTable — name + table of FxEffectDef pointers
// ============================================================

void ContentWriter::WriteAsset_FxImpactTable(FxImpactTable* asset)
{
    constexpr size_t WIRE_SIZE = 8u;
    constexpr size_t TABLE_COUNT = 15u;
    constexpr size_t PTRS_PER_ENTRY = static_cast<size_t>(IW5::SURF_TYPE_COUNT) + static_cast<size_t>(IW5::FX_FLESHTYPE_COUNT);
    const auto fill = m_stream->WriteWithFill(WIRE_SIZE);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    if (asset->table)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(4));
        const auto efill = m_stream->WriteWithFill(TABLE_COUNT * FX_IMPACT_ENTRY_SIZE);
        auto* ed = static_cast<uint8_t*>(efill.Offset().Offset());
        std::memset(ed, 0, TABLE_COUNT * FX_IMPACT_ENTRY_SIZE);

        for (size_t i = 0; i < TABLE_COUNT; ++i)
        {
            for (size_t p = 0; p < PTRS_PER_ENTRY; ++p)
            {
                FxEffectDef* ptr;
                if (p < static_cast<size_t>(IW5::SURF_TYPE_COUNT))
                    ptr = asset->table[i].nonflesh[p];
                else
                    ptr = asset->table[i].flesh[p - static_cast<size_t>(IW5::SURF_TYPE_COUNT)];
                WriteAssetPtr_FxEffectDef(ptr, efill.Offset().AtOffset(i * FX_IMPACT_ENTRY_SIZE + p * 4));
            }
        }
    }
    m_stream->PopBlock();
}
