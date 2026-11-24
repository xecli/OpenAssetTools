#include "Game/IW5Xenon/Material/MaterialJsonDumperIW5Xenon.h"

#include "Game/IW5/CommonIW5.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <format>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace
{
    void PutBe32(std::uint8_t* out, const std::uint32_t value)
    {
        for (auto i = 0u; i < 4u; i++)
            out[i] = static_cast<std::uint8_t>(value >> (24u - 8u * i));
    }

    Material* GivenMaterial(Zone& zone, const char* name, MaterialConstantDef* constants, MaterialStateBits* states)
    {
        auto* material = zone.Memory().Alloc<Material>();
        material->name = name;
        material->constantCount = 1u;
        material->constants = constants;
        material->stateBitsCount = 1u;
        material->states = states;
        zone.m_pools.AddAsset(ASSET_TYPE_MATERIAL, name, material, {}, {}, {});
        return material;
    }

    // A pixel shader whose cached part holds a constant table with the sampler "colorMapSampler".
    void GivenPixelShader(Zone& zone)
    {
        constexpr size_t TABLE = 4u;
        constexpr size_t TABLE_SIZE = 0x60u;
        auto* bytes = zone.Memory().Alloc<std::uint8_t>(TABLE + TABLE_SIZE);
        std::fill_n(bytes, TABLE + TABLE_SIZE, static_cast<std::uint8_t>(0u));
        PutBe32(bytes, TABLE_SIZE);
        auto* table = bytes + TABLE;
        PutBe32(table, 0x1Cu);
        PutBe32(table + 8u, 0xFFFF0300u);
        PutBe32(table + 12u, 1u);
        PutBe32(table + 16u, 0x1Cu);
        PutBe32(table + 0x1Cu, 0x30u); // name
        table[0x1Cu + 5u] = 3u;        // sampler register set
        table[0x1Cu + 9u] = 1u;        // one register
        PutBe32(table + 0x1Cu + 12u, 0x40u);
        std::ranges::copy(std::string("colorMapSampler"), table + 0x30u);

        auto* shader = zone.Memory().Alloc<PixelShader>();
        shader->name = "trivial.hlsl";
        shader->program.cachedProgram = bytes;
        shader->program.cachedBytes = static_cast<std::uint16_t>(TABLE + TABLE_SIZE);
        zone.m_pools.AddAsset(ASSET_TYPE_PIXELSHADER, shader->name, shader, {}, {}, {});
    }

    nlohmann::json DumpedMaterial(const MockOutputPath& output, const std::string& name)
    {
        const auto* file = output.GetMockedFile(std::format("materials/{}.json", name));
        REQUIRE(file);
        return nlohmann::json::parse(file->AsString());
    }
} // namespace

TEST_CASE("MaterialJsonDumperIW5Xenon: Writes the IW5 material JSON", "[iw5xenon][material][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();
    GivenPixelShader(zone);

    auto* image = zone.Memory().Alloc<Image>();
    image->name = "~white";
    zone.m_pools.AddAsset(ASSET_TYPE_IMAGE, image->name, image, {}, {}, {});

    auto* textures = zone.Memory().Alloc<MaterialTextureDef>(2u);
    textures[0].nameHash = IW5::Common::R_HashString("colorMap");
    textures[0].nameStart = 'c';
    textures[0].nameEnd = 'p';
    textures[0].samplerState = 0xE2u;
    textures[0].semantic = 2u;
    textures[0].u.image = image;
    textures[1].nameHash = 0x12345678u;
    textures[1].nameStart = 'a';
    textures[1].nameEnd = 'z';
    textures[1].samplerState = 0x13u;
    textures[1].semantic = 5u;
    textures[1].u.image = image;

    auto* constants = zone.Memory().Alloc<MaterialConstantDef>();
    constants->nameHash = IW5::Common::R_HashString("colorTint");
    std::ranges::copy(std::string("colorTint"), constants->name);
    constants->literal[0] = 1.0f;

    auto* states = zone.Memory().Alloc<MaterialStateBits>();
    states->loadBits[0] = 0x18128812u;
    states->loadBits[1] = 0xE00E0002u;

    auto* material = GivenMaterial(zone, "$levelbriefing", constants, states);
    material->textureCount = 2u;
    material->textures = textures;
    material->sortKey = 54u;
    material->cameraRegion = 5u;
    material->materialType = 8u;

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);
    material::JsonDumperIW5Xenon dumper;
    dumper.Dump(context);

    const auto j = DumpedMaterial(mockOutput, "$levelbriefing");
    CHECK(j["_game"] == "iw5xenon");
    CHECK(j["sortKey"] == 54);
    CHECK(j["cameraRegion"] == "none");
    CHECK(j["materialType"] == 8);
    CHECK(j["stateBitsEntry"].size() == 37u);

    // The sampler named by a shader of the zone is written by name, the other one by hash.
    CHECK(j["textures"][0]["name"] == "colorMap");
    CHECK(j["textures"][0]["semantic"] == "colorMap");
    CHECK(j["textures"][0]["samplerState"]
          == nlohmann::json{
              {"filter", "linear"  },
              {"mipMap", "disabled"},
              {"clampU", true      },
              {"clampV", true      },
              {"clampW", true      }
    });
    CHECK(j["textures"][0]["image"] == "~white");
    CHECK(j["textures"][1]["nameHash"] == 0x12345678u);
    CHECK(j["textures"][1]["nameStart"] == "a");
    CHECK(j["textures"][1]["nameEnd"] == "z");
    CHECK(j["textures"][1]["samplerState"]["filter"] == "aniso2x");
    CHECK(j["textures"][1]["samplerState"]["mipMap"] == "linear");
    CHECK(j["textures"][1]["semantic"] == "normalMap");

    CHECK(j["constants"][0]["name"] == "colorTint");
    CHECK(j["constants"][0]["literal"][0] == 1.0);

    // State bits decoded; the stencil functions of the disabled sides are kept next to them.
    const auto& stateBits = j["stateBits"][0];
    CHECK(stateBits["srcBlendRgb"] == "one");
    CHECK(stateBits["dstBlendRgb"] == "zero");
    CHECK(stateBits["alphaTest"] == "disabled");
    CHECK(stateBits["cullFace"] == "back");
    CHECK(stateBits["colorWriteRgb"] == true);
    CHECK(stateBits["depthTest"] == "disabled");
    CHECK(stateBits["depthWrite"] == false);
    CHECK_FALSE(stateBits.contains("stencilFront"));
    CHECK(stateBits["inactiveStencilFront"]["func"] == "always");
    CHECK(stateBits["inactiveStencilBack"]["func"] == "always");
    CHECK_FALSE(stateBits.contains("loadBits"));
}

