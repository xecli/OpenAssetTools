#include "Game/IW5Xenon/Font/FontCompilerIW5Xenon.h"

#include "Game/IW5/CommonIW5.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Image/DdsWriter.h"
#include "Image/GfxImageRecordIW5Xenon.h"
#include "Image/XenosTexture.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <sstream>
#include <stb_image_write.h>
#include <string>
#include <vector>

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
        PutU16(cmap, 2u, 1u);          // one encoding record
        PutU16(cmap, 4u, 3u);          // Windows
        PutU16(cmap, 6u, 1u);          // Unicode BMP
        PutU32(cmap, 8u, 12u);         // format 0 subtable
        PutU16(cmap, 14u, 262u);       // its length
        cmap[12u + 6u + 'A'] = '\x01'; // "A" is glyph 1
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

    class TestContext
    {
    public:
        TestContext()
            : m_zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX),
              m_creators(m_zone),
              m_context(m_zone, &m_creators, &m_ignored)
        {
            m_creators.AddAssetCreator(font::CreateCompilerIW5Xenon(m_zone.Memory(), m_search_path));

            auto* techset = m_zone.Memory().Alloc<TechniqueSet>();
            techset->name = "2d";
            AssetRegistration<AssetTechniqueSet> registration("2d", techset);
            m_context.AddAsset(std::move(registration));
        }

        Zone m_zone;
        MockSearchPath m_search_path;
        AssetCreatorCollection m_creators;
        IgnoredAssetLookup m_ignored;
        AssetCreationContext m_context;
    };

    std::uint32_t Be32(const std::uint8_t* bytes)
    {
        return static_cast<std::uint32_t>(bytes[0]) << 24u | static_cast<std::uint32_t>(bytes[1]) << 16u | static_cast<std::uint32_t>(bytes[2]) << 8u
               | bytes[3];
    }

    std::uint32_t Le32(const std::uint8_t* bytes)
    {
        return static_cast<std::uint32_t>(bytes[3]) << 24u | static_cast<std::uint32_t>(bytes[2]) << 16u | static_cast<std::uint32_t>(bytes[1]) << 8u
               | bytes[0];
    }

    // An Xbox 360 image as a loaded zone holds it: the record and the tiled texture memory of the texture.
    Image* GivenXenonImage(Zone& zone, const char* name, const image::Texture& texture)
    {
        const auto fetch = image::xenos::CreateFetchConstant(texture);
        REQUIRE(fetch);
        std::vector<std::uint8_t> pixels, mips;
        std::string error;
        REQUIRE(image::xenos::CreateTextureMemory(*fetch, texture, pixels, mips, error));
        pixels.insert(pixels.end(), mips.begin(), mips.end());
        const auto record = image::iw5xenon::CreateGfxImageRecord(*fetch, static_cast<std::uint32_t>(pixels.size()), {});

        auto* image = zone.Memory().Alloc<Image>();
        std::memset(image, 0, sizeof(*image));
        image->name = zone.Memory().Dup(name);
        std::memcpy(image->opaque00To38, record.data(), sizeof(image->opaque00To38));
        image->byteCountPlus3C = static_cast<std::uint32_t>(pixels.size());
        std::memcpy(image->opaque40To47, &record[0x40u], sizeof(image->opaque40To47));
        image->pixels = zone.Memory().Alloc<std::uint8_t>(pixels.size());
        std::memcpy(image->pixels, pixels.data(), pixels.size());
        return image;
    }

    // The texels of a compiled font image (B8G8R8A8).
    std::unique_ptr<image::Texture> DecodeXenonImage(const Image& image)
    {
        std::uint32_t dwords[6];
        for (auto i = 0u; i < 6u; i++)
            dwords[i] = Le32(image.opaque00To38 + 0x1Cu + i * 4u);
        const auto fetch = image::xenos::DecodeFetchConstant(dwords);
        const auto mipOffset = fetch.mipAddress ? fetch.mipAddress : fetch.baseAddress;
        std::string error;
        return image::xenos::ConvertTexture(fetch,
                                            image.pixels + fetch.baseAddress,
                                            image.byteCountPlus3C - fetch.baseAddress,
                                            image.pixels + mipOffset,
                                            image.byteCountPlus3C - mipOffset,
                                            error);
    }

    // The texel at the centre of the texture coordinates of a glyph.
    const std::uint8_t* GlyphCentreTexel(const image::Texture& texture, const Glyph& glyph)
    {
        const auto x = static_cast<unsigned>((glyph.s0 + glyph.s1) * 0.5f * static_cast<float>(texture.GetWidth()));
        const auto y = static_cast<unsigned>((glyph.t0 + glyph.t1) * 0.5f * static_cast<float>(texture.GetHeight()));
        return texture.GetBufferForMipLevel(0) + (y * texture.GetWidth() + x) * 4u;
    }

    // A loaded zone with a stock font of pixel height 16: a space and button glyph 1, a 4x4 opaque red block in the right
    // half of the top row of its 8x8 DXT5 atlas.
    void GivenLoadedStockFont(Zone& loaded, const char* fontName)
    {
        auto& memory = loaded.Memory();
        auto atlas = image::Texture::CreateForType(image::TextureType::T_2D, &image::format::BC3, 8, 8, 1, false);
        atlas->Allocate();
        auto* blocks = atlas->GetBufferForMipLevel(0);
        std::memset(blocks, 0, atlas->GetSizeOfMipLevel(0));
        auto* red = blocks + 16u; // block (1, 0)
        red[0] = 0xFFu;           // alpha 255
        red[1] = 0xFFu;
        red[9] = 0xF8u; // colours 0xF800
        red[11] = 0xF8u;

        auto* material = memory.Alloc<Material>();
        std::memset(material, 0, sizeof(*material));
        material->name = memory.Dup("fonts/stock_xenon");
        material->textureCount = 1u;
        material->textures = memory.Alloc<MaterialTextureDef>(1u);
        material->textures[0].nameHash = IW5::Common::R_HashString("colorMap");
        material->textures[0].semantic = IW5::TS_2D;
        material->textures[0].u.image = GivenXenonImage(loaded, "stock_xenon", *atlas);

        auto* font = memory.Alloc<Font>();
        font->fontName = memory.Dup(fontName);
        font->pixelHeight = 16;
        font->material = material;
        font->glyphCount = 2;
        font->glyphs = memory.Alloc<Glyph>(2u);
        font->glyphs[0] = Glyph{.letter = 0x20u, .x0 = 0, .y0 = -16, .dx = 4, .pixelWidth = 0, .pixelHeight = 0, .s0 = 0.f, .t0 = 0.f, .s1 = 0.f, .t1 = 0.f};
        font->glyphs[1] = Glyph{.letter = 1u, .x0 = 1, .y0 = -12, .dx = 5, .pixelWidth = 4, .pixelHeight = 4, .s0 = 0.5f, .t0 = 0.f, .s1 = 1.f, .t1 = 0.5f};
        auto* info = loaded.m_pools.AddAsset<AssetFont>(std::make_unique<XAssetInfo<Font>>(ASSET_TYPE_FONT, fontName, font));
        info->m_zone = &loaded;
        loaded.Register();
    }

    // A loaded zone with a stock font of pixel height 16 and the given glyphs, without a material (for metrics only).
    void GivenLoadedMetricsFont(Zone& loaded, const char* fontName, const std::vector<Glyph>& glyphs)
    {
        auto& memory = loaded.Memory();
        auto* font = memory.Alloc<Font>();
        font->fontName = memory.Dup(fontName);
        font->pixelHeight = 16;
        font->glyphCount = static_cast<int>(glyphs.size());
        font->glyphs = memory.Alloc<Glyph>(glyphs.size());
        std::memcpy(font->glyphs, glyphs.data(), glyphs.size() * sizeof(Glyph));
        auto* info = loaded.m_pools.AddAsset<AssetFont>(std::make_unique<XAssetInfo<Font>>(ASSET_TYPE_FONT, fontName, font));
        info->m_zone = &loaded;
        loaded.Register();
    }
} // namespace

