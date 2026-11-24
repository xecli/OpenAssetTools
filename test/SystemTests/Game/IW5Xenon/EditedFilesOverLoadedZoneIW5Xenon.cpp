/*
This makes sure that an asset read from files replaces the asset of the same name in a loaded zone.

- The zone `BaseZone` contains the string tables `mp/edited.csv` and `mp/unchanged.csv`
- The zone `TestZone` is built while loading `BaseZone`, with an edited `mp/edited.csv` in its asset folder and no file for `mp/unchanged.csv`
- `TestZone` is expected to hold the edited `mp/edited.csv` and the `mp/unchanged.csv` of `BaseZone`
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Linker.h"
#include "OatTestPaths.h"
#include "SystemTestsPaths.h"
#include "ZoneLoading.h"

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <string>
#include <type_traits>
#include <vector>

namespace fs = std::filesystem;

namespace
{
    void Link(const fs::path& testDir, const fs::path& outputPath, const std::string& zoneName, const std::vector<std::string>& loadedZones)
    {
        const auto testDirStr = testDir.string();
        const auto assetDirStr = (testDir / zoneName).string();
        const auto outputPathStr = outputPath.string();

        std::vector<const char*> argStrings{
            "SystemTests", // bin
            "--verbose",
            "--add-asset-search-path",
            assetDirStr.c_str(),
            "--source-search-path",
            testDirStr.c_str(),
            "--output-folder",
            outputPathStr.c_str(),
        };
        for (const auto& loadedZone : loadedZones)
        {
            argStrings.emplace_back("--load");
            argStrings.emplace_back(loadedZone.c_str());
        }
        argStrings.emplace_back(zoneName.c_str());

        LinkerArgs args;

        bool shouldContinue = true;
        const auto couldParseArgs = args.ParseArgs(static_cast<int>(argStrings.size()), argStrings.data(), shouldContinue);

        REQUIRE(couldParseArgs);
        REQUIRE(shouldContinue);

        const auto linker = Linker::Create(std::move(args));
        REQUIRE(linker->Start());
    }

    std::string FirstCell(const Zone& zone, const std::string& name)
    {
        const auto* stringTable = zone.m_pools.GetAsset<IW5Xenon::AssetStringTable>(name);
        REQUIRE(stringTable);
        REQUIRE(stringTable->Asset()->values);
        REQUIRE(stringTable->Asset()->values[0].string);

        return stringTable->Asset()->values[0].string;
    }

    TEST_CASE("Edited files replace the assets of a loaded zone (IW5 Xenon)", "[iw5][xbox][system][simple]")
    {
        const auto testDir = oat::paths::GetSystemTestsDirectory() / "Game/IW5Xenon/EditedFilesOverLoadedZone";
        const auto outputPath = oat::paths::GetTempDirectory("EditedFilesOverLoadedZoneIW5Xenon");

        Link(testDir, outputPath, "BaseZone", {});
        Link(testDir, outputPath, "TestZone", {(outputPath / "BaseZone.ff").string()});

        auto maybeZone = ZoneLoading::LoadZone((outputPath / "TestZone.ff").string(), std::nullopt);
        REQUIRE(maybeZone);
        const auto zone = std::move(*maybeZone);

        REQUIRE(zone->m_game_id == GameId::IW5XENON);
        REQUIRE(zone->m_platform == GamePlatform::XBOX);
        REQUIRE(zone->m_pools.GetTotalAssetCount() == 2);
        REQUIRE(FirstCell(*zone, "mp/edited.csv") == "edited");
        REQUIRE(FirstCell(*zone, "mp/unchanged.csv") == "kept");
    }
} // namespace
