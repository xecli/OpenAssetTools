#include "Game/IW5Xenon/Material/LoaderMaterialIW5Xenon.h"

#include "Game/IW5/CommonIW5.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <bit>
#include <catch2/catch_test_macros.hpp>
#include <format>
#include <string>

using namespace IW5Xenon;

namespace
{
    // A material with only the fields of the IW5 material JSON: one texture, one constant and one state bits entry used
    // by the unlit technique.
    const std::string MATERIAL_FILE = R"({
    "_type": "material", "_game": "iw5xenon", "_version": 1,
    "gameFlags": ["2", "10"], "sortKey": 54, "textureAtlas": {"rows": 1, "columns": 1}, "surfaceTypeBits": 0,
    "stateBitsEntry": [-1, -1, -1, -1, 0, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
                       -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1],
    "stateFlags": 1, "cameraRegion": "none", "techniqueSet": "",
    "textures": [{"name": "colorMap", "semantic": "colorMap", "image": "",
                  "samplerState": {"filter": "linear", "mipMap": "disabled", "clampU": true, "clampV": true, "clampW": true}}],
    "constants": [{"name": "colorTint", "literal": [1.0, 0.5, 0.25, 1.0]}],
    "stateBits": [{"srcBlendRgb": "one", "dstBlendRgb": "zero", "blendOpRgb": "disabled", "alphaTest": "disabled",
                   "cullFace": "back", "srcBlendAlpha": "one", "dstBlendAlpha": "zero", "blendOpAlpha": "disabled",
                   "colorWriteRgb": true, "colorWriteAlpha": true, "gammaWrite": false, "polymodeLine": false,
                   "depthWrite": false, "depthTest": "disabled", "polygonOffset": "offset0"}]
})";

    std::string WithFields(const std::string& file, const std::string& fields)
    {
        auto result = file;
        result.insert(result.rfind('}'), "," + fields);
        return result;
    }

    const Material* GetMaterial(const Zone& zone, const std::string& name)
    {
        const auto* info = zone.m_pools.GetAsset(ASSET_TYPE_MATERIAL, name);
        REQUIRE(info);
        return static_cast<const Material*>(info->m_ptr);
    }

    std::uint32_t Be32(const std::uint8_t* bytes)
    {
        return static_cast<std::uint32_t>(bytes[0]) << 24u | static_cast<std::uint32_t>(bytes[1]) << 16u | static_cast<std::uint32_t>(bytes[2]) << 8u
               | bytes[3];
    }

    class TestContext
    {
    public:
        TestContext()
            : m_zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX),
              m_creators(m_zone),
              m_context(m_zone, &m_creators, &m_ignored)
        {
            m_creators.AddAssetCreator(material::CreateLoaderIW5Xenon(m_zone.Memory(), m_search_path));
        }

        const Material* Load(const std::string& name)
        {
            REQUIRE(m_context.LoadDependency<AssetMaterial>(name));
            return GetMaterial(m_zone, name);
        }

        Zone m_zone;
        MockSearchPath m_search_path;
        AssetCreatorCollection m_creators;
        IgnoredAssetLookup m_ignored;
        AssetCreationContext m_context;
    };
} // namespace

