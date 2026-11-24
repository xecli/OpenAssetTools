#include "LoaderVehicleIW5Xenon.h"

#include "Game/IW5/ObjConstantsIW5.h"
#include "Game/IW5/Vehicle/VehicleFieldsIW5.h"
#include "Game/IW5/Vehicle/VehicleStringsIW5.h"
#include "Game/IW5Xenon/InfoString/InfoStringLoaderIW5Xenon.h"
#include "Game/IW5Xenon/InfoString/InfoStringToStructConverterIW5Xenon.h"
#include "Game/IW5Xenon/Vehicle/VehicleTurretIW5Xenon.h"
#include "Game/IW5Xenon/Weapon/ScalarFieldsIW5Xenon.h"
#include "Utils/Logging/Log.h"
#include "Vehicle/VehicleCommon.h"

#include <cassert>
#include <memory>
#include <string>
#include <type_traits>
#include <unordered_map>
#include <vector>

using namespace IW5Xenon;

// Vehicles are read with the IW5 field table into an IW5 VehicleDef, like on PC, which is then written to the IW5 Xbox
// 360 record: its scalars at their record offsets and its references as IW5 Xbox 360 assets.
namespace
{
    constexpr const char* SURFACE_SOUND_SUFFIXES[]{
        "_default", "_bark",    "_brick",   "_carpet", "_cloth",   "_concrete", "_dirt",         "_flesh",      "_foliage", "_glass", "_grass",
        "_gravel",  "_ice",     "_metal",   "_mud",    "_paper",   "_plaster",  "_rock",         "_sand",       "_snow",    "_water", "_wood",
        "_asphalt", "_ceramic", "_plastic", "_rubber", "_cushion", "_fruit",    "_paintedmetal", "_riotshield", "_slush",
    };

    class InfoStringToVehicleConverter final : public InfoStringToStructConverter
    {
    public:
        InfoStringToVehicleConverter(const InfoString& infoString,
                                     IW5::VehicleDef& vehicle,
                                     ZoneScriptStrings& zoneScriptStrings,
                                     MemoryManager& memory,
                                     AssetCreationContext& context,
                                     GenericAssetRegistration& registration)
            : InfoStringToStructConverter(
                  infoString, &vehicle, zoneScriptStrings, memory, context, registration, IW5::vehicle_fields, std::extent_v<decltype(IW5::vehicle_fields)>)
        {
        }

    protected:
        bool ConvertExtensionField(const IW5::cspField_t& field, const std::string& value) override
        {
            switch (static_cast<IW5::VehicleFieldType>(field.iFieldType))
            {
            case IW5::VFT_TYPE:
                return ConvertEnumInt(field.szName, value, field.iOffset, IW5::s_vehicleClassNames, std::extent_v<decltype(IW5::s_vehicleClassNames)>);

            case IW5::VFT_AXLE_STEERING:
            case IW5::VFT_AXLE_POWER:
            case IW5::VFT_AXLE_BRAKING:
                return ConvertEnumInt(field.szName, value, field.iOffset, IW5::s_vehicleAxleTypeNames, std::extent_v<decltype(IW5::s_vehicleAxleTypeNames)>);

            case IW5::VFT_TROPHY_TAGS:
                return ConvertTrophyTags(field, value);

            case IW5::VFT_CAM_Z_OFFSET_MODE:
                return ConvertEnumInt(
                    field.szName, value, field.iOffset, IW5::s_vehicleCameraZOffsetModeNames, std::extent_v<decltype(IW5::s_vehicleCameraZOffsetModeNames)>);

            case IW5::VFT_NUM:
            default:
                assert(false);
                return false;
            }
        }

