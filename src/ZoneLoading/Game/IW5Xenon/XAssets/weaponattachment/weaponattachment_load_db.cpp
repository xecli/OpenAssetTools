#include "weaponattachment_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/fx/fx_load_db.h"
#include "Game/IW5Xenon/XAssets/material/material_load_db.h"
#include "Game/IW5Xenon/XAssets/sndaliascustom/sndaliascustom_load_db.h"
#include "Game/IW5Xenon/XAssets/tracerdef/tracerdef_load_db.h"
#include "Game/IW5Xenon/XAssets/xmodel/xmodel_load_db.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <cassert>
#include <cstring>
#include <type_traits>

using namespace IW5Xenon;

namespace
{
    std::uint32_t U32(const std::uint8_t* p)
    {
        return (std::uint32_t(p[0]) << 24u) | (std::uint32_t(p[1]) << 16u) | (std::uint32_t(p[2]) << 8u) | p[3];
    }

    float F32(const std::uint8_t* p)
    {
        const auto bits = U32(p);
        float result{};
        std::memcpy(&result, &bits, sizeof(result));
        return result;
    }

    template<typename T> T* Pointer(const std::uint8_t* p)
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(U32(p)));
    }

    class BlockScope final
    {
    public:
        BlockScope(ZoneInputStream& stream, const XFileBlock block)
            : m_stream(stream)
        {
            m_stream.PushBlock(block);
        }

        ~BlockScope()
        {
            if (m_open)
                m_stream.PopBlock();
        }

        void Close()
        {
            if (m_open)
            {
                m_stream.PopBlock();
                m_open = false;
            }
        }

    private:
        ZoneInputStream& m_stream;
        bool m_open{true};
    };
} // namespace

Loader_WeaponAttachment::Loader_WeaponAttachment(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_ATTACHMENT, zone, stream, context)
{
}

XAssetInfo<WeaponAttachment>* Loader_WeaponAttachment::Load(WeaponAttachment** asset)
{
    assert(asset);
    m_asset_info = nullptr;
    m_dependencies.clear();
    m_sound_references.clear();
    BlockScope temp(m_stream, XFILE_BLOCK_TEMP);
    if (!*asset)
        return nullptr;
    const auto kind = GetZonePointerType(*asset);
    if (kind == ZonePointerType::FOLLOWING || kind == ZonePointerType::INSERT)
    {
        const auto inserted = kind == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : uintptr_t{0u};
        LoadRoot(asset);
        if (kind == ZonePointerType::INSERT)
            m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
    }
    else
    {
        *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
        m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_ATTACHMENT, *asset);
    }
    return m_asset_info;
}

