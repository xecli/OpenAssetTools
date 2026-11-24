/*
This makes sure that the linker lists the assets of the zone definition only and writes their dependencies within them.

- The zone `LinkedDependencies` lists the light definitions `light_a` and `light_b`; both use the image `falloff`, which
  only has a texture file and is not listed
- The linked zone lists the two light definitions in definition order; the image is written within `light_a` and
  `light_b` aliases it
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Image/DdsWriter.h"
#include "Image/Texture.h"
#include "Linker.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"

#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace std::string_literals;

namespace
{
    void WriteFile(const fs::path& path, const std::string& content)
    {
        fs::create_directories(path.parent_path());
        std::ofstream stream(path, std::ios::binary);
        stream << content;
    }

    void WriteDds(const fs::path& path)
    {
        image::Texture2D texture(&image::format::B8_G8_R8_A8, 32u, 32u);
        texture.Allocate();
        std::memset(texture.GetBufferForMipLevel(0, 0), 0x40, texture.GetSizeOfMipLevel(0));
        fs::create_directories(path.parent_path());
        std::ofstream stream(path, std::ios::binary);
        image::DdsWriter().DumpImage(stream, &texture);
    }

    void Link(const fs::path& assetDir, const fs::path& outputPath, const std::string& zoneName)
    {
        const auto assetDirStr = assetDir.string();
        const auto outputPathStr = outputPath.string();

        std::vector<const char*> argStrings{
            "SystemTests", // bin
            "--add-asset-search-path",
            assetDirStr.c_str(),
            "--source-search-path",
            assetDirStr.c_str(),
            "--output-folder",
            outputPathStr.c_str(),
            zoneName.c_str(),
        };

        LinkerArgs args;
        bool shouldContinue = true;
        REQUIRE(args.ParseArgs(static_cast<int>(argStrings.size()), argStrings.data(), shouldContinue));
        REQUIRE(shouldContinue);

        const auto linker = Linker::Create(std::move(args));
        REQUIRE(linker->Start());
    }

    TEST_CASE("IW5 Xenon linker writes the dependencies of the listed assets within them", "[iw5][xbox][system]")
    {
        const auto workDir = oat::paths::GetTempDirectory("LinkedDependenciesIW5Xenon");
        const auto assetDir = workDir / "assets";
        const auto outputPath = workDir / "out";
        fs::create_directories(outputPath);

        WriteFile(assetDir / "LinkedDependencies.zone", ">game,IW5Xenon\n>language,english\n\nlightdef,light_a\nlightdef,light_b\n");
        WriteFile(assetDir / "lights/light_a",
                  "\x05"
                  "falloff\0\x00\0"s);
        WriteFile(assetDir / "lights/light_b",
                  "\x07"
                  "falloff\0\x00\0"s);
        WriteDds(assetDir / "images/falloff.dds");

        Link(assetDir, outputPath, "LinkedDependencies");

        auto maybeZone = ZoneLoading::LoadZone((outputPath / "LinkedDependencies.ff").string(), std::nullopt);
        REQUIRE(maybeZone);
        const auto zone = std::move(*maybeZone);

        REQUIRE(zone->m_listed_assets.size() == 2u);
        CHECK(zone->m_listed_assets[0]->m_name == "light_a");
        CHECK(zone->m_listed_assets[1]->m_name == "light_b");

        const auto* image = zone->m_pools.GetAsset<IW5Xenon::AssetImage>("falloff");
        const auto* lightA = zone->m_pools.GetAsset<IW5Xenon::AssetLightDef>("light_a");
        const auto* lightB = zone->m_pools.GetAsset<IW5Xenon::AssetLightDef>("light_b");
        REQUIRE(image);
        REQUIRE(lightA);
        REQUIRE(lightB);
        CHECK(lightA->Asset()->attenuation == image->Asset());
        CHECK(lightB->Asset()->attenuation == image->Asset());
    }
} // namespace
