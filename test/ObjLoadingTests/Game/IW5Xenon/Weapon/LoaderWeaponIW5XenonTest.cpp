#include "Game/IW5Xenon/Weapon/LoaderWeaponIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>

using namespace IW5Xenon;
using namespace Catch;

namespace
{
    std::uint32_t BigEndian32(const std::uint8_t* bytes)
    {
        return (static_cast<std::uint32_t>(bytes[0]) << 24u) | (static_cast<std::uint32_t>(bytes[1]) << 16u) | (static_cast<std::uint32_t>(bytes[2]) << 8u)
               | bytes[3];
    }

    std::uint16_t BigEndian16(const std::uint8_t* bytes)
    {
        return static_cast<std::uint16_t>((bytes[0] << 8u) | bytes[1]);
    }
} // namespace

TEST_CASE("LoaderWeaponIW5Xenon: Loads a raw weapon", "[iw5xenon][weapon][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    auto* hudIcon = zone.Memory().Alloc<Material>();
    hudIcon->name = zone.Memory().Dup("hud_icon_test");
    zone.m_pools.AddAsset<AssetMaterial>(std::make_unique<XAssetInfo<Material>>(ASSET_TYPE_MATERIAL, "hud_icon_test", hudIcon));
    auto* flash = zone.Memory().Alloc<FxEffectDef>();
    zone.m_pools.AddAsset<AssetFx>(std::make_unique<XAssetInfo<FxEffectDef>>(ASSET_TYPE_FX, "muzzle_flash", flash));

    MockSearchPath searchPath;
    searchPath.AddFileData("weapons/test_weapon",
                           R"(WEAPONFILE\displayName\WEAPON_TEST\weaponType\bullet\weaponClass\rifle\damage\40\clipSize\30)"
                           R"(\hudIcon\hud_icon_test\viewFlashEffect\muzzle_flash\pickupSound\weap_pickup\fireSound\weap_fire)"
                           R"(\hideTags\tag_clip\aiVsAiAccuracyGraph\test.accu)");
    searchPath.AddFileData("accuracy/aivsai/test.accu", "WEAPONACCUFILE\n\n2\n0.0000 1.0000\n1.0000 0.5000");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = weapon::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    REQUIRE(loader->CreateAsset("test_weapon", context).HasBeenSuccessful());

    const auto* info = zone.m_pools.GetAsset(ASSET_TYPE_WEAPON, "test_weapon");
    REQUIRE(info);
    const auto* weapon = static_cast<const WeaponCompleteDef*>(info->m_ptr);
    CHECK(std::string(weapon->szInternalName) == "test_weapon");
    CHECK(std::string(weapon->szDisplayName) == "WEAPON_TEST");
    CHECK(weapon->ClipSize() == 30);
    CHECK(BigEndian32(&weapon->source[0x054]) == 30u);

    REQUIRE(weapon->hideTags);
    REQUIRE(weapon->hideTags[0] != 0u);
    CHECK(zone.m_script_strings.Value(weapon->hideTags[0]) == "tag_clip");

    REQUIRE(weapon->weapDef);
    const auto& weapDef = *weapon->weapDef;
    CHECK(weapDef.Damage() == 40);
    CHECK(BigEndian32(&weapDef.source[0x02C]) == IW5::WEAPTYPE_BULLET);
    CHECK(BigEndian32(&weapDef.source[0x030]) == IW5::WEAPCLASS_RIFLE);
    CHECK(weapDef.hudIcon == hudIcon);
    CHECK(weapDef.viewFlashEffect == flash);
    REQUIRE(weapDef.sounds[0].name);
    CHECK(std::string(weapDef.sounds[0].name->soundName) == "weap_pickup");

    // The accuracy graph is read from its file; both knot counts are in the records.
    REQUIRE(weapon->aiVsAiAccuracyGraphKnotCount == 2u);
    REQUIRE(weapon->aiVsAiAccuracyGraphKnots);
    CHECK(weapon->aiVsAiAccuracyGraphKnots[1].x == Approx(1.0f));
    CHECK(weapon->aiVsAiAccuracyGraphKnots[1].y == Approx(0.5f));
    CHECK(BigEndian16(&weapon->source[0x0A8]) == 2u);
    CHECK(BigEndian16(&weapDef.source[0x620]) == 2u);
    CHECK(weapDef.originalAiVsAiAccuracyGraphKnots == weapon->aiVsAiAccuracyGraphKnots);
}

