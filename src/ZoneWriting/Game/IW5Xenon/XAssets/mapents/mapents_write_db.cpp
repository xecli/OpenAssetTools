#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

void ContentWriter::WriteAssetPtr_MapEnts(IW5::MapEnts* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<IW5::MapEnts*>(ResolveZoneAsset(ptr, ASSET_TYPE_MAP_ENTS, ptr->name));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_MapEnts(ptr);
    }
    m_stream->PopBlock();
}

// ============================================================
// MapEnts — 0x60-byte wire root with trigger sub-structures
// ============================================================

void ContentWriter::WriteMapTriggers(const IW5::MapTriggers& triggers, ZoneOutputOffset rootOffset, size_t baseOffset)
{
    if (triggers.models && triggers.count > 0)
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(triggers.models, 8u, triggers.count);
        m_stream->MarkFollowing(rootOffset.AtOffset(baseOffset + 4));
        for (uint32_t i = 0; i < triggers.count; ++i)
        {
            const auto mfill = m_stream->WriteWithFill(8u);
            auto* md = static_cast<uint8_t*>(mfill.Offset().Offset());
            WriteBE32S(md, 0, triggers.models[i].contents);
            WriteBE16(md, 4, triggers.models[i].hullCount);
            WriteBE16(md, 6, triggers.models[i].firstHull);
        }
    }
    if (triggers.hulls && triggers.hullCount > 0)
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(triggers.hulls, 32u, triggers.hullCount);
        m_stream->MarkFollowing(rootOffset.AtOffset(baseOffset + 12));
        for (uint32_t i = 0; i < triggers.hullCount; ++i)
        {
            const auto hfill = m_stream->WriteWithFill(32u);
            auto* hd = static_cast<uint8_t*>(hfill.Offset().Offset());
            for (size_t j = 0; j < 3; ++j)
            {
                WriteBEFloat(hd, j * 4, triggers.hulls[i].bounds.midPoint.v[j]);
                WriteBEFloat(hd, 12 + j * 4, triggers.hulls[i].bounds.halfSize.v[j]);
            }
            WriteBE32S(hd, 24, triggers.hulls[i].contents);
            WriteBE16(hd, 28, triggers.hulls[i].slabCount);
            WriteBE16(hd, 30, triggers.hulls[i].firstSlab);
        }
    }
    if (triggers.slabs && triggers.slabCount > 0)
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(triggers.slabs, 20u, triggers.slabCount);
        m_stream->MarkFollowing(rootOffset.AtOffset(baseOffset + 20));
        for (uint32_t i = 0; i < triggers.slabCount; ++i)
        {
            const auto sfill = m_stream->WriteWithFill(20u);
            auto* sd = static_cast<uint8_t*>(sfill.Offset().Offset());
            for (size_t j = 0; j < 3; ++j)
                WriteBEFloat(sd, j * 4, triggers.slabs[i].dir[j]);
            WriteBEFloat(sd, 12, triggers.slabs[i].midPoint);
            WriteBEFloat(sd, 16, triggers.slabs[i].halfSize);
        }
    }
}