    private:
        bool ConvertTrophyTags(const IW5::cspField_t& field, const std::string& value)
        {
            std::vector<std::string> valueArray;
            if (!ParseAsArray(value, valueArray))
            {
                con::error("Failed to parse trophy tags as array");
                return false;
            }

            if (valueArray.size() > std::extent_v<decltype(IW5::VehicleDef::trophyTags)>)
            {
                con::error("Cannot have more than {} trophy tags!", std::extent_v<decltype(IW5::VehicleDef::trophyTags)>);
                return false;
            }

            auto* trophyTags = reinterpret_cast<scr_string_t*>(reinterpret_cast<uintptr_t>(m_structure) + field.iOffset);
            for (auto i = 0u; i < valueArray.size(); i++)
            {
                if (valueArray[i].empty())
                    continue;

                const auto scriptString = m_zone_script_strings.AddOrGetScriptString(valueArray[i]);
                trophyTags[i] = scriptString;
                m_registration.AddScriptString(scriptString);
            }

            return true;
        }
    };

    bool LoadDependencies(Vehicle& vehicle, const InfoString& infoString, AssetCreationContext& context, GenericAssetRegistration& registration)
    {
        if (vehicle.physPresetName && vehicle.physPresetName[0])
        {
            auto* physPreset = context.LoadDependency<AssetPhysPreset>(vehicle.physPresetName);
            if (physPreset == nullptr)
            {
                con::error("Failed to load phys preset asset \"{}\"", vehicle.physPresetName);
                return false;
            }

            vehicle.physPreset = physPreset->Asset();
            registration.AddDependency(physPreset);
        }

        if (vehicle.turretWeaponName && vehicle.turretWeaponName[0])
        {
            // Stock vehicles name the turret by its weapon file path ("mp/cobra_20mm_mp") and point at the weapon asset
            // named like the file ("cobra_20mm_mp").
            // A vehicle file names the weapon asset when its name differs from the turret weapon name in more than the path.
            auto namedWeapon = false;
            const auto& weaponName = infoString.GetValueForKey(vehicle_turret::KEY, &namedWeapon);
            std::string turretWeaponName(namedWeapon ? weaponName : vehicle.turretWeaponName);
            // A name with a leading comma names the weapon as a reference (an asset of another zone).
            if (turretWeaponName.starts_with(','))
                turretWeaponName.erase(0u, 1u);
            auto* weapon = context.LoadDependencyGeneric(ASSET_TYPE_WEAPON, turretWeaponName, false);
            if (weapon == nullptr && turretWeaponName.find('/') != std::string::npos)
                weapon = context.LoadDependencyGeneric(ASSET_TYPE_WEAPON, turretWeaponName.substr(turretWeaponName.rfind('/') + 1u), false);
            if (weapon == nullptr)
            {
                con::error("Failed to load weapon asset \"{}\"", vehicle.turretWeaponName);
                return false;
            }

            vehicle.turretWeapon = static_cast<WeaponCompleteDef*>(weapon->m_ptr);
            registration.AddDependency(weapon);
        }

        return true;
    }

    void CreateSurfaceSounds(IW5::VehicleDef& vehicle, MemoryManager& memory, AssetCreationContext& context, GenericAssetRegistration& registration)
    {
        if (vehicle.surfaceSndPrefix == nullptr || vehicle.surfaceSndPrefix[0] == '\0')
            return;

        static_assert(std::extent_v<decltype(IW5::VehicleDef::surfaceSnds)> == std::extent_v<decltype(SURFACE_SOUND_SUFFIXES)>);
        for (auto i = 0u; i < std::extent_v<decltype(IW5::VehicleDef::surfaceSnds)>; i++)
        {
            const auto soundName = std::string(vehicle.surfaceSndPrefix) + SURFACE_SOUND_SUFFIXES[i];
            vehicle.surfaceSnds[i].name = memory.Alloc<IW5::snd_alias_list_name>();
            vehicle.surfaceSnds[i].name->soundName = memory.Dup(soundName.c_str());
            registration.AddIndirectAssetReference(context.LoadIndirectAssetReference<AssetSound>(soundName));
        }
    }

