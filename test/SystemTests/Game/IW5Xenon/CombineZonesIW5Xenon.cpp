/*
This makes sure that assets of two loaded zones can be combined although the zones' script string tables differ.

- The zone `ZoneA` contains the animation `anim_a` with the bone names `tag_a`, `tag_shared` and the notetrack `note_a`
- The zone `ZoneB` contains the animation `anim_b` with the bone names `tag_b`, `tag_shared` and the notetrack `note_b`,
  at the same script string indices as the strings of `ZoneA`
- The zone `CombinedZone` is built while loading both and is expected to hold both animations with their own names
- The zone `OnlyAnimA` is built while loading `ZoneA`, which also holds the unused script string `unused_a`, and is
  expected to hold only the script strings of `anim_a`
*/

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Linker.h"
#include "OatTestPaths.h"
#include "SystemTestsPaths.h"
#include "ZoneLoading.h"
#include "ZoneWriting.h"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{
    void WriteAnimationZone(
        const fs::path& zonePath, const std::string& zoneName, const char* animName, const char* bone, const char* note, const bool reversed = false)
    {
        Zone zone(zoneName, 0, GameId::IW5XENON, GamePlatform::XBOX);
        zone.m_language = GameLanguage::LANGUAGE_ENGLISH;
        zone.m_script_strings.AddOrGetScriptString(std::format("unused_{}", zoneName == "ZoneA" ? "a" : "b"));
        // A zone written again numbers its script strings in another order.
        if (reversed)
        {
            zone.m_script_strings.AddOrGetScriptString(note);
            zone.m_script_strings.AddOrGetScriptString("tag_shared");
        }
        const auto boneIndex = zone.m_script_strings.AddOrGetScriptString(bone);
        const auto sharedIndex = zone.m_script_strings.AddOrGetScriptString("tag_shared");
        const auto noteIndex = zone.m_script_strings.AddOrGetScriptString(note);

        auto* anim = zone.Memory().Alloc<IW5Xenon::XAnimParts>();
        anim->name = animName;
        anim->numframes = 1u;
        anim->framerate = 30.0f;
        anim->boneCount[IW5Xenon::XANIM_PART_TYPE_ALL] = 2u;
        anim->names = zone.Memory().Alloc<IW5::ScriptString>(2u);
        anim->names[0] = static_cast<IW5::ScriptString>(boneIndex);
        anim->names[1] = static_cast<IW5::ScriptString>(sharedIndex);
        anim->notifyCount = 1u;
        anim->notify = zone.Memory().Alloc<IW5::XAnimNotifyInfo>(1u);
        anim->notify[0].name = static_cast<IW5::ScriptString>(noteIndex);
        anim->notify[0].time = 0.5f;
        zone.m_pools.AddAsset<IW5Xenon::AssetXAnim>(std::make_unique<XAssetInfo<IW5Xenon::XAnimParts>>(IW5Xenon::ASSET_TYPE_XANIMPARTS, anim->name, anim));

        std::ofstream stream(zonePath, std::ios::binary);
        REQUIRE(ZoneWriting::WriteZone(stream, zone));
    }

    void LinkZone(const fs::path& testDir, const fs::path& outputPath, const char* zoneName, const bool loadZoneB)
    {
        const auto testDirStr = testDir.string();
        const auto outputPathStr = outputPath.string();
        const auto zoneAPathStr = (outputPath / "ZoneA.ff").string();
        const auto zoneBPathStr = (outputPath / "ZoneB.ff").string();

        std::vector<const char*> argStrings{
            "SystemTests", // bin
            "--verbose",
            "--load",
            zoneAPathStr.c_str(),
        };
        if (loadZoneB)
        {
            argStrings.emplace_back("--load");
            argStrings.emplace_back(zoneBPathStr.c_str());
        }
        argStrings.insert(argStrings.end(), {"--source-search-path", testDirStr.c_str(), "--output-folder", outputPathStr.c_str(), zoneName});

        LinkerArgs args;

        bool shouldContinue = true;
        const auto couldParseArgs = args.ParseArgs(static_cast<int>(argStrings.size()), argStrings.data(), shouldContinue);

        REQUIRE(couldParseArgs);
        REQUIRE(shouldContinue);

        const auto linker = Linker::Create(std::move(args));
        REQUIRE(linker->Start());
    }

    void CheckAnimation(const Zone& zone, const char* animName, const char* bone, const char* note)
    {
        const auto* info = zone.m_pools.GetAsset<IW5Xenon::AssetXAnim>(animName);
        REQUIRE(info);
        const auto* anim = info->Asset();

        REQUIRE(anim->boneCount[IW5Xenon::XANIM_PART_TYPE_ALL] == 2u);
        REQUIRE(zone.m_script_strings.Value(anim->names[0]) == bone);
        REQUIRE(zone.m_script_strings.Value(anim->names[1]) == "tag_shared");
        REQUIRE(anim->notifyCount == 1u);
        REQUIRE(zone.m_script_strings.Value(anim->notify[0].name) == note);
        REQUIRE(anim->notify[0].time == 0.5f);
    }

    TEST_CASE("Assets of two zones with different script string tables combine (IW5 Xenon)", "[iw5][xbox][system][simple]")
    {
        const auto testDir = oat::paths::GetSystemTestsDirectory() / "Game/IW5Xenon/CombineZones";
        const auto outputPath = oat::paths::GetTempDirectory("CombineZonesIW5Xenon");

        WriteAnimationZone(outputPath / "ZoneA.ff", "ZoneA", "anim_a", "tag_a", "note_a");
        WriteAnimationZone(outputPath / "ZoneB.ff", "ZoneB", "anim_b", "tag_b", "note_b");
        LinkZone(testDir, outputPath, "CombinedZone", true);

        auto maybeZone = ZoneLoading::LoadZone((outputPath / "CombinedZone.ff").string(), std::nullopt);
        REQUIRE(maybeZone);
        const auto zone = std::move(*maybeZone);

        REQUIRE(zone->m_game_id == GameId::IW5XENON);
        REQUIRE(zone->m_pools.GetTotalAssetCount() == 2);
        CheckAnimation(*zone, "anim_a", "tag_a", "note_a");
        CheckAnimation(*zone, "anim_b", "tag_b", "note_b");
    }

    TEST_CASE("An asset taken from a loaded zone brings only its own script strings (IW5 Xenon)", "[iw5][xbox][system][simple]")
    {
        const auto testDir = oat::paths::GetSystemTestsDirectory() / "Game/IW5Xenon/CombineZones";
        const auto outputPath = oat::paths::GetTempDirectory("OnlyAnimAIW5Xenon");

        WriteAnimationZone(outputPath / "ZoneA.ff", "ZoneA", "anim_a", "tag_a", "note_a");
        LinkZone(testDir, outputPath, "OnlyAnimA", false);

        auto maybeZone = ZoneLoading::LoadZone((outputPath / "OnlyAnimA.ff").string(), std::nullopt);
        REQUIRE(maybeZone);
        const auto zone = std::move(*maybeZone);

        REQUIRE(zone->m_pools.GetTotalAssetCount() == 1);
        CheckAnimation(*zone, "anim_a", "tag_a", "note_a");

        std::vector<std::string> strings;
        for (auto i = 0u; i < zone->m_script_strings.Count(); i++)
        {
            if (const auto* value = zone->m_script_strings.CValue(i))
                strings.emplace_back(value);
        }
        REQUIRE(std::ranges::find(strings, "unused_a") == strings.end());
        REQUIRE(strings.size() == 3u);
    }

    std::vector<std::string> LinkOnlyAnimA(const fs::path& testDir, const fs::path& outputPath, const bool reversed)
    {
        WriteAnimationZone(outputPath / "ZoneA.ff", "ZoneA", "anim_a", "tag_a", "note_a", reversed);
        LinkZone(testDir, outputPath, "OnlyAnimA", false);

        auto maybeZone = ZoneLoading::LoadZone((outputPath / "OnlyAnimA.ff").string(), std::nullopt);
        REQUIRE(maybeZone);
        const auto zone = std::move(*maybeZone);
        CheckAnimation(*zone, "anim_a", "tag_a", "note_a");

        std::vector<std::string> strings;
        for (auto i = 0u; i < zone->m_script_strings.Count(); i++)
            strings.emplace_back(zone->m_script_strings.CValue(i) ? zone->m_script_strings.CValue(i) : "");
        return strings;
    }

    TEST_CASE("The script strings an asset takes from a loaded zone do not depend on the zone's numbering (IW5 Xenon)", "[iw5][xbox][system][simple]")
    {
        const auto testDir = oat::paths::GetSystemTestsDirectory() / "Game/IW5Xenon/CombineZones";

        const auto fromStock = LinkOnlyAnimA(testDir, oat::paths::GetTempDirectory("OnlyAnimAOrderIW5Xenon"), false);
        const auto fromRewritten = LinkOnlyAnimA(testDir, oat::paths::GetTempDirectory("OnlyAnimAReversedIW5Xenon"), true);
        REQUIRE(fromStock == fromRewritten);
    }
} // namespace
