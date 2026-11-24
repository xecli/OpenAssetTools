#include "Game/IW5Xenon/RawFile/LoaderRawFileIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <string>

using namespace IW5Xenon;

TEST_CASE("LoaderRawFileIW5Xenon: Compresses a rawfile at the best compression level, as the game's linker does", "[iw5xenon][rawfile][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    MockSearchPath searchPath;
    std::string content;
    for (auto i = 0; i < 64; i++)
        content += "main()\n{\n    level.value = " + std::to_string(i) + ";\n}\n";
    searchPath.AddFileData("maps/mp/test.gsc", content);

    const auto result = raw_file::CreateLoaderIW5Xenon(zone.Memory(), searchPath, zone)->CreateAsset("maps/mp/test.gsc", context);
    REQUIRE(result.HasBeenSuccessful());

    const auto* rawFile = static_cast<const IW5::RawFile*>(result.GetAssetInfo()->m_ptr);
    REQUIRE(rawFile->len == static_cast<int>(content.size()));
    REQUIRE(rawFile->compressedLen > 2);
    // A zlib stream compressed at level 9 starts 78 DA.
    CHECK(static_cast<std::uint8_t>(rawFile->buffer[0]) == 0x78u);
    CHECK(static_cast<std::uint8_t>(rawFile->buffer[1]) == 0xDAu);
}

TEST_CASE("LoaderRawFileIW5Xenon: Creates the empty rawfile named after the zone, which has no file", "[iw5xenon][rawfile][loading]")
{
    Zone zone("mp_test", 0, GameId::IW5XENON, GamePlatform::XBOX);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    MockSearchPath searchPath;
    // The file loader leaves it to a loaded zone of that name, which may hold it with content.
    CHECK_FALSE(raw_file::CreateLoaderIW5Xenon(zone.Memory(), searchPath, zone)->CreateAsset("mp_test", context).HasTakenAction());
    const auto loader = raw_file::CreateZoneRawFileCreatorIW5Xenon(zone.Memory(), searchPath, zone);

    const auto result = loader->CreateAsset("mp_test", context);
    REQUIRE(result.HasBeenSuccessful());
    const auto* rawFile = static_cast<const IW5::RawFile*>(result.GetAssetInfo()->m_ptr);
    CHECK(rawFile->len == 0);
    // Nothing compressed at level 9, as stock zones store it.
    REQUIRE(rawFile->compressedLen == 8);
    constexpr std::uint8_t EMPTY[8]{0x78u, 0xDAu, 0x03u, 0x00u, 0x00u, 0x00u, 0x00u, 0x01u};
    for (auto i = 0u; i < 8u; i++)
        CHECK(static_cast<std::uint8_t>(rawFile->buffer[i]) == EMPTY[i]);

    // Any other rawfile without a file is not created here.
    CHECK_FALSE(loader->CreateAsset("other", context).HasTakenAction());
}

TEST_CASE("LoaderRawFileIW5Xenon: Creates an empty rawfile from an empty file", "[iw5xenon][rawfile][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    MockSearchPath searchPath;
    searchPath.AddFileData("codescripts/$default", "");

    const auto result = raw_file::CreateLoaderIW5Xenon(zone.Memory(), searchPath, zone)->CreateAsset("codescripts/$default", context);
    REQUIRE(result.HasBeenSuccessful());
    const auto* rawFile = static_cast<const IW5::RawFile*>(result.GetAssetInfo()->m_ptr);
    CHECK(rawFile->len == 0);
    // Nothing compressed at level 9, as stock zones store an empty rawfile.
    REQUIRE(rawFile->compressedLen == 8);
    constexpr std::uint8_t EMPTY[8]{0x78u, 0xDAu, 0x03u, 0x00u, 0x00u, 0x00u, 0x00u, 0x01u};
    for (auto i = 0u; i < 8u; i++)
        CHECK(static_cast<std::uint8_t>(rawFile->buffer[i]) == EMPTY[i]);
}
