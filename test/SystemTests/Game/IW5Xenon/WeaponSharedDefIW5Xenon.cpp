/*
This makes sure that weapons sharing one definition write it once, as retail weapon variants do.

- The weapons `iw5_shared_mp` and `iw5_shared_akimbo_mp` point at the same weapon definition
- After the zone is loaded again, both weapons point at one definition
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <memory>
#include <string>

using namespace IW5Xenon;

namespace
{
    TEST_CASE("IW5 Xenon writes a weapon definition shared by two weapons once", "[iw5][xbox][system]")
    {
        const std::string name = "WeaponSharedDefIW5Xenon";
        const auto zonePath = (oat::paths::GetTempDirectory(name) / (name + ".ff")).string();
        {
            Zone zone(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            auto* definition = zone.Memory().Alloc<WeaponDef>();
            for (const auto* weaponName : {"iw5_shared_mp", "iw5_shared_akimbo_mp"})
            {
                auto* weapon = zone.Memory().Alloc<WeaponCompleteDef>();
                weapon->szInternalName = weaponName;
                weapon->weapDef = definition;
                zone.m_pools.AddAsset<AssetWeapon>(std::make_unique<XAssetInfo<WeaponCompleteDef>>(ASSET_TYPE_WEAPON, weapon->szInternalName, weapon));
            }

            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }

        const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        const auto* first = (*loaded)->m_pools.GetAsset<AssetWeapon>("iw5_shared_mp");
        const auto* second = (*loaded)->m_pools.GetAsset<AssetWeapon>("iw5_shared_akimbo_mp");
        REQUIRE(first);
        REQUIRE(second);
        REQUIRE(first->Asset()->weapDef);
        CHECK(first->Asset()->weapDef == second->Asset()->weapDef);
    }
} // namespace
