#include "Game/IW5Xenon/Script/LoaderScriptFileIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <string>

using namespace IW5Xenon;

namespace
{
    void AppendInt(std::string& data, const std::int32_t value)
    {
        char bytes[sizeof(value)];
        std::memcpy(bytes, &value, sizeof(value));
        data.append(bytes, sizeof(bytes));
    }

    std::string CreateGscBin(const std::string& name, const std::string& buffer, const std::int32_t len, const std::string& bytecode)
    {
        std::string data(name);
        data.push_back('\0');
        AppendInt(data, static_cast<std::int32_t>(buffer.size()));
        AppendInt(data, len);
        AppendInt(data, static_cast<std::int32_t>(bytecode.size()));
        data += buffer;
        data += bytecode;
        return data;
    }
} // namespace

TEST_CASE("LoaderScriptFileIW5Xenon: Loads a gscbin file", "[iw5xenon][script][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("1337.gscbin", CreateGscBin("1337", std::string("\x78\x9C\x03\x00", 4), 12, std::string("\x01\x02\x03", 3)));

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = script::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    const auto result = loader->CreateAsset("1337", context);
    REQUIRE(result.HasBeenSuccessful());

    // The script is registered under the Xbox 360 asset type number.
    const auto* info = zone.m_pools.GetAsset(ASSET_TYPE_SCRIPTFILE, "1337");
    REQUIRE(info);
    const auto* scriptFile = static_cast<const IW5::ScriptFile*>(info->m_ptr);
    CHECK(std::string(scriptFile->name) == "1337");
    CHECK(scriptFile->compressedLen == 4);
    CHECK(scriptFile->len == 12);
    CHECK(scriptFile->bytecodeLen == 3);
    CHECK(std::memcmp(scriptFile->buffer, "\x78\x9C\x03\x00", 4) == 0);
    CHECK(std::memcmp(scriptFile->bytecode, "\x01\x02\x03", 3) == 0);
}

TEST_CASE("LoaderScriptFileIW5Xenon: Loads a script without bytecode", "[iw5xenon][script][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("446.gscbin", CreateGscBin("446", std::string("\x78\xDA\x03\x00\x00\x00\x00\x01", 8), 0, std::string()));

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = script::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    REQUIRE(loader->CreateAsset("446", context).HasBeenSuccessful());
    const auto* scriptFile = static_cast<const IW5::ScriptFile*>(zone.m_pools.GetAsset(ASSET_TYPE_SCRIPTFILE, "446")->m_ptr);
    CHECK(scriptFile->compressedLen == 8);
    CHECK(scriptFile->len == 0);
    CHECK(scriptFile->bytecodeLen == 0);
    CHECK(scriptFile->bytecode == nullptr);
}

TEST_CASE("LoaderScriptFileIW5Xenon: Loads a script without compressed source or bytecode", "[iw5xenon][script][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    // code_post_gfx_mp holds $default with all three lengths zero.
    MockSearchPath searchPath;
    searchPath.AddFileData("$default.gscbin", CreateGscBin("$default", std::string(), 0, std::string()));

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = script::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    REQUIRE(loader->CreateAsset("$default", context).HasBeenSuccessful());
    const auto* scriptFile = static_cast<const IW5::ScriptFile*>(zone.m_pools.GetAsset(ASSET_TYPE_SCRIPTFILE, "$default")->m_ptr);
    CHECK(scriptFile->compressedLen == 0);
    CHECK(scriptFile->len == 0);
    CHECK(scriptFile->bytecodeLen == 0);
    CHECK(scriptFile->buffer == nullptr);
    CHECK(scriptFile->bytecode == nullptr);
}

TEST_CASE("LoaderScriptFileIW5Xenon: Rejects a gscbin file shorter than its lengths", "[iw5xenon][script][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    auto data = CreateGscBin("1337", std::string("\x78\x9C\x03\x00", 4), 12, std::string("\x01\x02\x03", 3));
    data.resize(data.size() - 2u);
    MockSearchPath searchPath;
    searchPath.AddFileData("1337.gscbin", data);

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = script::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    CHECK(loader->CreateAsset("1337", context).HasFailed());
}