TEST_CASE("LoaderMaterialIW5Xenon: Loads a material written with the IW5 material JSON fields only", "[iw5xenon][material][loading]")
{
    TestContext test;
    test.m_search_path.AddFileData("materials/$levelbriefing.json", MATERIAL_FILE);

    const auto* material = test.Load("$levelbriefing");

    // Root: game flags 0x12, sort key, atlas, the unlit technique's state bits entry, state flags, camera region none (5
    // on the Xbox 360, after its light-mapped opaque region) and material type 0.
    CHECK(material->gameFlags == 0x12u);
    CHECK(material->sortKey == 54u);
    CHECK(material->textureAtlasRowCount == 1u);
    CHECK(material->textureAtlasColumnCount == 1u);
    CHECK(material->stateBitsEntry[4] == 0u);
    CHECK(material->stateBitsEntry[5] == 0xFFu);
    CHECK(material->stateFlags == 1u);
    CHECK(material->cameraRegion == 5u);
    CHECK(material->materialType == 0u);
    CHECK(material->techniqueSet == nullptr);

    // Texture: name hash and first and last letter of "colorMap", sampler linear, no mip maps, clamped.
    REQUIRE(material->textureCount == 1u);
    CHECK(material->textures[0].nameHash == IW5::Common::R_HashString("colorMap"));
    CHECK(material->textures[0].nameStart == 'c');
    CHECK(material->textures[0].nameEnd == 'p');
    CHECK(material->textures[0].samplerState == 0xE2u);
    CHECK(material->textures[0].semantic == 2u);

    // Constant: name hash, name and the four values.
    REQUIRE(material->constantCount == 1u);
    const auto& constant = material->constants[0];
    CHECK(constant.nameHash == IW5::Common::R_HashString("colorTint"));
    CHECK(std::string(constant.name) == "colorTint");
    CHECK(std::bit_cast<std::uint32_t>(constant.literal[1]) == 0x3F000000u);

    // State bits: blending off, culling back faces, colour and alpha written; depth test off, stencil off.
    REQUIRE(material->stateBitsCount == 1u);
    CHECK(material->states[0].loadBits[0] == 0x18128812u);
    CHECK(material->states[0].loadBits[1] == 0x00000002u);
    CHECK(material->subMaterialCount == 0u);
}

TEST_CASE("LoaderMaterialIW5Xenon: Keeps the stored values the IW5 material JSON fields do not hold", "[iw5xenon][material][loading]")
{
    TestContext test;
    auto file = WithFields(MATERIAL_FILE, R"("materialType": 8, "subMaterials": ["layer"])");
    // The disabled stencil sides keep "always" as their function; the camera region is given by number.
    const auto inactive = R"("inactiveStencilFront": {"pass": "keep", "fail": "keep", "zfail": "keep", "func": "always"},)"
                          R"("inactiveStencilBack": {"pass": "keep", "fail": "keep", "zfail": "keep", "func": "always"},)";
    file.insert(file.find(R"("srcBlendRgb")"), inactive);
    file.replace(file.find(R"("none")"), 6u, "4");
    test.m_search_path.AddFileData("materials/m.json", file);
    test.m_search_path.AddFileData("materials/raw.json", WithFields(MATERIAL_FILE, R"("drawSurf": 1, "infoPadding": 2)"));

    const auto* material = test.Load("m");
    CHECK(material->states[0].loadBits[1] == 0xE00E0002u);
    CHECK(material->cameraRegion == 4u);
    CHECK(material->materialType == 8u);
    REQUIRE(material->subMaterialCount == 1u);
    CHECK(std::string(material->subMaterialNames[0]) == "layer");

    const auto* raw = test.Load("raw");
    CHECK(raw->drawSurf == 1u);
    CHECK(raw->infoPadding == 2u);
}

TEST_CASE("LoaderMaterialIW5Xenon: Fails on a state bits value the IW5 material JSON does not name", "[iw5xenon][material][loading]")
{
    TestContext test;
    auto file = MATERIAL_FILE;
    file.replace(file.find(R"("cullFace": "back")"), 18u, R"("cullFace": "sideways")");
    test.m_search_path.AddFileData("materials/m.json", file);

    CHECK_FALSE(test.m_context.LoadDependency<AssetMaterial>("m"));
}

