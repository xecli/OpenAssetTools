/*
This makes sure that the files an IW5 Xbox 360 loader reads are the files its dumper writes, for the formats of one
file each, with synthetic content only.

- A file is loaded into a zone and the zone is dumped
- The dumped files are loaded into a second zone and that zone is dumped again
- Both dumps are the same, and the first one holds the fields the file set
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Leaderboard/LeaderboardJsonDumperIW5Xenon.h"
#include "Game/IW5Xenon/Leaderboard/LoaderLeaderboardIW5Xenon.h"
#include "Game/IW5Xenon/Localize/LoaderLocalizeIW5Xenon.h"
#include "Game/IW5Xenon/Localize/LocalizeDumperIW5Xenon.h"
#include "Game/IW5Xenon/PhysPreset/LoaderPhysPresetIW5Xenon.h"
#include "Game/IW5Xenon/PhysPreset/PhysPresetInfoStringDumperIW5Xenon.h"
#include "Game/IW5Xenon/RawFile/LoaderRawFileIW5Xenon.h"
#include "Game/IW5Xenon/RawFile/RawFileDumperIW5Xenon.h"
#include "Game/IW5Xenon/StringTable/LoaderStringTableIW5Xenon.h"
#include "Game/IW5Xenon/StringTable/StringTableDumperIW5Xenon.h"
#include "Game/IW5Xenon/Tracer/LoaderTracerIW5Xenon.h"
#include "Game/IW5Xenon/Tracer/TracerDumperIW5Xenon.h"
#include "Game/IW5Xenon/Vehicle/LoaderVehicleIW5Xenon.h"
#include "Game/IW5Xenon/Vehicle/VehicleDumperIW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace
{
    using Files = std::map<std::string, std::string>;

    // Loads the assets from the files of the search path, dumps the zone and returns the dumped files.
    template<typename MakeLoader, typename Dumper>
    Files LoadAndDump(const std::string& zoneName, const Files& files, const std::vector<std::string>& assetNames, MakeLoader&& makeLoader, Dumper& dumper)
    {
        Zone zone(zoneName, 0, GameId::IW5XENON, GamePlatform::XBOX);
        zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
        MockSearchPath searchPath;
        for (const auto& [name, data] : files)
            searchPath.AddFileData(name, data);

        AssetCreatorCollection creators(zone);
        IgnoredAssetLookup ignored;
        AssetCreationContext context(zone, &creators, &ignored);

        const auto loader = makeLoader(zone.Memory(), searchPath, zone);
        for (const auto& assetName : assetNames)
            REQUIRE(loader->CreateAsset(assetName, context).HasBeenSuccessful());

        MockSearchPath objPath;
        MockOutputPath output;
        AssetDumpingContext dumpingContext(zone, "", output, objPath, std::nullopt);
        dumper.Dump(dumpingContext);

        Files dumped;
        for (const auto& file : output.GetMockedFileList())
            dumped[file.m_name] = file.AsString();
        return dumped;
    }

    template<typename MakeLoader, typename Dumper>
    Files RoundTrip(const std::string& zoneName, const Files& files, const std::vector<std::string>& assetNames, MakeLoader&& makeLoader, Dumper& dumper)
    {
        const auto first = LoadAndDump(zoneName, files, assetNames, makeLoader, dumper);
        REQUIRE_FALSE(first.empty());
        const auto second = LoadAndDump(zoneName, first, assetNames, makeLoader, dumper);
        CHECK(first == second);
        return first;
    }

    TEST_CASE("IW5 Xenon rawfile dump is the file that was loaded", "[iw5][xbox][system][rawfile]")
    {
        std::string content;
        for (auto i = 0; i < 32; i++)
            content += "main()\n{\n    level.value = " + std::to_string(i) + ";\n}\n";

        raw_file::DumperIW5Xenon dumper;
        const auto dumped = RoundTrip(
            "rawfile_zone",
            {
                {"maps/mp/test.gsc", content}
        },
            {"maps/mp/test.gsc"},
            [](MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
            {
                return raw_file::CreateLoaderIW5Xenon(memory, searchPath, zone);
            },
            dumper);

        REQUIRE(dumped.contains("maps/mp/test.gsc"));
        CHECK(dumped.at("maps/mp/test.gsc") == content);
    }

    TEST_CASE("IW5 Xenon string table dump is the file that was loaded", "[iw5][xbox][system][stringtable]")
    {
        const std::string csv = "ref,name,value\nfirst,One,1\nsecond,\"Two, with a comma\",2\n";

        string_table::DumperIW5Xenon dumper;
        const auto dumped = RoundTrip(
            "stringtable_zone",
            {
                {"mp/test.csv", csv}
        },
            {"mp/test.csv"},
            [](MemoryManager& memory, ISearchPath& searchPath, Zone&)
            {
                return string_table::CreateLoaderIW5Xenon(memory, searchPath);
            },
            dumper);

        REQUIRE(dumped.contains("mp/test.csv"));
        CHECK(dumped.at("mp/test.csv").find("Two, with a comma") != std::string::npos);
    }

    TEST_CASE("IW5 Xenon localized strings dump and load as the same string file", "[iw5][xbox][system][localize]")
    {
        const std::string strings = R"(VERSION             "1"
CONFIG              "C:/trees/cod3/cod3/bin/StringEd.cfg"
FILENOTES           ""

REFERENCE           MP_FIRST
LANG_ENGLISH        "First"

REFERENCE           MP_SECOND
LANG_ENGLISH        "Second"

ENDMARKER)";

        localize::DumperIW5Xenon dumper;
        const auto dumped = RoundTrip(
            "localized_zone",
            {
                {"english/localizedstrings/localized_zone.str", strings}
        },
            {"localized_zone"},
            [](MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
            {
                return localize::CreateLoaderIW5Xenon(memory, searchPath, zone);
            },
            dumper);

        REQUIRE(dumped.contains("english/localizedstrings/localized_zone.str"));
        const auto& text = dumped.at("english/localizedstrings/localized_zone.str");
        CHECK(text.find("MP_FIRST") != std::string::npos);
        CHECK(text.find("\"Second\"") != std::string::npos);
    }

    TEST_CASE("IW5 Xenon phys preset dump loads as the same phys preset", "[iw5][xbox][system][physpreset]")
    {
        phys_preset::InfoStringDumperIW5Xenon dumper;
        const auto dumped = RoundTrip(
            "physpreset_zone",
            {
                {"physic/test_phys_preset",
                 R"(PHYSIC\mass\1.25\bounce\0.25\friction\0.5\isFrictionInfinity\0\bulletForceScale\0.5\explosiveForceScale\0.75)"
                 R"(\sndAliasPrefix\physics_metal\piecesSpreadFraction\0.125\piecesUpwardVelocity\64\volumeType\linear)"
                 R"(\pitchType\quadratic\tempDefaultToCylinder\1\perSurfaceSndAlias\1)"}
        },
            {"test_phys_preset"},
            [](MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
            {
                return phys_preset::CreateRawLoaderIW5Xenon(memory, searchPath, zone);
            },
            dumper);

        REQUIRE(dumped.contains("physic/test_phys_preset"));
        const auto& text = dumped.at("physic/test_phys_preset");
        CHECK(text.find("physics_metal") != std::string::npos);
        CHECK(text.find("1.25") != std::string::npos);
    }

    TEST_CASE("IW5 Xenon vehicle dump loads as the same vehicle", "[iw5][xbox][system][vehicle]")
    {
        vehicle::DumperIW5Xenon dumper;
        const auto dumped = RoundTrip(
            "vehicle_zone",
            {
                {"vehicles/test_vehicle", R"(VEHICLEFILE\type\helicopter\health\350\topSpeed\10\surfaceSndPrefix\veh_tires)"}
        },
            {"test_vehicle"},
            [](MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
            {
                return vehicle::CreateRawLoaderIW5Xenon(memory, searchPath, zone);
            },
            dumper);

        REQUIRE(dumped.contains("vehicles/test_vehicle"));
        const auto& text = dumped.at("vehicles/test_vehicle");
        CHECK(text.find("helicopter") != std::string::npos);
        CHECK(text.find("veh_tires") != std::string::npos);
    }

    TEST_CASE("IW5 Xenon tracer dump loads as the same tracer", "[iw5][xbox][system][tracer]")
    {
        tracer::DumperIW5Xenon dumper;
        const auto dumped = RoundTrip(
            "tracer_zone",
            {
                {"tracer/test_tracer", R"(TRACER\drawInterval\3\speed\7500\beamLength\160\beamWidth\4\screwRadius\0.5\screwDist\100\colorR0\1\colorG0\0.5)"}
        },
            {"test_tracer"},
            [](MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
            {
                return tracer::CreateRawLoaderIW5Xenon(memory, searchPath, zone);
            },
            dumper);

        REQUIRE(dumped.contains("tracer/test_tracer"));
        CHECK(dumped.at("tracer/test_tracer").find("7500") != std::string::npos);
    }

    TEST_CASE("IW5 Xenon leaderboard dump loads as the same leaderboard", "[iw5][xbox][system][leaderboard]")
    {
        leaderboard::JsonDumperIW5Xenon dumper;
        const auto dumped = RoundTrip(
            "leaderboard_zone",
            {
                {"leaderboards/LB_TEST.json", R"JSON({
    "_type": "leaderboard",
    "_version": 1,
    "_game": "iw5",
    "id": 42,
    "xpColId": 1,
    "columns": [
        { "name": "Rank", "colId": 0, "type": "number", "aggregationFunction": "last" },
        { "name": "Score", "colId": 1, "statName": "score", "type": "bignumber", "precision": 2, "aggregationFunction": "max" }
    ],
    "updateType": "rank",
    "trackTypes": [ "ALLTIME", "WEEKLY" ]
})JSON"}
        },
            {"LB_TEST"},
            [](MemoryManager& memory, ISearchPath& searchPath, Zone&)
            {
                return leaderboard::CreateLoaderIW5Xenon(memory, searchPath);
            },
            dumper);

        REQUIRE(dumped.contains("leaderboards/LB_TEST.json"));
        CHECK(dumped.at("leaderboards/LB_TEST.json").find("\"id\": 42") != std::string::npos);
    }
} // namespace
