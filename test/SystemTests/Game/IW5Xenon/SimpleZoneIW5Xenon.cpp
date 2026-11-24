/*
This makes sure that a small zone definition with synthetic files links to an Xbox 360 fastfile that loads again.

- The definition names a rawfile and a string table, both stored beside the test
- The Linker writes the fastfile from the definition
- The fastfile loads as an IW5 Xbox 360 zone with exactly those two assets
- The rawfile keeps its content through the zone's compression
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Linker.h"
#include "OatTestPaths.h"
#include "SystemTestsPaths.h"
#include "ZoneLoading.h"

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <zlib.h>

namespace fs = std::filesystem;

namespace
{
    TEST_CASE("Simple Zone(IW5 Xenon)", "[iw5][xbox][system][simple]")
    {
        const auto assetSearchPath = (oat::paths::GetSystemTestsDirectory() / "Game/IW5Xenon/Simple").string();
        const auto sourceSearchPath = (oat::paths::GetSystemTestsDirectory() / "Game/IW5Xenon/Simple").string();
        const auto outputPath = oat::paths::GetTempDirectory("SimpleZoneIW5Xenon").string();

        const char* argStrings[]{
            "SystemTests", // bin
            "--verbose",
            "--asset-search-path",
            assetSearchPath.c_str(),
            "--source-search-path",
            sourceSearchPath.c_str(),
            "--output-folder",
            outputPath.c_str(),
            "SimpleZoneIW5Xenon",
        };

        LinkerArgs args;

        bool shouldContinue = true;
        const auto couldParseArgs = args.ParseArgs(std::extent_v<decltype(argStrings)>, argStrings, shouldContinue);

        REQUIRE(couldParseArgs);
        REQUIRE(shouldContinue);

        const auto linker = Linker::Create(std::move(args));
        const auto linkerResult = linker->Start();

        REQUIRE(linkerResult);

        const auto expectedZonePath = (fs::path(outputPath) / "SimpleZoneIW5Xenon.ff").string();
        auto maybeZone = ZoneLoading::LoadZone(expectedZonePath, std::nullopt);
        REQUIRE(maybeZone);

        auto zone = std::move(*maybeZone);

        REQUIRE(zone->m_game_id == GameId::IW5XENON);
        REQUIRE(zone->m_platform == GamePlatform::XBOX);
        REQUIRE(zone->m_name == "SimpleZoneIW5Xenon");
        REQUIRE(zone->m_pools.GetTotalAssetCount() == 2);

        const auto* rawFile = zone->m_pools.GetAsset<IW5Xenon::AssetRawFile>("SimpleZone.txt");
        REQUIRE(rawFile);
        std::ifstream sourceFile(fs::path(sourceSearchPath) / "SimpleZone.txt", std::ios::binary);
        REQUIRE(sourceFile.is_open());
        const std::string expectedContent((std::istreambuf_iterator<char>(sourceFile)), std::istreambuf_iterator<char>());
        REQUIRE_FALSE(expectedContent.empty());
        REQUIRE(rawFile->Asset()->len == static_cast<int>(expectedContent.size()));

        std::string inflated(expectedContent.size(), '\0');
        auto inflatedSize = static_cast<uLongf>(inflated.size());
        REQUIRE(uncompress(reinterpret_cast<Bytef*>(inflated.data()),
                           &inflatedSize,
                           reinterpret_cast<const Bytef*>(rawFile->Asset()->buffer),
                           static_cast<uLong>(rawFile->Asset()->compressedLen))
                == Z_OK);
        CHECK(inflated == expectedContent);

        const auto* stringTable = zone->m_pools.GetAsset<IW5Xenon::AssetStringTable>("simple.csv");
        REQUIRE(stringTable);
        CHECK(stringTable->Asset()->rowCount == 2);
        CHECK(stringTable->Asset()->columnCount == 2);
    }
} // namespace