void Loader_WeaponAttachment::LoadRoot(WeaponAttachment** asset)
{
    auto* loaded = m_stream.AllocOutOfBlock<WeaponAttachment>(4u);
    const auto fill = m_stream.LoadWithFill(0xA4u);
    const auto* b = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));
    std::memcpy(loaded->source.data(), b, loaded->source.size());
    auto ptr = [&](auto*& destination, const std::size_t offset)
    {
        destination = Pointer<std::remove_pointer_t<std::remove_reference_t<decltype(destination)>>>(b + offset);
        m_stream.AddPointerLookup(&destination, fill.BlockBuffer(offset));
    };
    ptr(loaded->szInternalName, 0x00u);
    ptr(loaded->szDisplayName, 0x04u);
    loaded->type = U32(b + 0x08u);
    loaded->weaponType = U32(b + 0x0Cu);
    loaded->weapClass = U32(b + 0x10u);
    ptr(loaded->worldModels, 0x14u);
    ptr(loaded->viewModels, 0x18u);
    ptr(loaded->reticleViewModels, 0x1Cu);
    ptr(loaded->ammoGeneral, 0x20u);
    ptr(loaded->sight, 0x24u);
    ptr(loaded->reload, 0x28u);
    ptr(loaded->addOns, 0x2Cu);
    ptr(loaded->general, 0x30u);
    ptr(loaded->aimAssist, 0x34u);
    ptr(loaded->ammunition, 0x38u);
    ptr(loaded->damage, 0x3Cu);
    ptr(loaded->locationDamage, 0x40u);
    ptr(loaded->idleSettings, 0x44u);
    ptr(loaded->adsSettings, 0x48u);
    ptr(loaded->adsSettingsMain, 0x4Cu);
    ptr(loaded->hipSpread, 0x50u);
    ptr(loaded->gunKick, 0x54u);
    ptr(loaded->viewKick, 0x58u);
    ptr(loaded->adsOverlay, 0x5Cu);
    ptr(loaded->ui, 0x60u);
    ptr(loaded->rumbles, 0x64u);
    ptr(loaded->projectile, 0x68u);
    for (std::size_t i = 0u; i < loaded->scales.size(); ++i)
        loaded->scales[i] = F32(b + 0x6Cu + i * 4u);
    loaded->loadIndex = U32(b + 0x9Cu);
    loaded->hideIronSightsWithThisAttachment = b[0xA0u] != 0u;
    loaded->shareAmmoWithAlt = b[0xA1u] != 0u;

    BlockScope virtualBlock(m_stream, XFILE_BLOCK_VIRTUAL);
    varXString = &loaded->szInternalName;
    LoadXString(false);
    varXString = &loaded->szDisplayName;
    LoadXString(false);
    LoadModels(loaded->worldModels, b + 0x14u, 16u);
    LoadModels(loaded->viewModels, b + 0x18u, 16u);
    LoadModels(loaded->reticleViewModels, b + 0x1Cu, 8u);
    LoadChild(loaded->ammoGeneral, b + 0x20u);
    LoadChild(loaded->sight, b + 0x24u);
    LoadChild(loaded->reload, b + 0x28u);
    LoadChild(loaded->addOns, b + 0x2Cu);
    LoadChild(loaded->general, b + 0x30u);
    LoadChild(loaded->aimAssist, b + 0x34u);
    LoadChild(loaded->ammunition, b + 0x38u);
    LoadChild(loaded->damage, b + 0x3Cu);
    LoadChild(loaded->locationDamage, b + 0x40u);
    LoadChild(loaded->idleSettings, b + 0x44u);
    LoadChild(loaded->adsSettings, b + 0x48u);
    LoadChild(loaded->adsSettingsMain, b + 0x4Cu);
    LoadChild(loaded->hipSpread, b + 0x50u);
    LoadChild(loaded->gunKick, b + 0x54u);
    LoadChild(loaded->viewKick, b + 0x58u);
    LoadChild(loaded->adsOverlay, b + 0x5Cu);
    LoadChild(loaded->ui, b + 0x60u);
    LoadChild(loaded->rumbles, b + 0x64u);
    LoadChild(loaded->projectile, b + 0x68u);
    virtualBlock.Close();
    auto* copy = m_memory.Alloc<WeaponAttachment>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info =
        static_cast<XAssetInfo<WeaponAttachment>*>(LinkAsset(copy->szInternalName, copy, std::move(m_dependencies), {}, std::move(m_sound_references)));
    *asset = m_asset_info->Asset();
}

void Loader_WeaponAttachment::LoadModels(XModel**& models, const std::uint8_t* source, const std::size_t count)
{
    if (!models)
        return;
    if (GetZonePointerType(models) != ZonePointerType::FOLLOWING)
    {
        models = static_cast<XModel**>(m_stream.ConvertOffsetToPointerLookup(models).Expect());
        return;
    }
    m_stream.Alloc(4u);
    const auto roots = m_stream.LoadWithFill(count * 4u);
    models = m_memory.Alloc<XModel*>(count ? count : 1u);
    m_stream.AddPointerLookup(models, roots.BlockBuffer(0u));
    for (std::size_t i = 0u; i < count; ++i)
    {
        const auto* p = static_cast<const std::uint8_t*>(roots.BlockBuffer(i * 4u));
        models[i] = Pointer<XModel>(p);
        m_stream.AddPointerLookup(&models[i], p);
        LoadModel(models[i], p);
    }
}

void Loader_WeaponAttachment::LoadModel(XModel*& model, const std::uint8_t* selector)
{
    if (!model)
        return;
    m_stream.AddPointerLookup(&model, selector);
    Loader_XModel loader(m_zone, m_stream, m_context);
    if (auto* info = loader.Load(&model))
        m_dependencies.push_back(info);
}

void Loader_WeaponAttachment::LoadMaterial(Material*& material, const std::uint8_t* selector)
{
    if (!material)
        return;
    m_stream.AddPointerLookup(&material, selector);
    Loader_Material loader(m_zone, m_stream, m_context);
    if (auto* info = loader.Load(&material))
        m_dependencies.push_back(info);
}

void Loader_WeaponAttachment::LoadEffect(FxEffectDef*& effect, const std::uint8_t* selector)
{
    if (!effect)
        return;
    m_stream.AddPointerLookup(&effect, selector);
    Loader_FxEffectDef loader(m_zone, m_stream, m_context);
    if (auto* info = loader.Load(&effect))
        m_dependencies.push_back(info);
}

