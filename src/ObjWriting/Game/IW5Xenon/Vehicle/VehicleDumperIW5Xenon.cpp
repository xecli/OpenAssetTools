#include "VehicleDumperIW5Xenon.h"

#include "Game/IW5/Vehicle/VehicleDumperIW5.h"
#include "Game/IW5Xenon/Vehicle/VehicleTurretIW5Xenon.h"
#include "Game/IW5Xenon/Weapon/PcStructuresIW5Xenon.h"

#include <string>
#include <utility>
#include <vector>

using namespace IW5Xenon;

namespace
{
    // The asset name of the turret weapon, when the loader cannot tell it from the turret weapon name: stock vehicles name
    // the weapon by its file path ("sp/AGM_114") in another case than the weapon asset ("agm_114").
    std::vector<std::pair<std::string, std::string>> TurretWeaponValues(const Vehicle& vehicle)
    {
        if (!vehicle.turretWeapon || !vehicle.turretWeapon->szInternalName || !vehicle.turretWeaponName)
            return {};

        const std::string turretWeaponName(vehicle.turretWeaponName);
        const std::string weaponName(vehicle.turretWeapon->szInternalName);
        if (turretWeaponName == weaponName || turretWeaponName.substr(turretWeaponName.rfind('/') + 1u) == weaponName)
            return {};

        return {
            {std::string(vehicle_turret::KEY), weaponName}
        };
    }
} // namespace

namespace vehicle
{
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetVehicle::Type>& asset)
    {
        PcStructureConverter converter;
        vehicle::DumperIW5::DumpVehicle(context, asset.m_name, *converter.Convert(*asset.Asset()), *asset.m_zone, TurretWeaponValues(*asset.Asset()));
    }
} // namespace vehicle
