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

void ContentWriter::WriteAssetPtr_FxEffectDef(FxEffectDef* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<FxEffectDef*>(ResolveZoneAsset(ptr, ASSET_TYPE_FX, ptr->name));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_FxEffectDef(ptr);
    }
    m_stream->PopBlock();
}

// ============================================================
// FxEffectDef — elements and their visuals
// ============================================================

void ContentWriter::WriteFxVisual(FxVisual& visual, ZoneOutputOffset ptrWritten, unsigned type)
{
    if (type == 8u)
        return;
    if (type == 10u || type == 12u)
    {
        if (visual.name)
        {
            varXString = &visual.name;
            varXStringWritten = ptrWritten;
            WriteXString(false);
        }
    }
    else if (type == 7u)
        WriteAssetPtr_XModel(visual.model, ptrWritten);
    else if (type == 9u)
        WriteAssetPtr_LightDef(visual.light, ptrWritten);
    else
        WriteAssetPtr_Material(visual.material, ptrWritten);
}

void ContentWriter::WriteFxElement(FxElement& e, ZoneOutputOffset ewire)
{
    if (e.velocity)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(ewire.AtOffset(offsetof(FxElemDefRecord, velSamples)));
        m_stream->Write<uint8_t>(e.velocity, 96u * (size_t(e.velocityCount) + 1u));
    }
    if (e.states)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(ewire.AtOffset(offsetof(FxElemDefRecord, visSamples)));
        m_stream->Write<uint8_t>(e.states, 48u * (size_t(e.stateCount) + 1u));
    }
    if (e.type != 11u && e.visualCount <= 1u)
    {
        if (e.visuals)
            WriteFxVisual(*e.visuals, ewire.AtOffset(offsetof(FxElemDefRecord, visuals)), e.type);
    }
    else if (e.visuals && e.visualSlots > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(ewire.AtOffset(offsetof(FxElemDefRecord, visuals)));
        const auto vfill = m_stream->WriteWithFill(e.visualSlots * 4u);
        auto* vd = static_cast<uint8_t*>(vfill.Offset().Offset());
        std::memset(vd, 0, e.visualSlots * 4u);
        for (size_t i = 0; i < e.visualSlots; ++i)
        {
            unsigned vtype = (e.type == 11u) ? 0u : e.type;
            WriteFxVisual(e.visuals[i], vfill.Offset().AtOffset(i * 4u), vtype);
        }
    }
    for (size_t i = 0; i < 3; ++i)
    {
        if (e.effectNames[i])
        {
            varXString = &e.effectNames[i];
            varXStringWritten = ewire.AtOffset(offsetof(FxElemDefRecord, effectOnImpact) + i * sizeof(StoredPointer));
            WriteXString(false);
        }
    }
    if (e.type == 3u && e.trail)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(ewire.AtOffset(offsetof(FxElemDefRecord, extended)));
        const auto tfill = m_stream->WriteWithFill(sizeof(FxTrailDefRecord));
        auto* td = static_cast<uint8_t*>(tfill.Offset().Offset());
        std::memcpy(td, StoredBytes(e.trail->source), sizeof(FxTrailDefRecord));
        ZeroPtrs(td, {offsetof(FxTrailDefRecord, verts), offsetof(FxTrailDefRecord, inds)});
        if (e.trail->vertices)
        {
            m_stream->Align(4);
            m_stream->MarkFollowing(tfill.Offset().AtOffset(offsetof(FxTrailDefRecord, verts)));
            m_stream->Write<uint8_t>(e.trail->vertices, e.trail->vertexCount * 20u);
        }
        if (e.trail->indices)
        {
            m_stream->Align(2);
            m_stream->MarkFollowing(tfill.Offset().AtOffset(offsetof(FxTrailDefRecord, inds)));
            m_stream->Write<uint8_t>(e.trail->indices, e.trail->indexCount * 2u);
        }
    }
    else if (e.extended && e.extendedSize > 0)
    {
        unsigned align = (e.extendedSize == 1u) ? 1u : 4u;
        m_stream->Align(align);
        m_stream->MarkFollowing(ewire.AtOffset(offsetof(FxElemDefRecord, extended)));
        m_stream->Write<uint8_t>(e.extended, e.extendedSize);
    }
}

void ContentWriter::WriteAsset_FxEffectDef(FxEffectDef* asset)
{
    // An effect taken from another zone holds that zone's script strings in the models of its elements, also where an
    // asset of this zone holds the effect (an impact table created from files).
    const AssetZoneScope zoneScope(*this, asset);
    constexpr size_t FX_WIRE_SIZE = sizeof(FxEffectDefRecord);
    const auto fill = m_stream->WriteWithFill(FX_WIRE_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memcpy(d, StoredBytes(asset->source), sizeof(FxEffectDefRecord));
    ZeroPtrs(d, {offsetof(FxEffectDefRecord, name), offsetof(FxEffectDefRecord, elemDefs)});

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    varXStringWritten = fill.Offset();
    WriteXString(false);

    if (asset->elements && asset->elementCount > 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(offsetof(FxEffectDefRecord, elemDefs)));
        const auto efill = m_stream->WriteWithFill(asset->elementCount * sizeof(FxElemDefRecord));
        for (size_t i = 0; i < asset->elementCount; ++i)
        {
            auto* ed = static_cast<uint8_t*>(efill.Offset().AtOffset(i * sizeof(FxElemDefRecord)).Offset());
            std::memcpy(ed, StoredBytes(asset->elements[i].source), sizeof(FxElemDefRecord));
            ZeroPtrs(ed,
                     {offsetof(FxElemDefRecord, velSamples),
                      offsetof(FxElemDefRecord, visSamples),
                      offsetof(FxElemDefRecord, visuals),
                      offsetof(FxElemDefRecord, effectOnImpact),
                      offsetof(FxElemDefRecord, effectOnDeath),
                      offsetof(FxElemDefRecord, effectEmitted),
                      offsetof(FxElemDefRecord, extended)});
        }
        for (size_t i = 0; i < asset->elementCount; ++i)
            WriteFxElement(asset->elements[i], efill.Offset().AtOffset(i * sizeof(FxElemDefRecord)));
    }
    m_stream->PopBlock();
}
