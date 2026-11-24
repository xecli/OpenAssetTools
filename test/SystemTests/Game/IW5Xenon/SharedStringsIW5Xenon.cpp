/*
This makes sure that a string value of the assets is written once, as the game's linker does.

- The image and the light definition are both named `shared_name`, given as separate copies of the name
- After the zone is loaded again, both names are the one string written for the image
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>

using namespace IW5Xenon;

namespace
{
    TEST_CASE("IW5 Xenon writes a string value of the assets once", "[iw5][xbox][system]")
    {
        const std::string name = "SharedStringsIW5Xenon";
        const auto zonePath = (oat::paths::GetTempDirectory(name) / (name + ".ff")).string();
        const std::string firstName = "shared_name";
        const std::string secondName = "shared_name";
        REQUIRE(firstName.c_str() != secondName.c_str());
        {
            Zone zone(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            auto* image = zone.Memory().Alloc<Image>();
            image->name = firstName.c_str();
            zone.m_pools.AddAsset<AssetImage>(std::make_unique<XAssetInfo<Image>>(ASSET_TYPE_IMAGE, image->name, image));
            auto* light = zone.Memory().Alloc<LightDef>();
            light->name = secondName.c_str();
            zone.m_pools.AddAsset<AssetLightDef>(std::make_unique<XAssetInfo<LightDef>>(ASSET_TYPE_LIGHT_DEF, light->name, light));

            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }

        const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        const auto* image = (*loaded)->m_pools.GetAsset<AssetImage>("shared_name");
        const auto* light = (*loaded)->m_pools.GetAsset<AssetLightDef>("shared_name");
        REQUIRE(image);
        REQUIRE(light);
        CHECK(image->Asset()->name == light->Asset()->name);
        CHECK(std::string(light->Asset()->name) == "shared_name");
    }
} // namespace
