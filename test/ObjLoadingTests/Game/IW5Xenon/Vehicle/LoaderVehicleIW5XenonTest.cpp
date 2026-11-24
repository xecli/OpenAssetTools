#include "Game/IW5Xenon/Vehicle/LoaderVehicleIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Weapon/LoaderWeaponIW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <string>

using namespace IW5Xenon;
using namespace Catch;

namespace
{
    template<typename T, AssetDefinition Asset_t> T* AddAsset(Zone& zone, const std::string& name, const char* T::* nameField)
    {
        auto* asset = zone.Memory().Alloc<T>();
        asset->*nameField = zone.Memory().Dup(name.c_str());
        zone.m_pools.AddAsset<Asset_t>(std::make_unique<XAssetInfo<T>>(Asset_t::EnumEntry, name, asset));
        return asset;
    }

    std::uint32_t BigEndian32(const std::uint8_t* bytes)
    {
        return (static_cast<std::uint32_t>(bytes[0]) << 24u) | (static_cast<std::uint32_t>(bytes[1]) << 16u) | (static_cast<std::uint32_t>(bytes[2]) << 8u)
               | bytes[3];
    }

    float BigEndianFloat(const std::uint8_t* bytes)
    {
        const auto bits = BigEndian32(bytes);
        float value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }
} // namespace

TEST_CASE("LoaderVehicleIW5Xenon: Loads a raw vehicle", "[iw5xenon][vehicle][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    auto* physPreset = AddAsset<IW5::PhysPreset, AssetPhysPreset>(zone, "vehicle_phys", &IW5::PhysPreset::name);
    auto* icon = AddAsset<Material, AssetMaterial>(zone, "compass_icon", &Material::name);

    MockSearchPath searchPath;
    searchPath.AddFileData("vehicles/test_vehicle",
                           R"(VEHICLEFILE\type\4 wheel\health\350\topSpeed\10\suspensionTravel\12.5\physicsPreset\vehicle_phys)"
                           R"(\compassFriendlyIcon\compass_icon\audioOriginTag\tag_engine\surfaceSndPrefix\veh_tires)"
                           R"(\useHintString\\audioOriginTagAlt\\accelerationGraph\)");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = vehicle::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    REQUIRE(loader->CreateAsset("test_vehicle", context).HasBeenSuccessful());

    const auto* info = zone.m_pools.GetAsset(ASSET_TYPE_VEHICLE, "test_vehicle");
    REQUIRE(info);
    const auto* vehicle = static_cast<const Vehicle*>(info->m_ptr);
    CHECK(std::string(vehicle->name) == "test_vehicle");
    CHECK(std::string(vehicle->physPresetName) == "vehicle_phys");
    CHECK(vehicle->physPreset == physPreset);
    CHECK(vehicle->compassFriendlyIcon == icon);
    CHECK(vehicle->compassEnemyIcon == nullptr);
    // Empty strings and script strings are left out, as in stock vehicles.
    CHECK(vehicle->useHintString == nullptr);
    CHECK(vehicle->accelGraphName == nullptr);
    CHECK(vehicle->audioOriginTagAlt == 0u);

    // Scalars are written big-endian at their record offsets.
    CHECK(BigEndian32(&vehicle->source[0x00C]) == 350u);
    CHECK(BigEndianFloat(&vehicle->source[0x018]) == Approx(176.0f));
    // The physics topSpeed and front suspension travel follow the vehicle's, as on PC.
    CHECK(BigEndianFloat(&vehicle->source[0x0C8]) == Approx(176.0f));
    CHECK(BigEndianFloat(&vehicle->source[0x0DC]) == Approx(12.5f));
    CHECK(BigEndianFloat(&vehicle->source[0x16C]) == Approx(12.5f));

    // The script string is the zone's and stays in the record.
    REQUIRE(vehicle->audioOriginTag != 0u);
    CHECK(zone.m_script_strings.Value(vehicle->audioOriginTag) == "tag_engine");
    CHECK(((vehicle->source[0x304] << 8u) | vehicle->source[0x305]) == vehicle->audioOriginTag);

    // The surface sounds are the prefix with each surface suffix.
    REQUIRE(vehicle->surfaceSnds[0].name);
    CHECK(std::string(vehicle->surfaceSnds[0].name->soundName) == "veh_tires_default");
    // Stock vehicles name these surfaces as uaz_surface_npc_paintedmetal and uaz_surface_npc_riotshield.
    REQUIRE(vehicle->surfaceSnds[28].name);
    CHECK(std::string(vehicle->surfaceSnds[28].name->soundName) == "veh_tires_paintedmetal");
    REQUIRE(vehicle->surfaceSnds[29].name);
    CHECK(std::string(vehicle->surfaceSnds[29].name->soundName) == "veh_tires_riotshield");
    REQUIRE(vehicle->surfaceSnds[30].name);
    CHECK(std::string(vehicle->surfaceSnds[30].name->soundName) == "veh_tires_slush");
    CHECK(vehicle->idleLowSnd.name == nullptr);
}