TEST_CASE("MaterialJsonDumperIW5Xenon: Keeps state bits the IW5 fields cannot hold as load bits", "[iw5xenon][material][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    auto* states = zone.Memory().Alloc<MaterialStateBits>();
    // Unused bit 29 of the first word set.
    states->loadBits[0] = 0x38128812u;
    GivenMaterial(zone, "m", zone.Memory().Alloc<MaterialConstantDef>(), states);

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);
    material::JsonDumperIW5Xenon dumper;
    dumper.Dump(context);

    const auto j = DumpedMaterial(mockOutput, "m");
    CHECK(j["stateBits"][0]["loadBits"] == nlohmann::json::array({0x38128812u, 0u}));
}

TEST_CASE("MaterialJsonDumperIW5Xenon: Names the material whose tables a material shares", "[iw5xenon][material][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

    auto* constants = zone.Memory().Alloc<MaterialConstantDef>();
    auto* states = zone.Memory().Alloc<MaterialStateBits>();
    GivenMaterial(zone, "$victory", constants, states);
    GivenMaterial(zone, "$defeat", constants, zone.Memory().Alloc<MaterialStateBits>());

    material::JsonDumperIW5Xenon dumper;
    dumper.Dump(context);

    // The material written before names nothing; the other one names it for its constant table only.
    const auto victory = DumpedMaterial(mockOutput, "$victory");
    const auto defeat = DumpedMaterial(mockOutput, "$defeat");
    CHECK(victory.contains("constantsOf") != defeat.contains("constantsOf"));
    const auto& sharer = victory.contains("constantsOf") ? victory : defeat;
    CHECK(sharer["constantsOf"] == (victory.contains("constantsOf") ? "$defeat" : "$victory"));
    CHECK_FALSE(victory.contains("stateBitsOf"));
    CHECK_FALSE(defeat.contains("stateBitsOf"));
    CHECK_FALSE(victory.contains("texturesOf"));
    CHECK_FALSE(defeat.contains("texturesOf"));
}

TEST_CASE("MaterialJsonDumperIW5Xenon: Names the material whose water record a water texture shares", "[iw5xenon][material][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    auto* water = zone.Memory().Alloc<Water>();
    const auto givenWaterMaterial = [&](const char* name)
    {
        auto* material = GivenMaterial(zone, name, zone.Memory().Alloc<MaterialConstantDef>(), zone.Memory().Alloc<MaterialStateBits>());
        material->textureCount = 1u;
        material->textures = zone.Memory().Alloc<MaterialTextureDef>();
        material->textures[0].semantic = 11u;
        material->textures[0].u.water = water;
    };
    givenWaterMaterial("wc/sewer_water");
    givenWaterMaterial("wc/river_water");

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);
    material::JsonDumperIW5Xenon dumper;
    dumper.Dump(context);

    const auto sewer = DumpedMaterial(mockOutput, "wc/sewer_water");
    const auto river = DumpedMaterial(mockOutput, "wc/river_water");
    REQUIRE(sewer["textures"][0].contains("water"));
    REQUIRE(river["textures"][0].contains("water"));
    CHECK(sewer["textures"][0].contains("waterOf") != river["textures"][0].contains("waterOf"));
}
