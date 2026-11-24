#include "Game/IW5Xenon/StringTable/LoaderStringTableIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <string>

using namespace IW5Xenon;

TEST_CASE("LoaderStringTableIW5Xenon: Gives an empty table its cell array", "[iw5xenon][stringtable][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    MockSearchPath searchPath;
    searchPath.AddFileData("mp/empty.csv", "");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    REQUIRE(string_table::CreateLoaderIW5Xenon(zone.Memory(), searchPath)->CreateAsset("mp/empty.csv", context).HasBeenSuccessful());

    const auto* table = static_cast<const IW5::StringTable*>(zone.m_pools.GetAsset(ASSET_TYPE_STRINGTABLE, "mp/empty.csv")->m_ptr);
    CHECK(table->columnCount == 0);
    CHECK(table->rowCount == 0);
    CHECK(table->values != nullptr);
}
