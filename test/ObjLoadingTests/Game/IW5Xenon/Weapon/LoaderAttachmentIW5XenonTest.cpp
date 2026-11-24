#include "Game/IW5Xenon/Weapon/LoaderAttachmentIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "SearchPath/MockSearchPath.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <cstring>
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

    float BigEndianFloat(const std::uint8_t* bytes)
    {
        const auto bits = BigEndian32(bytes);
        float value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }
} // namespace

TEST_CASE("LoaderAttachmentIW5Xenon: Loads an attachment JSON file", "[iw5xenon][attachment][loading]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    auto* model = zone.Memory().Alloc<XModel>();
    zone.m_pools.AddAsset<AssetXModel>(std::make_unique<XAssetInfo<XModel>>(ASSET_TYPE_XMODEL, "attach_model", model));
    auto* reticle = zone.Memory().Alloc<Material>();
    reticle->name = zone.Memory().Dup("reticle_center");
    zone.m_pools.AddAsset<AssetMaterial>(std::make_unique<XAssetInfo<Material>>(ASSET_TYPE_MATERIAL, "reticle_center", reticle));

    MockSearchPath searchPath;
    searchPath.AddFileData("attachment/test_scope.json", R"JSON({
    "_type": "attachment",
    "_version": 1,
    "_game": "iw5",
    "displayName": "WEAPON_TEST_SCOPE",
    "type": "scope",
    "weaponType": "bullet",
    "weapClass": "rifle",
    "worldModels": [ "attach_model" ],
    "viewModels": [],
    "reticleViewModels": [],
    "general": {
        "boltAction": true,
        "inheritsPerks": false,
        "enemyCrosshairRange": 1500,
        "reticleCenter": "reticle_center",
        "reticleCenterSize": 4,
        "reticleSideSize": 8,
        "moveSpeedScale": 0.9,
        "adsMoveSpeedScale": 0.5
    },
    "damage": {
        "damage": 40, "minDamage": 20, "meleeDamage": 135, "maxDamageRange": 1000, "minDamageRange": 2000, "playerDamage": 40, "minPlayerDamage": 20
    },
    "rumbles": { "fireRumble": "heavygun_fire" },
    "ammunitionScale": 1.0,
    "damageScale": 1.25,
    "damageScaleMin": 1.0,
    "stateTimersScale": 1.0,
    "fireTimersScale": 1.0,
    "idleSettingsScale": 1.0,
    "adsSettingsScale": 1.0,
    "adsSettingsScaleMain": 1.0,
    "hipSpreadScale": 1.0,
    "gunKickScale": 1.0,
    "viewKickScale": 1.0,
    "viewCenterScale": 1.0,
    "loadIndex": 3,
    "hideIronSightsWithThisAttachment": true,
    "shareAmmoWithAlt": false
})JSON");

    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    const auto loader = attachment::CreateLoaderIW5Xenon(zone.Memory(), searchPath);

    REQUIRE(loader->CreateAsset("test_scope", context).HasBeenSuccessful());

    const auto* info = zone.m_pools.GetAsset(ASSET_TYPE_ATTACHMENT, "test_scope");
    REQUIRE(info);
    const auto* attachment = static_cast<const WeaponAttachment*>(info->m_ptr);
    CHECK(std::string(attachment->szInternalName) == "test_scope");
    CHECK(std::string(attachment->szDisplayName) == "WEAPON_TEST_SCOPE");
    CHECK(attachment->type == IW5::ATTACHMENT_SCOPE);
    CHECK(attachment->weaponType == IW5::WEAPTYPE_BULLET);
    CHECK(attachment->weapClass == IW5::WEAPCLASS_RIFLE);
    REQUIRE(attachment->worldModels);
    CHECK(attachment->worldModels[0] == model);
    CHECK(attachment->worldModels[1] == nullptr);
    // The view model array is present although empty; the reticle view model array is not.
    REQUIRE(attachment->viewModels);
    CHECK(attachment->viewModels[0] == nullptr);
    CHECK(attachment->reticleViewModels == nullptr);
    CHECK(attachment->loadIndex == 3u);
    CHECK(attachment->hideIronSightsWithThisAttachment);
    CHECK(attachment->scales[1] == Approx(1.25f));

    // The record holds the scalars big-endian at their record offsets.
    CHECK(BigEndian32(&attachment->source[0x008]) == IW5::ATTACHMENT_SCOPE);
    CHECK(BigEndianFloat(&attachment->source[0x070]) == Approx(1.25f));
    CHECK(BigEndian32(&attachment->source[0x09C]) == 3u);
    CHECK(attachment->source[0x0A0] == 1u);

    REQUIRE(attachment->general);
    CHECK(attachment->general->reticleCenter == reticle);
    CHECK(attachment->general->source[0x000] == 1u);
    CHECK(BigEndianFloat(&attachment->general->source[0x018]) == Approx(0.9f));

    REQUIRE(attachment->damage);
    CHECK(BigEndian32(&attachment->damage->source[0x008]) == 135u);
    REQUIRE(attachment->rumbles);
    CHECK(std::string(attachment->rumbles->fireRumble) == "heavygun_fire");
    CHECK(attachment->rumbles->meleeImpactRumble == nullptr);
    CHECK(attachment->sight == nullptr);
    CHECK(attachment->projectile == nullptr);
}

