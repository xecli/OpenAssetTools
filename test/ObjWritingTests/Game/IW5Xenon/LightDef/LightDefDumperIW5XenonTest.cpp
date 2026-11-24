#include "Game/IW5Xenon/LightDef/LightDefDumperIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <string>

using namespace IW5Xenon;
using namespace std::string_literals;

namespace
{
    Image* GivenImage(Zone& zone, const std::string& name)
    {
        auto* image = zone.Memory().Alloc<Image>();
        image->name = zone.Memory().Dup(name.c_str());
        zone.m_pools.AddAsset<AssetImage>(std::make_unique<XAssetInfo<Image>>(ASSET_TYPE_IMAGE, name[0] == ',' ? name.substr(1) : name, image));
        return image;
    }

    void GivenLight(Zone& zone, const std::string& name, Image* attenuation, const std::uint32_t lookupStart)
    {
        auto* light = zone.Memory().Alloc<LightDef>();
        light->name = zone.Memory().Dup(name.c_str());
        light->attenuation = attenuation;
        light->opaque08[0] = 0x62u;
        light->opaque10[0] = 0x62u;
        light->word14 = lookupStart;
        zone.m_pools.AddAsset<AssetLightDef>(std::make_unique<XAssetInfo<LightDef>>(ASSET_TYPE_LIGHT_DEF, name, light));
    }
} // namespace

TEST_CASE("LightDefDumperIW5Xenon", "[iw5xenon][lightdef][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

    // light_a's image is only referenced; light_b starts 32 pixels later, so the zone gave that image a width of 30.
    auto* referenced = GivenImage(zone, ",light_falloff");
    auto* held = GivenImage(zone, "light_held");
    GivenLight(zone, "light_a", referenced, 1u);
    GivenLight(zone, "light_b", held, 33u);
    GivenLight(zone, "light_c", referenced, 99u);

    light_def::DumperIW5Xenon dumper;
    dumper.Dump(context);

    SECTION("Writes the width of a referenced attenuation image that a light follows")
    {
        const auto* file = mockOutput.GetMockedFile("lights/light_a");
        REQUIRE(file);
        CHECK(file->AsString() == "\x62light_falloff\0\x62\0\x1e\0\0\0"s);
    }

    SECTION("Writes no width for an image the zone holds")
    {
        const auto* file = mockOutput.GetMockedFile("lights/light_b");
        REQUIRE(file);
        CHECK(file->AsString() == "\x62light_held\0\x62\0"s);
    }

    SECTION("Writes no width when no light follows")
    {
        const auto* file = mockOutput.GetMockedFile("lights/light_c");
        REQUIRE(file);
        CHECK(file->AsString() == "\x62light_falloff\0\x62\0"s);
    }
}
