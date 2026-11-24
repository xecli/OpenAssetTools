#include "PcStructuresIW5Xenon.h"

#include "Game/IW5Xenon/Weapon/ScalarFieldsIW5Xenon.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

using namespace IW5Xenon;

namespace
{
    using scalar_fields::ReadScalars;

    // The sound fields from pickupSound to changeVariableZoomSound are 48 consecutive slots in both games.
    constexpr auto WEAPON_SOUND_COUNT = 48uz;
    static_assert(offsetof(IW5::WeaponDef, changeVariableZoomSound) - offsetof(IW5::WeaponDef, pickupSound)
                  == (WEAPON_SOUND_COUNT - 1u) * sizeof(IW5::SndAliasCustom));
    static_assert(std::tuple_size_v<decltype(WeaponDef::sounds)> == WEAPON_SOUND_COUNT);

    // The attachment of the Xbox 360 ReloadStateTimerEntry and NoteTrackToSoundEntry records is a 32-bit integer
    // holding the attachment combination in its low half; the loader keeps its two big-endian halves apart.
    IW5::WeaponAttachmentCombination CombinationFromInt(const std::uint16_t high, const std::uint16_t low)
    {
        IW5::WeaponAttachmentCombination combination{};
        combination.fields = high == 0u ? low : static_cast<std::uint16_t>(0u);
        return combination;
    }

    IW5::WeaponAttachmentCombination Combination(const WeaponAttachmentCombination& combination)
    {
        IW5::WeaponAttachmentCombination result{};
        result.fields = combination.fields;
        return result;
    }
} // namespace

namespace IW5Xenon
{
    IW5::XModel* PcStructureConverter::Model(const XModel* model)
    {
        if (!model)
            return nullptr;

        auto*& converted = m_converted[model];
        if (!converted)
        {
            auto* result = New<IW5::XModel>();
            result->name = model->name;
            converted = result;
        }

        return static_cast<IW5::XModel*>(converted);
    }

    IW5::XModel** PcStructureConverter::ModelArray(XModel* const* models, const std::size_t count)
    {
        if (!models)
            return nullptr;

        auto* result = New<IW5::XModel*>(count);
        for (auto i = 0uz; i < count; i++)
            result[i] = Model(models[i]);

        return result;
    }

    IW5::Material* PcStructureConverter::MaterialRef(const Material* material)
    {
        if (!material)
            return nullptr;

        auto*& converted = m_converted[material];
        if (!converted)
        {
            auto* result = New<IW5::Material>();
            result->info.name = material->name;
            converted = result;
        }

        return static_cast<IW5::Material*>(converted);
    }

    IW5::FxEffectDef* PcStructureConverter::Effect(const FxEffectDef* effect)
    {
        if (!effect)
            return nullptr;

        auto*& converted = m_converted[effect];
        if (!converted)
        {
            auto* result = New<IW5::FxEffectDef>();
            result->name = effect->name;
            converted = result;
        }

        return static_cast<IW5::FxEffectDef*>(converted);
    }

    IW5::PhysCollmap* PcStructureConverter::Collmap(const PhysCollmap* collmap)
    {
        if (!collmap)
            return nullptr;

        auto*& converted = m_converted[collmap];
        if (!converted)
        {
            auto* result = New<IW5::PhysCollmap>();
            result->name = collmap->name;
            converted = result;
        }

        return static_cast<IW5::PhysCollmap*>(converted);
    }

    IW5::SndAliasCustom PcStructureConverter::Sound(const char* soundName)
    {
        IW5::SndAliasCustom result{};
        if (!soundName)
            return result;

        auto* name = New<IW5::snd_alias_list_name>();
        name->soundName = soundName;
        result.name = name;
        return result;
    }

    IW5::SndAliasCustom PcStructureConverter::Sound(const WeaponSoundAlias& sound)
    {
        return Sound(sound.name ? sound.name->soundName : nullptr);
    }

    IW5::SndAliasCustom PcStructureConverter::Sound(const SoundAliasCustom& sound)
    {
        return Sound(sound.name ? sound.name->soundName : nullptr);
    }

