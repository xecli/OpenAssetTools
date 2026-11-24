#include "Game/IW5Xenon/Image/LoaderImageIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <string>

using namespace IW5Xenon;

namespace
{
    // The record of a streamed image with its pointers zero: format 0x1A at +0x34, map type 3, selector 0x0B,
    // category 3, 0x2000 bytes of texture memory, width 256, height 128, the streamed flag at +0x47 and a stream
    // part word ending in 0x5A.
    const std::string STREAMED_RECORD =
        std::string(0x34 * 2, '0') + "1a000000" + "030b030000002000" + "0100008000000001" + std::string(0x23 * 2, '0') + "5a" + "00000000";

    std::string StreamFile(const std::string& record, const std::string& flags, const std::string& languages)
    {
        return R"({"_type": "imageStream", "_version": 1, "_game": "iw5xenon", "record": ")" + record + R"(", "languageFlags": )" + flags + R"(, "languages": )"
               + languages + "}";
    }

    std::string Parts(const unsigned pak, const unsigned first)
    {
        std::string parts = "[";
        for (auto part = 0u; part < 4u; part++)
            parts += (part ? ", " : "") + std::string(R"({"pak": )") + std::to_string(pak) + R"(, "start": )" + std::to_string(first + part * 0x1000u)
                     + R"(, "end": )" + std::to_string(first + part * 0x1000u + 0x800u) + "}";
        return parts + "]";
    }

    std::uint32_t Be32(const std::uint8_t* bytes)
    {
        return static_cast<std::uint32_t>(bytes[0]) << 24u | static_cast<std::uint32_t>(bytes[1]) << 16u | static_cast<std::uint32_t>(bytes[2]) << 8u
               | bytes[3];
    }

    struct LoaderFixture
    {
        LoaderFixture()
            : zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX),
              creators(zone),
              context(zone, &creators, &ignored)
        {
        }

        AssetCreationResult Load(const std::string& name)
        {
            return image::CreateLoaderIW5Xenon(zone.Memory(), searchPath)->CreateAsset(name, context);
        }

        const Image* Get(const std::string& name)
        {
            const auto* info = zone.m_pools.GetAsset(ASSET_TYPE_IMAGE, name);
            return info ? static_cast<const Image*>(info->m_ptr) : nullptr;
        }

        Zone zone;
        MockSearchPath searchPath;
        AssetCreatorCollection creators;
        IgnoredAssetLookup ignored;
        AssetCreationContext context;
    };
} // namespace

TEST_CASE("LoaderImageIW5Xenon: Rebuilds a streamed image from its stream file", "[iw5xenon][image][loading]")
{
    REQUIRE(STREAMED_RECORD.size() == 224u);
    LoaderFixture fixture;
    fixture.searchPath.AddFileData("images/streamed_a.stream.json", StreamFile(STREAMED_RECORD, "33", "[" + Parts(2u, 0u) + ", " + Parts(3u, 0x4000u) + "]"));

    REQUIRE(fixture.Load("streamed_a").HasBeenSuccessful());
    const auto* image = fixture.Get("streamed_a");
    REQUIRE(image);

    CHECK(std::string(image->name) == "streamed_a");
    CHECK(image->pixels == nullptr);
    CHECK(image->opaque00To38[0x34] == 0x1Au);
    CHECK(image->opaque00To38[0x38] == 3u);
    CHECK(image->selectorBytePlus39 == 0x0Bu);
    CHECK(image->opaque3ATo3B[0] == 3u);
    CHECK(image->byteCountPlus3C == 0x2000u);
    CHECK(image->opaque40To47[0] == 1u);
    CHECK(image->opaque40To47[3] == 0x80u);
    CHECK(image->opaque40To47[7] == 1u);
    CHECK(image->opaque4CTo6B[0x1F] == 0x5Au);

    // Both language blocks of the table, four 12-byte records each, as the zone writer puts them in the header.
    CHECK(image->streamLanguageFlags == 0x21u);
    REQUIRE(image->streamFileNames != nullptr);
    CHECK(Be32(image->streamFileNames) == 2u);
    CHECK(Be32(image->streamFileNames + 4u) == 0u);
    CHECK(Be32(image->streamFileNames + 8u) == 0x800u);
    CHECK(Be32(image->streamFileNames + 3u * 12u + 4u) == 0x3000u);
    CHECK(Be32(image->streamFileNames + 4u * 12u) == 3u);
    CHECK(Be32(image->streamFileNames + 7u * 12u + 8u) == 0x7800u);
}

TEST_CASE("LoaderImageIW5Xenon: Refuses a stream file that does not match its record or languages", "[iw5xenon][image][loading]")
{
    LoaderFixture fixture;
    auto unstreamed = STREAMED_RECORD;
    unstreamed[0x47 * 2 + 1] = '0';
    fixture.searchPath.AddFileData("images/unstreamed.stream.json", StreamFile(unstreamed, "1", "[" + Parts(2u, 0u) + "]"));
    fixture.searchPath.AddFileData("images/one_language.stream.json", StreamFile(STREAMED_RECORD, "33", "[" + Parts(2u, 0u) + "]"));
    fixture.searchPath.AddFileData("images/short_record.stream.json", StreamFile(STREAMED_RECORD.substr(2), "1", "[" + Parts(2u, 0u) + "]"));
    fixture.searchPath.AddFileData(
        "images/three_parts.stream.json",
        StreamFile(STREAMED_RECORD, "1", R"([[{"pak": 1, "start": 0, "end": 1}, {"pak": 1, "start": 1, "end": 2}, {"pak": 1, "start": 2, "end": 3}]])"));

    CHECK(fixture.Load("unstreamed").HasFailed());
    CHECK(fixture.Load("one_language").HasFailed());
    CHECK(fixture.Load("short_record").HasFailed());
    CHECK(fixture.Load("three_parts").HasFailed());
}

TEST_CASE("LoaderImageIW5Xenon: Takes no action without an image file", "[iw5xenon][image][loading]")
{
    LoaderFixture fixture;
    const auto result = fixture.Load("missing");
    CHECK(!result.HasBeenSuccessful());
    CHECK(!result.HasFailed());
}