TEST_CASE("LoaderWeaponIW5Xenon: A named accuracy graph without a file leaves the graph empty", "[iw5xenon][weapon][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("weapons/none", R"(WEAPONFILE\displayName\WEAPON_NONE\aiVsAiAccuracyGraph\noweapon.accu)");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = weapon::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    REQUIRE(loader->CreateAsset("none", context).HasBeenSuccessful());
    const auto* weapon = static_cast<const WeaponCompleteDef*>(zone.m_pools.GetAsset(ASSET_TYPE_WEAPON, "none")->m_ptr);
    REQUIRE(weapon->weapDef);
    CHECK(std::string(weapon->weapDef->aiVsAiAccuracyGraphName) == "noweapon.accu");
    CHECK(weapon->aiVsAiAccuracyGraphKnotCount == 0u);
    CHECK(weapon->aiVsAiAccuracyGraphKnots == nullptr);
    CHECK(weapon->weapDef->originalAiVsAiAccuracyGraphKnots == nullptr);
}

TEST_CASE("LoaderWeaponIW5Xenon: A riot shield reads no accuracy graph", "[iw5xenon][weapon][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("weapons/test_shield",
                           R"(WEAPONFILE\displayName\WEAPON_TEST\weaponType\riotshield\aiVsAiAccuracyGraph\pistol.accu\aiVsPlayerAccuracyGraph\pistol.accu)");
    searchPath.AddFileData("accuracy/aivsai/pistol.accu", "WEAPONACCUFILE\n\n2\n0.0000 1.0000\n1.0000 0.5000");
    searchPath.AddFileData("accuracy/aivsplayer/pistol.accu", "WEAPONACCUFILE\n\n2\n0.0000 1.0000\n1.0000 0.5000");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = weapon::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    REQUIRE(loader->CreateAsset("test_shield", context).HasBeenSuccessful());
    const auto* weapon = static_cast<const WeaponCompleteDef*>(zone.m_pools.GetAsset(ASSET_TYPE_WEAPON, "test_shield")->m_ptr);
    REQUIRE(weapon->weapDef);
    // The graph names are kept; the knots stay empty although the graph files exist.
    CHECK(std::string(weapon->weapDef->aiVsAiAccuracyGraphName) == "pistol.accu");
    CHECK(weapon->aiVsAiAccuracyGraphKnotCount == 0u);
    CHECK(weapon->aiVsAiAccuracyGraphKnots == nullptr);
    CHECK(weapon->aiVsPlayerAccuracyGraphKnotCount == 0u);
    CHECK(weapon->aiVsPlayerAccuracyGraphKnots == nullptr);
    CHECK(weapon->weapDef->originalAiVsAiAccuracyGraphKnots == nullptr);
}

TEST_CASE("LoaderWeaponIW5Xenon: Names the bounce sound of each surface as stock weapons do", "[iw5xenon][weapon][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("weapons/test_grenade", R"(WEAPONFILE\displayName\WEAPON_TEST\bounceSound\grenade_bounce)");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = weapon::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    REQUIRE(loader->CreateAsset("test_grenade", context).HasBeenSuccessful());
    const auto* weapon = static_cast<const WeaponCompleteDef*>(zone.m_pools.GetAsset(ASSET_TYPE_WEAPON, "test_grenade")->m_ptr);
    REQUIRE(weapon->weapDef);
    const auto* bounceSound = weapon->weapDef->bounceSound;
    REQUIRE(bounceSound);

    const auto soundName = [bounceSound](const size_t surface)
    {
        REQUIRE(bounceSound[surface].name);
        return std::string(bounceSound[surface].name->soundName);
    };
    CHECK(soundName(0u) == "grenade_bounce_default");
    CHECK(soundName(13u) == "grenade_bounce_metal");
    CHECK(soundName(28u) == "grenade_bounce_paintedmetal");
    CHECK(soundName(29u) == "grenade_bounce_riotshield");
    CHECK(soundName(30u) == "grenade_bounce_slush");
}

TEST_CASE("LoaderWeaponIW5Xenon: Leaves the handed alternate adjust animations without a name", "[iw5xenon][weapon][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("weapons/test_pistol", R"(WEAPONFILE\altAdjustAnimR\\altAdjustAnimL\\idleAnimR\\altAdjustAnim\\displayName\WEAPON_TEST)");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = weapon::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    REQUIRE(loader->CreateAsset("test_pistol", context).HasBeenSuccessful());
    const auto* weapon = static_cast<const WeaponCompleteDef*>(zone.m_pools.GetAsset(ASSET_TYPE_WEAPON, "test_pistol")->m_ptr);
    REQUIRE(weapon->weapDef);
    constexpr auto altAdjust = static_cast<size_t>(IW5::WEAP_ALT_ANIM_ADJUST);
    CHECK(weapon->weapDef->szXAnimsRightHanded[altAdjust] == nullptr);
    CHECK(weapon->weapDef->szXAnimsLeftHanded[altAdjust] == nullptr);
    // The other empty animations keep an empty name.
    REQUIRE(weapon->weapDef->szXAnimsRightHanded[IW5::WEAP_ANIM_IDLE]);
    CHECK(std::string(weapon->weapDef->szXAnimsRightHanded[IW5::WEAP_ANIM_IDLE]).empty());
    REQUIRE(weapon->szXAnims[altAdjust]);
    CHECK(std::string(weapon->szXAnims[altAdjust]).empty());
}

