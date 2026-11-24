#include "WeaponDumperIW5Xenon.h"

#include "Game/IW5/Weapon/WeaponDumperIW5.h"
#include "Game/IW5Xenon/Weapon/FireAnimLengthIW5Xenon.h"
#include "Game/IW5Xenon/Weapon/PcStructuresIW5Xenon.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace IW5Xenon;

namespace
{
    constexpr auto WEAPON_ANIM_FIRE = 3u;

    std::uint32_t BigEndian32(const std::uint8_t* bytes)
    {
        return (static_cast<std::uint32_t>(bytes[0]) << 24u) | (static_cast<std::uint32_t>(bytes[1]) << 16u) | (static_cast<std::uint32_t>(bytes[2]) << 8u)
               | bytes[3];
    }

    // The length the game's linker takes from the named animation of the zone; 0 without the animation.
    int AnimLength(const char* const* anims, const Zone& zone)
    {
        if (!anims || !anims[WEAPON_ANIM_FIRE] || !anims[WEAPON_ANIM_FIRE][0])
            return 0;

        const auto* anim = zone.m_pools.GetAsset<AssetXAnim>(anims[WEAPON_ANIM_FIRE]);
        if (!anim || anim->IsReference() || !anim->Asset())
            return 0;

        return fire_anim_length::AnimLengthMsec(*anim->Asset());
    }

    // The weapon file names each fire animation length that is not 0, or that the animation of the zone does not give: the
    // animation can be in another zone (the throw animation of SP grenades), and a zone linked from the weapon files alone
    // holds no animation to take the length from.
    std::vector<std::pair<std::string, std::string>> FireAnimLengthValues(const WeaponCompleteDef& weapon, const Zone& zone)
    {
        std::vector<std::pair<std::string, std::string>> values;
        const auto addLength = [&](const char* key, const std::size_t offset, const char* const* anims)
        {
            const auto length = static_cast<int>(BigEndian32(&weapon.source[offset]));
            if (length != 0 || length != AnimLength(anims, zone))
                values.emplace_back(key, std::to_string(length));
        };
        addLength(fire_anim_length::KEY, 0x8Cu, weapon.szXAnims);
        addLength(fire_anim_length::KEY_AKIMBO, 0x90u, weapon.weapDef ? weapon.weapDef->szXAnimsRightHanded : nullptr);
        return values;
    }
} // namespace

namespace weapon
{
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetWeapon::Type>& asset)
    {
        PcStructureConverter converter;
        weapon::DumperIW5::DumpWeapon(
            context, asset.m_name, *converter.Convert(*asset.Asset()), *asset.m_zone, FireAnimLengthValues(*asset.Asset(), *asset.m_zone));
    }
} // namespace weapon