#define ATT_CHILD(T, SIZE, ALIGN, BODY)                                                                                                                        \
    void Loader_WeaponAttachment::LoadChild(T*& child, const std::uint8_t* selector)                                                                           \
    {                                                                                                                                                          \
        if (!child)                                                                                                                                            \
            return;                                                                                                                                            \
        child = m_stream.AllocOutOfBlock<T>(ALIGN);                                                                                                            \
        const auto fill = m_stream.LoadWithFill(SIZE);                                                                                                         \
        std::memcpy(child->source.data(), fill.BlockBuffer(0u), SIZE);                                                                                         \
        BODY                                                                                                                                                   \
    }

ATT_CHILD(
    AttAmmoGeneral, 0x18u, 4u, child->tracerType = Pointer<TracerDef>(static_cast<const std::uint8_t*>(fill.BlockBuffer(0x10u)));
    m_stream.AddPointerLookup(&child->tracerType, fill.BlockBuffer(0x10u));
    if (child->tracerType) {
        Loader_TracerDef l(m_zone, m_stream, m_context);
        if (auto* i = l.Load(&child->tracerType))
            m_dependencies.push_back(i);
    })
ATT_CHILD(AttSight, 0x07u, 2u, )
ATT_CHILD(AttReload, 0x02u, 2u, )
ATT_CHILD(AttAddOns, 0x02u, 2u, )
ATT_CHILD(AttGeneral, 0x20u, 4u, child->reticleCenter = Pointer<Material>(static_cast<const std::uint8_t*>(fill.BlockBuffer(8u)));
          child->reticleSide = Pointer<Material>(static_cast<const std::uint8_t*>(fill.BlockBuffer(12u)));
          m_stream.AddPointerLookup(&child->reticleCenter, fill.BlockBuffer(8u));
          m_stream.AddPointerLookup(&child->reticleSide, fill.BlockBuffer(12u));
          LoadMaterial(child->reticleCenter, static_cast<const std::uint8_t*>(fill.BlockBuffer(8u)));
          LoadMaterial(child->reticleSide, static_cast<const std::uint8_t*>(fill.BlockBuffer(12u)));)
ATT_CHILD(AttAimAssist, 0x0Cu, 4u, )
ATT_CHILD(AttAmmunition, 0x18u, 4u, )
ATT_CHILD(AttDamage, 0x1Cu, 4u, )
ATT_CHILD(AttLocationDamage, 0x4Cu, 4u, )
ATT_CHILD(AttIdleSettings, 0x18u, 4u, )
ATT_CHILD(AttADSSettings, 0x38u, 4u, )
ATT_CHILD(AttHipSpread, 0x30u, 4u, )
ATT_CHILD(AttGunKick, 0x50u, 4u, )
ATT_CHILD(AttViewKick, 0x28u, 4u, )
ATT_CHILD(AttADSOverlay, 0x28u, 4u, child->shader = Pointer<Material>(static_cast<const std::uint8_t*>(fill.BlockBuffer(0u)));
          child->shaderLowRes = Pointer<Material>(static_cast<const std::uint8_t*>(fill.BlockBuffer(4u)));
          child->shaderEMP = Pointer<Material>(static_cast<const std::uint8_t*>(fill.BlockBuffer(8u)));
          child->shaderEMPLowRes = Pointer<Material>(static_cast<const std::uint8_t*>(fill.BlockBuffer(12u)));
          m_stream.AddPointerLookup(&child->shader, fill.BlockBuffer(0u));
          m_stream.AddPointerLookup(&child->shaderLowRes, fill.BlockBuffer(4u));
          m_stream.AddPointerLookup(&child->shaderEMP, fill.BlockBuffer(8u));
          m_stream.AddPointerLookup(&child->shaderEMPLowRes, fill.BlockBuffer(12u));
          LoadMaterial(child->shader, static_cast<const std::uint8_t*>(fill.BlockBuffer(0u)));
          LoadMaterial(child->shaderLowRes, static_cast<const std::uint8_t*>(fill.BlockBuffer(4u)));
          LoadMaterial(child->shaderEMP, static_cast<const std::uint8_t*>(fill.BlockBuffer(8u)));
          LoadMaterial(child->shaderEMPLowRes, static_cast<const std::uint8_t*>(fill.BlockBuffer(12u)));)
