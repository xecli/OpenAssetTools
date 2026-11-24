#include "Game/IW5Xenon/Weapon/WeaponDumperIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockOutputPath.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <memory>
#include <string>

using namespace IW5Xenon;

namespace
{
    void GivenAnim(Zone& zone, const char* name, const std::uint16_t frames, const float frameRate)
    {
        auto* anim = zone.Memory().Alloc<XAnimParts>();
        anim->name = name;
        anim->numframes = frames;
        anim->framerate = frameRate;
        zone.m_pools.AddAsset(ASSET_TYPE_XANIMPARTS, name, anim, {}, {}, {});
    }

    void GivenWeapon(Zone& zone, const char* name, const char* fireAnim, const std::uint16_t fireAnimLength)
    {
        auto* anims = zone.Memory().Alloc<const char*>(42u);
        for (auto i = 1u; i < 42u; i++)
            anims[i] = "";
        anims[3] = fireAnim;

        auto* weapon = zone.Memory().Alloc<WeaponCompleteDef>();
        weapon->szInternalName = name;
        weapon->szXAnims = anims;
        weapon->weapDef = zone.Memory().Alloc<WeaponDef>();
        weapon->source[0x08E] = static_cast<std::uint8_t>(fireAnimLength >> 8u);
        weapon->source[0x08F] = static_cast<std::uint8_t>(fireAnimLength);
        zone.m_pools.AddAsset(ASSET_TYPE_WEAPON, name, weapon, {}, {}, {});
    }
} // namespace

TEST_CASE("WeaponDumperIW5Xenon: Names the fire animation lengths of a weapon", "[iw5xenon][weapon][dumper]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    zone.Register();

    MockSearchPath mockObjPath;
    MockOutputPath mockOutput;
    AssetDumpingContext context(zone, "", mockOutput, mockObjPath, std::nullopt);

    GivenAnim(zone, "viewmodel_test_fire", 12u, 30.0f);
    GivenWeapon(zone, "test_rifle", "viewmodel_test_fire", 400u);
    GivenWeapon(zone, "test_grenade", "viewmodel_other_throw", 366u);

    weapon::DumperIW5Xenon dumper;
    dumper.Dump(context);

    const auto* rifle = mockOutput.GetMockedFile("weapons/test_rifle");
    REQUIRE(rifle);
    CHECK(rifle->AsString().find("\\fireAnimLength\\400") != std::string::npos);
    // A length of 0 that the animation gives is not named.
    CHECK(rifle->AsString().find("fireAnimLengthAkimbo") == std::string::npos);

    const auto* grenade = mockOutput.GetMockedFile("weapons/test_grenade");
    REQUIRE(grenade);
    CHECK(grenade->AsString().find("\\fireAnimLength\\366") != std::string::npos);
    CHECK(grenade->AsString().find("fireAnimLengthAkimbo") == std::string::npos);
}
