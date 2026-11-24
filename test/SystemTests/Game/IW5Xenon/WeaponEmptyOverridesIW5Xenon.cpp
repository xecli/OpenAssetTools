/*
This makes sure that a weapon keeps an override table that is present without entries, as retail weapons have.

- The weapon `iw5_empty_mp` has an animation override table with no entries
- After the zone is loaded again, the table is still present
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
    TEST_CASE("IW5 Xenon keeps a weapon override table without entries", "[iw5][xbox][system]")
    {
        const std::string name = "WeaponEmptyOverridesIW5Xenon";
        const auto zonePath = (oat::paths::GetTempDirectory(name) / (name + ".ff")).string();
        {
            Zone zone(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            auto* weapon = zone.Memory().Alloc<WeaponCompleteDef>();
            weapon->szInternalName = "iw5_empty_mp";
            weapon->animOverrides = zone.Memory().Alloc<AnimOverrideEntry>();
            weapon->numAnimOverrides = 0u;
            zone.m_pools.AddAsset<AssetWeapon>(std::make_unique<XAssetInfo<WeaponCompleteDef>>(ASSET_TYPE_WEAPON, weapon->szInternalName, weapon));

            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }

        const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        const auto* info = (*loaded)->m_pools.GetAsset<AssetWeapon>("iw5_empty_mp");
        REQUIRE(info);
        CHECK(info->Asset()->numAnimOverrides == 0u);
        CHECK(info->Asset()->animOverrides != nullptr);
        CHECK(info->Asset()->soundOverrides == nullptr);
    }
} // namespace
