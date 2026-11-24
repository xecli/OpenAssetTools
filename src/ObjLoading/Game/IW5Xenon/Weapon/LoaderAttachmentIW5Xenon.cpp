#include "LoaderAttachmentIW5Xenon.h"

#include "Game/IW5/Weapon/JsonWeaponAttachment.h"
#include "Game/IW5/Weapon/LoaderAttachmentIW5.h"
#include "Game/IW5Xenon/InfoString/InfoStringToStructConverterIW5Xenon.h"
#include "Game/IW5Xenon/Weapon/ScalarFieldsIW5Xenon.h"
#include "Utils/Logging/Log.h"
#include "Weapon/AttachmentCommon.h"

#include <iterator>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>

using namespace IW5Xenon;

// Attachments are read from the IW5 attachment JSON, like on PC, into an IW5 attachment that references IW5 Xbox 360
// assets. That attachment is then written to the IW5 Xbox 360 records: the scalars of each record at their record
// offsets and the references as IW5 Xbox 360 assets.
namespace
{
    constexpr attachment::ReferencedAssetTypes XENON_ASSET_TYPES{
        .tracer = ASSET_TYPE_TRACER,
        .material = ASSET_TYPE_MATERIAL,
        .fx = ASSET_TYPE_FX,
        .sound = ASSET_TYPE_SOUND,
        .xmodel = ASSET_TYPE_XMODEL,
    };

    template<typename Out, typename In> Out* ConvertChild(In* in, MemoryManager& memory)
    {
        if (!in)
            return nullptr;

        auto* out = memory.Alloc<Out>();
        scalar_fields::WriteScalars(*in, out->source.data());
        return out;
    }

    // The optional "nullFields" of the IW5 Xbox 360 attachment JSON: pointer fields the record holds as null although the
    // JSON form writes them as empty values (the default attachment). Without it they are created as for any attachment.
    bool ApplyNullFields(const std::string& assetName, const std::string& content, WeaponAttachment& record)
    {
        const auto jRoot = nlohmann::json::parse(content, nullptr, false);
        if (jRoot.is_discarded() || !jRoot.is_object() || !jRoot.contains("nullFields"))
            return true;

        const auto& jFields = jRoot["nullFields"];
        if (!jFields.is_array())
        {
            con::error("Attachment \"{}\": nullFields must be an array", assetName);
            return false;
        }

        for (const auto& jField : jFields)
        {
            const auto field = jField.is_string() ? jField.get<std::string>() : std::string();
            if (field == "displayName")
                record.szDisplayName = nullptr;
            else if (field == "worldModels")
                record.worldModels = nullptr;
            else if (field == "viewModels")
                record.viewModels = nullptr;
            else
            {
                con::error("Attachment \"{}\": unknown null field \"{}\"", assetName, field);
                return false;
            }
        }

        return true;
    }

    class AttachmentLoader final : public AssetCreator<AssetAttachment>
    {
    public:
        AttachmentLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto file = m_search_path.Open(attachment::GetJsonFileNameForAssetName(assetName));
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            IW5::WeaponAttachment pcAttachment{};
            pcAttachment.szInternalName = m_memory.Dup(assetName.c_str());

            const std::string content((std::istreambuf_iterator<char>(*file.m_stream)), std::istreambuf_iterator<char>());
            std::istringstream stream(content);
            AssetRegistration<AssetAttachment> registration(assetName);
            if (!attachment::LoadJsonIW5(stream, m_memory, context, registration, pcAttachment, XENON_ASSET_TYPES))
            {
                con::error("Failed to load attachment \"{}\"", assetName);
                return AssetCreationResult::Failure();
            }

            auto* record = attachment::ConvertToIW5Xenon(pcAttachment, m_memory);
            if (!ApplyNullFields(assetName, content, *record))
                return AssetCreationResult::Failure();

            registration.SetAsset(record);
            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        }