    const IW5::TracerDef* PcStructureConverter::Convert(const TracerDef& tracer)
    {
        auto*& converted = m_converted[&tracer];
        if (converted)
            return static_cast<IW5::TracerDef*>(converted);

        auto* out = New<IW5::TracerDef>();
        converted = out;
        ReadScalars(*out, tracer.source.data());
        out->name = tracer.name;
        out->material = MaterialRef(tracer.material);
        return out;
    }

    const IW5::WeaponAttachment* PcStructureConverter::Convert(const WeaponAttachment& attachment)
    {
        auto*& converted = m_converted[&attachment];
        if (converted)
            return static_cast<IW5::WeaponAttachment*>(converted);

        auto* out = New<IW5::WeaponAttachment>();
        converted = out;
        ReadScalars(*out, attachment.source.data());

        out->szInternalName = attachment.szInternalName;
        out->szDisplayName = attachment.szDisplayName;
        out->worldModels = ModelArray(attachment.worldModels, 16u);
        out->viewModels = ModelArray(attachment.viewModels, 16u);
        out->reticleViewModels = ModelArray(attachment.reticleViewModels, 8u);

        const auto child = [this]<typename Out, typename In>(Out*& destination, const In* source) -> Out*
        {
            destination = nullptr;
            if (!source)
                return nullptr;

            destination = New<Out>();
            ReadScalars(*destination, source->source.data());
            return destination;
        };

        if (child(out->ammoGeneral, attachment.ammoGeneral) && attachment.ammoGeneral->tracerType)
            out->ammoGeneral->tracerType = const_cast<IW5::TracerDef*>(Convert(*attachment.ammoGeneral->tracerType));
        if (attachment.sight)
        {
            auto* sight = New<IW5::AttSight>();
            ReadScalars(*sight, attachment.sight->source.data());
            out->sight = reinterpret_cast<IW5::AttSight4*>(sight);
        }
        child(out->reload, attachment.reload);
        child(out->addOns, attachment.addOns);
        if (child(out->general, attachment.general))
        {
            out->general->reticleCenter = MaterialRef(attachment.general->reticleCenter);
            out->general->reticleSide = MaterialRef(attachment.general->reticleSide);
        }
        child(out->aimAssist, attachment.aimAssist);
        child(out->ammunition, attachment.ammunition);
        child(out->damage, attachment.damage);
        child(out->locationDamage, attachment.locationDamage);
        child(out->idleSettings, attachment.idleSettings);
        child(out->adsSettings, attachment.adsSettings);
        child(out->adsSettingsMain, attachment.adsSettingsMain);
        child(out->hipSpread, attachment.hipSpread);
        child(out->gunKick, attachment.gunKick);
        child(out->viewKick, attachment.viewKick);
        if (child(out->adsOverlay, attachment.adsOverlay))
        {
            out->adsOverlay->overlay.shader = MaterialRef(attachment.adsOverlay->shader);
            out->adsOverlay->overlay.shaderLowRes = MaterialRef(attachment.adsOverlay->shaderLowRes);
            out->adsOverlay->overlay.shaderEMP = MaterialRef(attachment.adsOverlay->shaderEMP);
            out->adsOverlay->overlay.shaderEMPLowRes = MaterialRef(attachment.adsOverlay->shaderEMPLowRes);
        }
        if (child(out->ui, attachment.ui))
        {
            out->ui->dpadIcon = MaterialRef(attachment.ui->dpadIcon);
            out->ui->ammoCounterIcon = MaterialRef(attachment.ui->ammoCounterIcon);
        }
        if (child(out->rumbles, attachment.rumbles))
        {
            out->rumbles->fireRumble = attachment.rumbles->fireRumble;
            out->rumbles->meleeImpactRumble = attachment.rumbles->meleeImpactRumble;
        }
        if (child(out->projectile, attachment.projectile))
        {
            const auto& projectile = *attachment.projectile;
            out->projectile->projectileModel = Model(projectile.projectileModel);
            out->projectile->projExplosionEffect = Effect(projectile.projExplosionEffect);
            out->projectile->projExplosionSound = Sound(projectile.projExplosionSound);
            out->projectile->projDudEffect = Effect(projectile.projDudEffect);
            out->projectile->projDudSound = Sound(projectile.projDudSound);
            out->projectile->projTrailEffect = Effect(projectile.projTrailEffect);
            out->projectile->projIgnitionEffect = Effect(projectile.projIgnitionEffect);
            out->projectile->projIgnitionSound = Sound(projectile.projIgnitionSound);
        }

        return out;
    }