TEST_CASE("FontCompilerIW5Xenon: Compiles a font from a TrueType file", "[iw5xenon][font][compiler]")
{
    TestContext test;
    test.m_search_path.AddFileData("fonts/test.ttf", GivenTrueTypeFont());
    test.m_search_path.AddFileData("fonts/testFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "generatedMaterialName": "fonts/test_xenon"})");

    auto* asset = test.m_context.LoadDependency<AssetFont>("fonts/testFont");
    REQUIRE(asset);
    const auto* font = asset->Asset();
    CHECK(font->pixelHeight == 16);
    REQUIRE(font->glyphCount == 0xE0);
    CHECK(font->glyphs[0].letter == 0x20u);
    CHECK(font->glyphs['A' - 0x20].dx == 10u);

    // Font and glow material: the 2d technique set, its unlit technique only, sort key 54, camera region none.
    REQUIRE(font->material);
    REQUIRE(font->glowMaterial);
    CHECK(std::string(font->material->name) == "fonts/test_xenon");
    CHECK(std::string(font->glowMaterial->name) == "fonts/test_xenon_glow");
    for (const auto* material : {font->material, font->glowMaterial})
    {
        CHECK(std::string(material->techniqueSet->name) == "2d");
        CHECK(material->sortKey == 54u);
        CHECK(material->stateBitsEntry[3] == 0xFFu);
        CHECK(material->stateBitsEntry[4] == 0u);
        CHECK(material->cameraRegion == 5u);
        REQUIRE(material->textureCount == 1u);
        CHECK(material->textures[0].nameHash == IW5::Common::R_HashString("colorMap"));
        CHECK(material->textures[0].samplerState == 0xE2u);
        REQUIRE(material->textures[0].u.image);
        CHECK(std::string(material->textures[0].u.image->name) == "fonts/test_xenon");
        REQUIRE(material->stateBitsCount == 1u);
        CHECK(material->states[0].loadBits[1] == 0xE00E0002u);
    }
    // Alpha blending for the font, additive colour for its glow with alpha blending disabled (the stock Xbox 360 font
    // materials' state bits, fonts/gamefonts_xenon and fonts/gamefonts_xenon_glow in code_post_gfx_mp).
    CHECK(font->material->states[0].loadBits[0] == 0x18129165u);
    CHECK(font->glowMaterial->states[0].loadBits[0] == 0x18229125u);

    // The image: 256 texels wide, its texture memory with it.
    const auto* image = font->material->textures[0].u.image;
    CHECK(image->pixels);
    CHECK(image->byteCountPlus3C > 0u);
    CHECK((image->opaque40To47[0] << 8 | image->opaque40To47[1]) == 256);
    // Its B8G8R8A8 texels are D3DFMT_A8R8G8B8, the format and component selectors of the stock 8_8_8_8 images.
    CHECK(Be32(image->opaque00To38 + 0x34u) == 0x18280186u);
}