TEST_CASE("LoaderWeaponIW5Xenon: Weapons share equal arrays", "[iw5xenon][weapon][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("weapons/test_rifle", R"(WEAPONFILE\displayName\WEAPON_TEST\hideTags\tag_clip\fireAnim\viewmodel_test_fire)");
    searchPath.AddFileData("weapons/test_smg", R"(WEAPONFILE\displayName\WEAPON_TEST\hideTags\tag_silencer\fireAnim\viewmodel_test_fire)");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = weapon::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    REQUIRE(loader->CreateAsset("test_rifle", context).HasBeenSuccessful());
    REQUIRE(loader->CreateAsset("test_smg", context).HasBeenSuccessful());
    const auto* rifle = static_cast<const WeaponCompleteDef*>(zone.m_pools.GetAsset(ASSET_TYPE_WEAPON, "test_rifle")->m_ptr);
    const auto* smg = static_cast<const WeaponCompleteDef*>(zone.m_pools.GetAsset(ASSET_TYPE_WEAPON, "test_smg")->m_ptr);
    REQUIRE(rifle->weapDef);
    REQUIRE(smg->weapDef);

    // Equal arrays of one weapon and of both weapons are one array.
    CHECK(rifle->weapDef->szXAnimsLeftHanded == rifle->weapDef->szXAnimsRightHanded);
    CHECK(rifle->weapDef->notetrackSoundMapValues == rifle->weapDef->notetrackSoundMapKeys);
    CHECK(rifle->weapDef->perpendicularBounce == rifle->weapDef->parallelBounce);
    CHECK(smg->szXAnims == rifle->szXAnims);
    CHECK(smg->scopes == rifle->scopes);
    CHECK(smg->weapDef->gunXModel == rifle->weapDef->gunXModel);
    CHECK(smg->weapDef->szXAnimsRightHanded == rifle->weapDef->szXAnimsRightHanded);

    // Arrays with different values are kept apart.
    CHECK(smg->hideTags != rifle->hideTags);
    CHECK(rifle->szXAnims != rifle->weapDef->szXAnimsRightHanded);
}

TEST_CASE("LoaderWeaponIW5Xenon: Weapons with equal definitions share one definition", "[iw5xenon][weapon][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("weapons/bmp_turret", R"(WEAPONFILE\displayName\WEAPON_BMP\weaponClass\turret\damage\200\fireSound\turret_fire)");
    searchPath.AddFileData("weapons/btr_turret", R"(WEAPONFILE\displayName\WEAPON_BTR\weaponClass\turret\damage\200\fireSound\turret_fire)");
    searchPath.AddFileData("weapons/t90_turret", R"(WEAPONFILE\displayName\WEAPON_T90\weaponClass\turret\damage\250\fireSound\turret_fire)");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = weapon::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    const auto load = [&](const std::string& name)
    {
        REQUIRE(loader->CreateAsset(name, context).HasBeenSuccessful());
        return static_cast<const WeaponCompleteDef*>(zone.m_pools.GetAsset(ASSET_TYPE_WEAPON, name)->m_ptr);
    };
    const auto* bmp = load("bmp_turret");
    const auto* btr = load("btr_turret");
    const auto* t90 = load("t90_turret");

    REQUIRE(bmp->weapDef);
    CHECK(btr->weapDef == bmp->weapDef);
    CHECK(std::string(btr->szDisplayName) == "WEAPON_BTR");
    CHECK(t90->weapDef != bmp->weapDef);
    CHECK(t90->weapDef->Damage() == 250);
}

