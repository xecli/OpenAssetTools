#pragma once

#include "Game/IW5Xenon/FxTypesIW5Xenon.h"
#include "Game/IW5Xenon/MaterialTypesIW5Xenon.h"
#include "Game/IW5Xenon/ModelTypesIW5Xenon.h"
#include "Game/IW5Xenon/PhysicsTypesIW5Xenon.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace IW5Xenon
{
    struct TracerDef;
    struct Sound;

    struct AttAmmoGeneral
    {
        std::array<std::uint8_t, 0x18u> source{};
        TracerDef* tracerType{};
    };

    struct AttSight
    {
        std::array<std::uint8_t, 0x07u> source{};
    };

    struct AttReload
    {
        std::array<std::uint8_t, 0x02u> source{};
    };

    struct AttAddOns
    {
        std::array<std::uint8_t, 0x02u> source{};
    };

    struct AttGeneral
    {
        std::array<std::uint8_t, 0x20u> source{};
        Material* reticleCenter{};
        Material* reticleSide{};
    };

    struct AttAimAssist
    {
        std::array<std::uint8_t, 0x0Cu> source{};
    };

    struct AttAmmunition
    {
        std::array<std::uint8_t, 0x18u> source{};
    };

    struct AttDamage
    {
        std::array<std::uint8_t, 0x1Cu> source{};
    };

    struct AttLocationDamage
    {
        std::array<std::uint8_t, 0x4Cu> source{};
    };

    struct AttIdleSettings
    {
        std::array<std::uint8_t, 0x18u> source{};
    };

    struct AttADSSettings
    {
        std::array<std::uint8_t, 0x38u> source{};
    };

    struct AttHipSpread
    {
        std::array<std::uint8_t, 0x30u> source{};
    };

    struct AttGunKick
    {
        std::array<std::uint8_t, 0x50u> source{};
    };

    struct AttViewKick
    {
        std::array<std::uint8_t, 0x28u> source{};
    };

    struct AttADSOverlay
    {
        std::array<std::uint8_t, 0x28u> source{};
        Material* shader{};
        Material* shaderLowRes{};
        Material* shaderEMP{};
        Material* shaderEMPLowRes{};
    };

    struct AttUI
    {
        std::array<std::uint8_t, 0x14u> source{};
        Material* dpadIcon{};
        Material* ammoCounterIcon{};
    };

    struct AttRumbles
    {
        std::array<std::uint8_t, 0x08u> source{};
        const char* fireRumble{};
        const char* meleeImpactRumble{};
    };

    struct SoundAliasCustomName
    {
        const char* soundName{};
        std::array<std::uint8_t, 4u> source{};
    };

    struct SoundAliasCustom
    {
        std::array<std::uint8_t, 4u> source{};
        SoundAliasCustomName* name{};
        Sound* sound{};
    };

    struct AttProjectile
    {
        std::array<std::uint8_t, 0x5Cu> source{};
        XModel* projectileModel{};
        FxEffectDef* projExplosionEffect{};
        FxEffectDef* projDudEffect{};
        FxEffectDef* projTrailEffect{};
        FxEffectDef* projIgnitionEffect{};
        SoundAliasCustom projExplosionSound{};
        SoundAliasCustom projDudSound{};
        SoundAliasCustom projIgnitionSound{};
    };

    struct WeaponAttachment
    {
        std::array<std::uint8_t, 0xA4u> source{};
        const char* szInternalName{};
        const char* szDisplayName{};
        std::uint32_t type{};
        std::uint32_t weaponType{};
        std::uint32_t weapClass{};
        XModel** worldModels{};
        XModel** viewModels{};
        XModel** reticleViewModels{};
        AttAmmoGeneral* ammoGeneral{};
        AttSight* sight{};
        AttReload* reload{};
        AttAddOns* addOns{};
        AttGeneral* general{};
        AttAimAssist* aimAssist{};
        AttAmmunition* ammunition{};
        AttDamage* damage{};
        AttLocationDamage* locationDamage{};
        AttIdleSettings* idleSettings{};
        AttADSSettings* adsSettings{};
        AttADSSettings* adsSettingsMain{};
        AttHipSpread* hipSpread{};
        AttGunKick* gunKick{};
        AttViewKick* viewKick{};
        AttADSOverlay* adsOverlay{};
        AttUI* ui{};
        AttRumbles* rumbles{};
        AttProjectile* projectile{};
        std::uint32_t loadIndex{};
        bool hideIronSightsWithThisAttachment{};
        bool shareAmmoWithAlt{};
        std::array<float, 12u> scales{};
    };

    static constexpr std::size_t WEAPON_ATTACHMENT_WIRE_SIZE = 0xA4u;
    static constexpr std::size_t ATT_PROJECTILE_WIRE_SIZE = 0x5Cu;
    static_assert(WeaponAttachment{}.source.size() == WEAPON_ATTACHMENT_WIRE_SIZE);
    static_assert(AttProjectile{}.source.size() == ATT_PROJECTILE_WIRE_SIZE);

    // The TU24 weapon reader consumes this as one reusable 32-bit selector
    // followed by an XString. It is intentionally separate from AudioTypes'
    // SoundAlias, whose payload is a full sound-bank record.
    struct WeaponSoundAliasName
    {
        const char* soundName;
    };

    struct WeaponSoundAlias
    {
        WeaponSoundAliasName* name;
    };

    struct TracerDef
    {
        std::array<std::uint8_t, 112u> source;
        const char* name;
        Material* material;
        std::uint32_t drawInterval;
        float speed;
        float beamLength;
        float beamWidth;
        float screwRadius;
        float screwDist;
        float colors[5][4];
    };

    struct WeaponAttachmentCombination
    {
        std::uint16_t fields;
    };

    struct AnimOverrideEntry
    {
        WeaponAttachmentCombination attachment1;
        WeaponAttachmentCombination attachment2;
        const char* overrideAnim;
        const char* altmodeAnim;
        std::uint32_t animTreeType;
        std::int32_t animTime;
        std::int32_t altTime;
    };

    struct SoundOverrideEntry
    {
        WeaponAttachmentCombination attachment1;
        WeaponAttachmentCombination attachment2;
        WeaponSoundAlias overrideSound;
        WeaponSoundAlias altmodeSound;
        std::uint32_t soundType;
    };

    struct FxOverrideEntry
    {
        WeaponAttachmentCombination attachment1;
        WeaponAttachmentCombination attachment2;
        FxEffectDef* overrideFx;
        FxEffectDef* altmodeFx;
        std::uint32_t fxType;
    };

    struct ReloadStateTimerEntry
    {
        WeaponAttachmentCombination attachment;
        std::uint16_t opaque;
        std::int32_t reloadAddTime;
        std::int32_t reloadStartAddTime;
    };

    struct NoteTrackToSoundEntry
    {
        WeaponAttachmentCombination attachment;
        std::uint16_t opaque;
        IW5::ScriptString* notetrackSoundMapKeys;
        IW5::ScriptString* notetrackSoundMapValues;
    };

    struct WeaponOverlay
    {
        Material* shader;
        Material* shaderLowRes;
        Material* shaderEMP;
        Material* shaderEMPLowRes;
        std::uint32_t reticle;
        float width;
        float height;
        float widthSplitscreen;
        float heightSplitscreen;
        std::uint32_t interfaceType;
    };

    struct WeaponDef
    {
        std::array<std::uint8_t, 1956u> source;
        const char* szOverlayName;
        XModel** gunXModel;
        XModel* handXModel;
        const char** szXAnimsRightHanded;
        const char** szXAnimsLeftHanded;
        const char* szModeName;
        IW5::ScriptString* notetrackSoundMapKeys;
        IW5::ScriptString* notetrackSoundMapValues;
        IW5::ScriptString* notetrackRumbleMapKeys;
        IW5::ScriptString* notetrackRumbleMapValues;
        FxEffectDef* viewFlashEffect;
        FxEffectDef* worldFlashEffect;
        std::array<WeaponSoundAlias, 48u> sounds;
        WeaponSoundAlias* bounceSound;
        WeaponSoundAlias* rollingSound;
        FxEffectDef* viewShellEjectEffect;
        FxEffectDef* worldShellEjectEffect;
        FxEffectDef* viewLastShotEjectEffect;
        FxEffectDef* worldLastShotEjectEffect;
        Material* reticleCenter;
        Material* reticleSide;
        XModel** worldModel;
        XModel* worldClipModel;
        XModel* rocketModel;
        XModel* knifeModel;
        XModel* worldKnifeModel;
        Material* hudIcon;
        Material* pickupIcon;
        Material* ammoCounterIcon;
        const char* szAmmoName;
        const char* szClipName;
        const char* szSharedAmmoCapName;
        WeaponOverlay overlay;
        PhysCollmap* physCollmap;
        XModel* projectileModel;
        FxEffectDef* projExplosionEffect;
        FxEffectDef* projDudEffect;
        WeaponSoundAlias projExplosionSound;
        WeaponSoundAlias projDudSound;
        float* parallelBounce;
        float* perpendicularBounce;
        FxEffectDef* projTrailEffect;
        FxEffectDef* projBeaconEffect;
        FxEffectDef* projIgnitionEffect;
        WeaponSoundAlias projIgnitionSound;
        const char* aiVsAiAccuracyGraphName;
        const char* aiVsPlayerAccuracyGraphName;
        IW5::vec2_t* originalAiVsAiAccuracyGraphKnots;
        IW5::vec2_t* originalAiVsPlayerAccuracyGraphKnots;
        const char* szUseHintString;
        const char* dropHintString;
        const char* szScript;
        float* locationDamageMultipliers;
        const char* fireRumble;
        const char* meleeImpactRumble;
        TracerDef* tracerType;
        WeaponSoundAlias turretOverheatSound;
        FxEffectDef* turretOverheatEffect;
        const char* turretBarrelSpinRumble;
        WeaponSoundAlias turretBarrelSpinMaxSnd;
        std::array<WeaponSoundAlias, 4u> turretBarrelSpinUpSnd;
        std::array<WeaponSoundAlias, 4u> turretBarrelSpinDownSnd;
        WeaponSoundAlias missileConeSoundAlias;
        WeaponSoundAlias missileConeSoundAliasAtBase;
        XModel* stowOffsetModel;

        [[nodiscard]] std::uint32_t U32(const std::size_t offset) const
        {
            return (std::uint32_t(source[offset]) << 24u) | (std::uint32_t(source[offset + 1u]) << 16u) | (std::uint32_t(source[offset + 2u]) << 8u)
                   | source[offset + 3u];
        }

        [[nodiscard]] std::int32_t S32(const std::size_t offset) const
        {
            return static_cast<std::int32_t>(U32(offset));
        }

        [[nodiscard]] float F32(const std::size_t offset) const
        {
            const auto bits = U32(offset);
            float value{};
            std::memcpy(&value, &bits, sizeof(value));
            return value;
        }

        [[nodiscard]] std::uint32_t PlayerAnimType() const
        {
            return U32(40u);
        }

        [[nodiscard]] std::int32_t ReticleCenterSize() const
        {
            return S32(304u);
        }

        [[nodiscard]] std::int32_t Damage() const
        {
            return S32(568u);
        }
    };

    struct WeaponCompleteDef
    {
        std::array<std::uint8_t, 184u> source;
        const char* szInternalName;
        WeaponDef* weapDef;
        const char* szDisplayName;
        IW5::ScriptString* hideTags;
        // Attachment bodies are decoded by the Xenon attachment loader. The
        // weapon reader still keeps its array route fail-closed because its
        // attachment array body contract is not known.
        WeaponAttachment** scopes;
        WeaponAttachment** underBarrels;
        WeaponAttachment** others;
        const char** szXAnims;
        std::uint32_t numAnimOverrides;
        AnimOverrideEntry* animOverrides;
        std::uint32_t numSoundOverrides;
        SoundOverrideEntry* soundOverrides;
        std::uint32_t numFxOverrides;
        FxOverrideEntry* fxOverrides;
        std::uint32_t numReloadStateTimerOverrides;
        ReloadStateTimerEntry* reloadOverrides;
        std::uint32_t numNotetrackOverrides;
        NoteTrackToSoundEntry* notetrackOverrides;
        std::uint16_t aiVsAiAccuracyGraphKnotCount;
        std::uint16_t aiVsPlayerAccuracyGraphKnotCount;
        IW5::vec2_t* aiVsAiAccuracyGraphKnots;
        IW5::vec2_t* aiVsPlayerAccuracyGraphKnots;
        Material* killIcon;
        Material* dpadIcon;
        const char* szAltWeaponName;

        [[nodiscard]] std::uint32_t U32(const std::size_t offset) const
        {
            return (std::uint32_t(source[offset]) << 24u) | (std::uint32_t(source[offset + 1u]) << 16u) | (std::uint32_t(source[offset + 2u]) << 8u)
                   | source[offset + 3u];
        }

        [[nodiscard]] std::int32_t S32(const std::size_t offset) const
        {
            return static_cast<std::int32_t>(U32(offset));
        }

        [[nodiscard]] float F32(const std::size_t offset) const
        {
            const auto bits = U32(offset);
            float value{};
            std::memcpy(&value, &bits, sizeof(value));
            return value;
        }

        [[nodiscard]] float AdsZoomFov() const
        {
            return F32(72u);
        }

        [[nodiscard]] std::int32_t AdsTransInTime() const
        {
            return S32(76u);
        }

        [[nodiscard]] std::int32_t ClipSize() const
        {
            return S32(84u);
        }

        [[nodiscard]] std::uint32_t ImpactType() const
        {
            return U32(88u);
        }
    };
} // namespace IW5Xenon
