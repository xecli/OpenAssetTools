#include "Game/IW5Xenon/LightDef/LightDefLoaderIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <string>

using namespace IW5Xenon;
using namespace std::string_literals;

namespace
{
    Image* AddImage(Zone& zone, const std::string& name, const unsigned width)
    {
        auto* image = zone.Memory().Alloc<Image>();
        image->name = zone.Memory().Dup(name.c_str());
        // The width is the big-endian 16-bit word at +0x40 of the image record.
        image->opaque40To47[0] = static_cast<std::uint8_t>(width >> 8u);
        image->opaque40To47[1] = static_cast<std::uint8_t>(width);
        zone.m_pools.AddAsset<AssetImage>(std::make_unique<XAssetInfo<Image>>(ASSET_TYPE_IMAGE, name, image));
        return image;
    }
} // namespace

TEST_CASE("LightDefLoaderIW5Xenon: Loads light definitions with their lookup starts", "[iw5xenon][lightdef][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    auto* attenuation = AddImage(zone, "light_falloff", 30u);
    auto* cucoloris = AddImage(zone, "light_cookie", 64u);

    MockSearchPath searchPath;
    searchPath.AddFileData("lights/light_a", "\x05light_falloff\0\x02light_cookie\0"s);
    searchPath.AddFileData("lights/light_b", "\x07light_falloff\0\x00\0"s);

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = light_def::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    REQUIRE(loader->CreateAsset("light_a", context).HasBeenSuccessful());
    REQUIRE(loader->CreateAsset("light_b", context).HasBeenSuccessful());

    const auto* lightA = static_cast<const LightDef*>(zone.m_pools.GetAsset(ASSET_TYPE_LIGHT_DEF, "light_a")->m_ptr);
    CHECK(std::string(lightA->name) == "light_a");
    CHECK(lightA->attenuation == attenuation);
    CHECK(lightA->opaque08[0] == 5u);
    CHECK(lightA->cucoloris == cucoloris);
    CHECK(lightA->opaque10[0] == 2u);
    // Each attenuation image takes its width plus two border pixels of the falloff lightmap.
    CHECK(lightA->word14 == 1u);

    const auto* lightB = static_cast<const LightDef*>(zone.m_pools.GetAsset(ASSET_TYPE_LIGHT_DEF, "light_b")->m_ptr);
    CHECK(lightB->opaque08[0] == 7u);
    CHECK(lightB->cucoloris == nullptr);
    CHECK(lightB->word14 == 33u);
}

TEST_CASE("LightDefLoaderIW5Xenon: A single light with a referenced attenuation image starts at one", "[iw5xenon][lightdef][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    // A zone that only references the image has a stand-in named with a leading comma, without the image data.
    auto* reference = zone.Memory().Alloc<Image>();
    reference->name = zone.Memory().Dup(",light_falloff");
    zone.m_pools.AddAsset<AssetImage>(std::make_unique<XAssetInfo<Image>>(ASSET_TYPE_IMAGE, "light_falloff", reference));

    MockSearchPath searchPath;
    searchPath.AddFileData("lights/light_a", "\x62light_falloff\0\x62\0"s);

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = light_def::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    REQUIRE(loader->CreateAsset("light_a", context).HasBeenSuccessful());
    const auto* light = static_cast<const LightDef*>(zone.m_pools.GetAsset(ASSET_TYPE_LIGHT_DEF, "light_a")->m_ptr);
    CHECK(light->attenuation == reference);
    CHECK(light->opaque08[0] == 0x62u);
    CHECK(light->word14 == 1u);
}

TEST_CASE("LightDefLoaderIW5Xenon: The recorded width of a referenced attenuation image places the next light", "[iw5xenon][lightdef][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    // The image is only referenced: another zone holds it, and it is not available to load.
    auto* reference = zone.Memory().Alloc<Image>();
    reference->name = zone.Memory().Dup(",light_falloff");
    zone.m_pools.AddAsset<AssetImage>(std::make_unique<XAssetInfo<Image>>(ASSET_TYPE_IMAGE, "light_falloff", reference));
    AddImage(zone, "light_cookie", 64u);

    MockSearchPath searchPath;
    // The dumped zone gave the referenced image a width of 30 (little-endian, after the cucoloris name).
    searchPath.AddFileData("lights/light_a", "\x62light_falloff\0\x62\0\x1e\0\0\0"s);
    searchPath.AddFileData("lights/light_b", "\x07light_cookie\0\x00\0"s);

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = light_def::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    REQUIRE(loader->CreateAsset("light_a", context).HasBeenSuccessful());
    REQUIRE(loader->CreateAsset("light_b", context).HasBeenSuccessful());

    const auto* lightA = static_cast<const LightDef*>(zone.m_pools.GetAsset(ASSET_TYPE_LIGHT_DEF, "light_a")->m_ptr);
    CHECK(lightA->attenuation == reference);
    CHECK(lightA->word14 == 1u);
    const auto* lightB = static_cast<const LightDef*>(zone.m_pools.GetAsset(ASSET_TYPE_LIGHT_DEF, "light_b")->m_ptr);
    CHECK(lightB->word14 == 33u);
    // The referenced image stays a reference.
    CHECK(zone.m_pools.GetAsset(ASSET_TYPE_IMAGE, "light_falloff")->m_ptr == reference);
}

TEST_CASE("LightDefLoaderIW5Xenon: A missing attenuation image fails the light definition", "[iw5xenon][lightdef][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("lights/light_a", "\x05missing\0\x00\0"s);

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = light_def::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    CHECK(loader->CreateAsset("light_a", context).HasFailed());
}
