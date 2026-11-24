#include "Game/IW5Xenon/Techset/TechsetCompilerIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Techset/TechsetNamesZoneStateIW5Xenon.h"
#include "SearchPath/MockSearchPath.h"
#include "Utils/TestMemoryManager.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <string>

using namespace IW5Xenon;
using namespace std::string_literals;

namespace
{
    MaterialTechnique* GivenTechnique(const std::string& name, AssetCreationContext& context, MemoryManager& memory)
    {
        // Techniques take their name from the zone's name table, as the technique compiler does.
        auto* technique = memory.Alloc<MaterialTechnique>();
        technique->name = context.GetZoneAssetCreationState<techset::TechsetNamesZoneStateIW5Xenon>().GetName(name);

        context.AddSubAsset<SubAssetTechnique>(name, technique);

        return technique;
    }

    size_t CountTechniques(const TechniqueSet& techset)
    {
        size_t count = 0u;
        for (const auto* technique : techset.techniques)
        {
            if (technique)
                count++;
        }
        return count;
    }
} // namespace

TEST_CASE("TechsetCompilerIW5Xenon", "[iw5xenon][techset][compiler]")
{
    Zone zone("test", 0, GameId::IW5XENON, GamePlatform::XBOX);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignoredAssets;
    AssetCreationContext context(zone, &creators, &ignoredAssets);
    MockSearchPath searchPath;
    TestMemoryManager memory;
    const auto sut = techset::CreateTechsetCompilerIW5Xenon(memory, searchPath);

    SECTION("Sets the world vertex format from the name")
    {
        const auto [techsetName, expectedWorldVertFormat] = GENERATE(Catch::Generators::table<const char*, unsigned>({
            {"2d",                                      0u },
            {"default",                                 0u },
            {"mc_l_sm_r0c0n0s0",                        0u },
            {"l_sm_r0c0n0s0",                           0u },
            {"l_sm_r0c0n0s0_b1c1",                      1u },
            {"l_sm_b0c0n0s0_b1c1n1",                    2u },
            {"l_sm_r0c0n0s0_b1c1n1s1_b2c2",             4u },
            {"l_sm_r0c0d0n0s0_b1c1n1s1_b2c2n2",         5u },
            {"l_sm_r0c0n0s0_b1c1_m2c2_m3c3",            6u },
            {"l_sm_r0c0n0s0_m1c1_m2c2_m3c3_m4c4",       9u },
            {"l_sm_r0c0n0s0_b1c1n1s1_m2c2_m3c3_m4c4",   10u},
            {"wc_l_sm_r0c0n0s0_b1c1n1s1_b2c2n2s2_m3c3", 8u },
            {"lit_sm_r0c0x0_b1c1",                      1u },
        }));

        CAPTURE(techsetName);
        searchPath.AddFileData(std::format("techsets/{}.techset", techsetName), "");

        const auto result = sut->CreateAsset(techsetName, context);
        REQUIRE(result.HasBeenSuccessful());

        const auto* techset = static_cast<TechniqueSet*>(result.GetAssetInfo()->m_ptr);
        CHECK(techset->worldVertFormat == expectedWorldVertFormat);
    }

    SECTION("Can parse a techset as dumped")
    {
        searchPath.AddFileData("techsets/2d.techset", R"TECHSET(// worldVertFormat 0
"unlit":
    trivial_vertcol_simple2d;

"thermal":
    trivial_vertcol_simple2d_thermal;

)TECHSET");

        auto* unlit = GivenTechnique("trivial_vertcol_simple2d", context, memory);
        auto* thermal = GivenTechnique("trivial_vertcol_simple2d_thermal", context, memory);

        const auto result = sut->CreateAsset("2d", context);
        REQUIRE(result.HasBeenSuccessful());

        const auto* techset = static_cast<TechniqueSet*>(result.GetAssetInfo()->m_ptr);
        CHECK(techset->name == "2d"s);
        CHECK(techset->remappedTechniqueSet == nullptr);
        CHECK(CountTechniques(*techset) == 2u);
        CHECK(techset->techniques[4] == unlit);
        CHECK(techset->techniques[35] == thermal);
    }

    SECTION("Can use the same technique for several types")
    {
        searchPath.AddFileData("techsets/shared.techset", R"TECHSET(
"depth prepass":
"build shadowmap depth":
  example_zprepass;

"lit":
"lit sun":
"debug bumpmap":
  example_lit;
)TECHSET");

        auto* zprepass = GivenTechnique("example_zprepass", context, memory);
        auto* lit = GivenTechnique("example_lit", context, memory);

        const auto result = sut->CreateAsset("shared", context);
        REQUIRE(result.HasBeenSuccessful());

        const auto* techset = static_cast<TechniqueSet*>(result.GetAssetInfo()->m_ptr);
        CHECK(CountTechniques(*techset) == 5u);
        CHECK(techset->techniques[0] == zprepass);
        CHECK(techset->techniques[2] == zprepass);
        CHECK(techset->techniques[9] == lit);
        CHECK(techset->techniques[11] == lit);
        CHECK(techset->techniques[36] == lit);
    }

    SECTION("Shares the name of a technique with the same name")
    {
        searchPath.AddFileData("techsets/shadowoverlay.techset", R"TECHSET(
"emissive":
    shadowoverlay;
)TECHSET");

        auto* technique = GivenTechnique("shadowoverlay", context, memory);

        const auto result = sut->CreateAsset("shadowoverlay", context);
        REQUIRE(result.HasBeenSuccessful());

        const auto* techset = static_cast<TechniqueSet*>(result.GetAssetInfo()->m_ptr);
        CHECK(techset->name == technique->name);
    }

    SECTION("Rejects technique types the Xbox 360 build does not have")
    {
        searchPath.AddFileData("techsets/instanced.techset", R"TECHSET(
"lit instanced":
  example_lit;
)TECHSET");

        GivenTechnique("example_lit", context, memory);

        CHECK(sut->CreateAsset("instanced", context).HasFailed());
    }

    SECTION("Takes no action when there is no techset file")
    {
        const auto result = sut->CreateAsset("missing", context);
        CHECK(!result.HasBeenSuccessful());
        CHECK(!result.HasFailed());
    }
}