    IW5::WeaponAttachment** PcStructureConverter::ConvertAttachmentArray(WeaponAttachment* const* attachments, const std::size_t count)
    {
        if (!attachments)
            return nullptr;

        auto* result = New<IW5::WeaponAttachment*>(count);
        for (auto i = 0uz; i < count; i++)
            result[i] = attachments[i] ? const_cast<IW5::WeaponAttachment*>(Convert(*attachments[i])) : nullptr;

        return result;
    }

    IW5::WeaponDef* PcStructureConverter::ConvertWeaponDef(const WeaponDef& weapon)
    {
        auto*& converted = m_converted[&weapon];
        if (converted)
            return static_cast<IW5::WeaponDef*>(converted);

        auto* out = New<IW5::WeaponDef>();
        converted = out;
        ReadScalars(*out, weapon.source.data());

        out->szOverlayName = weapon.szOverlayName;
        out->gunXModel = ModelArray(weapon.gunXModel, IW5::NUM_WEAP_ALTMODELS);
        out->handXModel = Model(weapon.handXModel);
        out->szXAnimsRightHanded = weapon.szXAnimsRightHanded;
        out->szXAnimsLeftHanded = weapon.szXAnimsLeftHanded;
        out->szModeName = weapon.szModeName;
        out->notetrackSoundMapKeys = weapon.notetrackSoundMapKeys;
        out->notetrackSoundMapValues = weapon.notetrackSoundMapValues;
        out->notetrackRumbleMapKeys = weapon.notetrackRumbleMapKeys;
        out->notetrackRumbleMapValues = weapon.notetrackRumbleMapValues;
        out->viewFlashEffect = Effect(weapon.viewFlashEffect);
        out->worldFlashEffect = Effect(weapon.worldFlashEffect);

        auto* sounds = &out->pickupSound;
        for (auto i = 0uz; i < WEAPON_SOUND_COUNT; i++)
            sounds[i] = Sound(weapon.sounds[i]);

        if (weapon.bounceSound)
        {
            out->bounceSound = New<IW5::SndAliasCustom>(IW5::SURF_TYPE_COUNT);
            for (auto i = 0uz; i < IW5::SURF_TYPE_COUNT; i++)
                out->bounceSound[i] = Sound(weapon.bounceSound[i]);
        }
        if (weapon.rollingSound)
        {
            out->rollingSound = New<IW5::SndAliasCustom>(IW5::SURF_TYPE_COUNT);
            for (auto i = 0uz; i < IW5::SURF_TYPE_COUNT; i++)
                out->rollingSound[i] = Sound(weapon.rollingSound[i]);
        }

        out->viewShellEjectEffect = Effect(weapon.viewShellEjectEffect);
        out->worldShellEjectEffect = Effect(weapon.worldShellEjectEffect);
        out->viewLastShotEjectEffect = Effect(weapon.viewLastShotEjectEffect);
        out->worldLastShotEjectEffect = Effect(weapon.worldLastShotEjectEffect);
        out->reticleCenter = MaterialRef(weapon.reticleCenter);
        out->reticleSide = MaterialRef(weapon.reticleSide);
        out->worldModel = ModelArray(weapon.worldModel, IW5::NUM_WEAP_ALTMODELS);
        out->worldClipModel = Model(weapon.worldClipModel);
        out->rocketModel = Model(weapon.rocketModel);
        out->knifeModel = Model(weapon.knifeModel);
        out->worldKnifeModel = Model(weapon.worldKnifeModel);
        out->hudIcon = MaterialRef(weapon.hudIcon);
        out->pickupIcon = MaterialRef(weapon.pickupIcon);
        out->ammoCounterIcon = MaterialRef(weapon.ammoCounterIcon);
        out->szAmmoName = weapon.szAmmoName;
        out->szClipName = weapon.szClipName;
        out->szSharedAmmoCapName = weapon.szSharedAmmoCapName;
        out->overlay.shader = MaterialRef(weapon.overlay.shader);
        out->overlay.shaderLowRes = MaterialRef(weapon.overlay.shaderLowRes);
        out->overlay.shaderEMP = MaterialRef(weapon.overlay.shaderEMP);
        out->overlay.shaderEMPLowRes = MaterialRef(weapon.overlay.shaderEMPLowRes);
        out->physCollmap = Collmap(weapon.physCollmap);
        out->projectileModel = Model(weapon.projectileModel);
        out->projExplosionEffect = Effect(weapon.projExplosionEffect);
        out->projDudEffect = Effect(weapon.projDudEffect);
        out->projExplosionSound = Sound(weapon.projExplosionSound);
        out->projDudSound = Sound(weapon.projDudSound);
        out->parallelBounce = weapon.parallelBounce;
        out->perpendicularBounce = weapon.perpendicularBounce;
        out->projTrailEffect = Effect(weapon.projTrailEffect);
        out->projBeaconEffect = Effect(weapon.projBeaconEffect);
        out->projIgnitionEffect = Effect(weapon.projIgnitionEffect);
        out->projIgnitionSound = Sound(weapon.projIgnitionSound);
        out->aiVsAiAccuracyGraphName = weapon.aiVsAiAccuracyGraphName;
        out->aiVsPlayerAccuracyGraphName = weapon.aiVsPlayerAccuracyGraphName;
        out->originalAiVsAiAccuracyGraphKnots = weapon.originalAiVsAiAccuracyGraphKnots;
        out->originalAiVsPlayerAccuracyGraphKnots = weapon.originalAiVsPlayerAccuracyGraphKnots;
        out->szUseHintString = weapon.szUseHintString;
        out->dropHintString = weapon.dropHintString;
        out->szScript = weapon.szScript;
        out->locationDamageMultipliers = weapon.locationDamageMultipliers;
        out->fireRumble = weapon.fireRumble;
        out->meleeImpactRumble = weapon.meleeImpactRumble;
        out->tracerType = weapon.tracerType ? const_cast<IW5::TracerDef*>(Convert(*weapon.tracerType)) : nullptr;
        out->turretOverheatSound = Sound(weapon.turretOverheatSound);
        out->turretOverheatEffect = Effect(weapon.turretOverheatEffect);
        out->turretBarrelSpinRumble = weapon.turretBarrelSpinRumble;
        out->turretBarrelSpinMaxSnd = Sound(weapon.turretBarrelSpinMaxSnd);
        for (auto i = 0uz; i < std::extent_v<decltype(IW5::WeaponDef::turretBarrelSpinUpSnd)>; i++)
            out->turretBarrelSpinUpSnd[i] = Sound(weapon.turretBarrelSpinUpSnd[i]);
        for (auto i = 0uz; i < std::extent_v<decltype(IW5::WeaponDef::turretBarrelSpinDownSnd)>; i++)
            out->turretBarrelSpinDownSnd[i] = Sound(weapon.turretBarrelSpinDownSnd[i]);
        out->missileConeSoundAlias = Sound(weapon.missileConeSoundAlias);
        out->missileConeSoundAliasAtBase = Sound(weapon.missileConeSoundAliasAtBase);
        out->stowOffsetModel = Model(weapon.stowOffsetModel);

        return out;
    }

