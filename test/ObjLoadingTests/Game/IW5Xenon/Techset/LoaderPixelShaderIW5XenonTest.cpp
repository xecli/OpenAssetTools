#include "Game/IW5Xenon/Techset/LoaderPixelShaderIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"
#include "Utils/MemoryManager.h"

#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <string>

using namespace IW5Xenon;
using namespace std::string_literals;

TEST_CASE("LoaderPixelShaderIW5Xenon", "[iw5xenon][techset][loader]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    AssetCreatorCollection creatorCollection(zone);
    IgnoredAssetLookup ignoredAssetLookup;
    AssetCreationContext context(zone, &creatorCollection, &ignoredAssetLookup);
    MemoryManager memory;
    MockSearchPath searchPath;
    const auto loader = techset::CreatePixelShaderLoaderIW5Xenon(memory, searchPath);

    SECTION("Loads both program parts unchanged")
    {
        const auto cached = "\x10\x2a\x11\x00\x00\x00\x00\x24"s;
        const auto physical = "\x00\x01\x02\x03\xc8\x0f\x00\x00\x00\x00\x00\x00"s;
        searchPath.AddFileData("shader_bin/ps_example.hlsl.cached.bin", cached);
        searchPath.AddFileData("shader_bin/ps_example.hlsl.physical.bin", physical);

        const auto result = loader->CreateAsset("example.hlsl", context);
        REQUIRE(result.HasBeenSuccessful());

        const auto* pixelShader = static_cast<PixelShader*>(result.GetAssetInfo()->m_ptr);
        CHECK(pixelShader->name == "example.hlsl"s);
        REQUIRE(pixelShader->program.cachedBytes == cached.size());
        REQUIRE(pixelShader->program.physicalBytes == physical.size());
        CHECK(std::memcmp(pixelShader->program.cachedProgram, cached.data(), cached.size()) == 0);
        CHECK(std::memcmp(pixelShader->program.physicalProgram, physical.data(), physical.size()) == 0);
    }

    SECTION("Loads a program without a physical part")
    {
        searchPath.AddFileData("shader_bin/ps_cached_only.cached.bin", "\x01\x02\x03\x04"s);

        const auto result = loader->CreateAsset("cached_only", context);
        REQUIRE(result.HasBeenSuccessful());

        const auto* pixelShader = static_cast<PixelShader*>(result.GetAssetInfo()->m_ptr);
        CHECK(pixelShader->program.cachedBytes == 4u);
        CHECK(pixelShader->program.physicalProgram == nullptr);
        CHECK(pixelShader->program.physicalBytes == 0u);
    }

    SECTION("Loads a shader without any program from an empty file")
    {
        searchPath.AddFileData("shader_bin/ps_null.hlsl.cached.bin", "");

        const auto result = loader->CreateAsset("null.hlsl", context);
        REQUIRE(result.HasBeenSuccessful());

        const auto* pixelShader = static_cast<PixelShader*>(result.GetAssetInfo()->m_ptr);
        CHECK(pixelShader->program.cachedProgram == nullptr);
        CHECK(pixelShader->program.cachedBytes == 0u);
        CHECK(pixelShader->program.physicalProgram == nullptr);
        CHECK(pixelShader->program.physicalBytes == 0u);
    }

    SECTION("Takes no action when no program file exists")
    {
        const auto result = loader->CreateAsset("missing", context);
        CHECK(!result.HasBeenSuccessful());
        CHECK(!result.HasFailed());
    }

    SECTION("Fails for a program that does not fit its 16-bit size")
    {
        searchPath.AddFileData("shader_bin/ps_large.physical.bin", std::string(0x10000u, '\0'));

        const auto result = loader->CreateAsset("large", context);
        CHECK(result.HasFailed());
    }
}