void ContentWriter::WriteAsset_MapEnts(IW5::MapEnts* asset)
{
    constexpr size_t MAPENTS_ROOT = 0x60u;
    const auto fill = m_stream->WriteWithFill(MAPENTS_ROOT);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, MAPENTS_ROOT);
    WriteBE32(d, 8, static_cast<uint32_t>(asset->numEntityChars));
    WriteBE32(d, 0x0C, asset->trigger.count);
    WriteBE32(d, 0x14, asset->trigger.hullCount);
    WriteBE32(d, 0x1C, asset->trigger.slabCount);
    WriteBE32(d, 0x24, asset->clientTrigger.trigger.count);
    WriteBE32(d, 0x2C, asset->clientTrigger.trigger.hullCount);
    WriteBE32(d, 0x34, asset->clientTrigger.trigger.slabCount);
    WriteBE16(d, 0x3C, asset->clientTrigger.numClientTriggerNodes);
    WriteBE32(d, 0x44, asset->clientTrigger.triggerStringLength);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    if (asset->entityString && asset->numEntityChars > 0)
    {
        m_stream->Align(1);
        m_stream->MarkFollowing(fill.Offset().AtOffset(4));
        m_stream->Write<char>(asset->entityString, asset->numEntityChars);
    }

    WriteMapTriggers(asset->trigger, fill.Offset(), 0x0C);
    WriteMapTriggers(asset->clientTrigger.trigger, fill.Offset(), 0x24);

    if (asset->clientTrigger.clientTriggerAabbTree && asset->clientTrigger.numClientTriggerNodes > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x40));
        for (uint16_t i = 0; i < asset->clientTrigger.numClientTriggerNodes; ++i)
        {
            const auto nfill = m_stream->WriteWithFill(28u);
            auto* nd = static_cast<uint8_t*>(nfill.Offset().Offset());
            const auto& node = asset->clientTrigger.clientTriggerAabbTree[i];
            for (size_t j = 0; j < 3; ++j)
            {
                WriteBEFloat(nd, j * 4, node.bounds.midPoint.v[j]);
                WriteBEFloat(nd, 12 + j * 4, node.bounds.halfSize.v[j]);
            }
            WriteBE16(nd, 24, node.firstChild);
            WriteBE16(nd, 26, node.childCount);
        }
    }
    if (asset->clientTrigger.triggerString && asset->clientTrigger.triggerStringLength > 0)
    {
        m_stream->Align(1);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x48));
        m_stream->Write<char>(asset->clientTrigger.triggerString, asset->clientTrigger.triggerStringLength);
    }
    if (asset->clientTrigger.triggerStringOffsets && asset->clientTrigger.trigger.count > 0)
    {
        m_stream->Align(2);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x4C));
        for (uint32_t i = 0; i < asset->clientTrigger.trigger.count; ++i)
        {
            const auto sfill = m_stream->WriteWithFill(2u);
            WriteBE16(sfill.Offset().Offset(), 0, asset->clientTrigger.triggerStringOffsets[i]);
        }
    }
    if (asset->clientTrigger.triggerType && asset->clientTrigger.trigger.count > 0)
    {
        m_stream->Align(1);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x50));
        m_stream->Write<unsigned char>(asset->clientTrigger.triggerType, asset->clientTrigger.trigger.count);
    }
    if (asset->clientTrigger.origins && asset->clientTrigger.trigger.count > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x54));
        for (uint32_t i = 0; i < asset->clientTrigger.trigger.count; ++i)
        {
            const auto ofill = m_stream->WriteWithFill(12u);
            auto* od = static_cast<uint8_t*>(ofill.Offset().Offset());
            for (size_t j = 0; j < 3; ++j)
                WriteBEFloat(od, j * 4, asset->clientTrigger.origins[i].v[j]);
        }
    }
    if (asset->clientTrigger.scriptDelay && asset->clientTrigger.trigger.count > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x58));
        for (uint32_t i = 0; i < asset->clientTrigger.trigger.count; ++i)
        {
            const auto sfill = m_stream->WriteWithFill(4u);
            WriteBEFloat(sfill.Offset().Offset(), 0, asset->clientTrigger.scriptDelay[i]);
        }
    }
    if (asset->clientTrigger.audioTriggers && asset->clientTrigger.trigger.count > 0)
    {
        m_stream->Align(2);
        m_stream->MarkFollowing(fill.Offset().AtOffset(0x5C));
        for (uint32_t i = 0; i < asset->clientTrigger.trigger.count; ++i)
        {
            const auto afill = m_stream->WriteWithFill(2u);
            WriteBE16(afill.Offset().Offset(), 0, static_cast<uint16_t>(asset->clientTrigger.audioTriggers[i]));
        }
    }
    m_stream->PopBlock();
}
