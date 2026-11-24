#include "Game/IW5Xenon/Techset/TechniqueCompilerIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Techset/LoaderPixelShaderIW5Xenon.h"
#include "SearchPath/MockSearchPath.h"
#include "Utils/MemoryManager.h"

#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <format>
#include <string>

using namespace IW5Xenon;
using namespace std::string_literals;

namespace
{
    void GivenShaderProgram(MockSearchPath& searchPath, const std::string& fileNameBase, const std::string& cached, const std::string& physical)
    {
        searchPath.AddFileData(std::format("shader_bin/{}.cached.bin", fileNameBase), cached);
        searchPath.AddFileData(std::format("shader_bin/{}.physical.bin", fileNameBase), physical);
    }

    std::string Hex(const std::string& bytes)
    {
        std::string result;
        for (const auto c : bytes)
            result += std::format("{:02x}", static_cast<unsigned char>(c));
        return result;
    }
} // namespace

TEST_CASE("TechniqueCompilerIW5Xenon", "[iw5xenon][techset][compiler]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    MemoryManager memory;
    AssetCreatorCollection creatorCollection(zone);
    IgnoredAssetLookup ignoredAssetLookup;
    AssetCreationContext context(zone, &creatorCollection, &ignoredAssetLookup);
    MockSearchPath searchPath;

    creatorCollection.AddAssetCreator(techset::CreatePixelShaderLoaderIW5Xenon(memory, searchPath));
    const auto compiler = techset::CreateTechniqueCompilerIW5Xenon(memory, searchPath);

    GivenShaderProgram(searchPath, "vs_simple.hlsl", "\x01\x02\x03\x04"s, "\x05\x06\x07\x08\x09\x0a\x0b\x0c"s);
    GivenShaderProgram(searchPath, "vs_simple.hlsl_world", "\x11\x12"s, "\x13\x14\x15\x16"s);
    GivenShaderProgram(searchPath, "ps_simple.hlsl", "\x21\x22\x23\x24"s, "\x25\x26\x27\x28"s);

    std::string declarationBytes(88u, '\0');
    declarationBytes[0] = '\x03';
    declarationBytes[5] = '\x01';
    declarationBytes[6] = '\x02';
    const auto declaration = Hex(declarationBytes);

    SECTION("Compiles a technique with every kind of argument")
    {
        searchPath.AddFileData("techniques/simple.tech",
                               std::format(R"TECHNIQUE(flags 0x0010;
{{
    vertexShader "simple.hlsl";
    vertexShader[8] "simple.hlsl*world";
    pixelShader "simple.hlsl";
    vertexDecl {};
    perPrimArgs 1; perObjArgs 1; stableArgs 3; customSamplerFlags 0x02; precompiledIndex 7;
    opaque65To67 0a0b0c;
        arg type 4 dest 4 codeConst 104 rows 0..4;
        arg type 6 dest 0 codeConst 92 rows 1..3;
        arg type 1 dest 2 literal 1 -0.5 1e-05 0;
        arg type 8 dest 3 literal 1 -0.5 1e-05 0;
        arg type 3 dest 0 value 0xa0ab1041;
}}
)TECHNIQUE",
                                           declaration));

        const auto result = compiler->CreateSubAsset("simple", context);
        REQUIRE(result.HasBeenSuccessful());

        const auto* technique = static_cast<MaterialTechnique*>(result.GetAssetInfo()->m_ptr);
        CHECK(technique->name == "simple"s);
        CHECK(technique->flags == 0x10u);
        REQUIRE(technique->passCount == 1u);

        const auto& pass = technique->passArray[0];
        REQUIRE(pass.vertexShaderMain);
        CHECK(pass.vertexShaderMain->name == "simple.hlsl"s);
        REQUIRE(pass.vertexShaderMain->program.cachedBytes == 4u);
        CHECK(std::memcmp(pass.vertexShaderMain->program.cachedProgram, "\x01\x02\x03\x04", 4u) == 0);
        REQUIRE(pass.vertexShaderMain->program.physicalBytes == 8u);
        CHECK(std::memcmp(pass.vertexShaderMain->program.physicalProgram, "\x05\x06\x07\x08\x09\x0a\x0b\x0c", 8u) == 0);

        for (auto i = 0u; i < std::extent_v<decltype(MaterialPass::vertexShader)>; i++)
        {
            if (i == 8u)
                continue;
            CHECK(pass.vertexShader[i] == nullptr);
        }
        REQUIRE(pass.vertexShader[8]);
        CHECK(pass.vertexShader[8]->name == "simple.hlsl*world"s);
        CHECK(pass.vertexShader[8]->program.cachedBytes == 2u);
        CHECK(pass.vertexShader[8]->program.physicalBytes == 4u);

        REQUIRE(pass.pixelShader);
        CHECK(pass.pixelShader->name == "simple.hlsl"s);
        CHECK(pass.pixelShader->program.cachedBytes == 4u);
        CHECK(zone.m_pools.GetAsset(ASSET_TYPE_PIXELSHADER, "simple.hlsl") != nullptr);
        // Shaders built from the same source share their name, as in the game's zones.
        CHECK(pass.vertexShaderMain->name == pass.pixelShader->name);

        REQUIRE(pass.vertexDecl);
        CHECK(std::memcmp(pass.vertexDecl, declarationBytes.data(), declarationBytes.size()) == 0);

        CHECK(pass.perPrimArgCount == 1u);
        CHECK(pass.perObjArgCount == 1u);
        CHECK(pass.stableArgCount == 3u);
        CHECK(pass.customSamplerFlags == 2u);
        CHECK(pass.precompiledIndex == 7u);
        CHECK(pass.opaque65To67[0] == 0x0Au);
        CHECK(pass.opaque65To67[1] == 0x0Bu);
        CHECK(pass.opaque65To67[2] == 0x0Cu);

        REQUIRE(pass.args);
        CHECK(pass.args[0].type == 4u);
        CHECK(pass.args[0].dest == 4u);
        CHECK(pass.args[0].u.codeConst.index == 104u);
        CHECK(pass.args[0].u.codeConst.firstRow == 0u);
        CHECK(pass.args[0].u.codeConst.rowCount == 4u);

        CHECK(pass.args[1].type == 6u);
        CHECK(pass.args[1].u.codeConst.index == 92u);
        CHECK(pass.args[1].u.codeConst.firstRow == 1u);
        CHECK(pass.args[1].u.codeConst.rowCount == 2u);

        CHECK(pass.args[2].type == 1u);
        CHECK(pass.args[2].dest == 2u);
        REQUIRE(pass.args[2].u.literalConst);
        CHECK((*pass.args[2].u.literalConst)[0] == 1.0f);
        CHECK((*pass.args[2].u.literalConst)[1] == -0.5f);
        CHECK((*pass.args[2].u.literalConst)[2] == 1e-05f);
        CHECK((*pass.args[2].u.literalConst)[3] == 0.0f);

        // Equal literals share one vector.
        CHECK(pass.args[3].u.literalConst == pass.args[2].u.literalConst);

        CHECK(pass.args[4].type == 3u);
        CHECK(pass.args[4].u.nameHash == 0xA0AB1041u);
    }

    SECTION("Passes of different techniques share vertex shaders and declarations")
    {
        const auto technique = std::format(R"TECHNIQUE(
{{
    vertexShader "simple.hlsl";
    pixelShader "simple.hlsl";
    vertexDecl {};
    perPrimArgs 0; perObjArgs 0; stableArgs 0; customSamplerFlags 0x00; precompiledIndex 0;
}}
)TECHNIQUE",
                                           declaration);
        searchPath.AddFileData("techniques/first.tech", technique);
        searchPath.AddFileData("techniques/second.tech", technique);

        const auto first = compiler->CreateSubAsset("first", context);
        const auto second = compiler->CreateSubAsset("second", context);
        REQUIRE(first.HasBeenSuccessful());
        REQUIRE(second.HasBeenSuccessful());

        const auto& firstPass = static_cast<MaterialTechnique*>(first.GetAssetInfo()->m_ptr)->passArray[0];
        const auto& secondPass = static_cast<MaterialTechnique*>(second.GetAssetInfo()->m_ptr)->passArray[0];
        CHECK(firstPass.vertexShaderMain == secondPass.vertexShaderMain);
        CHECK(firstPass.vertexDecl == secondPass.vertexDecl);
        CHECK(firstPass.pixelShader == secondPass.pixelShader);
        CHECK(firstPass.args == nullptr);
        CHECK(static_cast<MaterialTechnique*>(first.GetAssetInfo()->m_ptr)->flags == 0u);
    }

    SECTION("A pixel shader loaded after a vertex shader of the same name shares its name")
    {
        searchPath.AddFileData("techniques/vertex_only.tech", R"TECHNIQUE(
{
    vertexShader "simple.hlsl";
    perPrimArgs 0; perObjArgs 0; stableArgs 0; customSamplerFlags 0x00; precompiledIndex 0;
}
)TECHNIQUE");
        searchPath.AddFileData("techniques/pixel_only.tech", R"TECHNIQUE(
{
    pixelShader "simple.hlsl";
    perPrimArgs 0; perObjArgs 0; stableArgs 0; customSamplerFlags 0x00; precompiledIndex 0;
}
)TECHNIQUE");

        const auto vertexOnly = compiler->CreateSubAsset("vertex_only", context);
        const auto pixelOnly = compiler->CreateSubAsset("pixel_only", context);
        REQUIRE(vertexOnly.HasBeenSuccessful());
        REQUIRE(pixelOnly.HasBeenSuccessful());

        const auto* vertexShader = static_cast<MaterialTechnique*>(vertexOnly.GetAssetInfo()->m_ptr)->passArray[0].vertexShaderMain;
        const auto* pixelShader = static_cast<MaterialTechnique*>(pixelOnly.GetAssetInfo()->m_ptr)->passArray[0].pixelShader;
        REQUIRE(vertexShader);
        REQUIRE(pixelShader);
        CHECK(pixelShader->name == vertexShader->name);
    }

    SECTION("Compiles a technique with several passes")
    {
        searchPath.AddFileData("techniques/multipass.tech", R"TECHNIQUE(
{
    vertexShader "simple.hlsl";
    perPrimArgs 0; perObjArgs 0; stableArgs 0; customSamplerFlags 0x00; precompiledIndex 1;
}
{
    vertexShader "simple.hlsl*world";
    perPrimArgs 0; perObjArgs 0; stableArgs 0; customSamplerFlags 0x00; precompiledIndex 2;
}
)TECHNIQUE");

        const auto result = compiler->CreateSubAsset("multipass", context);
        REQUIRE(result.HasBeenSuccessful());

        const auto* technique = static_cast<MaterialTechnique*>(result.GetAssetInfo()->m_ptr);
        REQUIRE(technique->passCount == 2u);
        CHECK(technique->passArray[0].precompiledIndex == 1u);
        CHECK(technique->passArray[1].precompiledIndex == 2u);
        CHECK(technique->passArray[1].vertexShaderMain->name == "simple.hlsl*world"s);
        CHECK(technique->passArray[0].pixelShader == nullptr);
    }

    SECTION("Takes no action when there is no technique file")
    {
        const auto result = compiler->CreateSubAsset("missing", context);
        CHECK(!result.HasBeenSuccessful());
        CHECK(!result.HasFailed());
    }

    SECTION("Fails when the argument counts do not match the arguments")
    {
        searchPath.AddFileData("techniques/bad_count.tech", R"TECHNIQUE(
{
    perPrimArgs 0; perObjArgs 0; stableArgs 2; customSamplerFlags 0x00; precompiledIndex 0;
        arg type 3 dest 0 value 0x1;
}
)TECHNIQUE");

        CHECK(compiler->CreateSubAsset("bad_count", context).HasFailed());
    }

    SECTION("Fails when a value does not fit its argument type")
    {
        searchPath.AddFileData("techniques/bad_type.tech", R"TECHNIQUE(
{
    perPrimArgs 0; perObjArgs 0; stableArgs 1; customSamplerFlags 0x00; precompiledIndex 0;
        arg type 3 dest 0 literal 1 2 3 4;
}
)TECHNIQUE");

        CHECK(compiler->CreateSubAsset("bad_type", context).HasFailed());
    }

    SECTION("Fails when a shader is missing")
    {
        searchPath.AddFileData("techniques/missing_shader.tech", R"TECHNIQUE(
{
    vertexShader "missing.hlsl";
    perPrimArgs 0; perObjArgs 0; stableArgs 0; customSamplerFlags 0x00; precompiledIndex 0;
}
)TECHNIQUE");

        CHECK(compiler->CreateSubAsset("missing_shader", context).HasFailed());
    }

    SECTION("Fails for a malformed vertex declaration")
    {
        searchPath.AddFileData("techniques/bad_decl.tech", R"TECHNIQUE(
{
    vertexDecl 0300;
    perPrimArgs 0; perObjArgs 0; stableArgs 0; customSamplerFlags 0x00; precompiledIndex 0;
}
)TECHNIQUE");

        CHECK(compiler->CreateSubAsset("bad_decl", context).HasFailed());
    }
}
