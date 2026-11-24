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

// ============================================================
// Vehicles. Mirrors Loader_Vehicle: the 0x3FC root kept as source bytes
// (script strings stay raw; the zone keeps the source table), children in the
// machine order: names, physics preset, turret weapon, the 22 named sound
// slots interleaved with tags/fx/icons, then the 31 surface sounds.
// ============================================================

void ContentWriter::WriteAsset_Vehicle(Vehicle* asset)
{
    const AssetZoneScope zoneScope(*this, asset);
    const auto fill = m_stream->WriteWithFill(VEHICLE_WIRE_SIZE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memcpy(d, asset->source.data(), VEHICLE_WIRE_SIZE);
    WriteZoneScriptStrings(d + offsetof(VehicleWire, trophyTags), 4u);
    WriteZoneScriptStrings(d + offsetof(VehicleWire, audioOriginTag), 1u);
    WriteZoneScriptStrings(d + offsetof(VehicleWire, audioOriginTagAlt), 1u);

    const size_t phys = offsetof(VehicleWire, vehPhysDef);
    const size_t namedSounds[] = {offsetof(VehicleWire, turretSpinSnd),     offsetof(VehicleWire, turretStopSnd),     offsetof(VehicleWire, idleLowSnd),
                                  offsetof(VehicleWire, idleHighSnd),       offsetof(VehicleWire, engineLowSnd),      offsetof(VehicleWire, engineHighSnd),
                                  offsetof(VehicleWire, idleLowSndAlt),     offsetof(VehicleWire, idleHighSndAlt),    offsetof(VehicleWire, engineLowSndAlt),
                                  offsetof(VehicleWire, engineHighSndAlt),  offsetof(VehicleWire, turretSpinSndAlt),  offsetof(VehicleWire, turretStopSndAlt),
                                  offsetof(VehicleWire, engineStartUpSnd),  offsetof(VehicleWire, engineShutdownSnd), offsetof(VehicleWire, engineIdleSnd),
                                  offsetof(VehicleWire, engineSustainSnd),  offsetof(VehicleWire, engineRampUpSnd),   offsetof(VehicleWire, engineRampDownSnd),
                                  offsetof(VehicleWire, suspensionSoftSnd), offsetof(VehicleWire, suspensionHardSnd), offsetof(VehicleWire, collisionSnd),
                                  offsetof(VehicleWire, speedSnd)};
    SoundAliasCustom* namedSlots[] = {&asset->turretSpinSnd,    &asset->turretStopSnd,     &asset->idleLowSnd,        &asset->idleHighSnd,
                                      &asset->engineLowSnd,     &asset->engineHighSnd,     &asset->idleLowSndAlt,     &asset->idleHighSndAlt,
                                      &asset->engineLowSndAlt,  &asset->engineHighSndAlt,  &asset->turretSpinSndAlt,  &asset->turretStopSndAlt,
                                      &asset->engineStartUpSnd, &asset->engineShutdownSnd, &asset->engineIdleSnd,     &asset->engineSustainSnd,
                                      &asset->engineRampUpSnd,  &asset->engineRampDownSnd, &asset->suspensionSoftSnd, &asset->suspensionHardSnd,
                                      &asset->collisionSnd,     &asset->speedSnd};
    static_assert(std::size(namedSounds) == 22u && std::size(namedSlots) == 22u);

    for (const size_t offset : {offsetof(VehicleWire, name),
                                offsetof(VehicleWire, useHintString),
                                phys + offsetof(VehiclePhysDefWire, physPresetName),
                                phys + offsetof(VehiclePhysDefWire, physPreset),
                                phys + offsetof(VehiclePhysDefWire, accelGraphName),
                                offsetof(VehicleWire, turretWeaponName),
                                offsetof(VehicleWire, turretWeapon),
                                offsetof(VehicleWire, trophyExplodeFx),
                                offsetof(VehicleWire, trophyFlashFx),
                                offsetof(VehicleWire, compassFriendlyIcon),
                                offsetof(VehicleWire, compassEnemyIcon),
                                offsetof(VehicleWire, compassFriendlyAltIcon),
                                offsetof(VehicleWire, compassEnemyAltIcon),
                                offsetof(VehicleWire, surfaceSndPrefix)})
        WriteBE32(d, offset, 0u);
    for (const auto offset : namedSounds)
        WriteBE32(d, offset, 0u);
    for (size_t i = 0; i < VEHICLE_SURFACE_SND_COUNT; ++i)
        WriteBE32(d, offsetof(VehicleWire, surfaceSnds) + i * 4u, 0u);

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
    const auto sounds = [&](const size_t begin, const size_t end)
    {
        for (auto i = begin; i < end; ++i)
            WriteSndAliasCustom(*namedSlots[i], at(namedSounds[i]));
    };

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    str(asset->name, offsetof(VehicleWire, name));
    str(asset->useHintString, offsetof(VehicleWire, useHintString));
    str(asset->physPresetName, phys + offsetof(VehiclePhysDefWire, physPresetName));
    WriteAssetPtr_PhysPreset(asset->physPreset, at(phys + offsetof(VehiclePhysDefWire, physPreset)));
    str(asset->accelGraphName, phys + offsetof(VehiclePhysDefWire, accelGraphName));
    str(asset->turretWeaponName, offsetof(VehicleWire, turretWeaponName));
    WriteAssetPtr_WeaponCompleteDef(asset->turretWeapon, at(offsetof(VehicleWire, turretWeapon)));
    sounds(0, 2);
    WriteAssetPtr_FxEffectDef(asset->trophyExplodeFx, at(offsetof(VehicleWire, trophyExplodeFx)));
    WriteAssetPtr_FxEffectDef(asset->trophyFlashFx, at(offsetof(VehicleWire, trophyFlashFx)));
    WriteAssetPtr_Material(asset->compassFriendlyIcon, at(offsetof(VehicleWire, compassFriendlyIcon)));
    WriteAssetPtr_Material(asset->compassEnemyIcon, at(offsetof(VehicleWire, compassEnemyIcon)));
    WriteAssetPtr_Material(asset->compassFriendlyAltIcon, at(offsetof(VehicleWire, compassFriendlyAltIcon)));
    WriteAssetPtr_Material(asset->compassEnemyAltIcon, at(offsetof(VehicleWire, compassEnemyAltIcon)));
    sounds(2, 6);
    sounds(6, 10);
    sounds(10, 22);
    str(asset->surfaceSndPrefix, offsetof(VehicleWire, surfaceSndPrefix));
    for (size_t i = 0; i < VEHICLE_SURFACE_SND_COUNT; ++i)
        WriteSndAliasCustom(asset->surfaceSnds[i], at(offsetof(VehicleWire, surfaceSnds) + i * 4u));
    m_stream->PopBlock();
}
