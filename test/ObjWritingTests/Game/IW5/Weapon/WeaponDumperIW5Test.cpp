#include "Game/IW5/Weapon/WeaponDumperIW5.h"

#include "InfoString/InfoString.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdlib>
#include <sstream>
#include <string>

using namespace IW5;

namespace
{
    TEST_CASE("Weapon dumper names the override effects of other zones without their reference comma (IW5)", "[iw5][weapon][dumper]")
    {
        FxEffectDef referencedFlash{};
        referencedFlash.name = ",muzzleflashes/test_flash_view";
        FxEffectDef heldFlash{};
        heldFlash.name = "muzzleflashes/test_flash_alt";

        FxOverrideEntry fxOverride{};
        fxOverride.fxType = FXTYPE_VIEW_FLASH;
        fxOverride.overrideFx = &referencedFlash;
        fxOverride.altmodeFx = &heldFlash;

        WeaponDef weaponDef{};
        WeaponCompleteDef weapon{};
        weapon.szInternalName = "test_weapon_iw5";
        weapon.weapDef = &weaponDef;
        weapon.numFxOverrides = 1u;
        weapon.fxOverrides = &fxOverride;

        Zone zone("DumpingZone", 0, GameId::IW5, GamePlatform::PC);
        MockSearchPath objPath;
        MockOutputPath output;
        AssetDumpingContext context(zone, "", output, objPath, std::nullopt);
        weapon::DumperIW5::DumpWeapon(context, weapon.szInternalName, weapon, zone);

        const auto* file = output.GetMockedFile("weapons/test_weapon_iw5");
        REQUIRE(file);
        std::istringstream stream(file->AsString());
        InfoString infoString;
        REQUIRE(infoString.FromStream("WEAPONFILE", stream));
        CHECK(infoString.GetValueForKey("fxOverrides") == "none none view_flash muzzleflashes/test_flash_view muzzleflashes/test_flash_alt");
    }

    TEST_CASE("Weapon dumper writes floats that read back as the same value (IW5)", "[iw5][weapon][dumper]")
    {
        WeaponDef weaponDef{};
        weaponDef.fMaxDamageRange = 999999.0f;
        weaponDef.fMinDamageRange = 999999.12f;
        WeaponCompleteDef weapon{};
        weapon.szInternalName = "test_float_iw5";
        weapon.weapDef = &weaponDef;

        Zone zone("DumpingZone", 0, GameId::IW5, GamePlatform::PC);
        MockSearchPath objPath;
        MockOutputPath output;
        AssetDumpingContext context(zone, "", output, objPath, std::nullopt);
        weapon::DumperIW5::DumpWeapon(context, weapon.szInternalName, weapon, zone);

        const auto* file = output.GetMockedFile("weapons/test_float_iw5");
        REQUIRE(file);
        std::istringstream stream(file->AsString());
        InfoString infoString;
        REQUIRE(infoString.FromStream("WEAPONFILE", stream));

        bool found = false;
        const auto& minDamageRange = infoString.GetValueForKey("minDamageRange", &found);
        REQUIRE(found);
        CHECK(std::strtof(minDamageRange.c_str(), nullptr) == 999999.12f);
        CHECK(infoString.GetValueForKey("maxDamageRange", &found) == "999999");
    }
} // namespace
