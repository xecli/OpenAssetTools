#pragma once

#include "Game/IW5Xenon/WeaponTypesIW5Xenon.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace IW5
{
    struct PhysPreset;
}

namespace IW5Xenon
{
    // TU24 VehicleDef root. The machine reads one 0x3FC block with the read flag
    // set (li r5,0x3FC at 0x821E0E00, Load_Stream at 0x821E0E08) and allocates
    // it 4-byte aligned (mask 3 at 0x821E13B4/0x821E13B8). The root is read in
    // XFILE_BLOCK_TEMP; every child fixup runs with XFILE_BLOCK_VIRTUAL current.
    //
    // The pointer/scalar offsets below were recovered from the base loader
    // 0x821E0DF0 and the vehPhysDef sub-loader 0x821CD078. The scalar field
    // names between the loader-confirmed anchors come from the shared IW5 PC
    // VehicleDef schema and are not individually called out by the loader.
    static constexpr std::size_t VEHICLE_WIRE_SIZE = 0x3FCu;
    static constexpr std::size_t VEHICLE_PHYS_DEF_WIRE_SIZE = 0xB4u;
    static constexpr std::size_t VEHICLE_SURFACE_SND_COUNT = 31u;
    static constexpr std::size_t VEHICLE_SOUND_SLOT_COUNT = 53u;

    // Embedded VehiclePhysDef view (root + 0x0AC, size 0xB4). The sub-loader
    // performs one 180-byte no-op Load_Stream and then resolves its two strings
    // and one physpreset pointer relative to root + 0x0AC.
    struct VehiclePhysDefWire
    {
        std::uint8_t opaque00[0x04];
        std::uint32_t physPresetName; // 0x04, root + 0x0B0
        std::uint32_t physPreset;     // 0x08, root + 0x0B4
        std::uint32_t accelGraphName; // 0x0C, root + 0x0B8
        std::uint8_t opaque10[0xA4];
    };

    static_assert(sizeof(VehiclePhysDefWire) == VEHICLE_PHYS_DEF_WIRE_SIZE);
    static_assert(offsetof(VehiclePhysDefWire, physPresetName) == 0x04u);
    static_assert(offsetof(VehiclePhysDefWire, physPreset) == 0x08u);
    static_assert(offsetof(VehiclePhysDefWire, accelGraphName) == 0x0Cu);

