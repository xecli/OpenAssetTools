#pragma once

// A vehicle names its turret weapon by the weapon's file path ("mp/cobra_20mm_mp"), and the loader takes the weapon asset
// named like the file. Where the stock weapon asset is named otherwise (prague's flare names "sp/AGM_114", the weapon is
// "agm_114"), the dumped vehicle names the weapon asset under this key.
namespace IW5Xenon::vehicle_turret
{
    inline constexpr auto KEY = "turretWeapon";
} // namespace IW5Xenon::vehicle_turret