    // Stock vehicles hold no string where the vehicle file has an empty one.
    const char* NullIfEmpty(const char* value)
    {
        return value && value[0] ? value : nullptr;
    }

    void ConvertToXenon(IW5::VehicleDef& in, Vehicle& out, MemoryManager& memory)
    {
        scalar_fields::WriteScalars(in, out.source.data());

        out.type = static_cast<std::int32_t>(in.type);
        out.useHintString = NullIfEmpty(in.useHintString);
        out.physPresetName = NullIfEmpty(in.vehPhysDef.physPresetName);
        out.accelGraphName = NullIfEmpty(in.vehPhysDef.accelGraphName);
        out.turretWeaponName = NullIfEmpty(in.turretWeaponName);
        out.turretSpinSnd = ToXenonSound(in.turretSpinSnd, memory);
        out.turretStopSnd = ToXenonSound(in.turretStopSnd, memory);
        for (auto i = 0u; i < std::extent_v<decltype(IW5::VehicleDef::trophyTags)>; i++)
            out.trophyTags[i] = in.trophyTags[i];
        out.trophyExplodeFx = ToXenon<FxEffectDef>(in.trophyExplodeFx);
        out.trophyFlashFx = ToXenon<FxEffectDef>(in.trophyFlashFx);
        out.compassFriendlyIcon = ToXenon<Material>(in.compassFriendlyIcon);
        out.compassEnemyIcon = ToXenon<Material>(in.compassEnemyIcon);
        out.compassFriendlyAltIcon = ToXenon<Material>(in.compassFriendlyAltIcon);
        out.compassEnemyAltIcon = ToXenon<Material>(in.compassEnemyAltIcon);
        out.idleLowSnd = ToXenonSound(in.idleLowSnd, memory);
        out.idleHighSnd = ToXenonSound(in.idleHighSnd, memory);
        out.engineLowSnd = ToXenonSound(in.engineLowSnd, memory);
        out.engineHighSnd = ToXenonSound(in.engineHighSnd, memory);
        out.audioOriginTag = in.audioOriginTag;
        out.idleLowSndAlt = ToXenonSound(in.idleLowSndAlt, memory);
        out.idleHighSndAlt = ToXenonSound(in.idleHighSndAlt, memory);
        out.engineLowSndAlt = ToXenonSound(in.engineLowSndAlt, memory);
        out.engineHighSndAlt = ToXenonSound(in.engineHighSndAlt, memory);
        out.audioOriginTagAlt = in.audioOriginTagAlt;
        out.turretSpinSndAlt = ToXenonSound(in.turretSpinSndAlt, memory);
        out.turretStopSndAlt = ToXenonSound(in.turretStopSndAlt, memory);
        out.engineStartUpSnd = ToXenonSound(in.engineStartUpSnd, memory);
        out.engineShutdownSnd = ToXenonSound(in.engineShutdownSnd, memory);
        out.engineIdleSnd = ToXenonSound(in.engineIdleSnd, memory);
        out.engineSustainSnd = ToXenonSound(in.engineSustainSnd, memory);
        out.engineRampUpSnd = ToXenonSound(in.engineRampUpSnd, memory);
        out.engineRampDownSnd = ToXenonSound(in.engineRampDownSnd, memory);
        out.suspensionSoftSnd = ToXenonSound(in.suspensionSoftSnd, memory);
        out.suspensionHardSnd = ToXenonSound(in.suspensionHardSnd, memory);
        out.collisionSnd = ToXenonSound(in.collisionSnd, memory);
        out.speedSnd = ToXenonSound(in.speedSnd, memory);
        out.surfaceSndPrefix = NullIfEmpty(in.surfaceSndPrefix);
        for (auto i = 0u; i < VEHICLE_SURFACE_SND_COUNT; i++)
            out.surfaceSnds[i] = ToXenonSound(in.surfaceSnds[i], memory);
    }

