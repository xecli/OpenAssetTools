/*
This makes sure that a font compiled from a TrueType file is linked as the same font linked from its dumped files: the
zone lists only the font and writes its materials and their image within it.

- A zone holding the technique set `2d` is loaded with the definition
- The definition lists the font `fonts/testFont`, whose file names `fonts/test.ttf`
- The compiler creates the font, its two materials and their image; only the font is listed
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Linker.h"
#include "OatTestPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace IW5Xenon;

namespace
{
    void PutU16(std::string& bytes, const size_t offset, const std::uint16_t value)
    {
        bytes[offset] = static_cast<char>(value >> 8u);
        bytes[offset + 1u] = static_cast<char>(value);
    }

    void PutU32(std::string& bytes, const size_t offset, const std::uint32_t value)
    {
        PutU16(bytes, offset, static_cast<std::uint16_t>(value >> 16u));
        PutU16(bytes, offset + 2u, static_cast<std::uint16_t>(value));
    }

    // A TrueType font of two empty glyphs (.notdef and "A"): the tables stb_truetype needs and nothing more.
    std::string GivenTrueTypeFont()
    {
        struct Table
        {
            const char* tag;
            std::string data;
        };

        std::vector<Table> tables{
            {"cmap", std::string(4u + 8u + 262u, '\0')},
            {"glyf", std::string(4u,             '\0')},
            {"head", std::string(54u,            '\0')},
            {"hhea", std::string(36u,            '\0')},
            {"hmtx", std::string(8u,             '\0')},
            {"loca", std::string(6u,             '\0')},
            {"maxp", std::string(6u,             '\0')},
        };
        auto& cmap = tables[0].data;
        PutU16(cmap, 2u, 1u);
        PutU16(cmap, 4u, 3u);
        PutU16(cmap, 6u, 1u);
        PutU32(cmap, 8u, 12u);
        PutU16(cmap, 14u, 262u);
        cmap[12u + 6u + 'A'] = '\x01';
        PutU16(tables[2].data, 18u, 1000u);
        PutU16(tables[3].data, 4u, 800u);
        PutU16(tables[3].data, 6u, static_cast<std::uint16_t>(-200));
        PutU16(tables[3].data, 34u, 2u);
        PutU16(tables[4].data, 0u, 500u);
        PutU16(tables[4].data, 4u, 600u);
        PutU32(tables[6].data, 0u, 0x00005000u);
        PutU16(tables[6].data, 4u, 2u);

        std::string font(12u + tables.size() * 16u, '\0');
        PutU32(font, 0u, 0x00010000u);
        PutU16(font, 4u, static_cast<std::uint16_t>(tables.size()));
        for (auto i = 0u; i < tables.size(); i++)
        {
            const auto record = 12u + i * 16u;
            font.replace(record, 4u, tables[i].tag);
            PutU32(font, record + 8u, static_cast<std::uint32_t>(font.size()));
            PutU32(font, record + 12u, static_cast<std::uint32_t>(tables[i].data.size()));
            font += tables[i].data;
            font.resize((font.size() + 3u) & ~3u, '\0');
        }
        return font;
    }

    TEST_CASE("IW5 Xenon lists only the font compiled from a TrueType file", "[iw5][xbox][system]")
    {
        const std::string name = "FontFromTrueTypeIW5Xenon";
        const auto root = oat::paths::GetTempDirectory(name);
        const auto techsetZonePath = (root / "techsets_2d.ff").string();
        {
            Zone zone("techsets_2d", 0, GameId::IW5XENON, GamePlatform::XBOX);
            zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
            auto* techset = zone.Memory().Alloc<TechniqueSet>();
            techset->name = "2d";
            zone.m_pools.AddAsset<AssetTechniqueSet>(std::make_unique<XAssetInfo<TechniqueSet>>(ASSET_TYPE_TECHNIQUE_SET, techset->name, techset));
            std::ofstream stream(techsetZonePath, std::ios::binary);
            REQUIRE(ZoneWriting::WriteZone(stream, zone));
        }

        const auto assets = oat::paths::GetTempDirectory(name + "/assets");
        fs::create_directories(assets / "fonts");
        {
            std::ofstream ttf(assets / "fonts/test.ttf", std::ios::binary);
            ttf << GivenTrueTypeFont();
            std::ofstream json(assets / "fonts/testFont.json");
            json
                << R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16, "generatedMaterialName": "fonts/test_xenon"})";
            std::ofstream definition(assets / (name + ".zone"));
            definition << ">game,IW5Xenon\n>language,english\nfont,fonts/testFont\n";
        }

        const auto assetPath = assets.string();
        const auto outputPath = (root / "output").string();
        const char* argStrings[]{
            "SystemTests",
            "--asset-search-path",
            assetPath.c_str(),
            "--source-search-path",
            assetPath.c_str(),
            "--output-folder",
            outputPath.c_str(),
            "-l",
            techsetZonePath.c_str(),
            name.c_str(),
        };
        LinkerArgs args;
        auto shouldContinue = true;
        REQUIRE(args.ParseArgs(std::extent_v<decltype(argStrings)>, argStrings, shouldContinue));
        REQUIRE(shouldContinue);
        REQUIRE(Linker::Create(std::move(args))->Start());

        const auto loaded = ZoneLoading::LoadZone((fs::path(outputPath) / (name + ".ff")).string(), std::nullopt);
        REQUIRE(loaded);
        const auto& zone = **loaded;
        CHECK(zone.m_pools.GetAsset<AssetFont>("fonts/testFont"));
        CHECK(zone.m_pools.GetAsset<AssetMaterial>("fonts/test_xenon"));
        CHECK(zone.m_pools.GetAsset<AssetMaterial>("fonts/test_xenon_glow"));
        CHECK(zone.m_pools.GetAsset<AssetImage>("fonts/test_xenon"));
        REQUIRE(zone.m_listed_assets.size() == 1u);
        CHECK(zone.m_listed_assets[0]->m_name == "fonts/testFont");
    }
} // namespace
