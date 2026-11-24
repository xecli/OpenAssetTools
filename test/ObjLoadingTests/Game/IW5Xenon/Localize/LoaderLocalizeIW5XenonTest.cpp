#include "Game/IW5Xenon/Localize/LoaderLocalizeIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <string>

using namespace IW5Xenon;

namespace
{
    const std::string ZONE_STRINGS = R"(VERSION             "1"
CONFIG              "C:/trees/cod3/cod3/bin/StringEd.cfg"
FILENOTES           ""

REFERENCE           MP_FIRST
LANG_ENGLISH        "First"

REFERENCE           MP_SECOND
LANG_ENGLISH        "Second"

ENDMARKER)";

    struct LoaderFixture
    {
        LoaderFixture()
            : zone("localized_zone", 0, GameId::IW5XENON, GamePlatform::XBOX),
              creators(zone),
              context(zone, &creators, &ignored)
        {
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
        }

        Zone zone;
        MockSearchPath searchPath;
        AssetCreatorCollection creators;
        IgnoredAssetLookup ignored;
        AssetCreationContext context;
    };
} // namespace

TEST_CASE("LoaderLocalizeIW5Xenon: Creates one entry of the zone's string file by its name", "[iw5xenon][localize][loading]")
{
    LoaderFixture fixture;
    fixture.searchPath.AddFileData("english/localizedstrings/localized_zone.str", ZONE_STRINGS);
    const auto loader = localize::CreateLoaderIW5Xenon(fixture.zone.Memory(), fixture.searchPath, fixture.zone);

    const auto result = loader->CreateAsset("MP_SECOND", fixture.context);
    REQUIRE(result.HasBeenSuccessful());
    CHECK(result.GetAssetInfo()->m_name == "MP_SECOND");
    CHECK(std::string(static_cast<const IW5::LocalizeEntry*>(result.GetAssetInfo()->m_ptr)->value) == "Second");
    // Only the named entry is created.
    CHECK(fixture.zone.m_pools.GetAsset(ASSET_TYPE_LOCALIZE_ENTRY, "MP_FIRST") == nullptr);

    CHECK_FALSE(loader->CreateAsset("MP_THIRD", fixture.context).HasTakenAction());
}

TEST_CASE("LoaderLocalizeIW5Xenon: Creates every entry of a string file named by the asset", "[iw5xenon][localize][loading]")
{
    LoaderFixture fixture;
    fixture.searchPath.AddFileData("english/localizedstrings/localized_zone.str", ZONE_STRINGS);
    const auto loader = localize::CreateLoaderIW5Xenon(fixture.zone.Memory(), fixture.searchPath, fixture.zone);

    REQUIRE(loader->CreateAsset("localized_zone", fixture.context).HasBeenSuccessful());
    CHECK(fixture.zone.m_pools.GetAsset(ASSET_TYPE_LOCALIZE_ENTRY, "MP_FIRST") != nullptr);
    CHECK(fixture.zone.m_pools.GetAsset(ASSET_TYPE_LOCALIZE_ENTRY, "MP_SECOND") != nullptr);
}
