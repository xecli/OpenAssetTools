#include "Game/IW5Xenon/Techset/TechsetDumperIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"
#include "Utils/MemoryManager.h"

#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <format>
#include <string>

using namespace IW5Xenon;
using namespace std::literals;

namespace
{
    ShaderLoadDef GivenProgram(MemoryManager& memory, const std::string& cached, const std::string& physical)
    {
        ShaderLoadDef program{};
        program.cachedProgram = memory.Alloc<std::uint8_t>(cached.size());
        std::memcpy(program.cachedProgram, cached.data(), cached.size());
        program.cachedBytes = static_cast<std::uint16_t>(cached.size());
        program.physicalProgram = memory.Alloc<std::uint8_t>(physical.size());
        std::memcpy(program.physicalProgram, physical.data(), physical.size());
        program.physicalBytes = static_cast<std::uint16_t>(physical.size());
        return program;
    }

    TechniqueSet* GivenTechset(Zone& zone, MemoryManager& memory)
    {
        auto* vertexShader = memory.Alloc<VertexShader>();
        vertexShader->name = "simple.hlsl";
        vertexShader->program = GivenProgram(memory, "\x01\x02"s, "\x03\x04\x05\x06"s);

        auto* worldShader = memory.Alloc<VertexShader>();
        worldShader->name = "simple.hlsl*world";
        worldShader->program = GivenProgram(memory, "\x07"s, "\x08"s);

        auto* pixelShader = memory.Alloc<PixelShader>();
        pixelShader->name = "simple.hlsl";
        pixelShader->program = GivenProgram(memory, "\x11\x12"s, "\x13\x14"s);
        zone.m_pools.AddAsset(std::make_unique<XAssetInfo<PixelShader>>(ASSET_TYPE_PIXELSHADER, pixelShader->name, pixelShader));

        auto* nullShader = memory.Alloc<PixelShader>();
        nullShader->name = "null.hlsl";
        zone.m_pools.AddAsset(std::make_unique<XAssetInfo<PixelShader>>(ASSET_TYPE_PIXELSHADER, nullShader->name, nullShader));

        auto* declaration = memory.Alloc<VertexDeclaration>();
        declaration->streamCount = 0x03u;
        declaration->runtimeDeclarations[57] = 0xFFu;

        auto* literal = memory.Alloc<float>(4u);
        literal[0] = 1.0f;
        literal[1] = -0.5f;
        literal[2] = 1e-05f;
        literal[3] = 0.0f;

        auto* args = memory.Alloc<ShaderArgument>(3u);
        args[0].type = 4u;
        args[0].dest = 4u;
        args[0].u.codeConst = {.index = 104u, .firstRow = 0u, .rowCount = 4u};
        args[1].type = 1u;
        args[1].dest = 2u;
        args[1].u.literalConst = reinterpret_cast<const float (*)[4]>(literal);
        args[2].type = 3u;
        args[2].dest = 0u;
        args[2].u.nameHash = 0xA0AB1041u;

        auto* technique = memory.Alloc<MaterialTechnique>();
        technique->name = "simple_unlit";
        technique->flags = 0x10u;
        technique->passCount = 1u;
        technique->passArray = memory.Alloc<MaterialPass>(1u);
        auto& pass = technique->passArray[0];
        pass.vertexDecl = declaration;
        pass.vertexShaderMain = vertexShader;
        pass.vertexShader[8] = worldShader;
        pass.pixelShader = pixelShader;
        pass.perPrimArgCount = 1u;
        pass.perObjArgCount = 1u;
        pass.stableArgCount = 1u;
        pass.customSamplerFlags = 2u;
        pass.precompiledIndex = 7u;
        pass.opaque65To67[2] = 0x0Cu;
        pass.args = args;

        auto* techset = memory.Alloc<TechniqueSet>();
        techset->name = "simple";
        techset->techniques[4] = technique;
        techset->techniques[35] = technique;
        zone.m_pools.AddAsset(std::make_unique<XAssetInfo<TechniqueSet>>(ASSET_TYPE_TECHNIQUE_SET, techset->name, techset));

        return techset;
    }
} // namespace

TEST_CASE("TechsetDumperIW5Xenon", "[iw5xenon][techset][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    MemoryManager memory;
    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

    GivenTechset(zone, memory);

    SECTION("Dumps the techset in the IW5 techset format")
    {
        techset::DumperIW5Xenon dumper;
        dumper.Dump(context);

        const auto* file = mockOutput.GetMockedFile("techsets/simple.techset");
        REQUIRE(file);
        CHECK(file->AsString() == R"TECHSET(// worldVertFormat 0
"unlit":
    simple_unlit;

"thermal":
    simple_unlit;

)TECHSET");
    }

    SECTION("Dumps each technique once with every pass field")
    {
        techset::DumperIW5Xenon dumper;
        dumper.Dump(context);

        const auto* file = mockOutput.GetMockedFile("techniques/simple_unlit.tech");
        REQUIRE(file);
        const auto declaration = "03"s + std::string(172u, '0') + "ff"s;
        CHECK(file->AsString()
              == std::format(R"TECHNIQUE(flags 0x0010;
{{
    vertexShader "simple.hlsl";
    vertexShader[8] "simple.hlsl*world";
    pixelShader "simple.hlsl";
    vertexDecl {};
    perPrimArgs 1; perObjArgs 1; stableArgs 1; customSamplerFlags 0x02; precompiledIndex 7;
    opaque65To67 00000c;
        arg type 4 dest 4 codeConst 104 rows 0..4;
        arg type 1 dest 2 literal 1 -0.5 1e-05 0;
        arg type 3 dest 0 value 0xa0ab1041;
}}
)TECHNIQUE",
                             declaration));

        const auto* vertexProgram = mockOutput.GetMockedFile("shader_bin/vs_simple.hlsl.physical.bin");
        REQUIRE(vertexProgram);
        CHECK(vertexProgram->AsString() == "\x03\x04\x05\x06"s);
        CHECK(mockOutput.GetMockedFile("shader_bin/vs_simple.hlsl_world.cached.bin"));
    }

    SECTION("Dumps pixel shader programs")
    {
        techset::PixelShaderDumperIW5Xenon dumper;
        dumper.Dump(context);

        const auto* cached = mockOutput.GetMockedFile("shader_bin/ps_simple.hlsl.cached.bin");
        const auto* physical = mockOutput.GetMockedFile("shader_bin/ps_simple.hlsl.physical.bin");
        REQUIRE(cached);
        REQUIRE(physical);
        CHECK(cached->AsString() == "\x11\x12"s);
        CHECK(physical->AsString() == "\x13\x14"s);

        const auto* empty = mockOutput.GetMockedFile("shader_bin/ps_null.hlsl.cached.bin");
        REQUIRE(empty);
        CHECK(empty->m_data.empty());
        CHECK(!mockOutput.GetMockedFile("shader_bin/ps_null.hlsl.physical.bin"));
    }
}