TEST_CASE("FontCompilerIW5Xenon: Leaves compiled fonts to the font loader", "[iw5xenon][font][compiler]")
{
    TestContext test;
    test.m_search_path.AddFileData("fonts/compiled.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "pixelHeight": 16, "material": "m", "glyphs": []})");

    CHECK_FALSE(test.m_context.LoadDependency<AssetFont>("fonts/compiled"));
}

TEST_CASE("FontCompilerIW5Xenon: Fails on a font file that is not TrueType", "[iw5xenon][font][compiler]")
{
    TestContext test;
    test.m_search_path.AddFileData("fonts/bad.json", R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/bad.otf"})");

    CHECK_FALSE(test.m_context.LoadDependency<AssetFont>("fonts/bad"));
}

// The button glyphs below 0x20 come from the stock font of a loaded zone: its metrics unchanged at the same pixel height,
// its texels decoded from the DXT5 atlas into rows below the baked glyphs, in the stock glyph order.
TEST_CASE("FontCompilerIW5Xenon: Keeps the button glyphs of a stock font in a loaded zone", "[iw5xenon][font][compiler]")
{
    Zone loaded("LoadedZoneWithStockFont", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenLoadedStockFont(loaded, "fonts/zoneStockFont");

    TestContext test;
    test.m_search_path.AddFileData("fonts/test.ttf", GivenTrueTypeFont());
    test.m_search_path.AddFileData("fonts/keepFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "keepGlyphsFrom": "fonts/zoneStockFont"})");

    auto* asset = test.m_context.LoadDependency<AssetFont>("fonts/keepFont");
    REQUIRE(asset);
    const auto* font = asset->Asset();
    REQUIRE(font->glyphCount == 0xE1);
    CHECK(font->glyphs[0].letter == 0x20u);
    CHECK(font->glyphs[0x5F].letter == 0x7Fu);
    CHECK(font->glyphs[0x60].letter == 1u);
    CHECK(font->glyphs[0x61].letter == 0x80u);
    CHECK(font->glyphs[0xE0].letter == 0xFFu);

    const auto& button = font->glyphs[0x60];
    CHECK(button.x0 == 1);
    CHECK(button.y0 == -12);
    CHECK(button.dx == 5u);
    CHECK(button.pixelWidth == 4u);
    CHECK(button.pixelHeight == 4u);

    const auto atlas = DecodeXenonImage(*font->material->textures[0].u.image);
    REQUIRE(atlas);
    CHECK(atlas->GetWidth() == 256u);
    CHECK(button.s1 - button.s0 == Catch::Approx(4.0 / 256.0));
    CHECK((button.t1 - button.t0) * static_cast<float>(atlas->GetHeight()) == Catch::Approx(4.0));
    const auto* texel = GlyphCentreTexel(*atlas, button);
    CHECK(texel[0] == 0u);
    CHECK(texel[1] == 0u);
    CHECK(texel[2] == 255u);
    CHECK(texel[3] == 255u);

    // The baked glyphs keep their texels in the taller atlas.
    CHECK(font->glyphs[0].t0 == Catch::Approx(1.0 / atlas->GetHeight()));
}

namespace
{
    void AppendToString(void* context, void* data, const int size)
    {
        static_cast<std::string*>(context)->append(static_cast<const char*>(data), static_cast<size_t>(size));
    }

    // An 8x4 PNG, opaque blue.
    std::string GivenBluePng()
    {
        std::vector<std::uint8_t> rgba(8u * 4u * 4u, 0u);
        for (auto i = 0u; i < 8u * 4u; i++)
        {
            rgba[i * 4u + 2u] = 255u;
            rgba[i * 4u + 3u] = 255u;
        }
        std::string png;
        stbi_write_png_to_func(AppendToString, &png, 8, 4, 4, rgba.data(), 8 * 4);
        return png;
    }
} // namespace

// A glyph image replaces the texels of a kept button glyph: fitted into its 4x4 box with the aspect ratio kept (4x2,
// centred vertically), the glyph's metrics unchanged.
TEST_CASE("FontCompilerIW5Xenon: Replaces glyph texels with glyph images", "[iw5xenon][font][compiler]")
{
    Zone loaded("LoadedZoneWithStockFontForImages", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenLoadedStockFont(loaded, "fonts/imageStockFont");

    TestContext test;
    test.m_search_path.AddFileData("fonts/test.ttf", GivenTrueTypeFont());
    test.m_search_path.AddFileData("images/icons/blue.png", GivenBluePng());
    test.m_search_path.AddFileData("fonts/imageFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "keepGlyphsFrom": "fonts/imageStockFont", "glyphImages": {"1": "images/icons/blue.png"}})");

    auto* asset = test.m_context.LoadDependency<AssetFont>("fonts/imageFont");
    REQUIRE(asset);
    const auto* font = asset->Asset();
    REQUIRE(font->glyphCount == 0xE1);
    const auto& button = font->glyphs[0x60];
    CHECK(button.letter == 1u);
    CHECK(button.x0 == 1);
    CHECK(button.y0 == -12);
    CHECK(button.dx == 5u);
    CHECK(button.pixelWidth == 4u);
    CHECK(button.pixelHeight == 4u);

    const auto atlas = DecodeXenonImage(*font->material->textures[0].u.image);
    REQUIRE(atlas);
    CHECK(button.s1 - button.s0 == Catch::Approx(4.0 / 256.0));
    const auto x = static_cast<unsigned>(std::lround(button.s0 * 256.0f));
    const auto y = static_cast<unsigned>(std::lround(button.t0 * static_cast<float>(atlas->GetHeight())));
    const auto* texels = atlas->GetBufferForMipLevel(0);
    const auto texel = [&](const unsigned tx, const unsigned ty)
    {
        return texels + (ty * 256u + tx) * 4u;
    };
    // Rows 1 and 2 of the box are blue (B8G8R8A8), rows 0 and 3 transparent.
    for (auto column = 0u; column < 4u; column++)
    {
        CHECK(texel(x + column, y)[3] == 0u);
        CHECK(texel(x + column, y + 1u)[0] == 255u);
        CHECK(texel(x + column, y + 1u)[2] == 0u);
        CHECK(texel(x + column, y + 2u)[3] == 255u);
        CHECK(texel(x + column, y + 3u)[3] == 0u);
    }
}

TEST_CASE("FontCompilerIW5Xenon: Fails on a missing or undecodable glyph image", "[iw5xenon][font][compiler]")
{
    Zone loaded("LoadedZoneWithStockFontForBadImages", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenLoadedStockFont(loaded, "fonts/badImageStockFont");

    TestContext test;
    test.m_search_path.AddFileData("fonts/test.ttf", GivenTrueTypeFont());
    test.m_search_path.AddFileData("images/icons/broken.png", "not a png");
    test.m_search_path.AddFileData("fonts/missingImageFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "keepGlyphsFrom": "fonts/badImageStockFont", "glyphImages": {"1": "images/icons/none.png"}})");
    test.m_search_path.AddFileData("fonts/brokenImageFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "keepGlyphsFrom": "fonts/badImageStockFont", "glyphImages": {"1": "images/icons/broken.png"}})");

    CHECK_FALSE(test.m_context.LoadDependency<AssetFont>("fonts/missingImageFont"));
    CHECK_FALSE(test.m_context.LoadDependency<AssetFont>("fonts/brokenImageFont"));
}

// From a dump on the search path (font JSON, material JSON, DDS atlas), at another pixel height: the metrics and texels
// are scaled by the ratio of the pixel heights.
TEST_CASE("FontCompilerIW5Xenon: Keeps the button glyphs of a dumped stock font, scaled to the pixel height", "[iw5xenon][font][compiler]")
{
    auto atlas = image::Texture::CreateForType(image::TextureType::T_2D, &image::format::B8_G8_R8_A8, 16, 16, 1, false);
    atlas->Allocate();
    auto* texels = atlas->GetBufferForMipLevel(0);
    std::memset(texels, 0, atlas->GetSizeOfMipLevel(0));
    for (auto y = 0u; y < 8u; y++)
    {
        for (auto x = 0u; x < 8u; x++)
        {
            texels[(y * 16u + x) * 4u + 1u] = 255u;
            texels[(y * 16u + x) * 4u + 3u] = 255u;
        }
    }
    std::ostringstream dds;
    image::DdsWriter().DumpImage(dds, atlas.get());

    TestContext test;
    test.m_search_path.AddFileData("fonts/test.ttf", GivenTrueTypeFont());
    test.m_search_path.AddFileData("images/dumpstock.dds", dds.str());
    test.m_search_path.AddFileData("materials/fonts/dumpstock.json", R"({"textures": [{"name": "colorMap", "image": "dumpstock"}]})");
    test.m_search_path.AddFileData("fonts/dumpStockFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "pixelHeight": 32, "material": "fonts/dumpstock",
                                       "glyphs": [{"letter": " ", "x0": 0, "y0": -32, "dx": 8, "pixelWidth": 0, "pixelHeight": 0,
                                                   "s0": 0.0, "t0": 0.0, "s1": 0.0, "t1": 0.0},
                                                  {"letter": 2, "x0": 2, "y0": -24, "dx": 10, "pixelWidth": 8, "pixelHeight": 8,
                                                   "s0": 0.0, "t0": 0.0, "s1": 0.5, "t1": 0.5}]})");
    test.m_search_path.AddFileData("fonts/scaledFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "keepGlyphsFrom": "fonts/dumpStockFont"})");

    auto* asset = test.m_context.LoadDependency<AssetFont>("fonts/scaledFont");
    REQUIRE(asset);
    const auto* font = asset->Asset();
    REQUIRE(font->glyphCount == 0xE1);
    const auto& button = font->glyphs[0x60];
    CHECK(button.letter == 2u);
    CHECK(button.x0 == 1);
    CHECK(button.y0 == -12);
    CHECK(button.dx == 5u);
    CHECK(button.pixelWidth == 4u);
    CHECK(button.pixelHeight == 4u);

    const auto compiled = DecodeXenonImage(*font->material->textures[0].u.image);
    REQUIRE(compiled);
    CHECK(button.s1 - button.s0 == Catch::Approx(4.0 / 256.0));
    const auto* texel = GlyphCentreTexel(*compiled, button);
    CHECK(texel[0] == 0u);
    CHECK(texel[1] == 255u);
    CHECK(texel[2] == 0u);
    CHECK(texel[3] == 255u);
}

// The pixel height stays the font size; the glyphs are rendered at the height where the average advance of the letters
// and digits both fonts have equals the stock font's: "A" (600 of 1000 units, 9.6 texels at height 16) to the stock 6,
// so height 10. "B" is missing from the TrueType file and does not count.
TEST_CASE("FontCompilerIW5Xenon: Fits the glyph widths to a stock font", "[iw5xenon][font][compiler]")
{
    TestContext test;
    test.m_search_path.AddFileData("fonts/test.ttf", GivenTrueTypeFont());
    test.m_search_path.AddFileData("fonts/widthStockFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "pixelHeight": 16, "material": "fonts/none",
                                       "glyphs": [{"letter": "A", "x0": 0, "y0": -12, "dx": 6, "pixelWidth": 6, "pixelHeight": 12,
                                                   "s0": 0.0, "t0": 0.0, "s1": 0.0, "t1": 0.0},
                                                  {"letter": "B", "x0": 0, "y0": -12, "dx": 100, "pixelWidth": 6, "pixelHeight": 12,
                                                   "s0": 0.0, "t0": 0.0, "s1": 0.0, "t1": 0.0},
                                                  {"letter": "!", "x0": 0, "y0": -12, "dx": 100, "pixelWidth": 6, "pixelHeight": 12,
                                                   "s0": 0.0, "t0": 0.0, "s1": 0.0, "t1": 0.0}]})");
    test.m_search_path.AddFileData("fonts/fitFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "fitWidthTo": "fonts/widthStockFont"})");

    auto* asset = test.m_context.LoadDependency<AssetFont>("fonts/fitFont");
    REQUIRE(asset);
    const auto* font = asset->Asset();
    CHECK(font->pixelHeight == 16);
    REQUIRE(font->glyphCount == 0xE0);
    CHECK(font->glyphs['A' - 0x20].dx == 6u);
}

// glyphScale multiplies the render height, after fitWidthTo: "A" (600 of 1000 units) at 16 * 1.25 = 20 is 12 texels wide;
// fitted to the stock 6 (height 10) and then halved (height 5), 3. The pixel height stays 16.
TEST_CASE("FontCompilerIW5Xenon: Scales the glyphs by glyphScale", "[iw5xenon][font][compiler]")
{
    TestContext test;
    test.m_search_path.AddFileData("fonts/test.ttf", GivenTrueTypeFont());
    test.m_search_path.AddFileData("fonts/scaleStockFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "pixelHeight": 16, "material": "fonts/none",
                                       "glyphs": [{"letter": "A", "x0": 0, "y0": -12, "dx": 6, "pixelWidth": 6, "pixelHeight": 12,
                                                   "s0": 0.0, "t0": 0.0, "s1": 0.0, "t1": 0.0}]})");
    test.m_search_path.AddFileData("fonts/largerFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "glyphScale": 1.25})");
    test.m_search_path.AddFileData("fonts/fitHalfFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "fitWidthTo": "fonts/scaleStockFont", "glyphScale": 0.5})");
    test.m_search_path.AddFileData("fonts/zeroScaleFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "glyphScale": 0})");

    auto* larger = test.m_context.LoadDependency<AssetFont>("fonts/largerFont");
    REQUIRE(larger);
    CHECK(larger->Asset()->pixelHeight == 16);
    CHECK(larger->Asset()->glyphs['A' - 0x20].dx == 12u);

    auto* fitHalf = test.m_context.LoadDependency<AssetFont>("fonts/fitHalfFont");
    REQUIRE(fitHalf);
    CHECK(fitHalf->Asset()->pixelHeight == 16);
    CHECK(fitHalf->Asset()->glyphs['A' - 0x20].dx == 3u);

    CHECK_FALSE(test.m_context.LoadDependency<AssetFont>("fonts/zeroScaleFont"));
}

