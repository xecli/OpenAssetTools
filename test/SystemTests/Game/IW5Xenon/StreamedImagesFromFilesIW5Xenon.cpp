/*
This makes sure that a streamed image linked from its dumped files stays streamed.

- The zone `StreamedImages` lists the images `zeta`, `alpha` and `plain`, in this order
- `zeta` has a stream file and a texture file, `alpha` a stream file only and `plain` a texture file only
- `zeta` and `alpha` are expected to be written with their records and no pixels, their parts in the header's
  streamed-image table in the order the zone writes them, and `plain` with the pixels of its texture file
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Image/DdsWriter.h"
#include "Image/Texture.h"
#include "Linker.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{
    // The record of a streamed image with its pointers zero: an empty texture header with format 0x1A, map type 3,
    // category 3, width 256, height 128, the streamed flag at +0x47 and one 256x128 stream part of one level.
    const std::string STREAMED_RECORD = std::string(0x34 * 2, '0') + "1a000000" + "0300030000000000" + "0100008000000001" + "00000000" + "0100008004008000"
                                        + std::string(0x18 * 2, '0') + "00000000";

    void WriteFile(const fs::path& path, const std::string& content)
    {
        fs::create_directories(path.parent_path());
        std::ofstream stream(path, std::ios::binary);
        stream << content;
    }

    std::string StreamFile(const unsigned pak, const unsigned first)
    {
        std::string parts;
        for (auto part = 0u; part < 4u; part++)
            parts += (part ? ", " : "") + std::string(R"({"pak": )") + std::to_string(pak) + R"(, "start": )" + std::to_string(first + part * 0x1000u)
                     + R"(, "end": )" + std::to_string(first + part * 0x1000u + 0x800u) + "}";
        return R"({"_type": "imageStream", "_version": 1, "_game": "iw5xenon", "record": ")" + STREAMED_RECORD + R"(", "languageFlags": 1, "languages": [[)"
               + parts + "]]}";
    }

    void WriteDds(const fs::path& path)
    {
        image::Texture2D texture(&image::format::B8_G8_R8_A8, 32u, 32u);
        texture.Allocate();
        std::memset(texture.GetBufferForMipLevel(0, 0), 0x7F, texture.GetSizeOfMipLevel(0));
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

    std::uint32_t ReadBE32(const std::uint8_t* bytes)
    {
        return static_cast<std::uint32_t>(bytes[0]) << 24u | static_cast<std::uint32_t>(bytes[1]) << 16u | static_cast<std::uint32_t>(bytes[2]) << 8u
               | bytes[3];
    }

    const IW5Xenon::Image* GetImage(const Zone& zone, const std::string& name)
    {
        const auto* info = zone.m_pools.GetAsset<IW5Xenon::AssetImage>(name);
        REQUIRE(info);
        return info->Asset();
    }

    TEST_CASE("Streamed images linked from their stream files stay streamed (IW5 Xenon)", "[iw5][xbox][system][image]")
    {
        const auto workDir = oat::paths::GetTempDirectory("StreamedImagesFromFilesIW5Xenon");
        const auto assetDir = workDir / "assets";
        const auto outputPath = workDir / "out";
        fs::create_directories(outputPath);

        WriteFile(assetDir / "StreamedImages.zone", ">game,IW5Xenon\n\nimage,zeta\nimage,alpha\nimage,plain\n");
        WriteFile(assetDir / "images/zeta.stream.json", StreamFile(3u, 0x10000u));
        WriteDds(assetDir / "images/zeta.dds");
        WriteFile(assetDir / "images/alpha.stream.json", StreamFile(1u, 0x20000u));
        WriteDds(assetDir / "images/plain.dds");

        Link(assetDir, outputPath, "StreamedImages");

        std::ifstream fastFile(outputPath / "StreamedImages.ff", std::ios::binary);
        const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(fastFile)), std::istreambuf_iterator<char>());

        // Header: language flags at +0x15, the record count at +0x19 and the 12-byte records from +0x1D, four per
        // streamed image in write order.
        REQUIRE(bytes.size() > 0x1Du + 8u * 12u);
        CHECK(ReadBE32(&bytes[0x15]) == 1u);
        REQUIRE(ReadBE32(&bytes[0x19]) == 8u);
        CHECK(ReadBE32(&bytes[0x1D]) == 3u);
        CHECK(ReadBE32(&bytes[0x1D + 4u]) == 0x10000u);
        CHECK(ReadBE32(&bytes[0x1D + 4u * 12u]) == 1u);
        CHECK(ReadBE32(&bytes[0x1D + 7u * 12u + 8u]) == 0x23800u);

        auto maybeZone = ZoneLoading::LoadZone((outputPath / "StreamedImages.ff").string(), std::nullopt);
        REQUIRE(maybeZone);
        const auto zone = std::move(*maybeZone);

        const auto* zeta = GetImage(*zone, "zeta");
        const auto* alpha = GetImage(*zone, "alpha");
        const auto* plain = GetImage(*zone, "plain");

        CHECK(zeta->pixels == nullptr);
        CHECK(zeta->byteCountPlus3C == 0u);
        CHECK(zeta->opaque40To47[7] == 1u);
        CHECK(zeta->opaque00To38[0x34] == 0x1Au);
        REQUIRE(zeta->streamFileNames != nullptr);
        CHECK(ReadBE32(zeta->streamFileNames) == 3u);
        CHECK(ReadBE32(zeta->streamFileNames + 3u * 12u + 4u) == 0x13000u);

        CHECK(alpha->pixels == nullptr);
        REQUIRE(alpha->streamFileNames != nullptr);
        CHECK(ReadBE32(alpha->streamFileNames) == 1u);
        CHECK(ReadBE32(alpha->streamFileNames + 4u) == 0x20000u);

        CHECK(plain->streamFileNames == nullptr);
        CHECK(plain->opaque40To47[7] == 0u);
        CHECK(plain->pixels != nullptr);
        CHECK(plain->byteCountPlus3C > 0u);
    }
} // namespace