TEST_CASE("LoaderAttachmentIW5Xenon: Gives an attachment its arrays unless the JSON names them null", "[iw5xenon][attachment][loading]")
{
    const auto load = [](const char* json, const char* name, Zone& zone) -> const WeaponAttachment*
    {
        MockSearchPath searchPath;
        searchPath.AddFileData(std::string("attachment/") + name + ".json", json);
        AssetCreatorCollection creators(zone);
        IgnoredAssetLookup ignored;
        AssetCreationContext context(zone, &creators, &ignored);
        if (!attachment::CreateLoaderIW5Xenon(zone.Memory(), searchPath)->CreateAsset(name, context).HasBeenSuccessful())
            return nullptr;
        return static_cast<const WeaponAttachment*>(zone.m_pools.GetAsset(ASSET_TYPE_ATTACHMENT, name)->m_ptr);
    };

    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    // Every key of the JSON form, as the dumper writes the default attachment.
    const std::string common =
        R"JSON("_type": "attachment", "_version": 1, "_game": "iw5", "displayName": "", "type": "scope", "weaponType": "none", "weapClass": "rifle", "worldModels": [], "viewModels": [], "reticleViewModels": [], "adsSettingsScale": 0.0, "adsSettingsScaleMain": 0.0, "ammunitionScale": 0.0, "damageScale": 0.0, "damageScaleMin": 0.0, "fireTimersScale": 0.0, "gunKickScale": 0.0, "hideIronSightsWithThisAttachment": false, "hipSpreadScale": 0.0, "idleSettingsScale": 0.0, "loadIndex": 0, "shareAmmoWithAlt": false, "stateTimersScale": 0.0, "viewCenterScale": 0.0, "viewKickScale": 0.0)JSON";

    // Without the list: an empty display name and empty model arrays, as every stock attachment but the default one.
    const auto* plain = load(("{" + common + "}").c_str(), "plain", zone);
    REQUIRE(plain);
    REQUIRE(plain->szDisplayName);
    CHECK(std::string(plain->szDisplayName).empty());
    CHECK(plain->worldModels != nullptr);
    CHECK(plain->viewModels != nullptr);

    const auto* bare = load(("{" + common + R"JSON(, "nullFields": ["displayName", "worldModels", "viewModels"]})JSON").c_str(), "bare", zone);
    REQUIRE(bare);
    CHECK(bare->szDisplayName == nullptr);
    CHECK(bare->worldModels == nullptr);
    CHECK(bare->viewModels == nullptr);

    CHECK_FALSE(load(("{" + common + R"JSON(, "nullFields": ["projectile"]})JSON").c_str(), "unknown", zone));
}
