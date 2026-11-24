#include "Game/IW5Xenon/XAnim/LoaderXAnimIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/XAnim/XAnimFileIW5Xenon.h"
#include "Game/IW5Xenon/XAnim/XAnimPackedQuatIW5Xenon.h"
#include "SearchPath/MockSearchPath.h"
#include "XAnim/XAnimCommon.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <string>
#include <vector>

using namespace IW5Xenon;
using namespace IW5Xenon::xanim_quat;

namespace
{
    xanim::CommonXQuat ToCommon(const Quat4& quat)
    {
        return {quat[0], quat[1], quat[2], quat[3]};
    }

    xanim::BoneTrack FullTrack(const std::string& name, const std::vector<Quat4>& frames)
    {
        xanim::BoneTrack track;
        track.m_name = name;
        track.m_quat.m_type = frames.size() == 1u ? xanim::QuatType::FULL_QUAT_NO_SIZE : xanim::QuatType::FULL_QUAT;
        for (auto i = 0u; i < frames.size(); i++)
        {
            track.m_quat.m_frames.emplace_back(ToCommon(frames[i]));
            if (frames.size() > 1u)
                track.m_quat.m_indices.emplace_back(static_cast<std::uint16_t>(i));
        }
        track.m_trans.m_type = xanim::TransType::NO_TRANS;
        return track;
    }

    Quat4 Frame32(const std::uint32_t word)
    {
        return DecodeQuat32(word);
    }

    Quat4 Frame48(const std::uint16_t low)
    {
        return DecodeQuat48({0u, 0u, low});
    }
} // namespace

TEST_CASE("LoaderXAnimIW5Xenon: Packs full rotations in 32 bits where they fit and 48 bits otherwise", "[iw5xenon][xanim][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    // bone_a only fits the 48-bit form, bone_b the 32-bit form, bone_c is a 32-bit constant.
    const std::vector<Quat4> framesA{Frame48(1647u), Frame48(1700u), Frame48(1801u)};
    const std::vector<Quat4> framesB{Frame32(0u), Frame32(25u), Frame32(50u | 3u << 9u)};
    const std::vector<Quat4> framesC{Frame32(100u << 19u)};

    xanim::CommonXAnimParts common;
    common.m_num_frames = 2u;
    common.m_frame_rate = 30.0f;
    common.m_bone_tracks.emplace_back(FullTrack("bone_a", framesA));
    common.m_bone_tracks.emplace_back(FullTrack("bone_b", framesB));
    common.m_bone_tracks.emplace_back(FullTrack("bone_c", framesC));

    XAnimParts parts{};
    std::vector<scr_string_t> scriptStrings;
    REQUIRE_FALSE(xanim::ConvertCommonXAnimIW5Xenon(parts, common, zone.Memory(), zone.m_script_strings, scriptStrings).has_value());

    // Part type counts: none, about z, 32 bit, 48 bit, constants (about z, 32 bit, 48 bit), then translations.
    const std::uint8_t expectedCounts[11]{0u, 0u, 1u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, 3u};
    for (auto i = 0u; i < 11u; i++)
        CHECK(parts.boneCount[i] == expectedCounts[i]);
    CHECK(parts.boneCount[XANIM_PART_TYPE_ALL] == 3u);

    // The 32-bit track comes before the 48-bit one.
    REQUIRE(parts.names);
    CHECK(zone.m_script_strings[parts.names[0]] == "bone_b");
    CHECK(zone.m_script_strings[parts.names[1]] == "bone_a");
    CHECK(zone.m_script_strings[parts.names[2]] == "bone_c");

    // 32-bit frames in randomDataInt, 48-bit frames as three words each in randomDataShort.
    REQUIRE(parts.randomDataIntCount == 3u);
    for (auto i = 0u; i < 3u; i++)
        CHECK(Matches(DecodeQuat32(static_cast<std::uint32_t>(parts.randomDataInt[i])), framesB[i]));
    REQUIRE(parts.randomDataShortCount == 9u);
    for (auto i = 0u; i < 3u; i++)
    {
        const Quat48 words{static_cast<std::uint16_t>(parts.randomDataShort[i * 3u]),
                           static_cast<std::uint16_t>(parts.randomDataShort[i * 3u + 1u]),
                           static_cast<std::uint16_t>(parts.randomDataShort[i * 3u + 2u])};
        CHECK(Matches(DecodeQuat48(words), framesA[i]));
    }

    // The 32-bit constant leads dataInt; dataShort holds the two track sizes, byte indices go to dataByte.
    REQUIRE(parts.dataIntCount == 1u);
    CHECK(Matches(DecodeQuat32(static_cast<std::uint32_t>(parts.dataInt[0])), framesC[0]));
    REQUIRE(parts.dataShortCount == 2u);
    CHECK(parts.dataShort[0] == 2);
    CHECK(parts.dataShort[1] == 2);
    CHECK(parts.dataByteCount == 6u + 3u);
}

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

    // A console animation of two bones and one note over three frames: one dataShort word, one randomDataInt word,
    // byte indices and a delta part with a constant rotation only.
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
} // namespace