    // Fixed 32-bit Xenon serialization layout. Only the loader-confirmed anchor
    // offsets are named; the gaps stay opaque so no scalar is silently guessed.
    struct VehicleWire
    {
        std::uint32_t name;                   // 0x000, packed XString
        std::int32_t type;                    // 0x004, VehicleType scalar
        std::uint32_t useHintString;          // 0x008, packed XString
        std::uint8_t opaque00C[0x0A0];        // 0x00C
        VehiclePhysDefWire vehPhysDef;        // 0x0AC
        std::uint8_t opaque160[0x120];        // 0x160
        std::uint32_t turretWeaponName;       // 0x280, packed XString
        std::uint32_t turretWeapon;           // 0x284, weapon asset pointer
        std::uint8_t opaque288[0x024];        // 0x288
        std::uint32_t turretSpinSnd;          // 0x2AC, SndAliasCustom
        std::uint32_t turretStopSnd;          // 0x2B0, SndAliasCustom
        std::uint8_t opaque2B4[0x014];        // 0x2B4
        std::uint16_t trophyTags[4];          // 0x2C8, ScriptString[4]
        std::uint32_t trophyExplodeFx;        // 0x2D0, fx asset pointer
        std::uint32_t trophyFlashFx;          // 0x2D4, fx asset pointer
        std::uint32_t compassFriendlyIcon;    // 0x2D8, material asset pointer
        std::uint32_t compassEnemyIcon;       // 0x2DC, material asset pointer
        std::uint32_t compassFriendlyAltIcon; // 0x2E0, material asset pointer
        std::uint32_t compassEnemyAltIcon;    // 0x2E4, material asset pointer
        std::uint8_t opaque2E8[0x008];        // 0x2E8
        std::uint32_t idleLowSnd;             // 0x2F0, SndAliasCustom
        std::uint32_t idleHighSnd;            // 0x2F4, SndAliasCustom
        std::uint32_t engineLowSnd;           // 0x2F8, SndAliasCustom
        std::uint32_t engineHighSnd;          // 0x2FC, SndAliasCustom
        std::uint8_t opaque300[0x004];        // 0x300, engineSndSpeed scalar
        std::uint16_t audioOriginTag;         // 0x304, ScriptString
        std::uint16_t reserved306;            // 0x306, not read by the loader
        std::uint32_t idleLowSndAlt;          // 0x308, SndAliasCustom
        std::uint32_t idleHighSndAlt;         // 0x30C, SndAliasCustom
        std::uint32_t engineLowSndAlt;        // 0x310, SndAliasCustom
        std::uint32_t engineHighSndAlt;       // 0x314, SndAliasCustom
        std::uint8_t opaque318[0x004];        // 0x318, engineSndSpeedAlt scalar
        std::uint16_t audioOriginTagAlt;      // 0x31C, ScriptString
        std::uint16_t reserved31E;            // 0x31E, not read by the loader
        std::uint32_t turretSpinSndAlt;       // 0x320, SndAliasCustom
        std::uint32_t turretStopSndAlt;       // 0x324, SndAliasCustom
        std::uint32_t engineStartUpSnd;       // 0x328, SndAliasCustom
        std::uint8_t opaque32C[0x004];        // 0x32C, engineStartUpLength
        std::uint32_t engineShutdownSnd;      // 0x330, SndAliasCustom
        std::uint32_t engineIdleSnd;          // 0x334, SndAliasCustom
        std::uint32_t engineSustainSnd;       // 0x338, SndAliasCustom
        std::uint32_t engineRampUpSnd;        // 0x33C, SndAliasCustom
        std::uint8_t opaque340[0x004];        // 0x340, engineRampUpLength
        std::uint32_t engineRampDownSnd;      // 0x344, SndAliasCustom
        std::uint8_t opaque348[0x004];        // 0x348, engineRampDownLength
        std::uint32_t suspensionSoftSnd;      // 0x34C, SndAliasCustom
        std::uint8_t opaque350[0x004];        // 0x350, suspensionSoftCompression
        std::uint32_t suspensionHardSnd;      // 0x354, SndAliasCustom
        std::uint8_t opaque358[0x004];        // 0x358, suspensionHardCompression
        std::uint32_t collisionSnd;           // 0x35C, SndAliasCustom
        std::uint8_t opaque360[0x004];        // 0x360, collisionBlendSpeed
        std::uint32_t speedSnd;               // 0x364, SndAliasCustom
        std::uint8_t opaque368[0x004];        // 0x368, speedSndBlendSpeed
        std::uint32_t surfaceSndPrefix;       // 0x36C, packed XString
        std::uint32_t surfaceSnds[31];        // 0x370, SndAliasCustom[31]
        std::uint8_t opaque3EC[0x010];        // 0x3EC..0x3FB
    };