// centerScaled moves the TrueType glyphs up by half the height lost to the scaling (16 rendered at 8: 4 pixels), on top
// of yOffset; the button glyph kept from the stock font stays where it is.
TEST_CASE("FontCompilerIW5Xenon: Centres scaled glyphs in the line", "[iw5xenon][font][compiler]")
{
    Zone loaded("LoadedZoneWithStockFontForCentring", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenLoadedStockFont(loaded, "fonts/centreStockFont");

    TestContext test;
    test.m_search_path.AddFileData("fonts/test.ttf", GivenTrueTypeFont());
    test.m_search_path.AddFileData("fonts/lowFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "glyphScale": 0.5})");
    test.m_search_path.AddFileData("fonts/centredFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16, "yOffset": 1,
                                       "glyphScale": 0.5, "centerScaled": true, "keepGlyphsFrom": "fonts/centreStockFont"})");

    auto* low = test.m_context.LoadDependency<AssetFont>("fonts/lowFont");
    REQUIRE(low);
    const auto baseline = low->Asset()->glyphs['A' - 0x20].y0;

    auto* centred = test.m_context.LoadDependency<AssetFont>("fonts/centredFont");
    REQUIRE(centred);
    const auto* font = centred->Asset();
    CHECK(font->pixelHeight == 16);
    CHECK(font->glyphs['A' - 0x20].y0 == baseline + 1 - 4);
    REQUIRE(font->glyphs[0x60].letter == 1u);
    CHECK(font->glyphs[0x60].y0 == -12);
}

