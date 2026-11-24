#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

void ContentWriter::WriteAssetPtr_WeaponCompleteDef(WeaponCompleteDef* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<WeaponCompleteDef*>(ResolveZoneAsset(ptr, ASSET_TYPE_WEAPON, ptr->szInternalName));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_WeaponCompleteDef(ptr);
    }
    m_stream->PopBlock();
}

// ============================================================
// Weapons. Mirrors Loader_Weapon: a 184-byte WeaponCompleteDef root (TEMP)
// with the WeaponDef written inline in VIRTUAL (1956 bytes) and every array
// in loader order. Arrays the loader registers (strings, script strings,
// floats, vec2s, model and sound-alias pointer arrays) are reused by alias;
// attachment arrays may only point at attachments already written.
// ============================================================

namespace
{
    constexpr size_t WEAPON_COMPLETE_WIRE = 184u;
    constexpr size_t WEAPON_DEF_WIRE = 1956u;
} // namespace

void ContentWriter::WriteWeaponStringArray(const char** values, const size_t count, ZoneOutputOffset slot)
{
    if (!values || !m_stream->ReusableShouldWrite(values, slot))
        return;
    m_stream->Align(4);
    m_stream->ReusableAddOffset(values, count);
    m_stream->MarkFollowing(slot);
    const auto fill = m_stream->WriteWithFill(count * 4u);
    std::memset(fill.Offset().Offset(), 0, count * 4u);
    varXString = values;
    varXStringWritten = fill.Offset();
    WriteBigEndianXStringArray(false, count);
}

void ContentWriter::WriteWeaponScriptStringArray(IW5::ScriptString* values, const size_t count, ZoneOutputOffset slot)
{
    if (!values || !m_stream->ReusableShouldWrite(values, slot))
        return;
    m_stream->Align(2);
    m_stream->ReusableAddOffset(values, count);
    m_stream->MarkFollowing(slot);
    const auto fill = m_stream->WriteWithFill(count * 2u);
    for (size_t i = 0; i < count; ++i)
        WriteBE16(fill.Offset().Offset(), i * 2u, ZoneScriptString(values[i]));
}

void ContentWriter::WriteWeaponFloatArray(float* values, const size_t count, ZoneOutputOffset slot)
{
    if (!values || !m_stream->ReusableShouldWrite(values, slot))
        return;
    m_stream->Align(4);
    m_stream->ReusableAddOffset(values, count);
    m_stream->MarkFollowing(slot);
    const auto fill = m_stream->WriteWithFill(count * 4u);
    for (size_t i = 0; i < count; ++i)
        WriteBEFloat(fill.Offset().Offset(), i * 4u, values[i]);
}

void ContentWriter::WriteWeaponVec2Array(IW5::vec2_t* values, const size_t count, ZoneOutputOffset slot)
{
    if (!values || !m_stream->ReusableShouldWrite(values, slot))
        return;
    m_stream->Align(4);
    m_stream->ReusableAddOffset(values, count);
    m_stream->MarkFollowing(slot);
    const auto fill = m_stream->WriteWithFill(count * 8u);
    for (size_t i = 0; i < count; ++i)
    {
        WriteBEFloat(fill.Offset().Offset(), i * 8u, values[i].v[0]);
        WriteBEFloat(fill.Offset().Offset(), i * 8u + 4u, values[i].v[1]);
    }
}

void ContentWriter::WriteWeaponSoundAlias(const WeaponSoundAlias& alias, ZoneOutputOffset slot)
{
    if (alias.name)
        WriteSoundNameRecord(alias.name, alias.name->soundName, slot);
}

void ContentWriter::WriteWeaponSoundAliasArray(WeaponSoundAlias* aliases, const size_t count, ZoneOutputOffset slot)
{
    if (!aliases || !m_stream->ReusableShouldWrite(aliases, slot))
        return;
    m_stream->Align(4);
    m_stream->ReusableAddOffset(aliases, 4u, count);
    m_stream->MarkFollowing(slot);
    const auto fill = m_stream->WriteWithFill(count * 4u);
    std::memset(fill.Offset().Offset(), 0, count * 4u);
    for (size_t i = 0; i < count; ++i)
        WriteWeaponSoundAlias(aliases[i], fill.Offset().AtOffset(i * 4u));
}

