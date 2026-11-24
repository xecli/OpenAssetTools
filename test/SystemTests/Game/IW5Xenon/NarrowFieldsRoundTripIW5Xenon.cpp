#include "Game/IW5Xenon/IW5Xenon.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>

namespace
{
    // Fields narrower than their four-byte wire slot (a bool, an unsigned short) sit at the start of
    // the slot, followed by padding. Writing them as a big-endian word would move the value into the
    // padding, where neither the game nor the loader reads it.
    std::unique_ptr<Zone> WriteAndReload(const std::string& name, const std::function<void(Zone&)>& populate)
    {
        const auto zonePath = (oat::paths::GetTempDirectory(name) / (name + ".ff")).string();
        {
            Zone zone(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            populate(zone);
            std::ofstream stream(zonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }
        auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        return std::move(*loaded);
    }

    TEST_CASE("IW5 Xenon leaderboard column hidden flag survives writing and reloading", "[iw5][xbox][system]")
    {
        const auto zone = WriteAndReload("LeaderboardRoundTripIW5Xenon",
                                         [](Zone& zone)
                                         {
                                             auto* board = zone.Memory().Alloc<IW5::LeaderboardDef>();
                                             board->name = "LB_TEST";
                                             board->columnCount = 2;
                                             board->columns = zone.Memory().Alloc<IW5::LbColumnDef>(2u);
                                             board->columns[0] = {.name = "visible", .id = 1, .hidden = false, .statName = "a"};
                                             board->columns[1] = {.name = "hidden", .id = 2, .hidden = true, .statName = "b"};
                                             zone.m_pools.AddAsset<IW5Xenon::AssetLeaderboard>(
                                                 std::make_unique<XAssetInfo<IW5::LeaderboardDef>>(IW5Xenon::ASSET_TYPE_LEADERBOARD, board->name, board));
                                         });
        const auto* info = zone->m_pools.GetAsset<IW5Xenon::AssetLeaderboard>("LB_TEST");
        REQUIRE(info);
        REQUIRE_FALSE(info->Asset()->columns[0].hidden);
        REQUIRE(info->Asset()->columns[1].hidden);
        REQUIRE(info->Asset()->columns[1].id == 2);
    }

    TEST_CASE("IW5 Xenon structured data enum entry indices survive writing and reloading", "[iw5][xbox][system]")
    {
        const auto zone = WriteAndReload("StructuredDataRoundTripIW5Xenon",
                                         [](Zone& zone)
                                         {
                                             auto* entries = zone.Memory().Alloc<IW5::StructuredDataEnumEntry>(2u);
                                             entries[0] = {.string = "first", .index = 3u};
                                             entries[1] = {.string = "second", .index = 0x0102u};
                                             auto* enums = zone.Memory().Alloc<IW5::StructuredDataEnum>();
                                             enums->entryCount = 2;
                                             enums->entries = entries;
                                             auto* def = zone.Memory().Alloc<IW5::StructuredDataDef>();
                                             def->enumCount = 1;
                                             def->enums = enums;
                                             auto* set = zone.Memory().Alloc<IW5::StructuredDataDefSet>();
                                             set->name = "sdd_test";
                                             set->defCount = 1u;
                                             set->defs = def;
                                             zone.m_pools.AddAsset<IW5Xenon::AssetStructuredDataDefSet>(std::make_unique<XAssetInfo<IW5::StructuredDataDefSet>>(
                                                 IW5Xenon::ASSET_TYPE_STRUCTURED_DATA_DEF, set->name, set));
                                         });
        const auto* info = zone->m_pools.GetAsset<IW5Xenon::AssetStructuredDataDefSet>("sdd_test");
        REQUIRE(info);
        const auto& reloaded = info->Asset()->defs[0].enums[0];
        REQUIRE(reloaded.entries[0].index == 3u);
        REQUIRE(reloaded.entries[1].index == 0x0102u);
        REQUIRE(std::string(reloaded.entries[1].string) == "second");
    }
} // namespace
