#include "Game/IW5Xenon/Font/FontLoaderIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <format>
#include <string>

using namespace IW5Xenon;
using namespace Catch;

namespace
{
    Material* AddMaterial(Zone& zone, const std::string& name)
    {
        auto* material = zone.Memory().Alloc<Material>();
        material->name = zone.Memory().Dup(name.c_str());
        zone.m_pools.AddAsset<AssetMaterial>(std::make_unique<XAssetInfo<Material>>(ASSET_TYPE_MATERIAL, name, material));
        return material;
    }

    // A compiled IW5 font with every required letter, the extra letters listed first.
    std::string CreateFontJson(const std::string& extraGlyphs)
    {
        std::string glyphs = extraGlyphs;
        for (auto letter = 0x20; letter <= 0x7F; letter++)
        {
            if (!glyphs.empty())
                glyphs += ",";
            glyphs += std::format(R"({{"letter":{},"x0":-1,"y0":-12,"dx":9,"pixelWidth":8,"pixelHeight":14,"s0":0.25,"t0":0.5,"s1":0.375,"t1":0.75}})", letter);
        }

        return std::format(
            R"({{"_type":"font","_version":1,"_game":"iw5","pixelHeight":16,"material":"fonts/test","glowMaterial":"fonts/test_glow","glyphs":[{}]}})", glyphs);
    }
} // namespace

TEST_CASE("FontLoaderIW5Xenon: Loads a compiled font", "[iw5xenon][font][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    auto* material = AddMaterial(zone, "fonts/test");
    auto* glowMaterial = AddMaterial(zone, "fonts/test_glow");

    MockSearchPath searchPath;
    searchPath.AddFileData("fonts/testfont.json",
                           CreateFontJson(R"({"letter":233,"x0":0,"y0":-10,"dx":7,"pixelWidth":6,"pixelHeight":10,"s0":0,"t0":0,"s1":0.125,"t1":0.125})"));

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = font::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    REQUIRE(loader->CreateAsset("fonts/testfont", context).HasBeenSuccessful());

    const auto* info = zone.m_pools.GetAsset(ASSET_TYPE_FONT, "fonts/testfont");
    REQUIRE(info);
    const auto* font = static_cast<const Font*>(info->m_ptr);
    CHECK(std::string(font->fontName) == "fonts/testfont");
    CHECK(font->pixelHeight == 16);
    CHECK(font->material == material);
    CHECK(font->glowMaterial == glowMaterial);
    REQUIRE(font->glyphCount == 97);

    // The required letters come first, then the others by letter.
    CHECK(font->glyphs[0].letter == 0x20);
    CHECK(font->glyphs[0].x0 == -1);
    CHECK(font->glyphs[0].y0 == -12);
    CHECK(font->glyphs[0].dx == 9);
    CHECK(font->glyphs[0].s1 == Approx(0.375f));
    CHECK(font->glyphs[96].letter == 233);
    CHECK(font->glyphs[96].pixelWidth == 6);
}

TEST_CASE("FontLoaderIW5Xenon: A font without every required letter fails", "[iw5xenon][font][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    AddMaterial(zone, "fonts/test");

    MockSearchPath searchPath;
    searchPath.AddFileData("fonts/testfont.json",
                           R"({"_type":"font","_version":1,"_game":"iw5","pixelHeight":16,"material":"fonts/test","glyphs":[)"
                           R"({"letter":32,"x0":0,"y0":0,"dx":1,"pixelWidth":1,"pixelHeight":1,"s0":0,"t0":0,"s1":0,"t1":0}]})");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = font::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    CHECK(loader->CreateAsset("fonts/testfont", context).HasFailed());
}
