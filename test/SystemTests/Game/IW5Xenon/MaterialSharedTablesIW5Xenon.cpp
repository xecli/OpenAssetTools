/*
This makes sure that materials sharing their tables write them once, as stock zones keep the tables of identical
materials.

- The materials `$victory` and `$defeat` point at the same constant and state bits tables
- After the zone is loaded again, both materials point at one constant table and one state bits table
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
    TEST_CASE("IW5 Xenon writes material tables shared by two materials once", "[iw5][xbox][system]")
    {
        const std::string name = "MaterialSharedTablesIW5Xenon";
        const auto zonePath = (oat::paths::GetTempDirectory(name) / (name + ".ff")).string();
        {
            Zone zone(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            auto* constants = zone.Memory().Alloc<MaterialConstantDef>();
            constants->nameHash = 0x12000000u;
            auto* states = zone.Memory().Alloc<MaterialStateBits>(2u);
            states[1].loadBits[0] = 0x34u;
            for (const auto* materialName : {"$victory", "$defeat"})
            {
                auto* material = zone.Memory().Alloc<Material>();
                material->name = materialName;
                material->constantCount = 1u;
                material->constants = constants;
                material->stateBitsCount = 2u;
                material->states = states;
                zone.m_pools.AddAsset<AssetMaterial>(std::make_unique<XAssetInfo<Material>>(ASSET_TYPE_MATERIAL, material->name, material));
            }

            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }

        const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        const auto* first = (*loaded)->m_pools.GetAsset<AssetMaterial>("$victory");
        const auto* second = (*loaded)->m_pools.GetAsset<AssetMaterial>("$defeat");
        REQUIRE(first);
        REQUIRE(second);
        REQUIRE(first->Asset()->constants);
        REQUIRE(first->Asset()->states);
        CHECK(first->Asset()->constants == second->Asset()->constants);
        CHECK(first->Asset()->states == second->Asset()->states);
        CHECK(first->Asset()->constants[0].nameHash == 0x12000000u);
        CHECK(first->Asset()->states[1].loadBits[0] == 0x34u);
    }
} // namespace
