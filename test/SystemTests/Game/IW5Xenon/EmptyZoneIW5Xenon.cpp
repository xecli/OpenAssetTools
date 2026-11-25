/*
This makes sure that a zone definition without assets links to an empty fastfile, as the game ships patch zones without
changes.

- The definition only names the game and the language
- The Linker writes the fastfile and it loads with no assets
*/

#include "Linker.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>

namespace fs = std::filesystem;

namespace
{
    bool Link(const std::string& name, const fs::path& sourcePath, const fs::path& outputPath)
    {
        const auto source = sourcePath.string();
        const auto output = outputPath.string();
        const char* argStrings[]{
            "SystemTests",
            "--source-search-path",
            source.c_str(),
            "--output-folder",
            output.c_str(),
            name.c_str(),
        };

        LinkerArgs args;
        auto shouldContinue = true;
        REQUIRE(args.ParseArgs(std::extent_v<decltype(argStrings)>, argStrings, shouldContinue));
        REQUIRE(shouldContinue);
        return Linker::Create(std::move(args))->Start();
    }

    TEST_CASE("IW5 Xenon links a zone definition without assets", "[iw5][xbox][system]")
    {
        const std::string name = "EmptyZoneIW5Xenon";
        const auto sourcePath = oat::paths::GetTempDirectory(name + "/source");
        const auto outputPath = oat::paths::GetTempDirectory(name + "/output");
        {
            std::ofstream definition(sourcePath / (name + ".zone"));
            definition << ">game,IW5Xenon\n>language,english\n";
        }

        const auto source = sourcePath.string();
        const auto output = outputPath.string();
        const char* argStrings[]{
            "SystemTests",
            "--source-search-path",
            source.c_str(),
            "--output-folder",
            output.c_str(),
            name.c_str(),
        };

        LinkerArgs args;
        auto shouldContinue = true;
        REQUIRE(args.ParseArgs(std::extent_v<decltype(argStrings)>, argStrings, shouldContinue));
        REQUIRE(shouldContinue);
        REQUIRE(Linker::Create(std::move(args))->Start());

        const auto zonePath = (outputPath / (name + ".ff")).string();
        REQUIRE(fs::is_regular_file(zonePath));
        const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        CHECK((*loaded)->m_pools.GetTotalAssetCount() == 0u);
    }

    // The game's empty patch zones: 52 bytes of zone data, which do not compress below their size and are stored, with
    // the build time the definition gives in the header. The file then has the stock size, and the build time loads back.
    TEST_CASE("IW5 Xenon links an empty zone with its build time and stores its data uncompressed", "[iw5][xbox][system]")
    {
        const std::string name = "EmptyZoneBuildTimeIW5Xenon";
        const auto sourcePath = oat::paths::GetTempDirectory(name + "/source");
        const auto outputPath = oat::paths::GetTempDirectory(name + "/output");
        {
            std::ofstream definition(sourcePath / (name + ".zone"));
            definition << ">game,IW5Xenon\n>language,english\n>build_time,01C0FFEE12345678\n";
        }

        const auto source = sourcePath.string();
        const auto output = outputPath.string();
        const char* argStrings[]{
            "SystemTests",
            "--source-search-path",
            source.c_str(),
            "--output-folder",
            output.c_str(),
            name.c_str(),
        };

        LinkerArgs args;
        auto shouldContinue = true;
        REQUIRE(args.ParseArgs(std::extent_v<decltype(argStrings)>, argStrings, shouldContinue));
        REQUIRE(shouldContinue);
        REQUIRE(Linker::Create(std::move(args))->Start());

        const auto zonePath = (outputPath / (name + ".ff")).string();
        REQUIRE(fs::is_regular_file(zonePath));
        std::string file;
        {
            std::ifstream in(zonePath, std::ios::binary);
            file.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        }
        // Header (0x25 bytes), short frame header (5), stored block (4 + 12 + 52), end of stream (5).
        REQUIRE(file.size() == 0x25u + 5u + 4u + 12u + 52u + 5u);
        CHECK(static_cast<std::uint8_t>(file[0x25]) == 0xFFu);
        CHECK(static_cast<std::uint8_t>(file[0x2B]) >> 4u == 3u); // block type 3 after a zero E8 bit

        const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
        REQUIRE(loaded);
        CHECK((*loaded)->m_build_time == std::optional<std::uint64_t>(0x01C0FFEE12345678ull));
    }

    // A wrong zone property is an error of the definition: the Linker reports it and fails, it does not throw.
    TEST_CASE("IW5 Xenon fails to link a zone definition with an unknown language", "[iw5][xbox][system]")
    {
        const std::string name = "UnknownLanguageIW5Xenon";
        const auto sourcePath = oat::paths::GetTempDirectory(name + "/source");
        const auto outputPath = oat::paths::GetTempDirectory(name + "/output");
        {
            std::ofstream definition(sourcePath / (name + ".zone"));
            definition << ">game,IW5Xenon\n>language,English\n";
        }

        auto linked = true;
        REQUIRE_NOTHROW(linked = Link(name, sourcePath, outputPath));
        CHECK_FALSE(linked);
        CHECK_FALSE(fs::exists(outputPath / (name + ".ff")));
    }

    TEST_CASE("IW5 Xenon fails to link a zone definition with an invalid build time", "[iw5][xbox][system]")
    {
        const std::string name = "InvalidBuildTimeIW5Xenon";
        const auto sourcePath = oat::paths::GetTempDirectory(name + "/source");
        const auto outputPath = oat::paths::GetTempDirectory(name + "/output");
        {
            std::ofstream definition(sourcePath / (name + ".zone"));
            definition << ">game,IW5Xenon\n>language,english\n>build_time,0x01C0FFEE12345678\n";
        }

        auto linked = true;
        REQUIRE_NOTHROW(linked = Link(name, sourcePath, outputPath));
        CHECK_FALSE(linked);
        CHECK_FALSE(fs::exists(outputPath / (name + ".ff")));
    }

    // A definition that only names other targets builds those targets, and no fastfile of its own.
    TEST_CASE("IW5 Xenon builds the targets a zone definition names", "[iw5][xbox][system]")
    {
        const std::string name = "BuildTargetsIW5Xenon";
        const std::string firstTarget = "BuildTargetsFirstIW5Xenon";
        const std::string secondTarget = "BuildTargetsSecondIW5Xenon";
        const auto sourcePath = oat::paths::GetTempDirectory(name + "/source");
        const auto outputPath = oat::paths::GetTempDirectory(name + "/output");
        {
            std::ofstream definition(sourcePath / (name + ".zone"));
            definition << ">game,IW5Xenon\nbuild," << firstTarget << "\nbuild," << secondTarget << "\n";
        }
        for (const auto& target : {firstTarget, secondTarget})
        {
            std::ofstream definition(sourcePath / (target + ".zone"));
            definition << ">game,IW5Xenon\n>language,english\n";
        }

        REQUIRE(Link(name, sourcePath, outputPath));

        CHECK_FALSE(fs::exists(outputPath / (name + ".ff")));
        for (const auto& target : {firstTarget, secondTarget})
        {
            const auto zonePath = (outputPath / (target + ".ff")).string();
            REQUIRE(fs::is_regular_file(zonePath));
            const auto loaded = ZoneLoading::LoadZone(zonePath, std::nullopt);
            REQUIRE(loaded);
            CHECK((*loaded)->m_pools.GetTotalAssetCount() == 0u);
        }
    }
} // namespace
