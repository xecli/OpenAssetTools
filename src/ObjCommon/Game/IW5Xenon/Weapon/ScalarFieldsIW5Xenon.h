#pragma once

#include "Game/IW5/IW5.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

// The scalar fields of the IW5 Xbox 360 weapon, attachment, tracer and vehicle records, with their offsets.
//
// The field layouts are the Xbox 360 type records of the Modern Warfare 3 build 419 program database:
// WeaponCompleteDef (0xB8), WeaponDef (0x7A4), WeaponAttachment (0xA4) and its Att* children, TracerDef (0x70)
// and VehicleDef (0x3FC). The records name and order their fields like the IW5 structures, so each scalar is the
// big-endian value at its record offset of the IW5 field of the same name.
namespace IW5Xenon::scalar_fields
{
    template<typename T> void ReadBigEndian(T& out, const std::uint8_t* wire)
    {
        if constexpr (std::is_array_v<T>)
        {
            for (auto i = 0uz; i < std::extent_v<T>; i++)
                ReadBigEndian(out[i], wire + i * sizeof(out[0]));
        }
        else if constexpr (std::is_same_v<T, bool>)
        {
            out = wire[0] != 0u;
        }
        else
        {
            static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>);
            static_assert(sizeof(T) == 1u || sizeof(T) == 2u || sizeof(T) == 4u);

            std::uint32_t value = 0u;
            for (auto i = 0uz; i < sizeof(T); i++)
                value = (value << 8u) | wire[i];

            if constexpr (sizeof(T) == 1u)
            {
                const auto narrow = static_cast<std::uint8_t>(value);
                std::memcpy(&out, &narrow, sizeof(T));
            }
            else if constexpr (sizeof(T) == 2u)
            {
                const auto narrow = static_cast<std::uint16_t>(value);
                std::memcpy(&out, &narrow, sizeof(T));
            }
            else
            {
                std::memcpy(&out, &value, sizeof(T));
            }
        }
    }

    template<typename T> void WriteBigEndian(const T& in, std::uint8_t* wire)
    {
        if constexpr (std::is_array_v<T>)
        {
            for (auto i = 0uz; i < std::extent_v<T>; i++)
                WriteBigEndian(in[i], wire + i * sizeof(in[0]));
        }
        else if constexpr (std::is_same_v<T, bool>)
        {
            wire[0] = in ? 1u : 0u;
        }
        else
        {
            static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>);
            static_assert(sizeof(T) == 1u || sizeof(T) == 2u || sizeof(T) == 4u);

            std::uint32_t value = 0u;
            if constexpr (sizeof(T) == 1u)
            {
                std::uint8_t narrow;
                std::memcpy(&narrow, &in, sizeof(T));
                value = narrow;
            }
            else if constexpr (sizeof(T) == 2u)
            {
                std::uint16_t narrow;
                std::memcpy(&narrow, &in, sizeof(T));
                value = narrow;
            }
            else
            {
                std::memcpy(&value, &in, sizeof(T));
            }

            for (auto i = 0uz; i < sizeof(T); i++)
                wire[i] = static_cast<std::uint8_t>(value >> (8u * (sizeof(T) - 1u - i)));
        }
    }

    // Visits one IW5 field with its Xbox 360 record offset. The size is the field size of the Xbox 360 type record
    // and must match the IW5 field.
