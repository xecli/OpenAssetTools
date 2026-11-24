#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

// TU24 AddonMapEnts: 52-byte root, then name, entity string, MapTriggers arrays, ClipInfo,
// cmodels (each with its ClipInfo) and raw brush models. Mirrors Loader_AddonMapEnts.
void ContentWriter::WriteAsset_AddonMapEnts(AddonMapEnts* asset)
{
    const auto fill = m_stream->WriteWithFill(ADDON_MAP_ENTS_WIRE_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, ADDON_MAP_ENTS_WIRE_SIZE);
    WriteBE32S(d, 8, asset->numEntityChars);
    WriteBE32(d, 12, asset->trigger.count);
    WriteBE32(d, 20, asset->trigger.hullCount);
    WriteBE32(d, 28, asset->trigger.slabCount);
    WriteBE32(d, 40, asset->numSubModels);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    if (asset->entityString)
    {
        m_stream->Align(1);
        m_stream->MarkFollowing(fill.Offset().AtOffset(4));
        m_stream->Write<char>(asset->entityString, static_cast<size_t>(asset->numEntityChars));
    }

    WriteMapTriggers(asset->trigger, fill.Offset(), 12);
    WriteBlockClipInfo(asset->info, fill.Offset().AtOffset(36));

    if (asset->cmodels)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(44));
        const auto cmfill = m_stream->WriteWithFill(static_cast<size_t>(asset->numSubModels) * CLIPMAP_MODEL_WIRE_SIZE);
        auto* cmd = static_cast<uint8_t*>(cmfill.Offset().Offset());
        for (uint32_t i = 0; i < asset->numSubModels; ++i)
        {
            std::memcpy(cmd + i * CLIPMAP_MODEL_WIRE_SIZE, StoredBytes(asset->cmodels[i].source), CLIPMAP_MODEL_WIRE_SIZE);
            WriteBE32(cmd + i * CLIPMAP_MODEL_WIRE_SIZE, 28, 0u);
        }
        for (uint32_t i = 0; i < asset->numSubModels; ++i)
            WriteBlockClipInfo(asset->cmodels[i].info, cmfill.Offset().AtOffset(i * CLIPMAP_MODEL_WIRE_SIZE + 28));
    }

    if (asset->models)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(48));
        m_stream->Write<uint8_t>(asset->models, static_cast<size_t>(asset->numSubModels) * GFX_BRUSH_MODEL_WIRE_SIZE);
    }
    m_stream->PopBlock();
}