    const IW5::WeaponCompleteDef* PcStructureConverter::Convert(const WeaponCompleteDef& weapon)
    {
        auto*& converted = m_converted[&weapon];
        if (converted)
            return static_cast<IW5::WeaponCompleteDef*>(converted);

        auto* out = New<IW5::WeaponCompleteDef>();
        converted = out;
        ReadScalars(*out, weapon.source.data());

        out->szInternalName = weapon.szInternalName;
        out->weapDef = weapon.weapDef ? ConvertWeaponDef(*weapon.weapDef) : nullptr;
        out->szDisplayName = weapon.szDisplayName;
        out->hideTags = weapon.hideTags;
        out->scopes = ConvertAttachmentArray(weapon.scopes, std::extent_v<decltype(IW5::WeaponFullDef::scopes)>);
        out->underBarrels = ConvertAttachmentArray(weapon.underBarrels, std::extent_v<decltype(IW5::WeaponFullDef::underBarrels)>);
        out->others = ConvertAttachmentArray(weapon.others, std::extent_v<decltype(IW5::WeaponFullDef::others)>);
        out->szXAnims = weapon.szXAnims;

        out->numAnimOverrides = weapon.animOverrides ? weapon.numAnimOverrides : 0u;
        if (out->numAnimOverrides)
        {
            out->animOverrides = New<IW5::AnimOverrideEntry>(out->numAnimOverrides);
            for (auto i = 0uz; i < out->numAnimOverrides; i++)
            {
                const auto& in = weapon.animOverrides[i];
                auto& entry = out->animOverrides[i];
                entry.attachment1 = Combination(in.attachment1);
                entry.attachment2 = Combination(in.attachment2);
                entry.overrideAnim = in.overrideAnim;
                entry.altmodeAnim = in.altmodeAnim;
                entry.animTreeType = static_cast<IW5::weapAnimFiles_t>(in.animTreeType);
                entry.animTime = in.animTime;
                entry.altTime = in.altTime;
            }
        }

        out->numSoundOverrides = weapon.soundOverrides ? weapon.numSoundOverrides : 0u;
        if (out->numSoundOverrides)
        {
            out->soundOverrides = New<IW5::SoundOverrideEntry>(out->numSoundOverrides);
            for (auto i = 0uz; i < out->numSoundOverrides; i++)
            {
                const auto& in = weapon.soundOverrides[i];
                auto& entry = out->soundOverrides[i];
                entry.attachment1 = Combination(in.attachment1);
                entry.attachment2 = Combination(in.attachment2);
                entry.overrideSound = Sound(in.overrideSound);
                entry.altmodeSound = Sound(in.altmodeSound);
                entry.soundType = static_cast<IW5::SoundOverrideTypes>(in.soundType);
            }
        }

        out->numFxOverrides = weapon.fxOverrides ? weapon.numFxOverrides : 0u;
        if (out->numFxOverrides)
        {
            out->fxOverrides = New<IW5::FxOverrideEntry>(out->numFxOverrides);
            for (auto i = 0uz; i < out->numFxOverrides; i++)
            {
                const auto& in = weapon.fxOverrides[i];
                auto& entry = out->fxOverrides[i];
                entry.attachment1 = Combination(in.attachment1);
                entry.attachment2 = Combination(in.attachment2);
                entry.overrideFx = Effect(in.overrideFx);
                entry.altmodeFx = Effect(in.altmodeFx);
                entry.fxType = static_cast<IW5::FxOverrideTypes>(in.fxType);
            }
        }

        out->numReloadStateTimerOverrides = weapon.reloadOverrides ? weapon.numReloadStateTimerOverrides : 0u;
        if (out->numReloadStateTimerOverrides)
        {
            out->reloadOverrides = New<IW5::ReloadStateTimerEntry>(out->numReloadStateTimerOverrides);
            for (auto i = 0uz; i < out->numReloadStateTimerOverrides; i++)
            {
                const auto& in = weapon.reloadOverrides[i];
                auto& entry = out->reloadOverrides[i];
                entry.attachment = CombinationFromInt(in.attachment.fields, in.opaque);
                entry.reloadAddTime = in.reloadAddTime;
                entry.reloadStartAddTime = in.reloadStartAddTime;
            }
        }

        out->numNotetrackOverrides = weapon.notetrackOverrides ? weapon.numNotetrackOverrides : 0u;
        if (out->numNotetrackOverrides)
        {
            out->notetrackOverrides = New<IW5::NoteTrackToSoundEntry>(out->numNotetrackOverrides);
            for (auto i = 0uz; i < out->numNotetrackOverrides; i++)
            {
                const auto& in = weapon.notetrackOverrides[i];
                auto& entry = out->notetrackOverrides[i];
                entry.attachment = CombinationFromInt(in.attachment.fields, in.opaque);
                entry.notetrackSoundMapKeys = in.notetrackSoundMapKeys;
                entry.notetrackSoundMapValues = in.notetrackSoundMapValues;
            }
        }

        out->szAltWeaponName = weapon.szAltWeaponName;
        out->killIcon = MaterialRef(weapon.killIcon);
        out->dpadIcon = MaterialRef(weapon.dpadIcon);
        out->aiVsAiAccuracyGraphKnots = weapon.aiVsAiAccuracyGraphKnots;
        out->aiVsPlayerAccuracyGraphKnots = weapon.aiVsPlayerAccuracyGraphKnots;

        return out;
    }

