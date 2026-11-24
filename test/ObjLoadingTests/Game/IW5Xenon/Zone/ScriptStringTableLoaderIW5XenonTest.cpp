#include "Game/IW5Xenon/Zone/ScriptStringTableLoaderIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <string>

using namespace IW5Xenon;

namespace
{
    std::string TableFile(const std::string& strings)
    {
        return R"({"_type": "scriptStrings", "_version": 1, "_game": "iw5xenon", "strings": )" + strings + "}";
    }
} // namespace

TEST_CASE("ScriptStringTableLoaderIW5Xenon: Starts the zone with the dumped table", "[iw5xenon][scriptstrings][loader]")
{
    Zone zone("TableZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    MockSearchPath searchPath;
    searchPath.AddFileData("scriptstrings/TableZone.json", TableFile(R"(["tag_origin", "", "j_head", null])"));

    REQUIRE(script_string_table::LoadIW5Xenon(zone, searchPath));

    REQUIRE(zone.m_script_strings.Count() == 4u);
    CHECK(std::strcmp(zone.m_script_strings.CValue(0), "tag_origin") == 0);
    CHECK(std::strcmp(zone.m_script_strings.CValue(1), "") == 0);
    CHECK(std::strcmp(zone.m_script_strings.CValue(2), "j_head") == 0);
    CHECK(zone.m_script_strings.CValue(3) == nullptr);
    // A string an asset adds later keeps the dumped indices.
    CHECK(zone.m_script_strings.AddOrGetScriptString("j_head") == 2u);
    CHECK(zone.m_script_strings.AddOrGetScriptString("j_neck") == 4u);
}

TEST_CASE("ScriptStringTableLoaderIW5Xenon: Starts a zone without a dumped table empty, as the game's linker", "[iw5xenon][scriptstrings][loader]")
{
    Zone zone("OtherZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    MockSearchPath searchPath;
    searchPath.AddFileData("scriptstrings/TableZone.json", TableFile(R"(["tag_origin"])"));

    REQUIRE(script_string_table::LoadIW5Xenon(zone, searchPath));

    // No null string first; the strings the assets use are added in their order, a null string too.
    CHECK(zone.m_script_strings.Empty());
    CHECK(zone.m_script_strings.AddOrGetScriptString("tag_origin") == 0u);
    CHECK(zone.m_script_strings.AddOrGetScriptString(nullptr) == 1u);
}

TEST_CASE("ScriptStringTableLoaderIW5Xenon: Takes the table of a loaded zone of the same name", "[iw5xenon][scriptstrings][loader]")
{
    Zone loaded("SameZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    const char* table[]{"tag_player", "tag_origin"};
    loaded.m_script_strings.InitializeForExistingZone(table, 2u);
    loaded.Register();

    Zone zone("SameZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    MockSearchPath searchPath;

    REQUIRE(script_string_table::LoadIW5Xenon(zone, searchPath));

    REQUIRE(zone.m_script_strings.Count() == 2u);
    CHECK(std::strcmp(zone.m_script_strings.CValue(0), "tag_player") == 0);
    CHECK(std::strcmp(zone.m_script_strings.CValue(1), "tag_origin") == 0);
}

TEST_CASE("ScriptStringTableLoaderIW5Xenon: Rejects a table that is not a script string table", "[iw5xenon][scriptstrings][loader]")
{
    Zone zone("BadZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    MockSearchPath searchPath;
    searchPath.AddFileData("scriptstrings/BadZone.json", R"({"_type": "imageStream", "_version": 1, "strings": []})");

    CHECK_FALSE(script_string_table::LoadIW5Xenon(zone, searchPath));
    CHECK(zone.m_script_strings.Count() == 1u);
}

TEST_CASE("ScriptStringTableLoaderIW5Xenon: Starts a zone whose dumped table is empty without script strings", "[iw5xenon][scriptstrings][loader]")
{
    Zone zone("EmptyZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    MockSearchPath searchPath;
    searchPath.AddFileData("scriptstrings/EmptyZone.json", TableFile("[]"));

    REQUIRE(script_string_table::LoadIW5Xenon(zone, searchPath));

    CHECK(zone.m_script_strings.Empty());
}