TEST_CASE("LoaderMaterialIW5Xenon: A material takes the tables of the material its file names", "[iw5xenon][material][loading]")
{
    TestContext test;
    test.m_search_path.AddFileData("materials/$victory.json", MATERIAL_FILE);
    test.m_search_path.AddFileData("materials/$defeat.json", WithFields(MATERIAL_FILE, R"("constantsOf": "$victory", "stateBitsOf": "$victory")"));
    // Identical materials of map zones keep their own tables.
    test.m_search_path.AddFileData("materials/wall_trim.json", MATERIAL_FILE);

    const auto* defeat = test.Load("$defeat");
    const auto* trim = test.Load("wall_trim");
    const auto* victory = GetMaterial(test.m_zone, "$victory");
    REQUIRE(victory->constants);
    REQUIRE(victory->states);
    CHECK(defeat->constants == victory->constants);
    CHECK(defeat->states == victory->states);
    CHECK(defeat->textures != victory->textures);
    CHECK(std::string(defeat->name) == "$defeat");

    CHECK(trim->constants != victory->constants);
    CHECK(trim->states != victory->states);
}

TEST_CASE("LoaderMaterialIW5Xenon: Creates a water texture from its wave data", "[iw5xenon][material][loading]")
{
    TestContext test;
    auto file = MATERIAL_FILE;
    // One water texture of 1 x 1 wave values: H0 (1, 2), wTerm 3.
    const auto water = R"({"name": "normalMap", "semantic": "waterMap", "image": "",
                  "samplerState": {"filter": "linear", "mipMap": "linear", "clampU": false, "clampV": false, "clampW": false},
                  "water": {"floatTime": 0.0, "m": 1, "n": 1, "h0": "AACAPwAAAEA=", "wTerm": "AABAQA==", "lx": 37.0,
                            "lz": 37.0, "gravity": 800.0, "windvel": 76.0, "winddir": [1.0, 0.0], "amplitude": 0.06,
                            "codeConstant": [0.0, 0.0, 5.0, 0.0]}})";
    file.replace(file.find(R"({"name": "colorMap")"), file.find(R"(}}])") + 2u - file.find(R"({"name": "colorMap")"), water);
    test.m_search_path.AddFileData("materials/wc/water.json", file);

    const auto* material = test.Load("wc/water");
    REQUIRE(material->textureCount == 1u);
    CHECK(material->textures[0].semantic == 11u);
    const auto* waterDef = material->textures[0].u.water;
    REQUIRE(waterDef);
    CHECK(waterDef->M == 1u);
    CHECK(waterDef->N == 1u);
    // H0 as separate real and imaginary arrays, then wTerm, as big-endian floats.
    REQUIRE(waterDef->H0X);
    REQUIRE(waterDef->H0Y);
    REQUIRE(waterDef->wTerm);
    CHECK(Be32(waterDef->H0X) == 0x3F800000u);
    CHECK(Be32(waterDef->H0Y) == 0x40000000u);
    CHECK(Be32(waterDef->wTerm) == 0x40400000u);
    CHECK(std::bit_cast<std::uint32_t>(waterDef->Lx) == 0x42140000u);
    CHECK(std::bit_cast<std::uint32_t>(waterDef->gravity) == 0x44480000u);
}

TEST_CASE("LoaderMaterialIW5Xenon: Fails on a water texture without its wave data", "[iw5xenon][material][loading]")
{
    TestContext test;
    auto file = MATERIAL_FILE;
    file.replace(file.find(R"("semantic": "colorMap")"), 22u, R"("semantic": "waterMap")");
    test.m_search_path.AddFileData("materials/m.json", file);

    CHECK_FALSE(test.m_context.LoadDependency<AssetMaterial>("m"));
}