// keptGlyphsOffsetY moves the glyphs kept from the stock font (positive is down) and nothing else.
TEST_CASE("FontCompilerIW5Xenon: Moves the kept glyphs by keptGlyphsOffsetY", "[iw5xenon][font][compiler]")
{
    Zone loaded("LoadedZoneWithStockFontForOffset", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenLoadedStockFont(loaded, "fonts/offsetStockFont");

    TestContext test;
    test.m_search_path.AddFileData("fonts/test.ttf", GivenTrueTypeFont());
    test.m_search_path.AddFileData("fonts/plainFont.json", R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16})");
    test.m_search_path.AddFileData("fonts/offsetFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "keepGlyphsFrom": "fonts/offsetStockFont", "keptGlyphsOffsetY": 3})");

    auto* plain = test.m_context.LoadDependency<AssetFont>("fonts/plainFont");
    REQUIRE(plain);
    auto* offset = test.m_context.LoadDependency<AssetFont>("fonts/offsetFont");
    REQUIRE(offset);
    const auto* font = offset->Asset();
    REQUIRE(font->glyphs[0x60].letter == 1u);
    CHECK(font->glyphs[0x60].y0 == -9);
    CHECK(font->glyphs['A' - 0x20].y0 == plain->Asset()->glyphs['A' - 0x20].y0);
}