TEST_CASE("LoaderWeaponIW5Xenon: Takes the fire animation lengths from the fire animations", "[iw5xenon][weapon][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    const auto givenAnim = [&zone](const char* name, const std::uint16_t frames, const float frameRate)
    {
        auto* anim = zone.Memory().Alloc<XAnimParts>();
        anim->name = name;
        anim->numframes = frames;
        anim->framerate = frameRate;
        zone.m_pools.AddAsset<AssetXAnim>(std::make_unique<XAssetInfo<XAnimParts>>(ASSET_TYPE_XANIMPARTS, name, anim));
    };
    givenAnim("viewmodel_test_fire", 12u, 30.0f);
    givenAnim("viewmodel_test_fire_r", 7u, 24.0f);

    MockSearchPath searchPath;
    searchPath.AddFileData("weapons/test_pistol", R"(WEAPONFILE\displayName\WEAPON_TEST\fireAnim\viewmodel_test_fire\fireAnimR\viewmodel_test_fire_r)");
    // A length the animation cannot give (its animation is in another zone) is named in the file.
    searchPath.AddFileData("weapons/test_grenade", R"(WEAPONFILE\displayName\WEAPON_TEST\fireAnim\viewmodel_other_throw\fireAnimLength\366)");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = weapon::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    REQUIRE(loader->CreateAsset("test_pistol", context).HasBeenSuccessful());
    REQUIRE(loader->CreateAsset("test_grenade", context).HasBeenSuccessful());
    const auto* pistol = static_cast<const WeaponCompleteDef*>(zone.m_pools.GetAsset(ASSET_TYPE_WEAPON, "test_pistol")->m_ptr);
    const auto* grenade = static_cast<const WeaponCompleteDef*>(zone.m_pools.GetAsset(ASSET_TYPE_WEAPON, "test_grenade")->m_ptr);

    CHECK(BigEndian32(&pistol->source[0x08C]) == 400u);
    CHECK(BigEndian32(&pistol->source[0x090]) == 291u);
    CHECK(BigEndian32(&grenade->source[0x08C]) == 366u);
    CHECK(BigEndian32(&grenade->source[0x090]) == 0u);
}

TEST_CASE("LoaderWeaponIW5Xenon: Weapons share the sound alias record of a sound name", "[iw5xenon][weapon][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("weapons/test_rifle", R"(WEAPONFILE\displayName\WEAPON_RIFLE\pickupSound\weap_pickup\fireSound\weap_fire)");
    searchPath.AddFileData("weapons/test_smg", R"(WEAPONFILE\displayName\WEAPON_SMG\pickupSound\weap_fire\fireSound\weap_fire_smg)");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = weapon::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone);

    REQUIRE(loader->CreateAsset("test_rifle", context).HasBeenSuccessful());
    REQUIRE(loader->CreateAsset("test_smg", context).HasBeenSuccessful());
    const auto* rifle = static_cast<const WeaponCompleteDef*>(zone.m_pools.GetAsset(ASSET_TYPE_WEAPON, "test_rifle")->m_ptr);
    const auto* smg = static_cast<const WeaponCompleteDef*>(zone.m_pools.GetAsset(ASSET_TYPE_WEAPON, "test_smg")->m_ptr);
    REQUIRE(rifle->weapDef);
    REQUIRE(smg->weapDef);

    // pickupSound is the first sound, fireSound the eighth.
    const auto* rifleFire = rifle->weapDef->sounds[7].name;
    const auto* smgPickup = smg->weapDef->sounds[0].name;
    REQUIRE(rifleFire);
    REQUIRE(smgPickup);
    CHECK(smgPickup == rifleFire);
    CHECK(std::string(rifleFire->soundName) == "weap_fire");
    CHECK(smg->weapDef->sounds[7].name != rifleFire);
}

TEST_CASE("LoaderWeaponIW5Xenon: Makes one notetrack override entry per attachment", "[iw5xenon][weapon][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    for (const auto* name : {"shotgun", "gl"})
    {
        auto* attachment = zone.Memory().Alloc<WeaponAttachment>();
        attachment->szInternalName = name;
        attachment->type = IW5::ATTACHMENT_UNDERBARREL;
        zone.m_pools.AddAsset<AssetAttachment>(std::make_unique<XAssetInfo<WeaponAttachment>>(ASSET_TYPE_ATTACHMENT, name, attachment));
    }

    MockSearchPath searchPath;
    searchPath.AddFileData("weapons/test_rifle",
                           std::string(R"(WEAPONFILE\displayName\WEAPON_TEST\weaponType\bullet\attachments\)") + "shotgun\ngl" + R"(\notetrackOverrides\)"
                               + "shotgun lift_a lift_a\nshotgun lift_b lift_b\ngl load_c load_c");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    REQUIRE(weapon::CreateRawLoaderIW5Xenon(zone.Memory(), searchPath, zone)->CreateAsset("test_rifle", context).HasBeenSuccessful());
    const auto* weapon = static_cast<const WeaponCompleteDef*>(zone.m_pools.GetAsset(ASSET_TYPE_WEAPON, "test_rifle")->m_ptr);

    // Two lines of one attachment and one of another: two entries.
    CHECK(weapon->numNotetrackOverrides == 2u);
}
