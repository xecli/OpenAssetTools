#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>
#include <optional>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

void ContentWriter::WriteModelPointerArray(XModel** models, const size_t count, ZoneOutputOffset slot)
{
    if (!models || !m_stream->ReusableShouldWrite(models, slot))
        return;
    m_stream->Align(4);
    m_stream->ReusableAddOffset(models, count);
    m_stream->MarkFollowing(slot);
    const auto fill = m_stream->WriteWithFill(count * 4u);
    std::memset(fill.Offset().Offset(), 0, count * 4u);
    for (size_t i = 0; i < count; ++i)
        WriteAssetPtr_XModel(models[i], fill.Offset().AtOffset(i * 4u));
}

void ContentWriter::WriteAsset_WeaponAttachment(WeaponAttachment* asset)
{
    const auto fill = m_stream->WriteWithFill(WEAPON_ATTACHMENT_WIRE_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memcpy(d, asset->source.data(), WEAPON_ATTACHMENT_WIRE_SIZE);
    ZeroPtrs(d, {0x00, 0x04});
    for (size_t offset = 0x14; offset <= 0x68; offset += 4)
        WriteBE32(d, offset, 0u);

    const auto at = [&](const size_t offset)
    {
        return fill.Offset().AtOffset(offset);
    };
    // Copies a child's source bytes inline and returns its record so the caller can
    // zero and write the child's own pointers.
    const auto child = [&](const auto* record, const size_t rootOffset, const unsigned alignment) -> std::optional<ZoneStreamFillWriteAccessor>
    {
        if (!record)
            return std::nullopt;
        m_stream->Align(alignment);
        m_stream->MarkFollowing(at(rootOffset));
        auto cfill = m_stream->WriteWithFill(record->source.size());
        std::memcpy(cfill.Offset().Offset(), record->source.data(), record->source.size());
        return cfill;
    };

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->szInternalName;
    varXStringWritten = at(0x00);
    WriteXString(false);
    varXString = &asset->szDisplayName;
    varXStringWritten = at(0x04);
    WriteXString(false);
    WriteModelPointerArray(asset->worldModels, 16u, at(0x14));
    WriteModelPointerArray(asset->viewModels, 16u, at(0x18));
    WriteModelPointerArray(asset->reticleViewModels, 8u, at(0x1C));

    if (auto c = child(asset->ammoGeneral, 0x20, 4u))
    {
        WriteBE32(c->Offset().Offset(), 0x10, 0u);
        WriteAssetPtr_TracerDef(asset->ammoGeneral->tracerType, c->Offset().AtOffset(0x10));
    }
    child(asset->sight, 0x24, 2u);
    child(asset->reload, 0x28, 2u);
    child(asset->addOns, 0x2C, 2u);
    if (auto c = child(asset->general, 0x30, 4u))
    {
        ZeroPtrs(static_cast<uint8_t*>(c->Offset().Offset()), {8, 12});
        WriteAssetPtr_Material(asset->general->reticleCenter, c->Offset().AtOffset(8));
        WriteAssetPtr_Material(asset->general->reticleSide, c->Offset().AtOffset(12));
    }
    child(asset->aimAssist, 0x34, 4u);
    child(asset->ammunition, 0x38, 4u);
    child(asset->damage, 0x3C, 4u);
    child(asset->locationDamage, 0x40, 4u);
    child(asset->idleSettings, 0x44, 4u);
    child(asset->adsSettings, 0x48, 4u);
    child(asset->adsSettingsMain, 0x4C, 4u);
    child(asset->hipSpread, 0x50, 4u);
    child(asset->gunKick, 0x54, 4u);
    child(asset->viewKick, 0x58, 4u);
    if (auto c = child(asset->adsOverlay, 0x5C, 4u))
    {
        ZeroPtrs(static_cast<uint8_t*>(c->Offset().Offset()), {0, 4, 8, 12});
        WriteAssetPtr_Material(asset->adsOverlay->shader, c->Offset().AtOffset(0));
        WriteAssetPtr_Material(asset->adsOverlay->shaderLowRes, c->Offset().AtOffset(4));
        WriteAssetPtr_Material(asset->adsOverlay->shaderEMP, c->Offset().AtOffset(8));
        WriteAssetPtr_Material(asset->adsOverlay->shaderEMPLowRes, c->Offset().AtOffset(12));
    }
    if (auto c = child(asset->ui, 0x60, 4u))
    {
        ZeroPtrs(static_cast<uint8_t*>(c->Offset().Offset()), {0, 4});
        WriteAssetPtr_Material(asset->ui->dpadIcon, c->Offset().AtOffset(0));
        WriteAssetPtr_Material(asset->ui->ammoCounterIcon, c->Offset().AtOffset(4));
    }
    if (auto c = child(asset->rumbles, 0x64, 4u))
    {
        ZeroPtrs(static_cast<uint8_t*>(c->Offset().Offset()), {0, 4});
        varXString = &asset->rumbles->fireRumble;
        varXStringWritten = c->Offset().AtOffset(0);
        WriteXString(false);
        varXString = &asset->rumbles->meleeImpactRumble;
        varXStringWritten = c->Offset().AtOffset(4);
        WriteXString(false);
    }
    if (auto c = child(asset->projectile, 0x68, 4u))
    {
        const auto* p = asset->projectile;
        ZeroPtrs(static_cast<uint8_t*>(c->Offset().Offset()), {0x20, 0x28, 0x30, 0x34, 0x38, 0x4C, 0x54, 0x58});
        WriteAssetPtr_XModel(p->projectileModel, c->Offset().AtOffset(0x20));
        WriteAssetPtr_FxEffectDef(p->projExplosionEffect, c->Offset().AtOffset(0x28));
        WriteSndAliasCustom(p->projExplosionSound, c->Offset().AtOffset(0x30));
        WriteAssetPtr_FxEffectDef(p->projDudEffect, c->Offset().AtOffset(0x34));
        WriteSndAliasCustom(p->projDudSound, c->Offset().AtOffset(0x38));
        WriteAssetPtr_FxEffectDef(p->projTrailEffect, c->Offset().AtOffset(0x4C));
        WriteAssetPtr_FxEffectDef(p->projIgnitionEffect, c->Offset().AtOffset(0x54));
        WriteSndAliasCustom(p->projIgnitionSound, c->Offset().AtOffset(0x58));
    }
    m_stream->PopBlock();
}

void ContentWriter::WriteAssetPtr_WeaponAttachment(WeaponAttachment* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<WeaponAttachment*>(ResolveZoneAsset(ptr, ASSET_TYPE_ATTACHMENT, ptr->szInternalName));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_WeaponAttachment(ptr);
    }
    m_stream->PopBlock();
}