    private:
        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace attachment
{
    WeaponAttachment* ConvertToIW5Xenon(IW5::WeaponAttachment& in, MemoryManager& memory)
    {
        auto* out = memory.Alloc<WeaponAttachment>();
        scalar_fields::WriteScalars(in, out->source.data());

        out->szInternalName = in.szInternalName;
        out->szDisplayName = in.szDisplayName;
        out->type = static_cast<std::uint32_t>(in.type);
        out->weaponType = static_cast<std::uint32_t>(in.weaponType);
        out->weapClass = static_cast<std::uint32_t>(in.weapClass);
        // Stock attachments always hold their world and view model arrays, empty ones included, while the reticle view
        // model array is only present when it has a model.
        out->worldModels = in.worldModels ? reinterpret_cast<XModel**>(in.worldModels) : memory.Alloc<XModel*>(IW5::ATTACHMENT_WORLD_MODEL_COUNT);
        out->viewModels = in.viewModels ? reinterpret_cast<XModel**>(in.viewModels) : memory.Alloc<XModel*>(IW5::ATTACHMENT_VIEW_MODEL_COUNT);
        out->reticleViewModels = reinterpret_cast<XModel**>(in.reticleViewModels);

        if ((out->ammoGeneral = ConvertChild<AttAmmoGeneral>(in.ammoGeneral, memory)))
            out->ammoGeneral->tracerType = ToXenon<TracerDef>(in.ammoGeneral->tracerType);
        out->sight = ConvertChild<AttSight>(static_cast<IW5::AttSight*>(in.sight), memory);
        out->reload = ConvertChild<AttReload>(in.reload, memory);
        out->addOns = ConvertChild<AttAddOns>(in.addOns, memory);
        if ((out->general = ConvertChild<AttGeneral>(in.general, memory)))
        {
            out->general->reticleCenter = ToXenon<Material>(in.general->reticleCenter);
            out->general->reticleSide = ToXenon<Material>(in.general->reticleSide);
        }
        out->aimAssist = ConvertChild<AttAimAssist>(in.aimAssist, memory);
        out->ammunition = ConvertChild<AttAmmunition>(in.ammunition, memory);
        out->damage = ConvertChild<AttDamage>(in.damage, memory);
        out->locationDamage = ConvertChild<AttLocationDamage>(in.locationDamage, memory);
        out->idleSettings = ConvertChild<AttIdleSettings>(in.idleSettings, memory);
        out->adsSettings = ConvertChild<AttADSSettings>(in.adsSettings, memory);
        out->adsSettingsMain = ConvertChild<AttADSSettings>(in.adsSettingsMain, memory);
        out->hipSpread = ConvertChild<AttHipSpread>(in.hipSpread, memory);
        out->gunKick = ConvertChild<AttGunKick>(in.gunKick, memory);
        out->viewKick = ConvertChild<AttViewKick>(in.viewKick, memory);
        if ((out->adsOverlay = ConvertChild<AttADSOverlay>(in.adsOverlay, memory)))
        {
            out->adsOverlay->shader = ToXenon<Material>(in.adsOverlay->overlay.shader);
            out->adsOverlay->shaderLowRes = ToXenon<Material>(in.adsOverlay->overlay.shaderLowRes);
            out->adsOverlay->shaderEMP = ToXenon<Material>(in.adsOverlay->overlay.shaderEMP);
            out->adsOverlay->shaderEMPLowRes = ToXenon<Material>(in.adsOverlay->overlay.shaderEMPLowRes);
        }
        if ((out->ui = ConvertChild<AttUI>(in.ui, memory)))
        {
            out->ui->dpadIcon = ToXenon<Material>(in.ui->dpadIcon);
            out->ui->ammoCounterIcon = ToXenon<Material>(in.ui->ammoCounterIcon);
        }
        if ((out->rumbles = ConvertChild<AttRumbles>(in.rumbles, memory)))
        {
            out->rumbles->fireRumble = in.rumbles->fireRumble;
            out->rumbles->meleeImpactRumble = in.rumbles->meleeImpactRumble;
        }
        if ((out->projectile = ConvertChild<AttProjectile>(in.projectile, memory)))
        {
            const auto& projectile = *in.projectile;
            out->projectile->projectileModel = ToXenon<XModel>(projectile.projectileModel);
            out->projectile->projExplosionEffect = ToXenon<FxEffectDef>(projectile.projExplosionEffect);
            out->projectile->projDudEffect = ToXenon<FxEffectDef>(projectile.projDudEffect);
            out->projectile->projTrailEffect = ToXenon<FxEffectDef>(projectile.projTrailEffect);
            out->projectile->projIgnitionEffect = ToXenon<FxEffectDef>(projectile.projIgnitionEffect);
            out->projectile->projExplosionSound = ToXenonSound(projectile.projExplosionSound, memory);
            out->projectile->projDudSound = ToXenonSound(projectile.projDudSound, memory);
            out->projectile->projIgnitionSound = ToXenonSound(projectile.projIgnitionSound, memory);
        }

        out->loadIndex = static_cast<std::uint32_t>(in.loadIndex);
        out->hideIronSightsWithThisAttachment = in.hideIronSightsWithThisAttachment;
        out->shareAmmoWithAlt = in.shareAmmoWithAlt;
        out->scales = {
            in.ammunitionScale,
            in.damageScale,
            in.damageScaleMin,
            in.stateTimersScale,
            in.fireTimersScale,
            in.idleSettingsScale,
            in.adsSettingsScale,
            in.adsSettingsScaleMain,
            in.hipSpreadScale,
            in.gunKickScale,
            in.viewKickScale,
            in.viewCenterScale,
        };

        return out;
    }

    std::unique_ptr<AssetCreator<AssetAttachment>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<AttachmentLoader>(memory, searchPath);
    }
} // namespace attachment