TEST_CASE("LoaderVehicleIW5Xenon: A turret named by its weapon file path uses the weapon of that file", "[iw5xenon][vehicle][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    auto* weapon = AddAsset<WeaponCompleteDef, AssetWeapon>(zone, "cobra_20mm_mp", &WeaponCompleteDef::szInternalName);

    MockSearchPath searchPath;
    searchPath.AddFileData("vehicles/test_vehicle", R"(VEHICLEFILE\type\helicopter\turretWeaponName\mp/cobra_20mm_mp)");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = vehicle::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    REQUIRE(loader->CreateAsset("test_vehicle", context).HasBeenSuccessful());
    const auto* vehicle = static_cast<const Vehicle*>(zone.m_pools.GetAsset(ASSET_TYPE_VEHICLE, "test_vehicle")->m_ptr);
    CHECK(std::string(vehicle->turretWeaponName) == "mp/cobra_20mm_mp");
    CHECK(vehicle->turretWeapon == weapon);
}

TEST_CASE("LoaderVehicleIW5Xenon: A missing phys preset fails the vehicle", "[iw5xenon][vehicle][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("vehicles/test_vehicle", R"(VEHICLEFILE\type\4 wheel\physicsPreset\missing)");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = vehicle::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    CHECK(loader->CreateAsset("test_vehicle", context).HasFailed());
}

TEST_CASE("LoaderVehicleIW5Xenon: A turret weapon named by the vehicle file is the weapon of that name", "[iw5xenon][vehicle][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("weapons/agm_114", R"(WEAPONFILE\displayName\WEAPON_AGM)");
    searchPath.AddFileData("vehicles/flare", R"(VEHICLEFILE\type\helicopter\turretWeaponName\sp/AGM_114\turretWeapon\agm_114)");

    AssetCreatorCollection creators(zone);
    creators.AddAssetCreator(weapon::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone));
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = vehicle::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    REQUIRE(loader->CreateAsset("flare", context).HasBeenSuccessful());
    const auto* vehicle = static_cast<const Vehicle*>(zone.m_pools.GetAsset(ASSET_TYPE_VEHICLE, "flare")->m_ptr);
    CHECK(std::string(vehicle->turretWeaponName) == "sp/AGM_114");
    REQUIRE(vehicle->turretWeapon);
    CHECK(std::string(vehicle->turretWeapon->szInternalName) == "agm_114");
}

TEST_CASE("LoaderVehicleIW5Xenon: Vehicles share the sound alias record of a sound name", "[iw5xenon][vehicle][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("vehicles/hind", R"(VEHICLEFILE\type\helicopter\turretSpinSnd\heli_turret_spin\lowIdleSnd\heli_idle)");
    searchPath.AddFileData("vehicles/hind_ride", R"(VEHICLEFILE\type\helicopter\turretSpinSnd\heli_turret_spin\lowIdleSnd\heli_idle_ride)");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = vehicle::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    REQUIRE(loader->CreateAsset("hind", context).HasBeenSuccessful());
    REQUIRE(loader->CreateAsset("hind_ride", context).HasBeenSuccessful());
    const auto* hind = static_cast<const Vehicle*>(zone.m_pools.GetAsset(ASSET_TYPE_VEHICLE, "hind")->m_ptr);
    const auto* ride = static_cast<const Vehicle*>(zone.m_pools.GetAsset(ASSET_TYPE_VEHICLE, "hind_ride")->m_ptr);
    REQUIRE(hind->turretSpinSnd.name);
    CHECK(ride->turretSpinSnd.name == hind->turretSpinSnd.name);
    REQUIRE(ride->idleLowSnd.name);
    CHECK(ride->idleLowSnd.name != hind->idleLowSnd.name);
}

TEST_CASE("LoaderVehicleIW5Xenon: Converts miles per hour to inches per second in double precision", "[iw5xenon][vehicle][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    // 3.5 mph is 61.6 inches per second; multiplied in single precision it would be the float above 61.6.
    MockSearchPath searchPath;
    searchPath.AddFileData("vehicles/test_boat", R"(VEHICLEFILE\type\boat\topSpeed\3.5)");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = vehicle::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    REQUIRE(loader->CreateAsset("test_boat", context).HasBeenSuccessful());
    const auto* vehicle = static_cast<const Vehicle*>(zone.m_pools.GetAsset(ASSET_TYPE_VEHICLE, "test_boat")->m_ptr);
    CHECK(BigEndian32(&vehicle->source[0x018]) == 0x42766666u);
}

TEST_CASE("LoaderVehicleIW5Xenon: A turret weapon named as a reference is the weapon of the name without the comma", "[iw5xenon][vehicle][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("weapons/m1a1_turret", R"(WEAPONFILE\displayName\WEAPON_M1A1)");
    searchPath.AddFileData("vehicles/tank", R"(VEHICLEFILE\type\tank\turretWeaponName\sp/m1a1_turret\turretWeapon\,m1a1_turret)");

    AssetCreatorCollection creators(zone);
    creators.AddAssetCreator(weapon::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone));
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = vehicle::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    REQUIRE(loader->CreateAsset("tank", context).HasBeenSuccessful());
    const auto* vehicle = static_cast<const Vehicle*>(zone.m_pools.GetAsset(ASSET_TYPE_VEHICLE, "tank")->m_ptr);
    REQUIRE(vehicle->turretWeapon);
    CHECK(std::string(vehicle->turretWeapon->szInternalName) == "m1a1_turret");
}
