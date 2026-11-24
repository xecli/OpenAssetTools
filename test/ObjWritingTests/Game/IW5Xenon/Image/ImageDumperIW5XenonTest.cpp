#include "Game/IW5Xenon/Image/ImageDumperIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <nlohmann/json.hpp>
#include <string>

using namespace IW5Xenon;

namespace
{
    void Be32(std::uint8_t* bytes, const std::uint32_t value)
    {
        bytes[0] = static_cast<std::uint8_t>(value >> 24u);
        bytes[1] = static_cast<std::uint8_t>(value >> 16u);
        bytes[2] = static_cast<std::uint8_t>(value >> 8u);
        bytes[3] = static_cast<std::uint8_t>(value);
    }

    // A streamed image as a zone holds it: an empty texture header with its format, edge lengths and streamed flag,
    // no pixels, and four records of the streamed-image table per language (pak number, start and end offset).
    Image* GivenStreamedImage(Zone& zone, const std::string& name, const std::uint32_t languageFlags, const unsigned languages)
    {
        auto* image = zone.Memory().Alloc<Image>();
        std::memset(image, 0, sizeof(*image));
        image->name = zone.Memory().Dup(name.c_str());
        image->opaque00To38[0x34] = 0x1Au;
        image->opaque00To38[0x38] = 3u;
        image->selectorBytePlus39 = 0x0Bu;
        image->opaque3ATo3B[0] = 3u;
        image->byteCountPlus3C = 0x2000u;
        image->opaque40To47[0] = 1u; // width 256
        image->opaque40To47[3] = 0x80u;
        image->opaque40To47[7] = 1u;
        image->opaque4CTo6B[0x1F] = 0x5Au;
        image->streamLanguageFlags = languageFlags;
        image->streamFileNames = zone.Memory().Alloc<std::uint8_t>(languages * 48u);
        for (auto record = 0u; record < languages * 4u; record++)
        {
            Be32(image->streamFileNames + record * 12u, 2u + record / 4u);
            Be32(image->streamFileNames + record * 12u + 4u, 0x1000u * record);
            Be32(image->streamFileNames + record * 12u + 8u, 0x1000u * record + 0x800u);
        }
        zone.m_pools.AddAsset<AssetImage>(std::make_unique<XAssetInfo<Image>>(ASSET_TYPE_IMAGE, name, image));
        return image;
    }
} // namespace

TEST_CASE("ImageDumperIW5Xenon: Writes the stream file of a streamed image", "[iw5xenon][image][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

    GivenStreamedImage(zone, "streamed_a", 0x21u, 2u);
    auto* plain = zone.Memory().Alloc<Image>();
    std::memset(plain, 0, sizeof(*plain));
    plain->name = zone.Memory().Dup("plain_b");
    zone.m_pools.AddAsset<AssetImage>(std::make_unique<XAssetInfo<Image>>(ASSET_TYPE_IMAGE, "plain_b", plain));

    image::DumperIW5Xenon dumper;
    dumper.Dump(context);

    SECTION("Writes the record and the parts of each language even when the pak is missing")
    {
        const auto* file = mockOutput.GetMockedFile("images/streamed_a.stream.json");
        REQUIRE(file);
        const auto jRoot = nlohmann::json::parse(file->AsString());
        CHECK(jRoot["_type"] == "imageStream");
        CHECK(jRoot["_version"] == 1);
        CHECK(jRoot["_game"] == "iw5xenon");
        CHECK(jRoot["languageFlags"] == 0x21u);

        const auto record = jRoot["record"].get<std::string>();
        REQUIRE(record.size() == 224u);
        CHECK(record.substr(0x34 * 2, 2) == "1a");
        CHECK(record.substr(0x38 * 2, 16) == "030b030000002000");
        CHECK(record.substr(0x40 * 2, 16) == "0100008000000001");
        CHECK(record.substr(0x48 * 2, 8) == "00000000");
        CHECK(record.substr(0x6B * 2, 10) == "5a00000000");

        const auto& languages = jRoot["languages"];
        REQUIRE(languages.size() == 2u);
        REQUIRE(languages[0].size() == 4u);
        REQUIRE(languages[1].size() == 4u);
        CHECK(languages[0][0]
              == nlohmann::json({
                  {"pak",   2    },
                  {"start", 0    },
                  {"end",   0x800}
        }));
        CHECK(languages[0][3]
              == nlohmann::json({
                  {"pak",   2     },
                  {"start", 0x3000},
                  {"end",   0x3800}
        }));
        CHECK(languages[1][2]
              == nlohmann::json({
                  {"pak",   3     },
                  {"start", 0x6000},
                  {"end",   0x6800}
        }));
    }

    SECTION("Writes no stream file for an image that is not streamed")
    {
        CHECK(mockOutput.GetMockedFile("images/plain_b.stream.json") == nullptr);
    }
}
