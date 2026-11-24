#pragma once

#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Game/IW5Xenon/WeaponTypesIW5Xenon.h"

#include <cstddef>
#include <vector>

namespace IW5Xenon
{
    class Loader_WeaponAttachment final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_WeaponAttachment(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<WeaponAttachment>* Load(WeaponAttachment** asset);

    private:
        void LoadRoot(WeaponAttachment** asset);
        void LoadModels(XModel**& models, const std::uint8_t* selector, std::size_t count);
        void LoadModel(XModel*& model, const std::uint8_t* selector);
        void LoadMaterial(Material*& material, const std::uint8_t* selector);
        void LoadEffect(FxEffectDef*& effect, const std::uint8_t* selector);
        void LoadChild(AttAmmoGeneral*& child, const std::uint8_t* selector);
        void LoadChild(AttSight*& child, const std::uint8_t* selector);
        void LoadChild(AttReload*& child, const std::uint8_t* selector);
        void LoadChild(AttAddOns*& child, const std::uint8_t* selector);
        void LoadChild(AttGeneral*& child, const std::uint8_t* selector);
        void LoadChild(AttAimAssist*& child, const std::uint8_t* selector);
        void LoadChild(AttAmmunition*& child, const std::uint8_t* selector);
        void LoadChild(AttDamage*& child, const std::uint8_t* selector);
        void LoadChild(AttLocationDamage*& child, const std::uint8_t* selector);
        void LoadChild(AttIdleSettings*& child, const std::uint8_t* selector);
        void LoadChild(AttADSSettings*& child, const std::uint8_t* selector);
        void LoadChild(AttHipSpread*& child, const std::uint8_t* selector);
        void LoadChild(AttGunKick*& child, const std::uint8_t* selector);
        void LoadChild(AttViewKick*& child, const std::uint8_t* selector);
        void LoadChild(AttADSOverlay*& child, const std::uint8_t* selector);
        void LoadChild(AttUI*& child, const std::uint8_t* selector);
        void LoadChild(AttRumbles*& child, const std::uint8_t* selector);
        void LoadChild(AttProjectile*& child, const std::uint8_t* selector);
        void LoadSoundUnion(SoundAliasCustom& value, const std::uint8_t* selector);

        XAssetInfo<WeaponAttachment>* m_asset_info{};
        std::vector<XAssetInfoGeneric*> m_dependencies;
        std::vector<IndirectAssetReference> m_sound_references;
    };
} // namespace IW5Xenon