#define XENON_SCALAR_FIELD(member, offset, size)                                                                                                               \
    static_assert(sizeof(out.member) == (size));                                                                                                               \
    field(out.member, static_cast<std::size_t>(offset))

    // Scalar fields of the Xbox 360 type records (Modern Warfare 3 build 419 program database), in record order.
    // Pointer fields are not part of these lists; they come from the loaded asset.

    // WeaponDef: wire size 0x7A4, 383 scalar fields
    template<typename Visitor> void VisitScalars(IW5::WeaponDef& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(playerAnimType, 0x028, 4);
        XENON_SCALAR_FIELD(weapType, 0x02C, 4);
        XENON_SCALAR_FIELD(weapClass, 0x030, 4);
        XENON_SCALAR_FIELD(penetrateType, 0x034, 4);
        XENON_SCALAR_FIELD(inventoryType, 0x038, 4);
        XENON_SCALAR_FIELD(fireType, 0x03C, 4);
        XENON_SCALAR_FIELD(offhandClass, 0x040, 4);
        XENON_SCALAR_FIELD(stance, 0x044, 4);
        XENON_SCALAR_FIELD(iReticleCenterSize, 0x130, 4);
        XENON_SCALAR_FIELD(iReticleSideSize, 0x134, 4);
        XENON_SCALAR_FIELD(iReticleMinOfs, 0x138, 4);
        XENON_SCALAR_FIELD(activeReticleType, 0x13C, 4);
        XENON_SCALAR_FIELD(vStandMove, 0x140, 12);
        XENON_SCALAR_FIELD(vStandRot, 0x14C, 12);
        XENON_SCALAR_FIELD(strafeMove, 0x158, 12);
        XENON_SCALAR_FIELD(strafeRot, 0x164, 12);
        XENON_SCALAR_FIELD(vDuckedOfs, 0x170, 12);
        XENON_SCALAR_FIELD(vDuckedMove, 0x17C, 12);
        XENON_SCALAR_FIELD(vDuckedRot, 0x188, 12);
        XENON_SCALAR_FIELD(vProneOfs, 0x194, 12);
        XENON_SCALAR_FIELD(vProneMove, 0x1A0, 12);
        XENON_SCALAR_FIELD(vProneRot, 0x1AC, 12);
        XENON_SCALAR_FIELD(fPosMoveRate, 0x1B8, 4);
        XENON_SCALAR_FIELD(fPosProneMoveRate, 0x1BC, 4);
        XENON_SCALAR_FIELD(fStandMoveMinSpeed, 0x1C0, 4);
        XENON_SCALAR_FIELD(fDuckedMoveMinSpeed, 0x1C4, 4);
        XENON_SCALAR_FIELD(fProneMoveMinSpeed, 0x1C8, 4);
        XENON_SCALAR_FIELD(fPosRotRate, 0x1CC, 4);
        XENON_SCALAR_FIELD(fPosProneRotRate, 0x1D0, 4);
        XENON_SCALAR_FIELD(fStandRotMinSpeed, 0x1D4, 4);
        XENON_SCALAR_FIELD(fDuckedRotMinSpeed, 0x1D8, 4);
        XENON_SCALAR_FIELD(fProneRotMinSpeed, 0x1DC, 4);
        XENON_SCALAR_FIELD(hudIconRatio, 0x1F8, 4);
        XENON_SCALAR_FIELD(pickupIconRatio, 0x200, 4);
        XENON_SCALAR_FIELD(ammoCounterIconRatio, 0x208, 4);
        XENON_SCALAR_FIELD(ammoCounterClip, 0x20C, 4);
        XENON_SCALAR_FIELD(iStartAmmo, 0x210, 4);
        XENON_SCALAR_FIELD(iAmmoIndex, 0x218, 4);
        XENON_SCALAR_FIELD(iClipIndex, 0x220, 4);
        XENON_SCALAR_FIELD(iMaxAmmo, 0x224, 4);
        XENON_SCALAR_FIELD(shotCount, 0x228, 4);
        XENON_SCALAR_FIELD(iSharedAmmoCapIndex, 0x230, 4);
        XENON_SCALAR_FIELD(iSharedAmmoCap, 0x234, 4);
        XENON_SCALAR_FIELD(damage, 0x238, 4);
        XENON_SCALAR_FIELD(playerDamage, 0x23C, 4);
        XENON_SCALAR_FIELD(iMeleeDamage, 0x240, 4);
        XENON_SCALAR_FIELD(iDamageType, 0x244, 4);
        XENON_SCALAR_FIELD(stateTimers.iFireDelay, 0x248, 4);
        XENON_SCALAR_FIELD(stateTimers.iMeleeDelay, 0x24C, 4);
        XENON_SCALAR_FIELD(stateTimers.meleeChargeDelay, 0x250, 4);
        XENON_SCALAR_FIELD(stateTimers.iDetonateDelay, 0x254, 4);
        XENON_SCALAR_FIELD(stateTimers.iRechamberTime, 0x258, 4);
        XENON_SCALAR_FIELD(stateTimers.rechamberTimeOneHanded, 0x25C, 4);
        XENON_SCALAR_FIELD(stateTimers.iRechamberBoltTime, 0x260, 4);
        XENON_SCALAR_FIELD(stateTimers.iHoldFireTime, 0x264, 4);
        XENON_SCALAR_FIELD(stateTimers.iDetonateTime, 0x268, 4);
        XENON_SCALAR_FIELD(stateTimers.iMeleeTime, 0x26C, 4);
        XENON_SCALAR_FIELD(stateTimers.meleeChargeTime, 0x270, 4);
        XENON_SCALAR_FIELD(stateTimers.iReloadTime, 0x274, 4);
        XENON_SCALAR_FIELD(stateTimers.reloadShowRocketTime, 0x278, 4);
        XENON_SCALAR_FIELD(stateTimers.iReloadEmptyTime, 0x27C, 4);
        XENON_SCALAR_FIELD(stateTimers.iReloadAddTime, 0x280, 4);
        XENON_SCALAR_FIELD(stateTimers.iReloadStartTime, 0x284, 4);
        XENON_SCALAR_FIELD(stateTimers.iReloadStartAddTime, 0x288, 4);
        XENON_SCALAR_FIELD(stateTimers.iReloadEndTime, 0x28C, 4);
        XENON_SCALAR_FIELD(stateTimers.iDropTime, 0x290, 4);
        XENON_SCALAR_FIELD(stateTimers.iRaiseTime, 0x294, 4);
        XENON_SCALAR_FIELD(stateTimers.iAltDropTime, 0x298, 4);
        XENON_SCALAR_FIELD(stateTimers.quickDropTime, 0x29C, 4);
        XENON_SCALAR_FIELD(stateTimers.quickRaiseTime, 0x2A0, 4);
        XENON_SCALAR_FIELD(stateTimers.iBreachRaiseTime, 0x2A4, 4);
        XENON_SCALAR_FIELD(stateTimers.iEmptyRaiseTime, 0x2A8, 4);
        XENON_SCALAR_FIELD(stateTimers.iEmptyDropTime, 0x2AC, 4);
        XENON_SCALAR_FIELD(stateTimers.sprintInTime, 0x2B0, 4);
        XENON_SCALAR_FIELD(stateTimers.sprintLoopTime, 0x2B4, 4);
        XENON_SCALAR_FIELD(stateTimers.sprintOutTime, 0x2B8, 4);
        XENON_SCALAR_FIELD(stateTimers.stunnedTimeBegin, 0x2BC, 4);
        XENON_SCALAR_FIELD(stateTimers.stunnedTimeLoop, 0x2C0, 4);
        XENON_SCALAR_FIELD(stateTimers.stunnedTimeEnd, 0x2C4, 4);
        XENON_SCALAR_FIELD(stateTimers.nightVisionWearTime, 0x2C8, 4);
        XENON_SCALAR_FIELD(stateTimers.nightVisionWearTimeFadeOutEnd, 0x2CC, 4);
        XENON_SCALAR_FIELD(stateTimers.nightVisionWearTimePowerUp, 0x2D0, 4);
        XENON_SCALAR_FIELD(stateTimers.nightVisionRemoveTime, 0x2D4, 4);
        XENON_SCALAR_FIELD(stateTimers.nightVisionRemoveTimePowerDown, 0x2D8, 4);
        XENON_SCALAR_FIELD(stateTimers.nightVisionRemoveTimeFadeInStart, 0x2DC, 4);
        XENON_SCALAR_FIELD(stateTimers.fuseTime, 0x2E0, 4);
        XENON_SCALAR_FIELD(stateTimers.aiFuseTime, 0x2E4, 4);
        XENON_SCALAR_FIELD(stateTimers.blastFrontTime, 0x2E8, 4);
        XENON_SCALAR_FIELD(stateTimers.blastRightTime, 0x2EC, 4);
        XENON_SCALAR_FIELD(stateTimers.blastBackTime, 0x2F0, 4);
        XENON_SCALAR_FIELD(stateTimers.blastLeftTime, 0x2F4, 4);
        XENON_SCALAR_FIELD(stateTimers.raiseInterruptableTime, 0x2F8, 4);
        XENON_SCALAR_FIELD(stateTimers.firstRaiseInterruptableTime, 0x2FC, 4);
        XENON_SCALAR_FIELD(stateTimers.reloadInterruptableTime, 0x300, 4);
        XENON_SCALAR_FIELD(stateTimers.reloadEmptyInterruptableTime, 0x304, 4);
        XENON_SCALAR_FIELD(stateTimers.fireInterruptableTime, 0x308, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iFireDelay, 0x30C, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iMeleeDelay, 0x310, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.meleeChargeDelay, 0x314, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iDetonateDelay, 0x318, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iRechamberTime, 0x31C, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.rechamberTimeOneHanded, 0x320, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iRechamberBoltTime, 0x324, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iHoldFireTime, 0x328, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iDetonateTime, 0x32C, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iMeleeTime, 0x330, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.meleeChargeTime, 0x334, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iReloadTime, 0x338, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.reloadShowRocketTime, 0x33C, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iReloadEmptyTime, 0x340, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iReloadAddTime, 0x344, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iReloadStartTime, 0x348, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iReloadStartAddTime, 0x34C, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iReloadEndTime, 0x350, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iDropTime, 0x354, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iRaiseTime, 0x358, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iAltDropTime, 0x35C, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.quickDropTime, 0x360, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.quickRaiseTime, 0x364, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iBreachRaiseTime, 0x368, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iEmptyRaiseTime, 0x36C, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.iEmptyDropTime, 0x370, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.sprintInTime, 0x374, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.sprintLoopTime, 0x378, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.sprintOutTime, 0x37C, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.stunnedTimeBegin, 0x380, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.stunnedTimeLoop, 0x384, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.stunnedTimeEnd, 0x388, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.nightVisionWearTime, 0x38C, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.nightVisionWearTimeFadeOutEnd, 0x390, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.nightVisionWearTimePowerUp, 0x394, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.nightVisionRemoveTime, 0x398, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.nightVisionRemoveTimePowerDown, 0x39C, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.nightVisionRemoveTimeFadeInStart, 0x3A0, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.fuseTime, 0x3A4, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.aiFuseTime, 0x3A8, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.blastFrontTime, 0x3AC, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.blastRightTime, 0x3B0, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.blastBackTime, 0x3B4, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.blastLeftTime, 0x3B8, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.raiseInterruptableTime, 0x3BC, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.firstRaiseInterruptableTime, 0x3C0, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.reloadInterruptableTime, 0x3C4, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.reloadEmptyInterruptableTime, 0x3C8, 4);
        XENON_SCALAR_FIELD(akimboStateTimers.fireInterruptableTime, 0x3CC, 4);
        XENON_SCALAR_FIELD(autoAimRange, 0x3D0, 4);
        XENON_SCALAR_FIELD(aimAssistRange, 0x3D4, 4);
        XENON_SCALAR_FIELD(aimAssistRangeAds, 0x3D8, 4);
        XENON_SCALAR_FIELD(aimPadding, 0x3DC, 4);
        XENON_SCALAR_FIELD(enemyCrosshairRange, 0x3E0, 4);
        XENON_SCALAR_FIELD(moveSpeedScale, 0x3E4, 4);
        XENON_SCALAR_FIELD(adsMoveSpeedScale, 0x3E8, 4);
        XENON_SCALAR_FIELD(sprintDurationScale, 0x3EC, 4);
        XENON_SCALAR_FIELD(fAdsZoomInFrac, 0x3F0, 4);
        XENON_SCALAR_FIELD(fAdsZoomOutFrac, 0x3F4, 4);
        XENON_SCALAR_FIELD(overlay.reticle, 0x408, 4);
        XENON_SCALAR_FIELD(overlay.width, 0x40C, 4);
        XENON_SCALAR_FIELD(overlay.height, 0x410, 4);
        XENON_SCALAR_FIELD(overlay.widthSplitscreen, 0x414, 4);
        XENON_SCALAR_FIELD(overlay.heightSplitscreen, 0x418, 4);
        XENON_SCALAR_FIELD(overlayInterface, 0x41C, 4);
        XENON_SCALAR_FIELD(fAdsBobFactor, 0x420, 4);
        XENON_SCALAR_FIELD(fAdsViewBobMult, 0x424, 4);
        XENON_SCALAR_FIELD(fHipSpreadStandMin, 0x428, 4);
        XENON_SCALAR_FIELD(fHipSpreadDuckedMin, 0x42C, 4);
        XENON_SCALAR_FIELD(fHipSpreadProneMin, 0x430, 4);
        XENON_SCALAR_FIELD(hipSpreadStandMax, 0x434, 4);
        XENON_SCALAR_FIELD(hipSpreadDuckedMax, 0x438, 4);
        XENON_SCALAR_FIELD(hipSpreadProneMax, 0x43C, 4);
        XENON_SCALAR_FIELD(fHipSpreadDecayRate, 0x440, 4);
        XENON_SCALAR_FIELD(fHipSpreadFireAdd, 0x444, 4);
        XENON_SCALAR_FIELD(fHipSpreadTurnAdd, 0x448, 4);
        XENON_SCALAR_FIELD(fHipSpreadMoveAdd, 0x44C, 4);
        XENON_SCALAR_FIELD(fHipSpreadDuckedDecay, 0x450, 4);
        XENON_SCALAR_FIELD(fHipSpreadProneDecay, 0x454, 4);
        XENON_SCALAR_FIELD(fHipReticleSidePos, 0x458, 4);
        XENON_SCALAR_FIELD(fAdsIdleAmount, 0x45C, 4);
        XENON_SCALAR_FIELD(fHipIdleAmount, 0x460, 4);
        XENON_SCALAR_FIELD(adsIdleSpeed, 0x464, 4);
        XENON_SCALAR_FIELD(hipIdleSpeed, 0x468, 4);
        XENON_SCALAR_FIELD(fIdleCrouchFactor, 0x46C, 4);
        XENON_SCALAR_FIELD(fIdleProneFactor, 0x470, 4);
        XENON_SCALAR_FIELD(fGunMaxPitch, 0x474, 4);
        XENON_SCALAR_FIELD(fGunMaxYaw, 0x478, 4);
        XENON_SCALAR_FIELD(adsIdleLerpStartTime, 0x47C, 4);
        XENON_SCALAR_FIELD(adsIdleLerpTime, 0x480, 4);
        XENON_SCALAR_FIELD(swayMaxAngle, 0x484, 4);
        XENON_SCALAR_FIELD(swayLerpSpeed, 0x488, 4);
        XENON_SCALAR_FIELD(swayPitchScale, 0x48C, 4);
        XENON_SCALAR_FIELD(swayYawScale, 0x490, 4);
        XENON_SCALAR_FIELD(swayHorizScale, 0x494, 4);
        XENON_SCALAR_FIELD(swayVertScale, 0x498, 4);
        XENON_SCALAR_FIELD(swayShellShockScale, 0x49C, 4);
        XENON_SCALAR_FIELD(adsSwayMaxAngle, 0x4A0, 4);
        XENON_SCALAR_FIELD(adsSwayLerpSpeed, 0x4A4, 4);
        XENON_SCALAR_FIELD(adsSwayPitchScale, 0x4A8, 4);
        XENON_SCALAR_FIELD(adsSwayYawScale, 0x4AC, 4);
        XENON_SCALAR_FIELD(adsSwayHorizScale, 0x4B0, 4);
        XENON_SCALAR_FIELD(adsSwayVertScale, 0x4B4, 4);
        XENON_SCALAR_FIELD(adsViewErrorMin, 0x4B8, 4);
        XENON_SCALAR_FIELD(adsViewErrorMax, 0x4BC, 4);
        XENON_SCALAR_FIELD(dualWieldViewModelOffset, 0x4C4, 4);
        XENON_SCALAR_FIELD(killIconRatio, 0x4C8, 4);
        XENON_SCALAR_FIELD(iReloadAmmoAdd, 0x4CC, 4);
        XENON_SCALAR_FIELD(iReloadStartAdd, 0x4D0, 4);
        XENON_SCALAR_FIELD(ammoDropStockMin, 0x4D4, 4);
        XENON_SCALAR_FIELD(ammoDropClipPercentMin, 0x4D8, 4);
        XENON_SCALAR_FIELD(ammoDropClipPercentMax, 0x4DC, 4);
        XENON_SCALAR_FIELD(iExplosionRadius, 0x4E0, 4);
        XENON_SCALAR_FIELD(iExplosionRadiusMin, 0x4E4, 4);
        XENON_SCALAR_FIELD(iExplosionInnerDamage, 0x4E8, 4);
        XENON_SCALAR_FIELD(iExplosionOuterDamage, 0x4EC, 4);
        XENON_SCALAR_FIELD(damageConeAngle, 0x4F0, 4);
        XENON_SCALAR_FIELD(bulletExplDmgMult, 0x4F4, 4);
        XENON_SCALAR_FIELD(bulletExplRadiusMult, 0x4F8, 4);
        XENON_SCALAR_FIELD(iProjectileSpeed, 0x4FC, 4);
        XENON_SCALAR_FIELD(iProjectileSpeedUp, 0x500, 4);
        XENON_SCALAR_FIELD(iProjectileSpeedForward, 0x504, 4);
        XENON_SCALAR_FIELD(iProjectileActivateDist, 0x508, 4);
        XENON_SCALAR_FIELD(projLifetime, 0x50C, 4);
        XENON_SCALAR_FIELD(timeToAccelerate, 0x510, 4);
        XENON_SCALAR_FIELD(projectileCurvature, 0x514, 4);
        XENON_SCALAR_FIELD(projExplosion, 0x51C, 4);
        XENON_SCALAR_FIELD(stickiness, 0x530, 4);
        XENON_SCALAR_FIELD(lowAmmoWarningThreshold, 0x534, 4);
        XENON_SCALAR_FIELD(ricochetChance, 0x538, 4);
        XENON_SCALAR_FIELD(riotShieldEnableDamage, 0x53C, 1);
        XENON_SCALAR_FIELD(riotShieldHealth, 0x540, 4);
        XENON_SCALAR_FIELD(riotShieldDamageMult, 0x544, 4);
        XENON_SCALAR_FIELD(vProjectileColor, 0x558, 12);
        XENON_SCALAR_FIELD(guidedMissileType, 0x564, 4);
        XENON_SCALAR_FIELD(maxSteeringAccel, 0x568, 4);
        XENON_SCALAR_FIELD(projIgnitionDelay, 0x56C, 4);
        XENON_SCALAR_FIELD(fAdsAimPitch, 0x578, 4);
        XENON_SCALAR_FIELD(fAdsCrosshairInFrac, 0x57C, 4);
        XENON_SCALAR_FIELD(fAdsCrosshairOutFrac, 0x580, 4);
        XENON_SCALAR_FIELD(adsGunKickReducedKickBullets, 0x584, 4);
        XENON_SCALAR_FIELD(adsGunKickReducedKickPercent, 0x588, 4);
        XENON_SCALAR_FIELD(fAdsGunKickPitchMin, 0x58C, 4);
        XENON_SCALAR_FIELD(fAdsGunKickPitchMax, 0x590, 4);
        XENON_SCALAR_FIELD(fAdsGunKickYawMin, 0x594, 4);
        XENON_SCALAR_FIELD(fAdsGunKickYawMax, 0x598, 4);
        XENON_SCALAR_FIELD(fAdsGunKickAccel, 0x59C, 4);
        XENON_SCALAR_FIELD(fAdsGunKickSpeedMax, 0x5A0, 4);
        XENON_SCALAR_FIELD(fAdsGunKickSpeedDecay, 0x5A4, 4);
        XENON_SCALAR_FIELD(fAdsGunKickStaticDecay, 0x5A8, 4);
        XENON_SCALAR_FIELD(fAdsViewKickPitchMin, 0x5AC, 4);
        XENON_SCALAR_FIELD(fAdsViewKickPitchMax, 0x5B0, 4);
        XENON_SCALAR_FIELD(fAdsViewKickYawMin, 0x5B4, 4);
        XENON_SCALAR_FIELD(fAdsViewKickYawMax, 0x5B8, 4);
        XENON_SCALAR_FIELD(fAdsViewScatterMin, 0x5BC, 4);
        XENON_SCALAR_FIELD(fAdsViewScatterMax, 0x5C0, 4);
        XENON_SCALAR_FIELD(fAdsSpread, 0x5C4, 4);
        XENON_SCALAR_FIELD(hipGunKickReducedKickBullets, 0x5C8, 4);
        XENON_SCALAR_FIELD(hipGunKickReducedKickPercent, 0x5CC, 4);
        XENON_SCALAR_FIELD(fHipGunKickPitchMin, 0x5D0, 4);
        XENON_SCALAR_FIELD(fHipGunKickPitchMax, 0x5D4, 4);
        XENON_SCALAR_FIELD(fHipGunKickYawMin, 0x5D8, 4);
        XENON_SCALAR_FIELD(fHipGunKickYawMax, 0x5DC, 4);
        XENON_SCALAR_FIELD(fHipGunKickAccel, 0x5E0, 4);
        XENON_SCALAR_FIELD(fHipGunKickSpeedMax, 0x5E4, 4);
        XENON_SCALAR_FIELD(fHipGunKickSpeedDecay, 0x5E8, 4);
        XENON_SCALAR_FIELD(fHipGunKickStaticDecay, 0x5EC, 4);
        XENON_SCALAR_FIELD(fHipViewKickPitchMin, 0x5F0, 4);
        XENON_SCALAR_FIELD(fHipViewKickPitchMax, 0x5F4, 4);
        XENON_SCALAR_FIELD(fHipViewKickYawMin, 0x5F8, 4);
        XENON_SCALAR_FIELD(fHipViewKickYawMax, 0x5FC, 4);
        XENON_SCALAR_FIELD(fHipViewScatterMin, 0x600, 4);
        XENON_SCALAR_FIELD(fHipViewScatterMax, 0x604, 4);
        XENON_SCALAR_FIELD(fightDist, 0x608, 4);
        XENON_SCALAR_FIELD(maxDist, 0x60C, 4);
        XENON_SCALAR_FIELD(originalAiVsAiAccuracyGraphKnotCount, 0x620, 2);
        XENON_SCALAR_FIELD(originalAiVsPlayerAccuracyGraphKnotCount, 0x622, 2);
        XENON_SCALAR_FIELD(iPositionReloadTransTime, 0x624, 4);
        XENON_SCALAR_FIELD(leftArc, 0x628, 4);
        XENON_SCALAR_FIELD(rightArc, 0x62C, 4);
        XENON_SCALAR_FIELD(topArc, 0x630, 4);
        XENON_SCALAR_FIELD(bottomArc, 0x634, 4);
        XENON_SCALAR_FIELD(accuracy, 0x638, 4);
        XENON_SCALAR_FIELD(aiSpread, 0x63C, 4);
        XENON_SCALAR_FIELD(playerSpread, 0x640, 4);
        XENON_SCALAR_FIELD(minTurnSpeed, 0x644, 8);
        XENON_SCALAR_FIELD(maxTurnSpeed, 0x64C, 8);
        XENON_SCALAR_FIELD(pitchConvergenceTime, 0x654, 4);
        XENON_SCALAR_FIELD(yawConvergenceTime, 0x658, 4);
        XENON_SCALAR_FIELD(suppressTime, 0x65C, 4);
        XENON_SCALAR_FIELD(maxRange, 0x660, 4);
        XENON_SCALAR_FIELD(fAnimHorRotateInc, 0x664, 4);
        XENON_SCALAR_FIELD(fPlayerPositionDist, 0x668, 4);
        XENON_SCALAR_FIELD(iUseHintStringIndex, 0x674, 4);
        XENON_SCALAR_FIELD(dropHintStringIndex, 0x678, 4);
        XENON_SCALAR_FIELD(horizViewJitter, 0x67C, 4);
        XENON_SCALAR_FIELD(vertViewJitter, 0x680, 4);
        XENON_SCALAR_FIELD(scanSpeed, 0x684, 4);
        XENON_SCALAR_FIELD(scanAccel, 0x688, 4);
        XENON_SCALAR_FIELD(scanPauseTime, 0x68C, 4);
        XENON_SCALAR_FIELD(fOOPosAnimLength, 0x694, 8);
        XENON_SCALAR_FIELD(minDamage, 0x69C, 4);
        XENON_SCALAR_FIELD(minPlayerDamage, 0x6A0, 4);
        XENON_SCALAR_FIELD(fMaxDamageRange, 0x6A4, 4);
        XENON_SCALAR_FIELD(fMinDamageRange, 0x6A8, 4);
        XENON_SCALAR_FIELD(destabilizationRateTime, 0x6AC, 4);
        XENON_SCALAR_FIELD(destabilizationCurvatureMax, 0x6B0, 4);
        XENON_SCALAR_FIELD(destabilizeDistance, 0x6B4, 4);
        XENON_SCALAR_FIELD(turretADSEnabled, 0x6C8, 1);
        XENON_SCALAR_FIELD(turretADSTime, 0x6CC, 4);
        XENON_SCALAR_FIELD(turretFov, 0x6D0, 4);
        XENON_SCALAR_FIELD(turretFovADS, 0x6D4, 4);
        XENON_SCALAR_FIELD(turretScopeZoomRate, 0x6D8, 4);
        XENON_SCALAR_FIELD(turretScopeZoomMin, 0x6DC, 4);
        XENON_SCALAR_FIELD(turretScopeZoomMax, 0x6E0, 4);
        XENON_SCALAR_FIELD(turretOverheatUpRate, 0x6E4, 4);
        XENON_SCALAR_FIELD(turretOverheatDownRate, 0x6E8, 4);
        XENON_SCALAR_FIELD(turretOverheatPenalty, 0x6EC, 4);
        XENON_SCALAR_FIELD(turretBarrelSpinSpeed, 0x6FC, 4);
        XENON_SCALAR_FIELD(turretBarrelSpinUpTime, 0x700, 4);
        XENON_SCALAR_FIELD(turretBarrelSpinDownTime, 0x704, 4);
        XENON_SCALAR_FIELD(missileConeSoundRadiusAtTop, 0x734, 4);
        XENON_SCALAR_FIELD(missileConeSoundRadiusAtBase, 0x738, 4);
        XENON_SCALAR_FIELD(missileConeSoundHeight, 0x73C, 4);
        XENON_SCALAR_FIELD(missileConeSoundOriginOffset, 0x740, 4);
        XENON_SCALAR_FIELD(missileConeSoundVolumescaleAtCore, 0x744, 4);
        XENON_SCALAR_FIELD(missileConeSoundVolumescaleAtEdge, 0x748, 4);
        XENON_SCALAR_FIELD(missileConeSoundVolumescaleCoreSize, 0x74C, 4);
        XENON_SCALAR_FIELD(missileConeSoundPitchAtTop, 0x750, 4);
        XENON_SCALAR_FIELD(missileConeSoundPitchAtBottom, 0x754, 4);
        XENON_SCALAR_FIELD(missileConeSoundPitchTopSize, 0x758, 4);
        XENON_SCALAR_FIELD(missileConeSoundPitchBottomSize, 0x75C, 4);
        XENON_SCALAR_FIELD(missileConeSoundCrossfadeTopSize, 0x760, 4);
        XENON_SCALAR_FIELD(missileConeSoundCrossfadeBottomSize, 0x764, 4);
        XENON_SCALAR_FIELD(sharedAmmo, 0x768, 1);
        XENON_SCALAR_FIELD(lockonSupported, 0x769, 1);
        XENON_SCALAR_FIELD(requireLockonToFire, 0x76A, 1);
        XENON_SCALAR_FIELD(isAirburstWeapon, 0x76B, 1);
        XENON_SCALAR_FIELD(bigExplosion, 0x76C, 1);
        XENON_SCALAR_FIELD(noAdsWhenMagEmpty, 0x76D, 1);
        XENON_SCALAR_FIELD(avoidDropCleanup, 0x76E, 1);
        XENON_SCALAR_FIELD(inheritsPerks, 0x76F, 1);
        XENON_SCALAR_FIELD(crosshairColorChange, 0x770, 1);
        XENON_SCALAR_FIELD(bRifleBullet, 0x771, 1);
        XENON_SCALAR_FIELD(armorPiercing, 0x772, 1);
        XENON_SCALAR_FIELD(bBoltAction, 0x773, 1);
        XENON_SCALAR_FIELD(aimDownSight, 0x774, 1);
        XENON_SCALAR_FIELD(canHoldBreath, 0x775, 1);
        XENON_SCALAR_FIELD(canVariableZoom, 0x776, 1);
        XENON_SCALAR_FIELD(bRechamberWhileAds, 0x777, 1);
        XENON_SCALAR_FIELD(bBulletExplosiveDamage, 0x778, 1);
        XENON_SCALAR_FIELD(bCookOffHold, 0x779, 1);
        XENON_SCALAR_FIELD(bClipOnly, 0x77A, 1);
        XENON_SCALAR_FIELD(noAmmoPickup, 0x77B, 1);
        XENON_SCALAR_FIELD(adsFireOnly, 0x77C, 1);
        XENON_SCALAR_FIELD(cancelAutoHolsterWhenEmpty, 0x77D, 1);
        XENON_SCALAR_FIELD(disableSwitchToWhenEmpty, 0x77E, 1);
        XENON_SCALAR_FIELD(suppressAmmoReserveDisplay, 0x77F, 1);
        XENON_SCALAR_FIELD(laserSightDuringNightvision, 0x780, 1);
        XENON_SCALAR_FIELD(markableViewmodel, 0x781, 1);
        XENON_SCALAR_FIELD(noDualWield, 0x782, 1);
        XENON_SCALAR_FIELD(flipKillIcon, 0x783, 1);
        XENON_SCALAR_FIELD(bNoPartialReload, 0x784, 1);
        XENON_SCALAR_FIELD(bSegmentedReload, 0x785, 1);
        XENON_SCALAR_FIELD(blocksProne, 0x786, 1);
        XENON_SCALAR_FIELD(silenced, 0x787, 1);
        XENON_SCALAR_FIELD(isRollingGrenade, 0x788, 1);
        XENON_SCALAR_FIELD(projExplosionEffectForceNormalUp, 0x789, 1);
        XENON_SCALAR_FIELD(bProjImpactExplode, 0x78A, 1);
        XENON_SCALAR_FIELD(stickToPlayers, 0x78B, 1);
        XENON_SCALAR_FIELD(stickToVehicles, 0x78C, 1);
        XENON_SCALAR_FIELD(stickToTurrets, 0x78D, 1);
        XENON_SCALAR_FIELD(hasDetonator, 0x78E, 1);
        XENON_SCALAR_FIELD(disableFiring, 0x78F, 1);
        XENON_SCALAR_FIELD(timedDetonation, 0x790, 1);
        XENON_SCALAR_FIELD(rotate, 0x791, 1);
        XENON_SCALAR_FIELD(holdButtonToThrow, 0x792, 1);
        XENON_SCALAR_FIELD(freezeMovementWhenFiring, 0x793, 1);
        XENON_SCALAR_FIELD(thermalScope, 0x794, 1);
        XENON_SCALAR_FIELD(altModeSameWeapon, 0x795, 1);
        XENON_SCALAR_FIELD(turretBarrelSpinEnabled, 0x796, 1);
        XENON_SCALAR_FIELD(missileConeSoundEnabled, 0x797, 1);
        XENON_SCALAR_FIELD(missileConeSoundPitchshiftEnabled, 0x798, 1);
        XENON_SCALAR_FIELD(missileConeSoundCrossfadeEnabled, 0x799, 1);
        XENON_SCALAR_FIELD(offhandHoldIsCancelable, 0x79A, 1);
        XENON_SCALAR_FIELD(doNotAllowAttachmentsToOverrideSpread, 0x79B, 1);
        XENON_SCALAR_FIELD(stowTag, 0x79C, 2);
    }

    // WeaponCompleteDef: wire size 0xB8, 31 scalar fields
    template<typename Visitor> void VisitScalars(IW5::WeaponCompleteDef& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(numAnimOverrides, 0x020, 4);
        XENON_SCALAR_FIELD(numSoundOverrides, 0x028, 4);
        XENON_SCALAR_FIELD(numFxOverrides, 0x030, 4);
        XENON_SCALAR_FIELD(numReloadStateTimerOverrides, 0x038, 4);
        XENON_SCALAR_FIELD(numNotetrackOverrides, 0x040, 4);
        XENON_SCALAR_FIELD(fAdsZoomFov, 0x048, 4);
        XENON_SCALAR_FIELD(iAdsTransInTime, 0x04C, 4);
        XENON_SCALAR_FIELD(iAdsTransOutTime, 0x050, 4);
        XENON_SCALAR_FIELD(iClipSize, 0x054, 4);
        XENON_SCALAR_FIELD(impactType, 0x058, 4);
        XENON_SCALAR_FIELD(iFireTime, 0x05C, 4);
        XENON_SCALAR_FIELD(iFireTimeAkimbo, 0x060, 4);
        XENON_SCALAR_FIELD(dpadIconRatio, 0x064, 4);
        XENON_SCALAR_FIELD(penetrateMultiplier, 0x068, 4);
        XENON_SCALAR_FIELD(fAdsViewKickCenterSpeed, 0x06C, 4);
        XENON_SCALAR_FIELD(fHipViewKickCenterSpeed, 0x070, 4);
        XENON_SCALAR_FIELD(altWeapon, 0x078, 4);
        XENON_SCALAR_FIELD(iAltRaiseTime, 0x07C, 4);
        XENON_SCALAR_FIELD(iAltRaiseTimeAkimbo, 0x080, 4);
        XENON_SCALAR_FIELD(fireAnimLength, 0x08C, 4);
        XENON_SCALAR_FIELD(fireAnimLengthAkimbo, 0x090, 4);
        XENON_SCALAR_FIELD(iFirstRaiseTime, 0x094, 4);
        XENON_SCALAR_FIELD(iFirstRaiseTimeAkimbo, 0x098, 4);
        XENON_SCALAR_FIELD(ammoDropStockMax, 0x09C, 4);
        XENON_SCALAR_FIELD(adsDofStart, 0x0A0, 4);
        XENON_SCALAR_FIELD(adsDofEnd, 0x0A4, 4);
        XENON_SCALAR_FIELD(aiVsAiAccuracyGraphKnotCount, 0x0A8, 2);
        XENON_SCALAR_FIELD(aiVsPlayerAccuracyGraphKnotCount, 0x0AA, 2);
        XENON_SCALAR_FIELD(motionTracker, 0x0B4, 1);
        XENON_SCALAR_FIELD(enhanced, 0x0B5, 1);
        XENON_SCALAR_FIELD(dpadIconShowsAmmo, 0x0B6, 1);
    }

    // WeaponAttachment: wire size 0xA4, 18 scalar fields
    template<typename Visitor> void VisitScalars(IW5::WeaponAttachment& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(type, 0x008, 4);
        XENON_SCALAR_FIELD(weaponType, 0x00C, 4);
        XENON_SCALAR_FIELD(weapClass, 0x010, 4);
        XENON_SCALAR_FIELD(ammunitionScale, 0x06C, 4);
        XENON_SCALAR_FIELD(damageScale, 0x070, 4);
        XENON_SCALAR_FIELD(damageScaleMin, 0x074, 4);
        XENON_SCALAR_FIELD(stateTimersScale, 0x078, 4);
        XENON_SCALAR_FIELD(fireTimersScale, 0x07C, 4);
        XENON_SCALAR_FIELD(idleSettingsScale, 0x080, 4);
        XENON_SCALAR_FIELD(adsSettingsScale, 0x084, 4);
        XENON_SCALAR_FIELD(adsSettingsScaleMain, 0x088, 4);
        XENON_SCALAR_FIELD(hipSpreadScale, 0x08C, 4);
        XENON_SCALAR_FIELD(gunKickScale, 0x090, 4);
        XENON_SCALAR_FIELD(viewKickScale, 0x094, 4);
        XENON_SCALAR_FIELD(viewCenterScale, 0x098, 4);
        XENON_SCALAR_FIELD(loadIndex, 0x09C, 4);
        XENON_SCALAR_FIELD(hideIronSightsWithThisAttachment, 0x0A0, 1);
        XENON_SCALAR_FIELD(shareAmmoWithAlt, 0x0A1, 1);
    }

    // AttAmmoGeneral: wire size 0x18, 6 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttAmmoGeneral& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(penetrateType, 0x000, 4);
        XENON_SCALAR_FIELD(penetrateMultiplier, 0x004, 4);
        XENON_SCALAR_FIELD(impactType, 0x008, 4);
        XENON_SCALAR_FIELD(fireType, 0x00C, 4);
        XENON_SCALAR_FIELD(rifleBullet, 0x014, 1);
        XENON_SCALAR_FIELD(armorPiercing, 0x015, 1);
    }

    // AttSight: wire size 0x7, 7 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttSight& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(aimDownSight, 0x000, 1);
        XENON_SCALAR_FIELD(adsFire, 0x001, 1);
        XENON_SCALAR_FIELD(rechamberWhileAds, 0x002, 1);
        XENON_SCALAR_FIELD(noAdsWhenMagEmpty, 0x003, 1);
        XENON_SCALAR_FIELD(canHoldBreath, 0x004, 1);
        XENON_SCALAR_FIELD(canVariableZoom, 0x005, 1);
        XENON_SCALAR_FIELD(hideRailWithThisScope, 0x006, 1);
    }

    // AttReload: wire size 0x2, 2 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttReload& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(noPartialReload, 0x000, 1);
        XENON_SCALAR_FIELD(segmentedReload, 0x001, 1);
    }

    // AttAddOns: wire size 0x2, 2 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttAddOns& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(motionTracker, 0x000, 1);
        XENON_SCALAR_FIELD(silenced, 0x001, 1);
    }

    // AttGeneral: wire size 0x20, 7 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttGeneral& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(boltAction, 0x000, 1);
        XENON_SCALAR_FIELD(inheritsPerks, 0x001, 1);
        XENON_SCALAR_FIELD(enemyCrosshairRange, 0x004, 4);
        XENON_SCALAR_FIELD(reticleCenterSize, 0x010, 4);
        XENON_SCALAR_FIELD(reticleSideSize, 0x014, 4);
        XENON_SCALAR_FIELD(moveSpeedScale, 0x018, 4);
        XENON_SCALAR_FIELD(adsMoveSpeedScale, 0x01C, 4);
    }

    // AttAimAssist: wire size 0xC, 3 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttAimAssist& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(autoAimRange, 0x000, 4);
        XENON_SCALAR_FIELD(aimAssistRange, 0x004, 4);
        XENON_SCALAR_FIELD(aimAssistRangeAds, 0x008, 4);
    }

    // AttAmmunition: wire size 0x18, 6 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttAmmunition& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(maxAmmo, 0x000, 4);
        XENON_SCALAR_FIELD(startAmmo, 0x004, 4);
        XENON_SCALAR_FIELD(clipSize, 0x008, 4);
        XENON_SCALAR_FIELD(shotCount, 0x00C, 4);
        XENON_SCALAR_FIELD(reloadAmmoAdd, 0x010, 4);
        XENON_SCALAR_FIELD(reloadStartAdd, 0x014, 4);
    }

    // AttDamage: wire size 0x1C, 7 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttDamage& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(damage, 0x000, 4);
        XENON_SCALAR_FIELD(minDamage, 0x004, 4);
        XENON_SCALAR_FIELD(meleeDamage, 0x008, 4);
        XENON_SCALAR_FIELD(maxDamageRange, 0x00C, 4);
        XENON_SCALAR_FIELD(minDamageRange, 0x010, 4);
        XENON_SCALAR_FIELD(playerDamage, 0x014, 4);
        XENON_SCALAR_FIELD(minPlayerDamage, 0x018, 4);
    }

    // AttLocationDamage: wire size 0x4C, 19 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttLocationDamage& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(locNone, 0x000, 4);
        XENON_SCALAR_FIELD(locHelmet, 0x004, 4);
        XENON_SCALAR_FIELD(locHead, 0x008, 4);
        XENON_SCALAR_FIELD(locNeck, 0x00C, 4);
        XENON_SCALAR_FIELD(locTorsoUpper, 0x010, 4);
        XENON_SCALAR_FIELD(locTorsoLower, 0x014, 4);
        XENON_SCALAR_FIELD(locRightArmUpper, 0x018, 4);
        XENON_SCALAR_FIELD(locRightArmLower, 0x01C, 4);
        XENON_SCALAR_FIELD(locRightHand, 0x020, 4);
        XENON_SCALAR_FIELD(locLeftArmUpper, 0x024, 4);
        XENON_SCALAR_FIELD(locLeftArmLower, 0x028, 4);
        XENON_SCALAR_FIELD(locLeftHand, 0x02C, 4);
        XENON_SCALAR_FIELD(locRightLegUpper, 0x030, 4);
        XENON_SCALAR_FIELD(locRightLegLower, 0x034, 4);
        XENON_SCALAR_FIELD(locRightFoot, 0x038, 4);
        XENON_SCALAR_FIELD(locLeftLegUpper, 0x03C, 4);
        XENON_SCALAR_FIELD(locLeftLegLower, 0x040, 4);
        XENON_SCALAR_FIELD(locLeftFoot, 0x044, 4);
        XENON_SCALAR_FIELD(locGun, 0x048, 4);
    }

    // AttIdleSettings: wire size 0x18, 6 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttIdleSettings& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(hipIdleAmount, 0x000, 4);
        XENON_SCALAR_FIELD(hipIdleSpeed, 0x004, 4);
        XENON_SCALAR_FIELD(idleCrouchFactor, 0x008, 4);
        XENON_SCALAR_FIELD(idleProneFactor, 0x00C, 4);
        XENON_SCALAR_FIELD(adsIdleLerpStartTime, 0x010, 4);
        XENON_SCALAR_FIELD(adsIdleLerpTime, 0x014, 4);
    }

    // AttADSSettings: wire size 0x38, 14 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttADSSettings& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(adsSpread, 0x000, 4);
        XENON_SCALAR_FIELD(adsAimPitch, 0x004, 4);
        XENON_SCALAR_FIELD(adsTransInTime, 0x008, 4);
        XENON_SCALAR_FIELD(adsTransOutTime, 0x00C, 4);
        XENON_SCALAR_FIELD(adsReloadTransTime, 0x010, 4);
        XENON_SCALAR_FIELD(adsCrosshairInFrac, 0x014, 4);
        XENON_SCALAR_FIELD(adsCrosshairOutFrac, 0x018, 4);
        XENON_SCALAR_FIELD(adsZoomFov, 0x01C, 4);
        XENON_SCALAR_FIELD(adsZoomInFrac, 0x020, 4);
        XENON_SCALAR_FIELD(adsZoomOutFrac, 0x024, 4);
        XENON_SCALAR_FIELD(adsBobFactor, 0x028, 4);
        XENON_SCALAR_FIELD(adsViewBobMult, 0x02C, 4);
        XENON_SCALAR_FIELD(adsViewErrorMin, 0x030, 4);
        XENON_SCALAR_FIELD(adsViewErrorMax, 0x034, 4);
    }

    // AttHipSpread: wire size 0x30, 12 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttHipSpread& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(hipSpreadStandMin, 0x000, 4);
        XENON_SCALAR_FIELD(hipSpreadDuckedMin, 0x004, 4);
        XENON_SCALAR_FIELD(hipSpreadProneMin, 0x008, 4);
        XENON_SCALAR_FIELD(hipSpreadMax, 0x00C, 4);
        XENON_SCALAR_FIELD(hipSpreadDuckedMax, 0x010, 4);
        XENON_SCALAR_FIELD(hipSpreadProneMax, 0x014, 4);
        XENON_SCALAR_FIELD(hipSpreadFireAdd, 0x018, 4);
        XENON_SCALAR_FIELD(hipSpreadTurnAdd, 0x01C, 4);
        XENON_SCALAR_FIELD(hipSpreadMoveAdd, 0x020, 4);
        XENON_SCALAR_FIELD(hipSpreadDecayRate, 0x024, 4);
        XENON_SCALAR_FIELD(hipSpreadDuckedDecay, 0x028, 4);
        XENON_SCALAR_FIELD(hipSpreadProneDecay, 0x02C, 4);
    }

    // AttGunKick: wire size 0x50, 20 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttGunKick& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(hipGunKickReducedKickBullets, 0x000, 4);
        XENON_SCALAR_FIELD(hipGunKickReducedKickPercent, 0x004, 4);
        XENON_SCALAR_FIELD(hipGunKickPitchMin, 0x008, 4);
        XENON_SCALAR_FIELD(hipGunKickPitchMax, 0x00C, 4);
        XENON_SCALAR_FIELD(hipGunKickYawMin, 0x010, 4);
        XENON_SCALAR_FIELD(hipGunKickYawMax, 0x014, 4);
        XENON_SCALAR_FIELD(hipGunKickAccel, 0x018, 4);
        XENON_SCALAR_FIELD(hipGunKickSpeedMax, 0x01C, 4);
        XENON_SCALAR_FIELD(hipGunKickSpeedDecay, 0x020, 4);
        XENON_SCALAR_FIELD(hipGunKickStaticDecay, 0x024, 4);
        XENON_SCALAR_FIELD(adsGunKickReducedKickBullets, 0x028, 4);
        XENON_SCALAR_FIELD(adsGunKickReducedKickPercent, 0x02C, 4);
        XENON_SCALAR_FIELD(adsGunKickPitchMin, 0x030, 4);
        XENON_SCALAR_FIELD(adsGunKickPitchMax, 0x034, 4);
        XENON_SCALAR_FIELD(adsGunKickYawMin, 0x038, 4);
        XENON_SCALAR_FIELD(adsGunKickYawMax, 0x03C, 4);
        XENON_SCALAR_FIELD(adsGunKickAccel, 0x040, 4);
        XENON_SCALAR_FIELD(adsGunKickSpeedMax, 0x044, 4);
        XENON_SCALAR_FIELD(adsGunKickSpeedDecay, 0x048, 4);
        XENON_SCALAR_FIELD(adsGunKickStaticDecay, 0x04C, 4);
    }

    // AttViewKick: wire size 0x28, 10 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttViewKick& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(hipViewKickPitchMin, 0x000, 4);
        XENON_SCALAR_FIELD(hipViewKickPitchMax, 0x004, 4);
        XENON_SCALAR_FIELD(hipViewKickYawMin, 0x008, 4);
        XENON_SCALAR_FIELD(hipViewKickYawMax, 0x00C, 4);
        XENON_SCALAR_FIELD(hipViewKickCenterSpeed, 0x010, 4);
        XENON_SCALAR_FIELD(adsViewKickPitchMin, 0x014, 4);
        XENON_SCALAR_FIELD(adsViewKickPitchMax, 0x018, 4);
        XENON_SCALAR_FIELD(adsViewKickYawMin, 0x01C, 4);
        XENON_SCALAR_FIELD(adsViewKickYawMax, 0x020, 4);
        XENON_SCALAR_FIELD(adsViewKickCenterSpeed, 0x024, 4);
    }

    // AttADSOverlay: wire size 0x28, 6 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttADSOverlay& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(overlay.reticle, 0x010, 4);
        XENON_SCALAR_FIELD(overlay.width, 0x014, 4);
        XENON_SCALAR_FIELD(overlay.height, 0x018, 4);
        XENON_SCALAR_FIELD(overlay.widthSplitscreen, 0x01C, 4);
        XENON_SCALAR_FIELD(overlay.heightSplitscreen, 0x020, 4);
        XENON_SCALAR_FIELD(thermalScope, 0x024, 1);
    }

    // AttUI: wire size 0x14, 3 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttUI& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(dpadIconRatio, 0x008, 4);
        XENON_SCALAR_FIELD(ammoCounterIconRatio, 0x00C, 4);
        XENON_SCALAR_FIELD(ammoCounterClip, 0x010, 4);
    }

    // AttRumbles: wire size 0x8, 0 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttRumbles& out, Visitor&& field)
    {
        (void)out;
        (void)field;
    }

    // AttProjectile: wire size 0x5C, 15 scalar fields
    template<typename Visitor> void VisitScalars(IW5::AttProjectile& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(explosionRadius, 0x000, 4);
        XENON_SCALAR_FIELD(explosionInnerDamage, 0x004, 4);
        XENON_SCALAR_FIELD(explosionOuterDamage, 0x008, 4);
        XENON_SCALAR_FIELD(damageConeAngle, 0x00C, 4);
        XENON_SCALAR_FIELD(projectileSpeed, 0x010, 4);
        XENON_SCALAR_FIELD(projectileSpeedUp, 0x014, 4);
        XENON_SCALAR_FIELD(projectileActivateDist, 0x018, 4);
        XENON_SCALAR_FIELD(projectileLifetime, 0x01C, 4);
        XENON_SCALAR_FIELD(projExplosionType, 0x024, 4);
        XENON_SCALAR_FIELD(projExplosionEffectForceNormalUp, 0x02C, 1);
        XENON_SCALAR_FIELD(projImpactExplode, 0x03C, 1);
        XENON_SCALAR_FIELD(destabilizationRateTime, 0x040, 4);
        XENON_SCALAR_FIELD(destabilizationCurvatureMax, 0x044, 4);
        XENON_SCALAR_FIELD(destabilizeDistance, 0x048, 4);
        XENON_SCALAR_FIELD(projIgnitionDelay, 0x050, 4);
    }

    // TracerDef: wire size 0x70, 7 scalar fields
    template<typename Visitor> void VisitScalars(IW5::TracerDef& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(drawInterval, 0x008, 4);
        XENON_SCALAR_FIELD(speed, 0x00C, 4);
        XENON_SCALAR_FIELD(beamLength, 0x010, 4);
        XENON_SCALAR_FIELD(beamWidth, 0x014, 4);
        XENON_SCALAR_FIELD(screwRadius, 0x018, 4);
        XENON_SCALAR_FIELD(screwDist, 0x01C, 4);
        XENON_SCALAR_FIELD(colors, 0x020, 80);
    }

    // VehicleDef: wire size 0x3FC, 185 scalar fields
    template<typename Visitor> void VisitScalars(IW5::VehicleDef& out, Visitor&& field)
    {
        XENON_SCALAR_FIELD(type, 0x004, 4);
        XENON_SCALAR_FIELD(health, 0x00C, 4);
        XENON_SCALAR_FIELD(quadBarrel, 0x010, 4);
        XENON_SCALAR_FIELD(texScrollScale, 0x014, 4);
        XENON_SCALAR_FIELD(topSpeed, 0x018, 4);
        XENON_SCALAR_FIELD(accel, 0x01C, 4);
        XENON_SCALAR_FIELD(rotRate, 0x020, 4);
        XENON_SCALAR_FIELD(rotAccel, 0x024, 4);
        XENON_SCALAR_FIELD(maxBodyPitch, 0x028, 4);
        XENON_SCALAR_FIELD(maxBodyRoll, 0x02C, 4);
        XENON_SCALAR_FIELD(fakeBodyStabilizer, 0x030, 4);
        XENON_SCALAR_FIELD(fakeBodyAccelPitch, 0x034, 4);
        XENON_SCALAR_FIELD(fakeBodyAccelRoll, 0x038, 4);
        XENON_SCALAR_FIELD(fakeBodyVelPitch, 0x03C, 4);
        XENON_SCALAR_FIELD(fakeBodyVelRoll, 0x040, 4);
        XENON_SCALAR_FIELD(fakeBodySideVelPitch, 0x044, 4);
        XENON_SCALAR_FIELD(fakeBodyPitchStrength, 0x048, 4);
        XENON_SCALAR_FIELD(fakeBodyRollStrength, 0x04C, 4);
        XENON_SCALAR_FIELD(fakeBodyPitchDampening, 0x050, 4);
        XENON_SCALAR_FIELD(fakeBodyRollDampening, 0x054, 4);
        XENON_SCALAR_FIELD(fakeBodyBoatRockingAmplitude, 0x058, 4);
        XENON_SCALAR_FIELD(fakeBodyBoatRockingPeriod, 0x05C, 4);
        XENON_SCALAR_FIELD(fakeBodyBoatRockingRotationPeriod, 0x060, 4);
        XENON_SCALAR_FIELD(fakeBodyBoatRockingFadeoutSpeed, 0x064, 4);
        XENON_SCALAR_FIELD(boatBouncingMinForce, 0x068, 4);
        XENON_SCALAR_FIELD(boatBouncingMaxForce, 0x06C, 4);
        XENON_SCALAR_FIELD(boatBouncingRate, 0x070, 4);
        XENON_SCALAR_FIELD(boatBouncingFadeinSpeed, 0x074, 4);
        XENON_SCALAR_FIELD(boatBouncingFadeoutSteeringAngle, 0x078, 4);
        XENON_SCALAR_FIELD(collisionDamage, 0x07C, 4);
        XENON_SCALAR_FIELD(collisionSpeed, 0x080, 4);
        XENON_SCALAR_FIELD(killcamOffset, 0x084, 12);
        XENON_SCALAR_FIELD(playerProtected, 0x090, 4);
        XENON_SCALAR_FIELD(bulletDamage, 0x094, 4);
        XENON_SCALAR_FIELD(armorPiercingDamage, 0x098, 4);
        XENON_SCALAR_FIELD(grenadeDamage, 0x09C, 4);
        XENON_SCALAR_FIELD(projectileDamage, 0x0A0, 4);
        XENON_SCALAR_FIELD(projectileSplashDamage, 0x0A4, 4);
        XENON_SCALAR_FIELD(heavyExplosiveDamage, 0x0A8, 4);
        XENON_SCALAR_FIELD(vehPhysDef.physicsEnabled, 0x0AC, 4);
        XENON_SCALAR_FIELD(vehPhysDef.steeringAxle, 0x0BC, 4);
        XENON_SCALAR_FIELD(vehPhysDef.powerAxle, 0x0C0, 4);
        XENON_SCALAR_FIELD(vehPhysDef.brakingAxle, 0x0C4, 4);
        XENON_SCALAR_FIELD(vehPhysDef.topSpeed, 0x0C8, 4);
        XENON_SCALAR_FIELD(vehPhysDef.reverseSpeed, 0x0CC, 4);
        XENON_SCALAR_FIELD(vehPhysDef.maxVelocity, 0x0D0, 4);
        XENON_SCALAR_FIELD(vehPhysDef.maxPitch, 0x0D4, 4);
        XENON_SCALAR_FIELD(vehPhysDef.maxRoll, 0x0D8, 4);
        XENON_SCALAR_FIELD(vehPhysDef.suspensionTravelFront, 0x0DC, 4);
        XENON_SCALAR_FIELD(vehPhysDef.suspensionTravelRear, 0x0E0, 4);
        XENON_SCALAR_FIELD(vehPhysDef.suspensionStrengthFront, 0x0E4, 4);
        XENON_SCALAR_FIELD(vehPhysDef.suspensionDampingFront, 0x0E8, 4);
        XENON_SCALAR_FIELD(vehPhysDef.suspensionStrengthRear, 0x0EC, 4);
        XENON_SCALAR_FIELD(vehPhysDef.suspensionDampingRear, 0x0F0, 4);
        XENON_SCALAR_FIELD(vehPhysDef.frictionBraking, 0x0F4, 4);
        XENON_SCALAR_FIELD(vehPhysDef.frictionCoasting, 0x0F8, 4);
        XENON_SCALAR_FIELD(vehPhysDef.frictionTopSpeed, 0x0FC, 4);
        XENON_SCALAR_FIELD(vehPhysDef.frictionSide, 0x100, 4);
        XENON_SCALAR_FIELD(vehPhysDef.frictionSideRear, 0x104, 4);
        XENON_SCALAR_FIELD(vehPhysDef.velocityDependentSlip, 0x108, 4);
        XENON_SCALAR_FIELD(vehPhysDef.rollStability, 0x10C, 4);
        XENON_SCALAR_FIELD(vehPhysDef.rollResistance, 0x110, 4);
        XENON_SCALAR_FIELD(vehPhysDef.pitchResistance, 0x114, 4);
        XENON_SCALAR_FIELD(vehPhysDef.yawResistance, 0x118, 4);
        XENON_SCALAR_FIELD(vehPhysDef.uprightStrengthPitch, 0x11C, 4);
        XENON_SCALAR_FIELD(vehPhysDef.uprightStrengthRoll, 0x120, 4);
        XENON_SCALAR_FIELD(vehPhysDef.targetAirPitch, 0x124, 4);
        XENON_SCALAR_FIELD(vehPhysDef.airYawTorque, 0x128, 4);
        XENON_SCALAR_FIELD(vehPhysDef.airPitchTorque, 0x12C, 4);
        XENON_SCALAR_FIELD(vehPhysDef.minimumMomentumForCollision, 0x130, 4);
        XENON_SCALAR_FIELD(vehPhysDef.collisionLaunchForceScale, 0x134, 4);
        XENON_SCALAR_FIELD(vehPhysDef.wreckedMassScale, 0x138, 4);
        XENON_SCALAR_FIELD(vehPhysDef.wreckedBodyFriction, 0x13C, 4);
        XENON_SCALAR_FIELD(vehPhysDef.minimumJoltForNotify, 0x140, 4);
        XENON_SCALAR_FIELD(vehPhysDef.slipThresholdFront, 0x144, 4);
        XENON_SCALAR_FIELD(vehPhysDef.slipThresholdRear, 0x148, 4);
        XENON_SCALAR_FIELD(vehPhysDef.slipFricScaleFront, 0x14C, 4);
        XENON_SCALAR_FIELD(vehPhysDef.slipFricScaleRear, 0x150, 4);
        XENON_SCALAR_FIELD(vehPhysDef.slipFricRateFront, 0x154, 4);
        XENON_SCALAR_FIELD(vehPhysDef.slipFricRateRear, 0x158, 4);
        XENON_SCALAR_FIELD(vehPhysDef.slipYawTorque, 0x15C, 4);
        XENON_SCALAR_FIELD(boostDuration, 0x160, 4);
        XENON_SCALAR_FIELD(boostRechargeTime, 0x164, 4);
        XENON_SCALAR_FIELD(boostAcceleration, 0x168, 4);
        XENON_SCALAR_FIELD(suspensionTravel, 0x16C, 4);
        XENON_SCALAR_FIELD(maxSteeringAngle, 0x170, 4);
        XENON_SCALAR_FIELD(steeringLerp, 0x174, 4);
        XENON_SCALAR_FIELD(minSteeringScale, 0x178, 4);
        XENON_SCALAR_FIELD(minSteeringSpeed, 0x17C, 4);
        XENON_SCALAR_FIELD(vehHelicopterBoundsRadius, 0x180, 4);
        XENON_SCALAR_FIELD(vehHelicopterMaxSpeed, 0x184, 4);
        XENON_SCALAR_FIELD(vehHelicopterMaxSpeedVertical, 0x188, 4);
        XENON_SCALAR_FIELD(vehHelicopterMaxAccel, 0x18C, 4);
        XENON_SCALAR_FIELD(vehHelicopterMaxAccelVertical, 0x190, 4);
        XENON_SCALAR_FIELD(vehHelicopterDecelerationFwd, 0x194, 4);
        XENON_SCALAR_FIELD(vehHelicopterDecelerationSide, 0x198, 4);
        XENON_SCALAR_FIELD(vehHelicopterDecelerationUp, 0x19C, 4);
        XENON_SCALAR_FIELD(vehHelicopterMaxYawRate, 0x1A0, 4);
        XENON_SCALAR_FIELD(vehHelicopterMaxYawAccel, 0x1A4, 4);
        XENON_SCALAR_FIELD(vehHelicopterTiltFromVelocity, 0x1A8, 4);
        XENON_SCALAR_FIELD(vehHelicopterTiltFromControllerAxes, 0x1AC, 4);
        XENON_SCALAR_FIELD(vehHelicopterTiltFromAcceleration, 0x1B0, 4);
        XENON_SCALAR_FIELD(vehHelicopterTiltFromDeceleration, 0x1B4, 4);
        XENON_SCALAR_FIELD(vehHelicopterTiltFromFwdAndYaw_VelAtMaxTilt, 0x1B8, 4);
        XENON_SCALAR_FIELD(vehHelicopterTiltFromFwdAndYaw, 0x1BC, 4);
        XENON_SCALAR_FIELD(vehHelicopterTiltMomentum, 0x1C0, 4);
        XENON_SCALAR_FIELD(vehHelicopterTiltSpeed, 0x1C4, 4);
        XENON_SCALAR_FIELD(vehHelicopterMaxPitch, 0x1C8, 4);
        XENON_SCALAR_FIELD(vehHelicopterMaxRoll, 0x1CC, 4);
        XENON_SCALAR_FIELD(vehHelicopterHoverSpeedThreshold, 0x1D0, 4);
        XENON_SCALAR_FIELD(vehHelicopterJitterJerkyness, 0x1D4, 4);
        XENON_SCALAR_FIELD(vehHelicopterLookaheadTime, 0x1D8, 4);
        XENON_SCALAR_FIELD(vehHelicopterSoftCollisions, 0x1DC, 4);
        XENON_SCALAR_FIELD(camLookEnabled, 0x1E0, 4);
        XENON_SCALAR_FIELD(camRelativeControl, 0x1E4, 4);
        XENON_SCALAR_FIELD(camLerp, 0x1E8, 4);
        XENON_SCALAR_FIELD(camHeight, 0x1EC, 4);
        XENON_SCALAR_FIELD(camRadius, 0x1F0, 4);
        XENON_SCALAR_FIELD(camPitchInfluence, 0x1F4, 4);
        XENON_SCALAR_FIELD(camYawInfluence, 0x1F8, 4);
        XENON_SCALAR_FIELD(camRollInfluence, 0x1FC, 4);
        XENON_SCALAR_FIELD(camFovIncrease, 0x200, 4);
        XENON_SCALAR_FIELD(camFovOffset, 0x204, 4);
        XENON_SCALAR_FIELD(camFovSpeed, 0x208, 4);
        XENON_SCALAR_FIELD(camReturnSpeed, 0x20C, 4);
        XENON_SCALAR_FIELD(camReturnLerp, 0x210, 4);
        XENON_SCALAR_FIELD(vehCam_UseGDT, 0x214, 4);
        XENON_SCALAR_FIELD(vehCam_anglesPitch, 0x218, 4);
        XENON_SCALAR_FIELD(vehCam_anglesYaw, 0x21C, 4);
        XENON_SCALAR_FIELD(vehCam_anglesRoll, 0x220, 4);
        XENON_SCALAR_FIELD(vehCam_offsetX, 0x224, 4);
        XENON_SCALAR_FIELD(vehCam_offsetY, 0x228, 4);
        XENON_SCALAR_FIELD(vehCam_offsetZ, 0x22C, 4);
        XENON_SCALAR_FIELD(vehCam_radius, 0x230, 4);
        XENON_SCALAR_FIELD(vehCam_speedInfluence, 0x234, 4);
        XENON_SCALAR_FIELD(vehCam_pitchTurnRate, 0x238, 4);
        XENON_SCALAR_FIELD(vehCam_pitchClamp, 0x23C, 4);
        XENON_SCALAR_FIELD(vehCam_yawTurnRate, 0x240, 4);
        XENON_SCALAR_FIELD(vehCam_yawClamp, 0x244, 4);
        XENON_SCALAR_FIELD(vehCam_zOffsetMode, 0x248, 4);
        XENON_SCALAR_FIELD(vehCam_anglesPitch3P, 0x24C, 4);
        XENON_SCALAR_FIELD(vehCam_anglesYaw3P, 0x250, 4);
        XENON_SCALAR_FIELD(vehCam_anglesRoll3P, 0x254, 4);
        XENON_SCALAR_FIELD(vehCam_offsetX3P, 0x258, 4);
        XENON_SCALAR_FIELD(vehCam_offsetY3P, 0x25C, 4);
        XENON_SCALAR_FIELD(vehCam_offsetZ3P, 0x260, 4);
        XENON_SCALAR_FIELD(vehCam_radius3P, 0x264, 4);
        XENON_SCALAR_FIELD(vehCam_speedInfluence3P, 0x268, 4);
        XENON_SCALAR_FIELD(vehCam_pitchTurnRate3P, 0x26C, 4);
        XENON_SCALAR_FIELD(vehCam_pitchClamp3P, 0x270, 4);
        XENON_SCALAR_FIELD(vehCam_yawTurnRate3P, 0x274, 4);
        XENON_SCALAR_FIELD(vehCam_yawClamp3P, 0x278, 4);
        XENON_SCALAR_FIELD(vehCam_zOffsetMode3P, 0x27C, 4);
        XENON_SCALAR_FIELD(turretHorizSpanLeft, 0x288, 4);
        XENON_SCALAR_FIELD(turretHorizSpanRight, 0x28C, 4);
        XENON_SCALAR_FIELD(turretVertSpanUp, 0x290, 4);
        XENON_SCALAR_FIELD(turretVertSpanDown, 0x294, 4);
        XENON_SCALAR_FIELD(turretHorizResistLeft, 0x298, 4);
        XENON_SCALAR_FIELD(turretHorizResistRight, 0x29C, 4);
        XENON_SCALAR_FIELD(turretVertResistUp, 0x2A0, 4);
        XENON_SCALAR_FIELD(turretVertResistDown, 0x2A4, 4);
        XENON_SCALAR_FIELD(turretRotRate, 0x2A8, 4);
        XENON_SCALAR_FIELD(trophyEnabled, 0x2B4, 4);
        XENON_SCALAR_FIELD(trophyRadius, 0x2B8, 4);
        XENON_SCALAR_FIELD(trophyInactiveRadius, 0x2BC, 4);
        XENON_SCALAR_FIELD(trophyAmmoCount, 0x2C0, 4);
        XENON_SCALAR_FIELD(trophyReloadTime, 0x2C4, 4);
        XENON_SCALAR_FIELD(trophyTags, 0x2C8, 8);
        XENON_SCALAR_FIELD(compassIconWidth, 0x2E8, 4);
        XENON_SCALAR_FIELD(compassIconHeight, 0x2EC, 4);
        XENON_SCALAR_FIELD(engineSndSpeed, 0x300, 4);
        XENON_SCALAR_FIELD(audioOriginTag, 0x304, 2);
        XENON_SCALAR_FIELD(engineSndSpeedAlt, 0x318, 4);
        XENON_SCALAR_FIELD(audioOriginTagAlt, 0x31C, 2);
        XENON_SCALAR_FIELD(engineStartUpLength, 0x32C, 4);
        XENON_SCALAR_FIELD(engineRampUpLength, 0x340, 4);
        XENON_SCALAR_FIELD(engineRampDownLength, 0x348, 4);
        XENON_SCALAR_FIELD(suspensionSoftCompression, 0x350, 4);
        XENON_SCALAR_FIELD(suspensionHardCompression, 0x358, 4);
        XENON_SCALAR_FIELD(collisionBlendSpeed, 0x360, 4);
        XENON_SCALAR_FIELD(speedSndBlendSpeed, 0x368, 4);
        XENON_SCALAR_FIELD(surfaceSndBlendSpeed, 0x3EC, 4);
        XENON_SCALAR_FIELD(slideVolume, 0x3F0, 4);
        XENON_SCALAR_FIELD(slideBlendSpeed, 0x3F4, 4);
        XENON_SCALAR_FIELD(inAirPitch, 0x3F8, 4);
    }

#undef XENON_SCALAR_FIELD

    // Reads every scalar field of an IW5 structure from its big-endian Xbox 360 record.
    template<typename T> void ReadScalars(T& out, const std::uint8_t* wire)
    {
        VisitScalars(out,
                     [wire](auto& member, const std::size_t offset)
                     {
                         ReadBigEndian(member, wire + offset);
                     });
    }

    // Writes every scalar field of an IW5 structure to its big-endian Xbox 360 record.
    template<typename T> void WriteScalars(T& in, std::uint8_t* wire)
    {
        VisitScalars(in,
                     [wire](const auto& member, const std::size_t offset)
                     {
                         WriteBigEndian(member, wire + offset);
                     });
    }
} // namespace IW5Xenon::scalar_fields