TEST_CASE("FontCompilerIW5Xenon: Fails to fit widths to a stock font without letters or digits in common", "[iw5xenon][font][compiler]")
{
    TestContext test;
    test.m_search_path.AddFileData("fonts/test.ttf", GivenTrueTypeFont());
    test.m_search_path.AddFileData("fonts/symbolStockFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "pixelHeight": 16, "material": "fonts/none",
                                       "glyphs": [{"letter": "!", "x0": 0, "y0": -12, "dx": 6, "pixelWidth": 6, "pixelHeight": 12,
                                                   "s0": 0.0, "t0": 0.0, "s1": 0.0, "t1": 0.0}]})");
    test.m_search_path.AddFileData("fonts/unfitFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "fitWidthTo": "fonts/symbolStockFont"})");

    CHECK_FALSE(test.m_context.LoadDependency<AssetFont>("fonts/unfitFont"));
}

TEST_CASE("FontCompilerIW5Xenon: Refuses conflicting or invalid metric options", "[iw5xenon][font][compiler]")
{
    TestContext test;
    test.m_search_path.AddFileData("fonts/test.ttf", GivenTrueTypeFont());
    test.m_search_path.AddFileData("fonts/bothFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "alignTo": "fonts/anyFont", "centerScaled": true})");
    test.m_search_path.AddFileData("fonts/checkFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "metricsCheck": "strict"})");
    test.m_search_path.AddFileData("fonts/advanceFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "matchAdvanceOf": "0123456789"})");

    CHECK_FALSE(test.m_context.LoadDependency<AssetFont>("fonts/bothFont"));
    CHECK_FALSE(test.m_context.LoadDependency<AssetFont>("fonts/checkFont"));
    CHECK_FALSE(test.m_context.LoadDependency<AssetFont>("fonts/advanceFont"));
}