void ContentWriter::WriteWeaponAttachmentArray(WeaponAttachment** attachments, const size_t count, ZoneOutputOffset slot)
{
    if (!attachments || !m_stream->ReusableShouldWrite(attachments, slot))
        return;
    // TU24 aligns the FOLLOWING array to four.
    m_stream->Align(4);
    m_stream->ReusableAddOffset(attachments, count);
    m_stream->MarkFollowing(slot);
    const auto fill = m_stream->WriteWithFill(count * 4u);
    std::memset(fill.Offset().Offset(), 0, count * 4u);
    for (size_t i = 0; i < count; ++i)
    {
        auto* attachment = attachments[i];
        if (!attachment)
            continue;
        // An attachment not yet in the zone is written inline after the array (the loader
        // reads it like a top-level attachment); otherwise the element aliases it.
        WriteAssetPtr_WeaponAttachment(attachment, fill.Offset().AtOffset(i * 4u));
    }
}

void ContentWriter::WriteWeaponDef(WeaponCompleteDef& complete, WeaponDef& weapon)
{
    m_stream->Align(4);
    m_stream->ReusableAddOffset(&weapon);
    const auto fill = m_stream->WriteWithFill(WEAPON_DEF_WIRE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memcpy(d, weapon.source.data(), WEAPON_DEF_WIRE);
    for (const size_t offset : {0u,    4u,    8u,    12u,   16u,   20u,   24u,   28u,   32u,   36u,   72u,   76u,   272u,  276u,  280u,  284u,  288u,
                                292u,  296u,  300u,  480u,  484u,  488u,  492u,  496u,  500u,  508u,  516u,  532u,  540u,  556u,  1016u, 1020u, 1024u,
                                1028u, 1216u, 1304u, 1312u, 1316u, 1320u, 1324u, 1352u, 1356u, 1360u, 1364u, 1392u, 1396u, 1552u, 1556u, 1560u, 1564u,
                                1644u, 1648u, 1680u, 1720u, 1724u, 1728u, 1732u, 1776u, 1780u, 1784u, 1800u, 1836u, 1840u, 1952u})
        WriteBE32(d, offset, 0u);
    for (size_t i = 0; i < weapon.sounds.size(); ++i)
        WriteBE32(d, 80u + i * 4u, 0u);
    for (size_t i = 0; i < 4u; ++i)
    {
        WriteBE32(d, 1804u + i * 4u, 0u);
        WriteBE32(d, 1820u + i * 4u, 0u);
    }
    // stowTag
    WriteZoneScriptStrings(d + 1948u, 1u);

    const auto at = [&](const size_t offset)
    {
        return fill.Offset().AtOffset(offset);
    };
    const auto str = [&](const char*& value, const size_t offset)
    {
        varXString = &value;
        varXStringWritten = at(offset);
        WriteXString(false);
    };
    str(weapon.szOverlayName, 0u);
    WriteModelPointerArray(weapon.gunXModel, 16u, at(4u));
    WriteAssetPtr_XModel(weapon.handXModel, at(8u));
    WriteWeaponStringArray(weapon.szXAnimsRightHanded, 42u, at(12u));
    WriteWeaponStringArray(weapon.szXAnimsLeftHanded, 42u, at(16u));
    str(weapon.szModeName, 20u);
    WriteWeaponScriptStringArray(weapon.notetrackSoundMapKeys, 24u, at(24u));
    WriteWeaponScriptStringArray(weapon.notetrackSoundMapValues, 24u, at(28u));
    WriteWeaponScriptStringArray(weapon.notetrackRumbleMapKeys, 16u, at(32u));
    WriteWeaponScriptStringArray(weapon.notetrackRumbleMapValues, 16u, at(36u));
    WriteAssetPtr_FxEffectDef(weapon.viewFlashEffect, at(72u));
    WriteAssetPtr_FxEffectDef(weapon.worldFlashEffect, at(76u));
    for (size_t i = 0; i < weapon.sounds.size(); ++i)
        WriteWeaponSoundAlias(weapon.sounds[i], at(80u + i * 4u));
    WriteWeaponSoundAliasArray(weapon.bounceSound, 31u, at(272u));
    WriteWeaponSoundAliasArray(weapon.rollingSound, 31u, at(276u));
    WriteAssetPtr_FxEffectDef(weapon.viewShellEjectEffect, at(280u));
    WriteAssetPtr_FxEffectDef(weapon.worldShellEjectEffect, at(284u));
    WriteAssetPtr_FxEffectDef(weapon.viewLastShotEjectEffect, at(288u));
    WriteAssetPtr_FxEffectDef(weapon.worldLastShotEjectEffect, at(292u));
    WriteAssetPtr_Material(weapon.reticleCenter, at(296u));
    WriteAssetPtr_Material(weapon.reticleSide, at(300u));
    WriteModelPointerArray(weapon.worldModel, 16u, at(480u));
    WriteAssetPtr_XModel(weapon.worldClipModel, at(484u));
    WriteAssetPtr_XModel(weapon.rocketModel, at(488u));
    WriteAssetPtr_XModel(weapon.knifeModel, at(492u));
    WriteAssetPtr_XModel(weapon.worldKnifeModel, at(496u));
    WriteAssetPtr_Material(weapon.hudIcon, at(500u));
    WriteAssetPtr_Material(weapon.pickupIcon, at(508u));
    WriteAssetPtr_Material(weapon.ammoCounterIcon, at(516u));
    str(weapon.szAmmoName, 532u);
    str(weapon.szClipName, 540u);
    str(weapon.szSharedAmmoCapName, 556u);
    WriteAssetPtr_Material(weapon.overlay.shader, at(1016u));
    WriteAssetPtr_Material(weapon.overlay.shaderLowRes, at(1020u));
    WriteAssetPtr_Material(weapon.overlay.shaderEMP, at(1024u));
    WriteAssetPtr_Material(weapon.overlay.shaderEMPLowRes, at(1028u));
    WriteAssetPtr_PhysCollmap(weapon.physCollmap, at(1216u));
    WriteAssetPtr_XModel(weapon.projectileModel, at(1304u));
    WriteAssetPtr_FxEffectDef(weapon.projExplosionEffect, at(1312u));
    WriteAssetPtr_FxEffectDef(weapon.projDudEffect, at(1316u));
    WriteWeaponSoundAlias(weapon.projExplosionSound, at(1320u));
    WriteWeaponSoundAlias(weapon.projDudSound, at(1324u));
    WriteWeaponFloatArray(weapon.parallelBounce, 31u, at(1352u));
    WriteWeaponFloatArray(weapon.perpendicularBounce, 31u, at(1356u));
    WriteAssetPtr_FxEffectDef(weapon.projTrailEffect, at(1360u));
    WriteAssetPtr_FxEffectDef(weapon.projBeaconEffect, at(1364u));
    WriteAssetPtr_FxEffectDef(weapon.projIgnitionEffect, at(1392u));
    WriteWeaponSoundAlias(weapon.projIgnitionSound, at(1396u));
    // Each accuracy graph is a pair, name[i] then knots[i]; the knot arrays use the
    // WeaponDef's own counts (+0x620/+0x622), which can differ from the complete definition's.
    const auto originalKnotCount = [&](const size_t offset)
    {
        return static_cast<size_t>((weapon.source[offset] << 8u) | weapon.source[offset + 1u]);
    };
    str(weapon.aiVsAiAccuracyGraphName, 1552u);
    WriteWeaponVec2Array(weapon.originalAiVsAiAccuracyGraphKnots, originalKnotCount(1568u), at(1560u));
    str(weapon.aiVsPlayerAccuracyGraphName, 1556u);
    WriteWeaponVec2Array(weapon.originalAiVsPlayerAccuracyGraphKnots, originalKnotCount(1570u), at(1564u));
    str(weapon.szUseHintString, 1644u);
    str(weapon.dropHintString, 1648u);
    str(weapon.szScript, 1680u);
    WriteWeaponFloatArray(weapon.locationDamageMultipliers, 20u, at(1720u));
    str(weapon.fireRumble, 1724u);
    str(weapon.meleeImpactRumble, 1728u);
    WriteAssetPtr_TracerDef(weapon.tracerType, at(1732u));
    WriteWeaponSoundAlias(weapon.turretOverheatSound, at(1776u));
    WriteAssetPtr_FxEffectDef(weapon.turretOverheatEffect, at(1780u));
    str(weapon.turretBarrelSpinRumble, 1784u);
    WriteWeaponSoundAlias(weapon.turretBarrelSpinMaxSnd, at(1800u));
    for (size_t i = 0; i < 4u; ++i)
        WriteWeaponSoundAlias(weapon.turretBarrelSpinUpSnd[i], at(1804u + i * 4u));
    for (size_t i = 0; i < 4u; ++i)
        WriteWeaponSoundAlias(weapon.turretBarrelSpinDownSnd[i], at(1820u + i * 4u));
    WriteWeaponSoundAlias(weapon.missileConeSoundAlias, at(1836u));
    WriteWeaponSoundAlias(weapon.missileConeSoundAliasAtBase, at(1840u));
    WriteAssetPtr_XModel(weapon.stowOffsetModel, at(1952u));
}

void ContentWriter::WriteAsset_WeaponCompleteDef(WeaponCompleteDef* asset)
{
    const AssetZoneScope zoneScope(*this, asset);
    const auto fill = m_stream->WriteWithFill(WEAPON_COMPLETE_WIRE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memcpy(d, asset->source.data(), WEAPON_COMPLETE_WIRE);
    for (const size_t offset : {0u, 4u, 8u, 12u, 16u, 20u, 24u, 28u, 36u, 44u, 52u, 60u, 68u, 116u, 132u, 136u, 172u, 176u})
        WriteBE32(d, offset, 0u);
    // A definition written for an earlier weapon is aliased at its wire body, as retail
    // weapon variants share one. Otherwise it follows inline; the loader aligns it in
    // TEMP for the host object and again in VIRTUAL before its wire body.
    const auto writeWeaponDef = asset->weapDef && m_stream->ReusableShouldWrite(asset->weapDef, fill.Offset().AtOffset(4u));
    if (writeWeaponDef)
    {
        WriteBE32(d, 4u, 0xFFFFFFFFu);
        m_stream->Align(4);
    }

    const auto at = [&](const size_t offset)
    {
        return fill.Offset().AtOffset(offset);
    };
    const auto str = [&](const char*& value, const size_t offset)
    {
        varXString = &value;
        varXStringWritten = at(offset);
        WriteXString(false);
    };

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    str(asset->szInternalName, 0u);
    if (writeWeaponDef)
        WriteWeaponDef(*asset, *asset->weapDef);
    str(asset->szDisplayName, 8u);
    WriteWeaponScriptStringArray(asset->hideTags, 32u, at(12u));
    WriteWeaponAttachmentArray(asset->scopes, 6u, at(16u));
    WriteWeaponAttachmentArray(asset->underBarrels, 3u, at(20u));
    WriteWeaponAttachmentArray(asset->others, 4u, at(24u));
    WriteWeaponStringArray(asset->szXAnims, 42u, at(28u));

    // A FOLLOWING override table aligns VIRTUAL to four, even an empty one: stock
    // zones keep empty tables present. Children follow the batch.
    if (asset->animOverrides && asset->numAnimOverrides == 0)
    {
        m_stream->MarkFollowing(at(36u));
        m_stream->Align(4);
    }
    if (asset->animOverrides && asset->numAnimOverrides > 0)
    {
        m_stream->MarkFollowing(at(36u));
        m_stream->Align(4);
        const auto ofill = m_stream->WriteWithFill(asset->numAnimOverrides * 24u);
        auto* od = static_cast<uint8_t*>(ofill.Offset().Offset());
        std::memset(od, 0, asset->numAnimOverrides * 24u);
        for (size_t i = 0; i < asset->numAnimOverrides; ++i)
        {
            const auto& e = asset->animOverrides[i];
            WriteBE16(od, i * 24u, e.attachment1.fields);
            WriteBE16(od, i * 24u + 2u, e.attachment2.fields);
            WriteBE32(od, i * 24u + 12u, e.animTreeType);
            WriteBE32S(od, i * 24u + 16u, e.animTime);
            WriteBE32S(od, i * 24u + 20u, e.altTime);
        }
        for (size_t i = 0; i < asset->numAnimOverrides; ++i)
        {
            auto& e = asset->animOverrides[i];
            varXString = &e.overrideAnim;
            varXStringWritten = ofill.Offset().AtOffset(i * 24u + 4u);
            WriteXString(false);
            varXString = &e.altmodeAnim;
            varXStringWritten = ofill.Offset().AtOffset(i * 24u + 8u);
            WriteXString(false);
        }
    }
    if (asset->soundOverrides && asset->numSoundOverrides == 0)
    {
        m_stream->MarkFollowing(at(44u));
        m_stream->Align(4);
    }
    if (asset->soundOverrides && asset->numSoundOverrides > 0)
    {
        m_stream->MarkFollowing(at(44u));
        m_stream->Align(4);
        const auto ofill = m_stream->WriteWithFill(asset->numSoundOverrides * 16u);
        auto* od = static_cast<uint8_t*>(ofill.Offset().Offset());
        std::memset(od, 0, asset->numSoundOverrides * 16u);
        for (size_t i = 0; i < asset->numSoundOverrides; ++i)
        {
            const auto& e = asset->soundOverrides[i];
            WriteBE16(od, i * 16u, e.attachment1.fields);
            WriteBE16(od, i * 16u + 2u, e.attachment2.fields);
            WriteBE32(od, i * 16u + 12u, e.soundType);
        }
        for (size_t i = 0; i < asset->numSoundOverrides; ++i)
        {
            WriteWeaponSoundAlias(asset->soundOverrides[i].overrideSound, ofill.Offset().AtOffset(i * 16u + 4u));
            WriteWeaponSoundAlias(asset->soundOverrides[i].altmodeSound, ofill.Offset().AtOffset(i * 16u + 8u));
        }
    }
    if (asset->fxOverrides && asset->numFxOverrides == 0)
    {
        m_stream->MarkFollowing(at(52u));
        m_stream->Align(4);
    }
    if (asset->fxOverrides && asset->numFxOverrides > 0)
    {
        m_stream->MarkFollowing(at(52u));
        m_stream->Align(4);
        const auto ofill = m_stream->WriteWithFill(asset->numFxOverrides * 16u);
        auto* od = static_cast<uint8_t*>(ofill.Offset().Offset());
        std::memset(od, 0, asset->numFxOverrides * 16u);
        for (size_t i = 0; i < asset->numFxOverrides; ++i)
        {
            const auto& e = asset->fxOverrides[i];
            WriteBE16(od, i * 16u, e.attachment1.fields);
            WriteBE16(od, i * 16u + 2u, e.attachment2.fields);
            WriteBE32(od, i * 16u + 12u, e.fxType);
        }
        for (size_t i = 0; i < asset->numFxOverrides; ++i)
        {
            WriteAssetPtr_FxEffectDef(asset->fxOverrides[i].overrideFx, ofill.Offset().AtOffset(i * 16u + 4u));
            WriteAssetPtr_FxEffectDef(asset->fxOverrides[i].altmodeFx, ofill.Offset().AtOffset(i * 16u + 8u));
        }
    }
    if (asset->reloadOverrides && asset->numReloadStateTimerOverrides == 0)
    {
        m_stream->MarkFollowing(at(60u));
        m_stream->Align(4);
    }
    if (asset->reloadOverrides && asset->numReloadStateTimerOverrides > 0)
    {
        m_stream->MarkFollowing(at(60u));
        m_stream->Align(4);
        const auto ofill = m_stream->WriteWithFill(asset->numReloadStateTimerOverrides * 12u);
        auto* od = static_cast<uint8_t*>(ofill.Offset().Offset());
        for (size_t i = 0; i < asset->numReloadStateTimerOverrides; ++i)
        {
            const auto& e = asset->reloadOverrides[i];
            WriteBE16(od, i * 12u, e.attachment.fields);
            WriteBE16(od, i * 12u + 2u, e.opaque);
            WriteBE32S(od, i * 12u + 4u, e.reloadAddTime);
            WriteBE32S(od, i * 12u + 8u, e.reloadStartAddTime);
        }
    }
    if (asset->notetrackOverrides && asset->numNotetrackOverrides == 0)
    {
        m_stream->MarkFollowing(at(68u));
        m_stream->Align(4);
    }
    if (asset->notetrackOverrides && asset->numNotetrackOverrides > 0)
    {
        m_stream->MarkFollowing(at(68u));
        m_stream->Align(4);
        const auto ofill = m_stream->WriteWithFill(asset->numNotetrackOverrides * 12u);
        auto* od = static_cast<uint8_t*>(ofill.Offset().Offset());
        std::memset(od, 0, asset->numNotetrackOverrides * 12u);
        for (size_t i = 0; i < asset->numNotetrackOverrides; ++i)
        {
            WriteBE16(od, i * 12u, asset->notetrackOverrides[i].attachment.fields);
            WriteBE16(od, i * 12u + 2u, asset->notetrackOverrides[i].opaque);
        }
        for (size_t i = 0; i < asset->numNotetrackOverrides; ++i)
        {
            WriteWeaponScriptStringArray(asset->notetrackOverrides[i].notetrackSoundMapKeys, 24u, ofill.Offset().AtOffset(i * 12u + 4u));
            WriteWeaponScriptStringArray(asset->notetrackOverrides[i].notetrackSoundMapValues, 24u, ofill.Offset().AtOffset(i * 12u + 8u));
        }
    }

    str(asset->szAltWeaponName, 116u);
    WriteAssetPtr_Material(asset->killIcon, at(132u));
    WriteAssetPtr_Material(asset->dpadIcon, at(136u));
    WriteWeaponVec2Array(asset->aiVsAiAccuracyGraphKnots, asset->aiVsAiAccuracyGraphKnotCount, at(172u));
    WriteWeaponVec2Array(asset->aiVsPlayerAccuracyGraphKnots, asset->aiVsPlayerAccuracyGraphKnotCount, at(176u));
    m_stream->PopBlock();
}
