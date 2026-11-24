/*
This makes sure that a console animation file loads and dumps again without change, the way the game's animations do.

- A console animation file is built here: two bones, one note, three frames and a delta part; it links and dumps again
  byte for byte
- A compiled animation of the IW5 PC tests links to a console animation, which dumps as console file and PC animation
- The dumped console file links back to the same animation
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/XAnim/LoaderXAnimIW5Xenon.h"
#include "Game/IW5Xenon/XAnim/XAnimDumperIW5Xenon.h"
#include "Game/IW5Xenon/XAnim/XAnimFileIW5Xenon.h"
#include "OatTestPaths.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <cstdint>
#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>

using namespace IW5Xenon;

namespace
{
    std::string Be16(const std::uint16_t value)
    {
        return {static_cast<char>(value >> 8u), static_cast<char>(value)};
    }

    std::string Le16(const std::uint16_t value)
    {
        return {static_cast<char>(value), static_cast<char>(value >> 8u)};
    }

    std::string Text(const std::string& value)
    {
        return Le16(static_cast<std::uint16_t>(value.size())) + value;
    }

    std::string ConsoleAnimation()
    {
        std::string file = std::string(xanim_file::MAGIC, 4) + std::string("\x01\x00\x00\x00", 4);
        file += std::string(4u, '\0');
        file += Be16(0u) + Be16(1u) + Be16(0u) + Be16(0u) + Be16(1u) + Be16(3u);
        file += std::string("\x00\x01\x00\x01\x00\x00\x00\x00\x00\x00\x00\x00", 12);
        file += std::string("\x02\x01\x00\x00", 4);
        file += std::string("\x00\x00\x00\x00", 4) + std::string("\x00\x00\x00\x02", 4);
        file += std::string("\x41\xF0\x00\x00", 4) + std::string("\x41\x20\x00\x00", 4);
        file += '\x01' + Text("tag_origin") + Text("j_bone");
        file += '\x01' + Text("end") + std::string("\x3F\x80\x00\x00", 4);
        file += std::string("\x00", 1) + '\x01' + Be16(0x1234u) + std::string("\x00", 1);
        file += std::string("\x00", 1) + std::string("\x00", 1) + '\x01' + std::string("\xDE\xAD\xBE\xEF", 4);
        file += '\x01' + std::string("\x00\x02", 2);
        file += '\x01' + std::string("\x00", 1) + std::string("\x00", 1) + '\x01' + Be16(0u) + Be16(1u) + Be16(2u) + Be16(3u) + Be16(0x7FFFu);
        return file;
    }

    TEST_CASE("XAnim console file loads and dumps without change (IW5 Xenon)", "[iw5][xbox][system][xanim]")
    {
        const auto consoleFile = ConsoleAnimation();
        const auto consoleName = xanim_file::GetFileName("test_anim");

        MockSearchPath searchPath;
        searchPath.AddFileData(consoleName, consoleFile);

        Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
        AssetCreatorCollection creators(zone);
        IgnoredAssetLookup ignored;
        AssetCreationContext context(zone, &creators, &ignored);

        const auto loader = xanim::CreateLoaderIW5Xenon(zone.Memory(), searchPath, zone);
        REQUIRE(loader->CreateAsset("test_anim", context).HasBeenSuccessful());

        const auto* asset = zone.m_pools.GetAsset<AssetXAnim>("test_anim");
        REQUIRE(asset);
        CHECK(std::string(asset->Asset()->name) == "test_anim");
        CHECK(asset->Asset()->numframes == 3u);

        MockSearchPath objPath;
        MockOutputPath output;
        xanim::DumperIW5Xenon dumper;
        AssetDumpingContext dumpingContext(zone, "", output, objPath, std::nullopt);
        dumper.Dump(dumpingContext);

        const auto* dumpedConsole = output.GetMockedFile(consoleName);
        REQUIRE(dumpedConsole != nullptr);
        CHECK(dumpedConsole->AsString() == consoleFile);
    }

    // The animations of the IW5 PC tests are compiled animations: they link to console animations, which dump to a
    // console file and the PC form, and the console file links back to the same animation.
    TEST_CASE("XAnim compiled animation links and dumps as console and PC animation (IW5 Xenon)", "[iw5][xbox][system][xanim]")
    {
        const auto [animName] = GENERATE(Catch::Generators::table<std::string>({
            {"test_anim"},
            {"test_anim2"},
        }));
        CAPTURE(animName);

        const auto filePath = oat::paths::GetTestDirectory() / std::format("SystemTests/Game/IW5/XAnim/{}", animName);
        std::ifstream file(filePath, std::ios::binary);
        REQUIRE(file.is_open());
        const std::string compiled((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        REQUIRE_FALSE(compiled.empty());

        const auto dump = [&](const std::string& fileName, const std::string& data)
        {
            MockSearchPath searchPath;
            searchPath.AddFileData(fileName, data);

            Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
            AssetCreatorCollection creators(zone);
            IgnoredAssetLookup ignored;
            AssetCreationContext context(zone, &creators, &ignored);
            REQUIRE(xanim::CreateLoaderIW5Xenon(zone.Memory(), searchPath, zone)->CreateAsset(animName, context).HasBeenSuccessful());

            MockSearchPath objPath;
            MockOutputPath output;
            xanim::DumperIW5Xenon dumper;
            AssetDumpingContext dumpingContext(zone, "", output, objPath, std::nullopt);
            dumper.Dump(dumpingContext);

            const auto* console = output.GetMockedFile(xanim_file::GetFileName(animName));
            const auto* pc = output.GetMockedFile(std::format("xanim/{}", animName));
            REQUIRE(console != nullptr);
            REQUIRE(pc != nullptr);
            return std::make_pair(console->AsString(), pc->AsString());
        };

        const auto [console, pc] = dump(std::format("xanim/{}", animName), compiled);
        REQUIRE_FALSE(pc.empty());

        const auto [consoleAgain, pcAgain] = dump(xanim_file::GetFileName(animName), console);
        CHECK(consoleAgain == console);
        CHECK(pcAgain == pc);
    }
} // namespace