// alignTo lines the capitals up with the stock font's, so both fonts need capitals with ink.
TEST_CASE("FontCompilerIW5Xenon: Fails to align to a stock font without inked capitals", "[iw5xenon][font][compiler]")
{
    Zone loaded("LoadedZoneWithStockFontForAlign", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenLoadedMetricsFont(loaded,
                           "fonts/alignStockFont",
                           {
                               Glyph{.letter = 'H', .x0 = 0, .y0 = -12, .dx = 8, .pixelWidth = 6, .pixelHeight = 8, .s0 = 0.f, .t0 = 0.f, .s1 = 0.f, .t1 = 0.f}
    });

    TestContext test;
    test.m_search_path.AddFileData("fonts/test.ttf", GivenTrueTypeFont());
    test.m_search_path.AddFileData("fonts/alignFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "alignTo": "fonts/alignStockFont", "metricsCheck": "off"})");

    // The TrueType file's capitals have no ink.
    CHECK_FALSE(test.m_context.LoadDependency<AssetFont>("fonts/alignFont"));
}

// matchAdvanceOf gives the listed characters the stock advance: the space takes the stock 4 (the TrueType space is 0).
TEST_CASE("FontCompilerIW5Xenon: Gives the listed characters the stock advance", "[iw5xenon][font][compiler]")
{
    Zone loaded("LoadedZoneWithStockFontForAdvance", 0, GameId::IW5XENON, GamePlatform::XBOX);
    GivenLoadedStockFont(loaded, "fonts/advanceStockFont");

    TestContext test;
    test.m_search_path.AddFileData("fonts/test.ttf", GivenTrueTypeFont());
    test.m_search_path.AddFileData("fonts/spacedFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "keepGlyphsFrom": "fonts/advanceStockFont", "matchAdvanceOf": " A"})");

    auto* asset = test.m_context.LoadDependency<AssetFont>("fonts/spacedFont");
    REQUIRE(asset);
    const auto* font = asset->Asset();
    REQUIRE(font->glyphs[0].letter == 0x20u);
    CHECK(font->glyphs[0].dx == 4u);
    // "A" is not in the stock font: skipped (a warning), its advance stays the TrueType one.
    CHECK(font->glyphs['A' - 0x20].dx == 10u);
}

// A letter with ink in the stock font it replaces (here the font of the same name in a loaded zone) and none in the
// compiled font draws as a gap: an error unless the check is off.
TEST_CASE("FontCompilerIW5Xenon: Refuses a font that loses letters of the stock font", "[iw5xenon][font][compiler]")
{
    Zone loaded("LoadedZoneWithStockFontForEmpty", 0, GameId::IW5XENON, GamePlatform::XBOX);
    const std::vector<Glyph> stockGlyphs{
        Glyph{.letter = 'B', .x0 = 0, .y0 = -12, .dx = 8, .pixelWidth = 6, .pixelHeight = 12, .s0 = 0.f, .t0 = 0.f, .s1 = 0.f, .t1 = 0.f}
    };
    GivenLoadedMetricsFont(loaded, "fonts/gapFont", stockGlyphs);
    GivenLoadedMetricsFont(loaded, "fonts/gapOffFont", stockGlyphs);

    TestContext test;
    test.m_search_path.AddFileData("fonts/test.ttf", GivenTrueTypeFont());
    test.m_search_path.AddFileData("fonts/gapFont.json", R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16})");
    test.m_search_path.AddFileData("fonts/gapOffFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "metricsCheck": "off"})");

    CHECK_FALSE(test.m_context.LoadDependency<AssetFont>("fonts/gapFont"));
    CHECK(test.m_context.LoadDependency<AssetFont>("fonts/gapOffFont"));
}

TEST_CASE("FontCompilerIW5Xenon: Fails when the stock font to keep glyphs from is missing", "[iw5xenon][font][compiler]")
{
    TestContext test;
    test.m_search_path.AddFileData("fonts/test.ttf", GivenTrueTypeFont());
    test.m_search_path.AddFileData("fonts/lostFont.json",
                                   R"({"_type": "font", "_game": "iw5", "_version": 1, "file": "fonts/test.ttf", "fontSize": 16,
                                       "keepGlyphsFrom": "fonts/lostFont"})");

    CHECK_FALSE(test.m_context.LoadDependency<AssetFont>("fonts/lostFont"));
}
