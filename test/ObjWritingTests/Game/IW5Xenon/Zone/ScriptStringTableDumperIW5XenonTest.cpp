#include "Game/IW5Xenon/Zone/ScriptStringTableDumperIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

using namespace IW5Xenon;

TEST_CASE("ScriptStringTableDumperIW5Xenon: Writes the script string table of a zone in order", "[iw5xenon][scriptstrings][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    const char* table[]{"tag_origin", "", "j_head", nullptr};
    zone.m_script_strings.InitializeForExistingZone(table, std::extent_v<decltype(table)>);

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

    script_string_table::DumperIW5Xenon dumper;
    CHECK(dumper.GetProgressTotalCount(context) == 1u);
    dumper.Dump(context);

    const auto* file = mockOutput.GetMockedFile("scriptstrings/MockZone.json");
    REQUIRE(file);
    const auto jRoot = nlohmann::json::parse(file->AsString());
    CHECK(jRoot["_type"] == "scriptStrings");
    CHECK(jRoot["_version"] == 1);
    CHECK(jRoot["_game"] == "iw5xenon");
    REQUIRE(jRoot["strings"].size() == 4u);
    CHECK(jRoot["strings"][0] == "tag_origin");
    CHECK(jRoot["strings"][1] == "");
    CHECK(jRoot["strings"][2] == "j_head");
    CHECK(jRoot["strings"][3].is_null());
}

TEST_CASE("ScriptStringTableDumperIW5Xenon: Writes the empty table of a zone without script strings", "[iw5xenon][scriptstrings][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.m_script_strings.InitializeForExistingZone(nullptr, 0u);

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

    script_string_table::DumperIW5Xenon dumper;
    CHECK(dumper.GetProgressTotalCount(context) == 1u);
    dumper.Dump(context);

    const auto* file = mockOutput.GetMockedFile("scriptstrings/MockZone.json");
    REQUIRE(file);
    const auto jRoot = nlohmann::json::parse(file->AsString());
    REQUIRE(jRoot["strings"].is_array());
    CHECK(jRoot["strings"].empty());
}

TEST_CASE("ScriptStringTableDumperIW5Xenon: Does not store the null entry a zone without script strings keeps", "[iw5xenon][scriptstrings][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    REQUIRE(zone.m_script_strings.Count() == 1u);

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

    script_string_table::DumperIW5Xenon dumper;
    dumper.Dump(context);

    const auto* file = mockOutput.GetMockedFile("scriptstrings/MockZone.json");
    REQUIRE(file);
    CHECK(nlohmann::json::parse(file->AsString())["strings"].empty());
}