    // The game's linker writes the sound alias record of a sound name once: vehicles of a zone naming the same sound point
    // at one record, as do two sounds of one vehicle.
    class VehicleSoundSharing
    {
    public:
        void Share(Vehicle& vehicle)
        {
            for (auto* sound :
                 {&vehicle.turretSpinSnd,    &vehicle.turretStopSnd,    &vehicle.idleLowSnd,        &vehicle.idleHighSnd,       &vehicle.engineLowSnd,
                  &vehicle.engineHighSnd,    &vehicle.idleLowSndAlt,    &vehicle.idleHighSndAlt,    &vehicle.engineLowSndAlt,   &vehicle.engineHighSndAlt,
                  &vehicle.turretSpinSndAlt, &vehicle.turretStopSndAlt, &vehicle.engineStartUpSnd,  &vehicle.engineShutdownSnd, &vehicle.engineIdleSnd,
                  &vehicle.engineSustainSnd, &vehicle.engineRampUpSnd,  &vehicle.engineRampDownSnd, &vehicle.suspensionSoftSnd, &vehicle.suspensionHardSnd,
                  &vehicle.collisionSnd,     &vehicle.speedSnd})
                ShareSound(*sound);
            for (auto& sound : vehicle.surfaceSnds)
                ShareSound(sound);
        }

    private:
        void ShareSound(SoundAliasCustom& sound)
        {
            if (!sound.name || !sound.name->soundName)
                return;

            sound.name = m_records.try_emplace(sound.name->soundName, sound.name).first->second;
        }

        std::unordered_map<std::string, SoundAliasCustomName*> m_records;
    };

    InfoStringAssetCreator CreateVehicle(MemoryManager& memory, Zone& zone)
    {
        auto soundSharing = std::make_shared<VehicleSoundSharing>();
        return [&memory, &zone, soundSharing](const std::string& assetName, const InfoString& infoString, AssetCreationContext& context)
        {
            auto* vehicle = memory.Alloc<Vehicle>();
            vehicle->name = memory.Dup(assetName.c_str());

            AssetRegistration<AssetVehicle> registration(assetName, vehicle);

            IW5::VehicleDef pcVehicle{};
            InfoStringToVehicleConverter converter(infoString, pcVehicle, zone.m_script_strings, memory, context, registration);
            if (!converter.Convert())
            {
                con::error("Failed to parse vehicle: \"{}\"", assetName);
                return AssetCreationResult::Failure();
            }

            pcVehicle.vehPhysDef.topSpeed = pcVehicle.topSpeed;
            pcVehicle.vehPhysDef.suspensionTravelFront = pcVehicle.suspensionTravel;
            CreateSurfaceSounds(pcVehicle, memory, context, registration);

            ConvertToXenon(pcVehicle, *vehicle, memory);
            soundSharing->Share(*vehicle);
            if (!LoadDependencies(*vehicle, infoString, context, registration))
            {
                con::error("Failed to parse vehicle: \"{}\"", assetName);
                return AssetCreationResult::Failure();
            }

            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        };
    }
} // namespace

namespace vehicle
{
    std::unique_ptr<AssetCreator<AssetVehicle>> CreateRawLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
    {
        return std::make_unique<RawInfoStringLoader<AssetVehicle>>(
            searchPath, GetFileNameForAssetName, IW5::INFO_STRING_PREFIX_VEHICLE, CreateVehicle(memory, zone));
    }

    std::unique_ptr<AssetCreator<AssetVehicle>> CreateGdtLoaderIW5Xenon(MemoryManager& memory, IGdtQueryable& gdt, Zone& zone)
    {
        return std::make_unique<GdtInfoStringLoader<AssetVehicle>>(gdt, IW5::GDF_FILENAME_VEHICLE, CreateVehicle(memory, zone));
    }
} // namespace vehicle