ATT_CHILD(AttUI, 0x14u, 4u, child->dpadIcon = Pointer<Material>(static_cast<const std::uint8_t*>(fill.BlockBuffer(0u)));
          child->ammoCounterIcon = Pointer<Material>(static_cast<const std::uint8_t*>(fill.BlockBuffer(4u)));
          m_stream.AddPointerLookup(&child->dpadIcon, fill.BlockBuffer(0u));
          m_stream.AddPointerLookup(&child->ammoCounterIcon, fill.BlockBuffer(4u));
          LoadMaterial(child->dpadIcon, static_cast<const std::uint8_t*>(fill.BlockBuffer(0u)));
          LoadMaterial(child->ammoCounterIcon, static_cast<const std::uint8_t*>(fill.BlockBuffer(4u)));)
ATT_CHILD(AttRumbles, 0x08u, 4u, child->fireRumble = Pointer<const char>(static_cast<const std::uint8_t*>(fill.BlockBuffer(0u)));
          child->meleeImpactRumble = Pointer<const char>(static_cast<const std::uint8_t*>(fill.BlockBuffer(4u)));
          m_stream.AddPointerLookup(&child->fireRumble, fill.BlockBuffer(0u));
          m_stream.AddPointerLookup(&child->meleeImpactRumble, fill.BlockBuffer(4u));
          varXString = &child->fireRumble;
          LoadXString(false);
          varXString = &child->meleeImpactRumble;
          LoadXString(false);)

ATT_CHILD(AttProjectile, 0x5Cu, 4u, child->projectileModel = Pointer<XModel>(static_cast<const std::uint8_t*>(fill.BlockBuffer(0x20u)));
          child->projExplosionEffect = Pointer<FxEffectDef>(static_cast<const std::uint8_t*>(fill.BlockBuffer(0x28u)));
          child->projDudEffect = Pointer<FxEffectDef>(static_cast<const std::uint8_t*>(fill.BlockBuffer(0x34u)));
          child->projTrailEffect = Pointer<FxEffectDef>(static_cast<const std::uint8_t*>(fill.BlockBuffer(0x4Cu)));
          child->projIgnitionEffect = Pointer<FxEffectDef>(static_cast<const std::uint8_t*>(fill.BlockBuffer(0x54u)));
          m_stream.AddPointerLookup(&child->projectileModel, fill.BlockBuffer(0x20u));
          m_stream.AddPointerLookup(&child->projExplosionEffect, fill.BlockBuffer(0x28u));
          m_stream.AddPointerLookup(&child->projDudEffect, fill.BlockBuffer(0x34u));
          m_stream.AddPointerLookup(&child->projTrailEffect, fill.BlockBuffer(0x4Cu));
          m_stream.AddPointerLookup(&child->projIgnitionEffect, fill.BlockBuffer(0x54u));
          LoadModel(child->projectileModel, static_cast<const std::uint8_t*>(fill.BlockBuffer(0x20u)));
          LoadEffect(child->projExplosionEffect, static_cast<const std::uint8_t*>(fill.BlockBuffer(0x28u)));
          LoadSoundUnion(child->projExplosionSound, static_cast<const std::uint8_t*>(fill.BlockBuffer(0x30u)));
          LoadEffect(child->projDudEffect, static_cast<const std::uint8_t*>(fill.BlockBuffer(0x34u)));
          LoadSoundUnion(child->projDudSound, static_cast<const std::uint8_t*>(fill.BlockBuffer(0x38u)));
          LoadEffect(child->projTrailEffect, static_cast<const std::uint8_t*>(fill.BlockBuffer(0x4Cu)));
          LoadEffect(child->projIgnitionEffect, static_cast<const std::uint8_t*>(fill.BlockBuffer(0x54u)));
          LoadSoundUnion(child->projIgnitionSound, static_cast<const std::uint8_t*>(fill.BlockBuffer(0x58u)));)

#undef ATT_CHILD

void Loader_WeaponAttachment::LoadSoundUnion(SoundAliasCustom& value, const std::uint8_t* selector)
{
    // The shared TU24 0x82315180 helper cannot register the enclosing union slot:
    // a caller's slot may live in another block than the helper's current block
    // (Vehicle reads it from the TEMP root). This record's projectile child is
    // loaded inside VIRTUAL, so the slot is in the helper's block and its
    // in-place rewrite can be registered here, before the field is populated.
    if (U32(selector) == 0xFFFFFFFFu)
        m_stream.AddPointerLookup(&value.name, selector);

    // Shared TU24 0x82315180 wire helper. The selector semantics live there so
    // Vehicle and any other IW5Xenon record with SndAliasCustom slots reuse the
    // exact machine behaviour instead of a per-loader copy.
    Loader_SndAliasCustom loader(m_zone, m_stream, m_context);
    loader.Load(value, selector, m_dependencies, m_sound_references);
}