TEST_CASE("LoaderMaterialIW5Xenon: A water texture takes the water of the material its file names", "[iw5xenon][material][loading]")
{
    TestContext test;
    auto file = MATERIAL_FILE;
    const auto water = R"({"name": "normalMap", "semantic": "waterMap", "image": "",
                  "samplerState": {"filter": "linear", "mipMap": "linear", "clampU": false, "clampV": false, "clampW": false},
                  "water": {"floatTime": 0.0, "m": 1, "n": 1, "h0": "AACAPwAAAEA=", "wTerm": "AABAQA==", "lx": 37.0,
                            "lz": 37.0, "gravity": 800.0, "windvel": 76.0, "winddir": [1.0, 0.0], "amplitude": 0.06,
                            "codeConstant": [0.0, 0.0, 5.0, 0.0]}})";
    file.replace(file.find(R"({"name": "colorMap")"), file.find(R"(}}])") + 2u - file.find(R"({"name": "colorMap")"), water);
    test.m_search_path.AddFileData("materials/wc/water.json", file);
    auto sharer = file;
    sharer.insert(sharer.find(R"("water": {)"), R"("waterOf": "wc/water", )");
    test.m_search_path.AddFileData("materials/wc/water2.json", sharer);
    // Identical water of a material that names no other keeps its own record.
    test.m_search_path.AddFileData("materials/wc/water3.json", file);

    const auto* second = test.Load("wc/water2");
    const auto* first = GetMaterial(test.m_zone, "wc/water");
    const auto* third = test.Load("wc/water3");
    REQUIRE(first->textures[0].u.water);
    CHECK(second->textures[0].u.water == first->textures[0].u.water);
    CHECK(third->textures[0].u.water != first->textures[0].u.water);
}

TEST_CASE("LoaderMaterialIW5Xenon: Creates the water image a water texture names without a file", "[iw5xenon][material][loading]")
{
    TestContext test;
    auto file = MATERIAL_FILE;
    const auto water = R"({"name": "normalMap", "semantic": "waterMap", "image": "custom_water_setup",
                  "samplerState": {"filter": "linear", "mipMap": "linear", "clampU": false, "clampV": false, "clampW": false},
                  "water": {"floatTime": 0.0, "m": 1, "n": 1, "h0": "AACAPwAAAEA=", "wTerm": "AABAQA==", "lx": 37.0,
                            "lz": 37.0, "gravity": 800.0, "windvel": 76.0, "winddir": [1.0, 0.0], "amplitude": 0.06,
                            "codeConstant": [0.0, 0.0, 5.0, 0.0]}})";
    file.replace(file.find(R"({"name": "colorMap")"), file.find(R"(}}])") + 2u - file.find(R"({"name": "colorMap")"), water);
    test.m_search_path.AddFileData("materials/wc/water.json", file);

    const auto* material = test.Load("wc/water");
    const auto* waterDef = material->textures[0].u.water;
    REQUIRE(waterDef);
    REQUIRE(waterDef->image);
    const auto* info = test.m_zone.m_pools.GetAsset(ASSET_TYPE_IMAGE, "custom_water_setup");
    REQUIRE(info);
    const auto& image = *static_cast<const Image*>(info->m_ptr);
    CHECK(&image == waterDef->image);

    // The record the game's linker writes for the water image of every stock water material.
    const std::string expected = "03000000010000000000000000000000000000000000ffff0000ffff02008080020000003fe00700001400008001000000"
                                 "1a000028000102030b05000000300000400040000100";
    std::string actual;
    const auto hex = [&actual](const std::uint8_t* bytes, const size_t count)
    {
        for (auto i = 0u; i < count; i++)
            actual += std::format("{:02x}", bytes[i]);
    };
    hex(image.opaque00To38, sizeof(image.opaque00To38));
    hex(&image.selectorBytePlus39, 1u);
    hex(image.opaque3ATo3B, sizeof(image.opaque3ATo3B));
    const std::uint8_t count[]{static_cast<std::uint8_t>(image.byteCountPlus3C >> 24u),
                               static_cast<std::uint8_t>(image.byteCountPlus3C >> 16u),
                               static_cast<std::uint8_t>(image.byteCountPlus3C >> 8u),
                               static_cast<std::uint8_t>(image.byteCountPlus3C)};
    hex(count, 4u);
    hex(image.opaque40To47, 7u);
    CHECK(actual == expected);
    CHECK(image.pixels != nullptr);
}
