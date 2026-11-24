/*
This makes sure that a zone lists only the assets of its asset list and writes the others within the assets that use them,
as the game's linker does.

- The image `atten` is used by the light definitions `light_a` and `light_b`
- When only the two light definitions are listed, the zone lists two assets; the image is written within `light_a` and
  `light_b` aliases it
- When the zone does not say what it lists, every asset is listed
- An asset listed before the asset that uses it is aliased where its list entry points to it
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace
{
    struct ZoneAssets
    {
        XAssetInfoGeneric* image;
        XAssetInfoGeneric* lightA;
        XAssetInfoGeneric* lightB;
    };

    ZoneAssets AddAssets(Zone& zone)
    {
        auto* image = zone.Memory().Alloc<Image>();
        image->name = "atten";
        auto* imageInfo = zone.m_pools.AddAsset<AssetImage>(std::make_unique<XAssetInfo<Image>>(ASSET_TYPE_IMAGE, image->name, image));

        const auto addLight = [&](const char* name)
        {
            auto* light = zone.Memory().Alloc<LightDef>();
            light->name = name;
            light->attenuation = image;
            light->word14 = 7u;
            return zone.m_pools.AddAsset<AssetLightDef>(std::make_unique<XAssetInfo<LightDef>>(ASSET_TYPE_LIGHT_DEF, light->name, light));
        };
        auto* lightA = addLight("light_a");
        auto* lightB = addLight("light_b");
        return {imageInfo, lightA, lightB};
    }

    std::unique_ptr<Zone> WriteAndLoad(const std::string& name, const std::vector<int>& listed)
    {
        const auto zonePath = (oat::paths::GetTempDirectory(name) / (name + ".ff")).string();
        {
            Zone zone(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            const auto assets = AddAssets(zone);
            XAssetInfoGeneric* const all[]{assets.image, assets.lightA, assets.lightB};
            for (const auto index : listed)
                zone.m_listed_assets.emplace_back(all[index]);
            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }

        auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        return std::move(*loaded);
    }

    TEST_CASE("IW5 Xenon writes an unlisted asset within the listed asset that uses it", "[iw5][xbox][system]")
    {
        const auto zone = WriteAndLoad("ListedAssetsIW5Xenon", {1, 2});

        REQUIRE(zone->m_listed_assets.size() == 2u);
        CHECK(zone->m_listed_assets[0]->m_name == "light_a");
        CHECK(zone->m_listed_assets[1]->m_name == "light_b");

        const auto* image = zone->m_pools.GetAsset<AssetImage>("atten");
        REQUIRE(image);
        const auto* lightA = zone->m_pools.GetAsset<AssetLightDef>("light_a");
        const auto* lightB = zone->m_pools.GetAsset<AssetLightDef>("light_b");
        REQUIRE(lightA);
        REQUIRE(lightB);
        CHECK(lightA->Asset()->attenuation == image->Asset());
        CHECK(lightB->Asset()->attenuation == image->Asset());
        CHECK(lightB->Asset()->word14 == 7u);
    }

    TEST_CASE("IW5 Xenon lists every asset of a zone that does not say what it lists", "[iw5][xbox][system]")
    {
        const auto zone = WriteAndLoad("AllAssetsListedIW5Xenon", {});

        REQUIRE(zone->m_listed_assets.size() == 3u);
        CHECK(zone->m_listed_assets[0]->m_name == "atten");
        CHECK(zone->m_listed_assets[1]->m_name == "light_a");
        CHECK(zone->m_listed_assets[2]->m_name == "light_b");
    }

    TEST_CASE("IW5 Xenon aliases a listed asset at its list entry", "[iw5][xbox][system]")
    {
        const auto zone = WriteAndLoad("ListedFirstIW5Xenon", {0, 2});

        REQUIRE(zone->m_listed_assets.size() == 2u);
        CHECK(zone->m_listed_assets[0]->m_name == "atten");
        CHECK(zone->m_listed_assets[1]->m_name == "light_b");
        const auto* image = zone->m_pools.GetAsset<AssetImage>("atten");
        const auto* lightB = zone->m_pools.GetAsset<AssetLightDef>("light_b");
        REQUIRE(image);
        REQUIRE(lightB);
        CHECK(lightB->Asset()->attenuation == image->Asset());
        // light_a is neither listed nor used by a listed asset.
        CHECK(zone->m_pools.GetAsset<AssetLightDef>("light_a") == nullptr);
    }
} // namespace