TEST_CASE("LoaderXAnimIW5Xenon: Loads an animation from its console file as it is stored", "[iw5xenon][xanim][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    MockSearchPath searchPath;
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    searchPath.AddFileData(xanim_file::GetFileName("anim_a"), ConsoleAnimation());
    // A compiled animation of the same name is not read when the console file is there.
    searchPath.AddFileData(xanim::GetCompiledFileNameForAssetName("anim_a"), "not an animation");

    REQUIRE(xanim::CreateLoaderIW5Xenon(zone.Memory(), searchPath, zone)->CreateAsset("anim_a", context).HasBeenSuccessful());
    const auto* info = zone.m_pools.GetAsset(ASSET_TYPE_XANIMPARTS, "anim_a");
    REQUIRE(info);
    const auto& parts = *static_cast<const XAnimParts*>(info->m_ptr);

    CHECK(parts.numframes == 3u);
    CHECK(parts.boneCount[0] == 1u);
    CHECK(parts.boneCount[2] == 1u);
    CHECK(parts.boneCount[XANIM_PART_TYPE_ALL] == 2u);
    CHECK(parts.notifyCount == 1u);
    CHECK(parts.indexCount == 2u);
    CHECK(parts.framerate == 30.0f);
    CHECK(parts.frequency == 10.0f);

    // Names and notes are script strings of the zone, added sorted by value.
    REQUIRE(parts.names);
    CHECK(zone.m_script_strings[parts.names[0]] == "tag_origin");
    CHECK(zone.m_script_strings[parts.names[1]] == "j_bone");
    REQUIRE(parts.notify);
    CHECK(zone.m_script_strings[parts.notify[0].name] == "end");
    CHECK(parts.notify[0].time == 1.0f);
    CHECK(parts.notify[0].name < parts.names[1]);
    CHECK(parts.names[1] < parts.names[0]);

    REQUIRE(parts.dataShort);
    CHECK(parts.dataShort[0] == 0x1234);
    CHECK(parts.dataByte == nullptr);
    REQUIRE(parts.randomDataInt);
    CHECK(static_cast<std::uint32_t>(parts.randomDataInt[0]) == 0xDEADBEEFu);
    REQUIRE(parts.indices._1);
    CHECK(parts.indices._1[1] == 2u);

    REQUIRE(parts.deltaPart);
    CHECK(parts.deltaPart->trans == nullptr);
    CHECK(parts.deltaPart->quat2 == nullptr);
    REQUIRE(parts.deltaPart->quat);
    CHECK(parts.deltaPart->quat->size == 0u);
    CHECK(parts.deltaPart->quat->u.frame0.value[2] == 3);
    CHECK(parts.deltaPart->quat->u.frame0.value[3] == 0x7FFF);
}

TEST_CASE("LoaderXAnimIW5Xenon: Refuses a console file that ends early or has data after its end", "[iw5xenon][xanim][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    MockSearchPath searchPath;
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto file = ConsoleAnimation();
    searchPath.AddFileData(xanim_file::GetFileName("short"), file.substr(0u, file.size() - 1u));
    searchPath.AddFileData(xanim_file::GetFileName("long"), file + '\0');

    const auto loader = xanim::CreateLoaderIW5Xenon(zone.Memory(), searchPath, zone);
    CHECK(loader->CreateAsset("short", context).HasFailed());
    CHECK(loader->CreateAsset("long", context).HasFailed());
}