    static_assert(sizeof(VehicleWire) == VEHICLE_WIRE_SIZE);
    static_assert(offsetof(VehicleWire, name) == 0x000u);
    static_assert(offsetof(VehicleWire, type) == 0x004u);
    static_assert(offsetof(VehicleWire, useHintString) == 0x008u);
    static_assert(offsetof(VehicleWire, vehPhysDef) == 0x0ACu);
    static_assert(offsetof(VehicleWire, turretWeaponName) == 0x280u);
    static_assert(offsetof(VehicleWire, turretWeapon) == 0x284u);
    static_assert(offsetof(VehicleWire, turretSpinSnd) == 0x2ACu);
    static_assert(offsetof(VehicleWire, turretStopSnd) == 0x2B0u);
    static_assert(offsetof(VehicleWire, trophyTags) == 0x2C8u);
    static_assert(offsetof(VehicleWire, trophyExplodeFx) == 0x2D0u);
    static_assert(offsetof(VehicleWire, trophyFlashFx) == 0x2D4u);
    static_assert(offsetof(VehicleWire, compassFriendlyIcon) == 0x2D8u);
    static_assert(offsetof(VehicleWire, compassEnemyIcon) == 0x2DCu);
    static_assert(offsetof(VehicleWire, compassFriendlyAltIcon) == 0x2E0u);
    static_assert(offsetof(VehicleWire, compassEnemyAltIcon) == 0x2E4u);
    static_assert(offsetof(VehicleWire, idleLowSnd) == 0x2F0u);
    static_assert(offsetof(VehicleWire, idleHighSnd) == 0x2F4u);
    static_assert(offsetof(VehicleWire, engineLowSnd) == 0x2F8u);
    static_assert(offsetof(VehicleWire, engineHighSnd) == 0x2FCu);
    static_assert(offsetof(VehicleWire, audioOriginTag) == 0x304u);
    static_assert(offsetof(VehicleWire, idleLowSndAlt) == 0x308u);
    static_assert(offsetof(VehicleWire, idleHighSndAlt) == 0x30Cu);
    static_assert(offsetof(VehicleWire, engineLowSndAlt) == 0x310u);
    static_assert(offsetof(VehicleWire, engineHighSndAlt) == 0x314u);
    static_assert(offsetof(VehicleWire, audioOriginTagAlt) == 0x31Cu);
    static_assert(offsetof(VehicleWire, turretSpinSndAlt) == 0x320u);
    static_assert(offsetof(VehicleWire, turretStopSndAlt) == 0x324u);
    static_assert(offsetof(VehicleWire, engineStartUpSnd) == 0x328u);
    static_assert(offsetof(VehicleWire, engineShutdownSnd) == 0x330u);
    static_assert(offsetof(VehicleWire, engineIdleSnd) == 0x334u);
    static_assert(offsetof(VehicleWire, engineSustainSnd) == 0x338u);
    static_assert(offsetof(VehicleWire, engineRampUpSnd) == 0x33Cu);
    static_assert(offsetof(VehicleWire, engineRampDownSnd) == 0x344u);
    static_assert(offsetof(VehicleWire, suspensionSoftSnd) == 0x34Cu);
    static_assert(offsetof(VehicleWire, suspensionHardSnd) == 0x354u);
    static_assert(offsetof(VehicleWire, collisionSnd) == 0x35Cu);
    static_assert(offsetof(VehicleWire, speedSnd) == 0x364u);
    static_assert(offsetof(VehicleWire, surfaceSndPrefix) == 0x36Cu);
    static_assert(offsetof(VehicleWire, surfaceSnds) == 0x370u);

    // Host view of the decoded root. The raw root is preserved verbatim; the
    // eight direct asset slots are populated by their
    // established child loaders, which own the FOLLOWING/INSERT/packed/null
    // behaviour. All 53 SndAliasCustom slots are populated through the shared
    // TU24 0x82315180 helper at their exact machine positions; the six 16-bit
    // ScriptString halfwords remain fail-closed while nonzero because the
    // 0x821F6AA0 host remap is not known (see Loader_Vehicle).
    struct Vehicle
    {
        std::array<std::uint8_t, VEHICLE_WIRE_SIZE> source{};
        const char* name{};
        std::int32_t type{};
        const char* useHintString{};
        const char* physPresetName{};
        IW5::PhysPreset* physPreset{};
        const char* accelGraphName{};
        const char* turretWeaponName{};
        WeaponCompleteDef* turretWeapon{};
        SoundAliasCustom turretSpinSnd{};
        SoundAliasCustom turretStopSnd{};
        std::uint16_t trophyTags[4]{};
        FxEffectDef* trophyExplodeFx{};
        FxEffectDef* trophyFlashFx{};
        Material* compassFriendlyIcon{};
        Material* compassEnemyIcon{};
        Material* compassFriendlyAltIcon{};
        Material* compassEnemyAltIcon{};
        SoundAliasCustom idleLowSnd{};
        SoundAliasCustom idleHighSnd{};
        SoundAliasCustom engineLowSnd{};
        SoundAliasCustom engineHighSnd{};
        std::uint16_t audioOriginTag{};
        SoundAliasCustom idleLowSndAlt{};
        SoundAliasCustom idleHighSndAlt{};
        SoundAliasCustom engineLowSndAlt{};
        SoundAliasCustom engineHighSndAlt{};
        std::uint16_t audioOriginTagAlt{};
        SoundAliasCustom turretSpinSndAlt{};
        SoundAliasCustom turretStopSndAlt{};
        SoundAliasCustom engineStartUpSnd{};
        SoundAliasCustom engineShutdownSnd{};
        SoundAliasCustom engineIdleSnd{};
        SoundAliasCustom engineSustainSnd{};
        SoundAliasCustom engineRampUpSnd{};
        SoundAliasCustom engineRampDownSnd{};
        SoundAliasCustom suspensionSoftSnd{};
        SoundAliasCustom suspensionHardSnd{};
        SoundAliasCustom collisionSnd{};
        SoundAliasCustom speedSnd{};
        const char* surfaceSndPrefix{};
        SoundAliasCustom surfaceSnds[VEHICLE_SURFACE_SND_COUNT]{};
    };
} // namespace IW5Xenon