    const IW5::VehicleDef* PcStructureConverter::Convert(const Vehicle& vehicle)
    {
        auto*& converted = m_converted[&vehicle];
        if (converted)
            return static_cast<IW5::VehicleDef*>(converted);

        auto* out = New<IW5::VehicleDef>();
        converted = out;
        ReadScalars(*out, vehicle.source.data());

        out->name = vehicle.name;
        out->useHintString = vehicle.useHintString;
        out->vehPhysDef.physPresetName = vehicle.physPresetName;
        out->vehPhysDef.physPreset = vehicle.physPreset;
        out->vehPhysDef.accelGraphName = vehicle.accelGraphName;
        out->turretWeaponName = vehicle.turretWeaponName;
        out->turretWeapon = vehicle.turretWeapon ? const_cast<IW5::WeaponCompleteDef*>(Convert(*vehicle.turretWeapon)) : nullptr;
        out->turretSpinSnd = Sound(vehicle.turretSpinSnd);
        out->turretStopSnd = Sound(vehicle.turretStopSnd);
        for (auto i = 0uz; i < std::extent_v<decltype(IW5::VehicleDef::trophyTags)>; i++)
            out->trophyTags[i] = vehicle.trophyTags[i];
        out->trophyExplodeFx = Effect(vehicle.trophyExplodeFx);
        out->trophyFlashFx = Effect(vehicle.trophyFlashFx);
        out->compassFriendlyIcon = MaterialRef(vehicle.compassFriendlyIcon);
        out->compassEnemyIcon = MaterialRef(vehicle.compassEnemyIcon);
        out->compassFriendlyAltIcon = MaterialRef(vehicle.compassFriendlyAltIcon);
        out->compassEnemyAltIcon = MaterialRef(vehicle.compassEnemyAltIcon);
        out->idleLowSnd = Sound(vehicle.idleLowSnd);
        out->idleHighSnd = Sound(vehicle.idleHighSnd);
        out->engineLowSnd = Sound(vehicle.engineLowSnd);
        out->engineHighSnd = Sound(vehicle.engineHighSnd);
        out->audioOriginTag = vehicle.audioOriginTag;
        out->idleLowSndAlt = Sound(vehicle.idleLowSndAlt);
        out->idleHighSndAlt = Sound(vehicle.idleHighSndAlt);
        out->engineLowSndAlt = Sound(vehicle.engineLowSndAlt);
        out->engineHighSndAlt = Sound(vehicle.engineHighSndAlt);
        out->audioOriginTagAlt = vehicle.audioOriginTagAlt;
        out->turretSpinSndAlt = Sound(vehicle.turretSpinSndAlt);
        out->turretStopSndAlt = Sound(vehicle.turretStopSndAlt);
        out->engineStartUpSnd = Sound(vehicle.engineStartUpSnd);
        out->engineShutdownSnd = Sound(vehicle.engineShutdownSnd);
        out->engineIdleSnd = Sound(vehicle.engineIdleSnd);
        out->engineSustainSnd = Sound(vehicle.engineSustainSnd);
        out->engineRampUpSnd = Sound(vehicle.engineRampUpSnd);
        out->engineRampDownSnd = Sound(vehicle.engineRampDownSnd);
        out->suspensionSoftSnd = Sound(vehicle.suspensionSoftSnd);
        out->suspensionHardSnd = Sound(vehicle.suspensionHardSnd);
        out->collisionSnd = Sound(vehicle.collisionSnd);
        out->speedSnd = Sound(vehicle.speedSnd);
        out->surfaceSndPrefix = vehicle.surfaceSndPrefix;
        for (auto i = 0uz; i < VEHICLE_SURFACE_SND_COUNT; i++)
            out->surfaceSnds[i] = Sound(vehicle.surfaceSnds[i]);

        return out;
    }
} // namespace IW5Xenon
