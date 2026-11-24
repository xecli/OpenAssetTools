#include "LoaderWeaponIW5Xenon.h"

#include "Game/IW5/ObjConstantsIW5.h"
#include "Game/IW5/Weapon/WeaponFields.h"
#include "Game/IW5Xenon/InfoString/InfoStringLoaderIW5Xenon.h"
#include "Game/IW5Xenon/InfoString/InfoStringToStructConverterIW5Xenon.h"
#include "Game/IW5Xenon/Weapon/FireAnimLengthIW5Xenon.h"
#include "Game/IW5Xenon/Weapon/ScalarFieldsIW5Xenon.h"
#include "Parsing/Graph2D/Graph2DReader.h"
#include "Pool/GlobalAssetPool.h"
#include "Utils/Logging/Log.h"
#include "Weapon/WeaponCommon.h"

#include <cassert>
#include <charconv>
#include <cstring>
#include <format>
#include <limits>
#include <memory>
#include <string>
#include <type_traits>
#include <unordered_map>

using namespace IW5;
using IW5Xenon::ToXenon;

// Weapons are read with the IW5 field table into an IW5 WeaponFullDef, like on PC, with the IW5 converter's handling of
// every weapon field, but the referenced assets are IW5 Xbox 360 assets. The IW5 weapon is then written to the IW5 Xbox
// 360 WeaponCompleteDef and WeaponDef records: the scalars at their record offsets and the references as IW5 Xbox 360
// assets.
namespace
{
    class InfoStringToWeaponConverter final : public IW5Xenon::InfoStringToStructConverter
    {
        bool ConvertHideTags(const cspField_t& field, const std::string& value)
        {
            std::vector<std::string> valueArray;
            if (!ParseAsArray(value, valueArray))
            {
                con::error("Failed to parse hide tags as array");
                return false;
            }

            if (valueArray.size() > std::extent_v<decltype(WeaponFullDef::hideTags)>)
            {
                con::error("Cannot have more than {} hide tags!", std::extent_v<decltype(WeaponFullDef::hideTags)>);
                return false;
            }

            auto* hideTags = reinterpret_cast<scr_string_t*>(reinterpret_cast<uintptr_t>(m_structure) + field.iOffset);

            if (valueArray.size() < std::extent_v<decltype(WeaponFullDef::hideTags)>)
            {
                m_registration.AddScriptString(m_zone_script_strings.AddOrGetScriptString(nullptr));
            }

            auto currentHideTag = 0u;
            for (; currentHideTag < valueArray.size(); currentHideTag++)
            {
                const auto& currentValue = valueArray[currentHideTag];
                const auto scrString =
                    !currentValue.empty() ? m_zone_script_strings.AddOrGetScriptString(currentValue) : m_zone_script_strings.AddOrGetScriptString(nullptr);
                hideTags[currentHideTag] = scrString;
                m_registration.AddScriptString(scrString);
            }

            for (; currentHideTag < std::extent_v<decltype(WeaponFullDef::hideTags)>; currentHideTag++)
            {
                hideTags[currentHideTag] = m_zone_script_strings.GetScriptString(nullptr);
            }

            return true;
        }

        [[nodiscard]] bool ConvertPerSurfaceTypeSound(const cspField_t& field, const std::string& value) const
        {
            auto** perSurfaceTypeSound = reinterpret_cast<SndAliasCustom**>(reinterpret_cast<uintptr_t>(m_structure) + field.iOffset);
            if (value.empty())
            {
                *perSurfaceTypeSound = nullptr;
                return true;
            }

            *perSurfaceTypeSound = m_memory.Alloc<SndAliasCustom>(SURF_TYPE_COUNT);
            for (auto i = 0u; i < SURF_TYPE_COUNT; i++)
            {
                const auto currentPerSurfaceTypeSound = value + surfaceTypeSoundSuffixes[i];

                (*perSurfaceTypeSound)[i].name = m_memory.Alloc<snd_alias_list_name>();
                (*perSurfaceTypeSound)[i].name->soundName = m_memory.Dup(currentPerSurfaceTypeSound.c_str());
            }

            return true;
        }

        [[nodiscard]] bool ConvertNoteTrackMap(const cspField_t& field, const std::string& value, const char* mapName, const size_t keyAndValueCount)
        {
            std::vector<std::array<std::string, 2>> pairs;
            if (!ParseAsArray(value, pairs))
            {
                con::error("Failed to parse notetrack{}map as pairs", mapName);
                return false;
            }

            if (pairs.size() > std::extent_v<decltype(WeaponFullDef::notetrackSoundMapKeys)>)
            {
                con::error("Cannot have more than {} notetrack{}map entries!", std::extent_v<decltype(WeaponFullDef::notetrackSoundMapKeys)>, mapName);
                return false;
            }

            auto* keys = reinterpret_cast<scr_string_t*>(reinterpret_cast<uintptr_t>(m_structure) + field.iOffset);
            auto* values = &keys[keyAndValueCount];
            auto currentEntryNum = 0u;

            if (pairs.size() < keyAndValueCount)
            {
                m_registration.AddScriptString(m_zone_script_strings.AddOrGetScriptString(nullptr));
            }

            for (; currentEntryNum < pairs.size(); currentEntryNum++)
            {
                const auto& currentValue = pairs[currentEntryNum];
                const auto keyScriptString = !currentValue[0].empty() ? m_zone_script_strings.AddOrGetScriptString(currentValue[0])
                                                                      : m_zone_script_strings.AddOrGetScriptString(nullptr);
                const auto valueScriptString = !currentValue[1].empty() ? m_zone_script_strings.AddOrGetScriptString(currentValue[1])
                                                                        : m_zone_script_strings.AddOrGetScriptString(nullptr);

                keys[currentEntryNum] = keyScriptString;
                m_registration.AddScriptString(keyScriptString);

                values[currentEntryNum] = valueScriptString;
                m_registration.AddScriptString(valueScriptString);
            }

            for (; currentEntryNum < keyAndValueCount; currentEntryNum++)
            {
                const auto emptyScr = m_zone_script_strings.GetScriptString(nullptr);
                keys[currentEntryNum] = emptyScr;
                values[currentEntryNum] = emptyScr;
            }

            return true;
        }

        bool ConvertAnimName(const cspField_t& field, const std::string& value)
        {
            if (ConvertString(value, field.iOffset))
            {
                if (!value.empty())
                    m_registration.AddIndirectAssetReference(m_context.LoadIndirectAssetReference<IW5Xenon::AssetXAnim>(value));

                return true;
            }

            return false;
        }

        bool ConvertAttachments(const std::string& value)
        {
            std::vector<std::string> valueArray;
            if (!ParseAsArray(value, valueArray))
            {
                con::error("Failed to parse attachments as array");
                return false;
            }

            auto currentScope = 0u;
            auto currentUnderBarrel = 0u;
            auto currentOther = 0u;
            for (const auto& attachmentName : valueArray)
            {
                auto* attachmentInfo = m_context.LoadDependency<IW5Xenon::AssetAttachment>(attachmentName);
                if (!attachmentInfo)
                    return false;
                m_registration.AddDependency(attachmentInfo);
                auto* attachment = reinterpret_cast<WeaponAttachment*>(attachmentInfo->Asset());
                const auto attachmentType = static_cast<AttachmentType>(attachmentInfo->Asset()->type);

                if (attachmentType == ATTACHMENT_SCOPE)
                {
                    if (currentScope >= std::extent_v<decltype(WeaponFullDef::scopes)>)
                    {
                        con::error("Cannot have more than {} scopes", std::extent_v<decltype(WeaponFullDef::scopes)>);
                        return false;
                    }

                    m_weapon.scopes[currentScope++] = attachment;
                }
                else if (attachmentType == ATTACHMENT_UNDERBARREL)
                {
                    if (currentUnderBarrel >= std::extent_v<decltype(WeaponFullDef::underBarrels)>)
                    {
                        con::error("Cannot have more than {} under barrels", std::extent_v<decltype(WeaponFullDef::underBarrels)>);
                        return false;
                    }

                    m_weapon.underBarrels[currentUnderBarrel++] = attachment;
                }
                else if (attachmentType == ATTACHMENT_OTHER)
                {
                    if (currentOther >= std::extent_v<decltype(WeaponFullDef::others)>)
                    {
                        con::error("Cannot have more than {} other attachments", std::extent_v<decltype(WeaponFullDef::others)>);
                        return false;
                    }

                    m_weapon.others[currentOther++] = attachment;
                }
            }

            return true;
        }

        bool ConvertAnimOverrides(const std::string& value)
        {
            std::vector<std::array<std::string, 7>> valueArray;
            if (!ParseAsArray(value, valueArray))
            {
                con::error("Failed to parse anim overrides as array");
                return false;
            }

            auto* animOverrides = m_memory.Alloc<AnimOverrideEntry>(valueArray.size());

            auto i = 0u;
            for (const auto& overrideValues : valueArray)
            {
                auto& animOverride = animOverrides[i++];

                if (!ParseSingleWeaponAttachment(overrideValues[0], animOverride.attachment1))
                    return false;

                if (!ParseSingleWeaponAttachment(overrideValues[1], animOverride.attachment2))
                    return false;

                if (!ParseAnimFile(overrideValues[2], animOverride.animTreeType))
                    return false;

                ParseAnim(overrideValues[3], animOverride.overrideAnim);
                ParseAnim(overrideValues[4], animOverride.altmodeAnim);

                if (!ParseInt(overrideValues[5], animOverride.animTime))
                    return false;

                if (!ParseInt(overrideValues[6], animOverride.altTime))
                    return false;
            }

            m_weapon.weapCompleteDef.animOverrides = animOverrides;
            m_weapon.weapCompleteDef.numAnimOverrides = static_cast<unsigned>(valueArray.size());

            return true;
        }

        bool ConvertSoundOverrides(const std::string& value)
        {
            std::vector<std::array<std::string, 5>> valueArray;
            if (!ParseAsArray(value, valueArray))
            {
                con::error("Failed to parse sound overrides as array");
                return false;
            }

            auto* soundOverrides = m_memory.Alloc<SoundOverrideEntry>(valueArray.size());

            auto i = 0u;
            for (const auto& overrideValues : valueArray)
            {
                auto& soundOverride = soundOverrides[i++];

                if (!ParseSingleWeaponAttachment(overrideValues[0], soundOverride.attachment1))
                    return false;

                if (!ParseSingleWeaponAttachment(overrideValues[1], soundOverride.attachment2))
                    return false;

                if (!ParseSoundType(overrideValues[2], soundOverride.soundType))
                    return false;

                ParseSoundAlias(overrideValues[3], soundOverride.overrideSound);
                ParseSoundAlias(overrideValues[4], soundOverride.altmodeSound);
            }

            m_weapon.weapCompleteDef.soundOverrides = soundOverrides;
            m_weapon.weapCompleteDef.numSoundOverrides = static_cast<unsigned>(valueArray.size());

            return true;
        }

        bool ConvertFxOverrides(const std::string& value)
        {
            std::vector<std::array<std::string, 5>> valueArray;
            if (!ParseAsArray(value, valueArray))
            {
                con::error("Failed to parse attachments as array");
                return false;
            }

            auto* fxOverrides = m_memory.Alloc<FxOverrideEntry>(valueArray.size());

            auto i = 0u;
            for (const auto& overrideValues : valueArray)
            {
                auto& fxOverride = fxOverrides[i++];

                if (!ParseSingleWeaponAttachment(overrideValues[0], fxOverride.attachment1))
                    return false;

                if (!ParseSingleWeaponAttachment(overrideValues[1], fxOverride.attachment2))
                    return false;

                if (!ParseFxType(overrideValues[2], fxOverride.fxType))
                    return false;

                if (!ParseFxEffectDef(overrideValues[3], fxOverride.overrideFx))
                    return false;

                if (!ParseFxEffectDef(overrideValues[4], fxOverride.altmodeFx))
                    return false;
            }

            m_weapon.weapCompleteDef.fxOverrides = fxOverrides;
            m_weapon.weapCompleteDef.numFxOverrides = static_cast<unsigned>(valueArray.size());

            return true;
        }

        bool ConvertReloadOverrides(const std::string& value)
        {
            std::vector<std::array<std::string, 3>> valueArray;
            if (!ParseAsArray(value, valueArray))
            {
                con::error("Failed to parse reload overrides as array");
                return false;
            }

            auto* reloadOverrides = m_memory.Alloc<ReloadStateTimerEntry>(valueArray.size());

            auto i = 0u;
            for (const auto& overrideValues : valueArray)
            {
                auto& reloadOverride = reloadOverrides[i++];

                if (!ParseSingleWeaponAttachment(overrideValues[0], reloadOverride.attachment))
                    return false;

                reloadOverride.unused = 0u;

                if (!ParseInt(overrideValues[1], reloadOverride.reloadAddTime))
                    return false;

                if (!ParseInt(overrideValues[2], reloadOverride.reloadStartAddTime))
                    return false;
            }

            m_weapon.weapCompleteDef.reloadOverrides = reloadOverrides;
            m_weapon.weapCompleteDef.numReloadStateTimerOverrides = static_cast<unsigned>(valueArray.size());

            return true;
        }

        bool ConvertNoteTrackOverrides(const std::string& value)
        {
            std::vector<std::array<std::string, 3>> valueArray;
            if (!ParseAsArray(value, valueArray))
            {
                con::error("Failed to parse note track overrides as array");
                return false;
            }

            std::vector<NoteTrackToSoundEntry> overrideVector;
            NoteTrackToSoundEntry currentOverride;
            auto currentOverrideKeyOffset = 0u;
            currentOverride.unused = 0u;
            std::string lastAttachment;

            // The overrides of one attachment are one entry: a new entry starts with the first line and with each line
            // naming another attachment than the line before.
            auto first = true;
            for (const auto& overrideValues : valueArray)
            {
                if (first || lastAttachment != overrideValues[0])
                {
                    first = false;
                    if (currentOverrideKeyOffset > 0u)
                        overrideVector.emplace_back(currentOverride);

                    if (!ParseSingleWeaponAttachment(overrideValues[0], currentOverride.attachment))
                        return false;

                    currentOverride.notetrackSoundMapKeys = m_memory.Alloc<ScriptString>(24u);
                    currentOverride.notetrackSoundMapValues = m_memory.Alloc<ScriptString>(24u);
                    lastAttachment = overrideValues[0];
                    currentOverrideKeyOffset = 0u;
                }

                if (currentOverrideKeyOffset >= 24u)
                {
                    con::error("Cannot have more than {} note track overrides per attachment", 24u);
                    return false;
                }

                ParseScriptString(overrideValues[1], currentOverride.notetrackSoundMapKeys[currentOverrideKeyOffset]);
                ParseScriptString(overrideValues[2], currentOverride.notetrackSoundMapValues[currentOverrideKeyOffset]);
                currentOverrideKeyOffset++;
            }

            if (currentOverrideKeyOffset > 0u)
                overrideVector.emplace_back(currentOverride);

            m_weapon.weapCompleteDef.notetrackOverrides = m_memory.Alloc<NoteTrackToSoundEntry>(overrideVector.size());
            memcpy(m_weapon.weapCompleteDef.notetrackOverrides, overrideVector.data(), sizeof(NoteTrackToSoundEntry) * overrideVector.size());
            m_weapon.weapCompleteDef.numNotetrackOverrides = static_cast<unsigned>(overrideVector.size());

            return true;
        }

        bool ParseSingleWeaponAttachment(const std::string& value, WeaponAttachmentCombination& attachment)
        {
            attachment.fields = 0u;
            if (value == "none")
                return true;

            for (auto i = 0u; i < std::extent_v<decltype(WeaponFullDef::scopes)>; i++)
            {
                const auto* scope = ToXenon<const IW5Xenon::WeaponAttachment>(m_weapon.scopes[i]);
                if (scope && scope->szInternalName && value == scope->szInternalName)
                {
                    attachment.scope = static_cast<unsigned short>(i + 1);
                    return true;
                }
            }

            for (auto i = 0u; i < std::extent_v<decltype(WeaponFullDef::underBarrels)>; i++)
            {
                const auto* underBarrel = ToXenon<const IW5Xenon::WeaponAttachment>(m_weapon.underBarrels[i]);
                if (underBarrel && underBarrel->szInternalName && value == underBarrel->szInternalName)
                {
                    attachment.underBarrel = static_cast<unsigned short>(i + 1);
                    return true;
                }
            }

            for (auto i = 0u; i < std::extent_v<decltype(WeaponFullDef::others)>; i++)
            {
                const auto* other = ToXenon<const IW5Xenon::WeaponAttachment>(m_weapon.others[i]);
                if (other && other->szInternalName && value == other->szInternalName)
                {
                    attachment.other = static_cast<unsigned short>(1u << i);
                    return true;
                }
            }

            con::error("Weapon does not have attachment \"{}\"", value);
            return false;
        }

        void ParseAnim(const std::string& value, const char*& animName) const
        {
            if (value == "none")
            {
                animName = nullptr;
                return;
            }

            animName = m_memory.Dup(value.c_str());
            m_registration.AddIndirectAssetReference(m_context.LoadIndirectAssetReference<IW5Xenon::AssetXAnim>(value));
        }

        void ParseSoundAlias(const std::string& value, SndAliasCustom& soundAlias) const
        {
            if (value == "none")
            {
                soundAlias.name = nullptr;
                return;
            }

            soundAlias.name = m_memory.Alloc<snd_alias_list_name>();
            soundAlias.name->soundName = m_memory.Dup(value.c_str());
            m_registration.AddIndirectAssetReference(m_context.LoadIndirectAssetReference<IW5Xenon::AssetSound>(value));
        }

        bool ParseFxEffectDef(const std::string& value, FxEffectDef*& fx) const
        {
            if (value == "none")
            {
                fx = nullptr;
                return true;
            }

            auto* fxInfo = m_context.LoadDependency<IW5Xenon::AssetFx>(value);
            if (!fxInfo)
            {
                con::error("Failed to load fx for override \"{}\"", value);
                return false;
            }

            fx = reinterpret_cast<FxEffectDef*>(fxInfo->Asset());
            m_registration.AddDependency(fxInfo);

            return true;
        }

        static bool ParseAnimFile(const std::string& value, weapAnimFiles_t& animFile)
        {
            for (auto i = 0u; i < std::extent_v<decltype(weapAnimFilesNames)>; i++)
            {
                if (value == weapAnimFilesNames[i])
                {
                    animFile = static_cast<weapAnimFiles_t>(i);
                    return true;
                }
            }

            con::error("Unknown anim file \"{}\"", value);
            return false;
        }

        static bool ParseSoundType(const std::string& value, SoundOverrideTypes& soundType)
        {
            for (auto i = 0u; i < std::extent_v<decltype(soundOverrideTypeNames)>; i++)
            {
                if (value == soundOverrideTypeNames[i])
                {
                    soundType = static_cast<SoundOverrideTypes>(i);
                    return true;
                }
            }

            con::error("Unknown sound type \"{}\"", value);
            return false;
        }

        static bool ParseFxType(const std::string& value, FxOverrideTypes& fxType)
        {
            for (auto i = 0u; i < std::extent_v<decltype(fxOverrideTypeNames)>; i++)
            {
                if (value == fxOverrideTypeNames[i])
                {
                    fxType = static_cast<FxOverrideTypes>(i);
                    return true;
                }
            }

            con::error("Unknown fx type \"{}\"", value);
            return false;
        }

        static bool ParseInt(const std::string& value, int& out)
        {
            size_t size;
            out = std::stoi(value, &size);

            if (size != value.size())
            {
                con::error("Invalid int value: \"{}\"", value);
                return false;
            }

            return true;
        }

        void ParseScriptString(const std::string& value, ScriptString& out) const
        {
            out = m_zone_script_strings.AddOrGetScriptString(value);
            m_registration.AddScriptString(out);
        }

    protected:
        bool ConvertExtensionField(const cspField_t& field, const std::string& value) override
        {
            switch (static_cast<weapFieldType_t>(field.iFieldType))
            {
            case WFT_WEAPONTYPE:
                return ConvertEnumInt(field.szName, value, field.iOffset, szWeapTypeNames, std::extent_v<decltype(szWeapTypeNames)>);

            case WFT_WEAPONCLASS:
                return ConvertEnumInt(field.szName, value, field.iOffset, szWeapClassNames, std::extent_v<decltype(szWeapClassNames)>);

            case WFT_OVERLAYRETICLE:
                return ConvertEnumInt(field.szName, value, field.iOffset, szWeapOverlayReticleNames, std::extent_v<decltype(szWeapOverlayReticleNames)>);

            case WFT_PENETRATE_TYPE:
                return ConvertEnumInt(field.szName, value, field.iOffset, penetrateTypeNames, std::extent_v<decltype(penetrateTypeNames)>);

            case WFT_IMPACT_TYPE:
                return ConvertEnumInt(field.szName, value, field.iOffset, impactTypeNames, std::extent_v<decltype(impactTypeNames)>);

            case WFT_STANCE:
                return ConvertEnumInt(field.szName, value, field.iOffset, szWeapStanceNames, std::extent_v<decltype(szWeapStanceNames)>);

            case WFT_PROJ_EXPLOSION:
                return ConvertEnumInt(field.szName, value, field.iOffset, szProjectileExplosionNames, std::extent_v<decltype(szProjectileExplosionNames)>);

            case WFT_OFFHAND_CLASS:
                return ConvertEnumInt(field.szName, value, field.iOffset, offhandClassNames, std::extent_v<decltype(offhandClassNames)>);

            case WFT_ANIMTYPE:
                return ConvertEnumInt(field.szName, value, field.iOffset, playerAnimTypeNames, std::extent_v<decltype(playerAnimTypeNames)>);

            case WFT_ACTIVE_RETICLE_TYPE:
                return ConvertEnumInt(field.szName, value, field.iOffset, activeReticleNames, std::extent_v<decltype(activeReticleNames)>);

            case WFT_GUIDED_MISSILE_TYPE:
                return ConvertEnumInt(field.szName, value, field.iOffset, guidedMissileNames, std::extent_v<decltype(guidedMissileNames)>);

            case WFT_PER_SURFACE_TYPE_SOUND:
                return ConvertPerSurfaceTypeSound(field, value);

            case WFT_STICKINESS:
                return ConvertEnumInt(field.szName, value, field.iOffset, stickinessNames, std::extent_v<decltype(stickinessNames)>);

            case WFT_OVERLAYINTERFACE:
                return ConvertEnumInt(field.szName, value, field.iOffset, overlayInterfaceNames, std::extent_v<decltype(overlayInterfaceNames)>);

            case WFT_INVENTORYTYPE:
                return ConvertEnumInt(field.szName, value, field.iOffset, szWeapInventoryTypeNames, std::extent_v<decltype(szWeapInventoryTypeNames)>);

            case WFT_FIRETYPE:
                return ConvertEnumInt(field.szName, value, field.iOffset, szWeapFireTypeNames, std::extent_v<decltype(szWeapFireTypeNames)>);

            case WFT_AMMOCOUNTER_CLIPTYPE:
                return ConvertEnumInt(field.szName, value, field.iOffset, ammoCounterClipNames, std::extent_v<decltype(ammoCounterClipNames)>);

            case WFT_ICONRATIO_HUD:
            case WFT_ICONRATIO_PICKUP:
            case WFT_ICONRATIO_AMMOCOUNTER:
            case WFT_ICONRATIO_KILL:
            case WFT_ICONRATIO_DPAD:
                return ConvertEnumInt(field.szName, value, field.iOffset, weapIconRatioNames, std::extent_v<decltype(weapIconRatioNames)>);

            case WFT_HIDETAGS:
                return ConvertHideTags(field, value);

            case WFT_NOTETRACKSOUNDMAP:
                return ConvertNoteTrackMap(field, value, "sound", std::extent_v<decltype(WeaponFullDef::notetrackSoundMapKeys)>);

            case WFT_NOTETRACKRUMBLEMAP:
                return ConvertNoteTrackMap(field, value, "rumble", std::extent_v<decltype(WeaponFullDef::notetrackRumbleMapKeys)>);

            case WFT_ANIM_NAME:
                return ConvertAnimName(field, value);

            case WFT_ATTACHMENT:
                return ConvertAttachments(value);

            case WFT_ANIM_OVERRIDES:
                return ConvertAnimOverrides(value);

            case WFT_SOUND_OVERRIDES:
                return ConvertSoundOverrides(value);

            case WFT_FX_OVERRIDES:
                return ConvertFxOverrides(value);

            case WFT_RELOAD_OVERRIDES:
                return ConvertReloadOverrides(value);

            case WFT_NOTETRACK_OVERRIDES:
                return ConvertNoteTrackOverrides(value);

            default:
                assert(false);
                return false;
            }
        }

    public:
        InfoStringToWeaponConverter(const InfoString& infoString,
                                    WeaponFullDef& weaponFullDef,
                                    ZoneScriptStrings& zoneScriptStrings,
                                    MemoryManager& memory,
                                    AssetCreationContext& context,
                                    GenericAssetRegistration& registration,
                                    const cspField_t* fields,
                                    const size_t fieldCount)
            : IW5Xenon::InfoStringToStructConverter(infoString, &weaponFullDef, zoneScriptStrings, memory, context, registration, fields, fieldCount),
              m_weapon(weaponFullDef)
        {
        }

    private:
        WeaponFullDef& m_weapon;
    };

    void InitWeaponFullDef(WeaponFullDef& weapon)
    {
        weapon.weapCompleteDef.weapDef = &weapon.weapDef;
        weapon.weapCompleteDef.hideTags = weapon.hideTags;
        weapon.weapCompleteDef.szXAnims = weapon.szXAnims;
        weapon.weapCompleteDef.scopes = weapon.scopes;
        weapon.weapCompleteDef.underBarrels = weapon.underBarrels;
        weapon.weapCompleteDef.others = weapon.others;
        weapon.weapDef.gunXModel = weapon.gunXModel;
        weapon.weapDef.szXAnimsRightHanded = weapon.szXAnimsRightHanded;
        weapon.weapDef.szXAnimsLeftHanded = weapon.szXAnimsLeftHanded;
        weapon.weapDef.notetrackSoundMapKeys = weapon.notetrackSoundMapKeys;
        weapon.weapDef.notetrackSoundMapValues = weapon.notetrackSoundMapValues;
        weapon.weapDef.notetrackRumbleMapKeys = weapon.notetrackRumbleMapKeys;
        weapon.weapDef.notetrackRumbleMapValues = weapon.notetrackRumbleMapValues;
        weapon.weapDef.worldModel = weapon.worldModel;
        weapon.weapDef.parallelBounce = weapon.parallelBounce;
        weapon.weapDef.perpendicularBounce = weapon.perpendicularBounce;
        weapon.weapDef.locationDamageMultipliers = weapon.locationDamageMultipliers;

        for (const auto& field : weapon_fields)
        {
            if (field.iFieldType != CSPFT_STRING)
                continue;

            *reinterpret_cast<const char**>(reinterpret_cast<char*>(&weapon) + field.iOffset) = "";
        }
    }

    void CheckProjectileValues(const WeaponCompleteDef& weaponCompleteDef, const WeaponDef& weaponDef)
    {
        if (weaponDef.iProjectileSpeed <= 0)
            con::error("Projectile speed for WeapType {} must be greater than 0.0", weaponCompleteDef.szDisplayName);
        if (weaponDef.destabilizationCurvatureMax >= 1000000000.0f || weaponDef.destabilizationCurvatureMax < 0.0f)
            con::error("Destabilization angle for for WeapType {} must be between 0 and 45 degrees", weaponCompleteDef.szDisplayName);
        if (weaponDef.destabilizationRateTime < 0.0f)
            con::error("Destabilization rate time for for WeapType {} must be non-negative", weaponCompleteDef.szDisplayName);
    }

    void CheckTurretBarrelSpin(const WeaponCompleteDef& weaponCompleteDef, const WeaponDef& weaponDef)
    {
        if (weaponDef.weapClass != WEAPCLASS_TURRET)
            con::error("Rotating barrel set for non-turret weapon {}.", weaponCompleteDef.szInternalName);

        if (0.0f == weaponDef.turretBarrelSpinSpeed)
        {
            con::error("Rotating barrel spin speed '{}' is invalid for weapon {}.", weaponDef.turretBarrelSpinSpeed, weaponCompleteDef.szInternalName);
        }
        if (0.0f < weaponDef.turretOverheatUpRate && 0.0f >= weaponDef.turretOverheatDownRate)
        {
            con::error("Turret overheat Up rate is set, but the down rate '{}' is invalid for weapon {}.",
                       weaponDef.turretOverheatDownRate,
                       weaponCompleteDef.szInternalName);
        }
    }

    void CheckThermalScope(const WeaponCompleteDef& weaponCompleteDef, const WeaponDef& weaponDef)
    {
        if (0.0f != weaponDef.fAdsZoomInFrac)
        {
            con::error("Weapon {} ({}) has thermal scope set. ADS Zoom In frac should be 0 to prevent zoom-in blur ({}).",
                       weaponCompleteDef.szInternalName,
                       weaponCompleteDef.szDisplayName,
                       weaponDef.fAdsZoomInFrac);
        }

        if (0.0f != weaponDef.fAdsZoomOutFrac)
        {
            con::error("Weapon {} ({}) has thermal scope set. ADS Zoom Out frac should be 0 to prevent zoom-out blur ({}).",
                       weaponCompleteDef.szInternalName,
                       weaponCompleteDef.szDisplayName,
                       weaponDef.fAdsZoomOutFrac);
        }
    }

    void CalculateWeaponFields(WeaponFullDef& weapon)
    {
        auto& weaponCompleteDef = weapon.weapCompleteDef;
        auto& weaponDef = weapon.weapDef;

        // The game's linker derives no field of a weapon of type none: the stock one (code_post_gfx's "none", the only
        // stock weapon of that type) keeps zero ADS fractions although its ADS times are zero.
        if (weaponDef.weapType == WEAPTYPE_NONE)
            return;

        // Unlike the PC loader, no last-shot eject effect is taken from the shell eject effect: every stock weapon that
        // has both names them alike in its file, and the one that names only shell ejects (common's defaultweapon) holds
        // no last-shot effects.

        if (weaponCompleteDef.iAdsTransInTime <= 0)
            weaponDef.fOOPosAnimLength[0] = 0.0033333334f;
        else
            weaponDef.fOOPosAnimLength[0] = 1.0f / static_cast<float>(weaponCompleteDef.iAdsTransInTime);

        if (weaponCompleteDef.iAdsTransOutTime <= 0)
            weaponDef.fOOPosAnimLength[1] = 0.0020000001f;
        else
            weaponDef.fOOPosAnimLength[1] = 1.0f / static_cast<float>(weaponCompleteDef.iAdsTransOutTime);

        if (weaponDef.fMaxDamageRange < 0.0f)
            weaponDef.fMaxDamageRange = 999999.0f;
        if (weaponDef.fMinDamageRange < 0.0f)
            weaponDef.fMinDamageRange = 999999.12f;

        if (weaponDef.enemyCrosshairRange > 15000.0f)
            con::error("Enemy crosshair ranges should be less than {}", 15000.0f);

        if (weaponDef.weapType == WEAPTYPE_PROJECTILE)
            CheckProjectileValues(weaponCompleteDef, weaponDef);

        if (weaponDef.turretBarrelSpinEnabled)
            CheckTurretBarrelSpin(weaponCompleteDef, weaponDef);

        if (weaponDef.thermalScope)
            CheckThermalScope(weaponCompleteDef, weaponDef);

        if (weaponDef.offhandClass && !weaponDef.bClipOnly)
        {
            con::error("Weapon {} ({}) is an offhand weapon but is not set to clip only, which is not supported since we can't reload the offhand slot.",
                       weaponCompleteDef.szInternalName,
                       weaponCompleteDef.szDisplayName);
        }

        if (weaponDef.weapType == WEAPTYPE_BULLET)
        {
            if (weaponDef.bulletExplDmgMult <= 0.0f)
                con::error("Detected invalid bulletExplDmgMult of '{}' for weapon '{}'; please update weapon settings.",
                           weaponDef.bulletExplDmgMult,
                           weaponCompleteDef.szInternalName);
            if (weaponDef.bulletExplRadiusMult <= 0.0f)
                con::error("Detected invalid bulletExplRadiusMult of '{}' for weapon '{}'; please update weapon settings.",
                           weaponDef.bulletExplRadiusMult,
                           weaponCompleteDef.szInternalName);
        }
    }

    // The game's weapon reader has no fields for the left- and right-handed alternate adjust animations: stock weapons
    // keep them without a name, where the file has an empty value.
    void ClearHandedAltAdjustAnims(WeaponFullDef& weapon)
    {
        for (auto* anims : {weapon.szXAnimsRightHanded, weapon.szXAnimsLeftHanded})
        {
            auto& anim = anims[WEAP_ALT_ANIM_ADJUST];
            if (anim && !anim[0])
                anim = nullptr;
        }
    }

    // The game's linker takes the fire animation lengths from the fire animations, which the zone or a loaded zone holds; a
    // weapon file names a length its animation cannot give.
    int FireAnimLength(const char* animName, const InfoString& infoString, const char* key, const Zone& zone)
    {
        auto recorded = false;
        const auto& value = infoString.GetValueForKey(key, &recorded);
        if (recorded)
        {
            auto length = 0;
            const auto result = std::from_chars(value.data(), value.data() + value.size(), length);
            if (result.ec != std::errc() || result.ptr != value.data() + value.size())
                con::error("Invalid {} \"{}\"", key, value);
            return length;
        }

        if (!animName || !animName[0])
            return 0;

        const XAssetInfo<IW5Xenon::XAnimParts>* anim = zone.m_pools.GetAsset<IW5Xenon::AssetXAnim>(animName);
        if (!anim || anim->IsReference())
            anim = GameGlobalAssetPools::GetGlobalPoolsForGame(zone.m_game_id)->GetAsset<IW5Xenon::AssetXAnim>(animName);
        if (!anim || anim->IsReference() || !anim->Asset())
            return 0;

        return IW5Xenon::fire_anim_length::AnimLengthMsec(*anim->Asset());
    }

    void SetFireAnimLengths(WeaponFullDef& weapon, const InfoString& infoString, const Zone& zone)
    {
        auto& complete = weapon.weapCompleteDef;
        complete.fireAnimLength = FireAnimLength(weapon.szXAnims[WEAP_ANIM_FIRE], infoString, IW5Xenon::fire_anim_length::KEY, zone);
        complete.fireAnimLengthAkimbo = FireAnimLength(weapon.szXAnimsRightHanded[WEAP_ANIM_FIRE], infoString, IW5Xenon::fire_anim_length::KEY_AKIMBO, zone);
    }

    // Reads an accuracy graph file; the IW5 Xbox 360 build has no accuracy graph sub assets, so it is read directly.
    // Stock weapons can name a graph without having one (the "none" weapon names noweapon.accu and holds no knots), and
    // the dumper writes no file for them, so a missing file leaves the graph empty.
    bool LoadAccuracyGraph(const std::string& graphAssetName, vec2_t*& graphKnots, uint16_t& graphKnotCount, MemoryManager& memory, ISearchPath& searchPath)
    {
        const auto fileName = weapon::GetFileNameForAccuracyGraph(graphAssetName);
        const auto file = searchPath.Open(fileName);
        if (!file.IsOpen())
        {
            graphKnots = nullptr;
            graphKnotCount = 0u;
            return true;
        }

        const auto graph = graph2d::Read("accuracy graph", "WEAPONACCUFILE", *file.m_stream, fileName, graphAssetName);
        if (!graph)
        {
            con::error("Failed to load accuracy graph \"{}\"", graphAssetName);
            return false;
        }

        if (graph->knots.size() > std::numeric_limits<uint16_t>::max())
        {
            con::error("Accuracy graph \"{}\" has too many knots", graphAssetName);
            return false;
        }

        graphKnotCount = static_cast<uint16_t>(graph->knots.size());
        graphKnots = memory.Alloc<vec2_t>(graphKnotCount);
        for (auto i = 0u; i < graphKnotCount; i++)
        {
            graphKnots[i].x = static_cast<float>(graph->knots[i].x);
            graphKnots[i].y = static_cast<float>(graph->knots[i].y);
        }

        return true;
    }

    bool LoadAccuracyGraphs(WeaponFullDef& weaponFullDef, MemoryManager& memory, ISearchPath& searchPath)
    {
        auto& weapDef = weaponFullDef.weapDef;
        auto& complete = weaponFullDef.weapCompleteDef;

        // The game's linker reads no accuracy graph for a riot shield or a weapon of type none: such a weapon keeps the
        // names of its graphs but holds no knots, also when another weapon of the zone holds the knots of that graph
        // (every stock weapon of these types; every stock weapon of another type that names a graph holds its knots).
        if (weapDef.weapType == WEAPTYPE_RIOTSHIELD || weapDef.weapType == WEAPTYPE_NONE)
            return true;

        if (weapDef.aiVsAiAccuracyGraphName && weapDef.aiVsAiAccuracyGraphName[0])
        {
            if (!LoadAccuracyGraph(weapon::GetAssetNameForAiVsAiAccuracyGraph(weapDef.aiVsAiAccuracyGraphName),
                                   weapDef.originalAiVsAiAccuracyGraphKnots,
                                   weapDef.originalAiVsAiAccuracyGraphKnotCount,
                                   memory,
                                   searchPath))
                return false;

            complete.aiVsAiAccuracyGraphKnots = weapDef.originalAiVsAiAccuracyGraphKnots;
            complete.aiVsAiAccuracyGraphKnotCount = weapDef.originalAiVsAiAccuracyGraphKnotCount;
        }

        if (weapDef.aiVsPlayerAccuracyGraphName && weapDef.aiVsPlayerAccuracyGraphName[0])
        {
            if (!LoadAccuracyGraph(weapon::GetAssetNameForAiVsPlayerAccuracyGraph(weapDef.aiVsPlayerAccuracyGraphName),
                                   weapDef.originalAiVsPlayerAccuracyGraphKnots,
                                   weapDef.originalAiVsPlayerAccuracyGraphKnotCount,
                                   memory,
                                   searchPath))
                return false;

            complete.aiVsPlayerAccuracyGraphKnots = weapDef.originalAiVsPlayerAccuracyGraphKnots;
            complete.aiVsPlayerAccuracyGraphKnotCount = weapDef.originalAiVsPlayerAccuracyGraphKnotCount;
        }

        return true;
    }

    IW5Xenon::WeaponSoundAlias Sound(const SndAliasCustom& sound, MemoryManager& memory)
    {
        return IW5Xenon::ToXenonWeaponSound(sound, memory);
    }

    IW5Xenon::WeaponSoundAlias* SoundArray(const SndAliasCustom* sounds, const size_t count, MemoryManager& memory)
    {
        if (!sounds)
            return nullptr;

        auto* result = memory.Alloc<IW5Xenon::WeaponSoundAlias>(count);
        for (auto i = 0uz; i < count; i++)
            result[i] = Sound(sounds[i], memory);

        return result;
    }

    // The sound fields from pickupSound to changeVariableZoomSound are 48 consecutive slots in both games.
    constexpr auto WEAPON_SOUND_COUNT = 48uz;
    static_assert(offsetof(WeaponDef, changeVariableZoomSound) - offsetof(WeaponDef, pickupSound) == (WEAPON_SOUND_COUNT - 1u) * sizeof(SndAliasCustom));
    static_assert(std::tuple_size_v<decltype(IW5Xenon::WeaponDef::sounds)> == WEAPON_SOUND_COUNT);

    // The attachment of the Xbox 360 ReloadStateTimerEntry and NoteTrackToSoundEntry records is a 32-bit integer holding
    // the attachment combination in its low half.
    void SetCombinationInt(const WeaponAttachmentCombination& combination, IW5Xenon::WeaponAttachmentCombination& high, std::uint16_t& low)
    {
        high.fields = 0u;
        low = combination.fields;
    }

    IW5Xenon::WeaponDef* ConvertWeaponDef(WeaponDef& in, MemoryManager& memory)
    {
        auto* out = memory.Alloc<IW5Xenon::WeaponDef>();
        IW5Xenon::scalar_fields::WriteScalars(in, out->source.data());

        out->szOverlayName = in.szOverlayName;
        out->gunXModel = reinterpret_cast<IW5Xenon::XModel**>(in.gunXModel);
        out->handXModel = ToXenon<IW5Xenon::XModel>(in.handXModel);
        out->szXAnimsRightHanded = in.szXAnimsRightHanded;
        out->szXAnimsLeftHanded = in.szXAnimsLeftHanded;
        out->szModeName = in.szModeName;
        out->notetrackSoundMapKeys = in.notetrackSoundMapKeys;
        out->notetrackSoundMapValues = in.notetrackSoundMapValues;
        out->notetrackRumbleMapKeys = in.notetrackRumbleMapKeys;
        out->notetrackRumbleMapValues = in.notetrackRumbleMapValues;
        out->viewFlashEffect = ToXenon<IW5Xenon::FxEffectDef>(in.viewFlashEffect);
        out->worldFlashEffect = ToXenon<IW5Xenon::FxEffectDef>(in.worldFlashEffect);

        const auto* sounds = &in.pickupSound;
        for (auto i = 0uz; i < WEAPON_SOUND_COUNT; i++)
            out->sounds[i] = Sound(sounds[i], memory);

        out->bounceSound = SoundArray(in.bounceSound, SURF_TYPE_COUNT, memory);
        out->rollingSound = SoundArray(in.rollingSound, SURF_TYPE_COUNT, memory);
        out->viewShellEjectEffect = ToXenon<IW5Xenon::FxEffectDef>(in.viewShellEjectEffect);
        out->worldShellEjectEffect = ToXenon<IW5Xenon::FxEffectDef>(in.worldShellEjectEffect);
        out->viewLastShotEjectEffect = ToXenon<IW5Xenon::FxEffectDef>(in.viewLastShotEjectEffect);
        out->worldLastShotEjectEffect = ToXenon<IW5Xenon::FxEffectDef>(in.worldLastShotEjectEffect);
        out->reticleCenter = ToXenon<IW5Xenon::Material>(in.reticleCenter);
        out->reticleSide = ToXenon<IW5Xenon::Material>(in.reticleSide);
        out->worldModel = reinterpret_cast<IW5Xenon::XModel**>(in.worldModel);
        out->worldClipModel = ToXenon<IW5Xenon::XModel>(in.worldClipModel);
        out->rocketModel = ToXenon<IW5Xenon::XModel>(in.rocketModel);
        out->knifeModel = ToXenon<IW5Xenon::XModel>(in.knifeModel);
        out->worldKnifeModel = ToXenon<IW5Xenon::XModel>(in.worldKnifeModel);
        out->hudIcon = ToXenon<IW5Xenon::Material>(in.hudIcon);
        out->pickupIcon = ToXenon<IW5Xenon::Material>(in.pickupIcon);
        out->ammoCounterIcon = ToXenon<IW5Xenon::Material>(in.ammoCounterIcon);
        out->szAmmoName = in.szAmmoName;
        out->szClipName = in.szClipName;
        out->szSharedAmmoCapName = in.szSharedAmmoCapName;
        out->overlay.shader = ToXenon<IW5Xenon::Material>(in.overlay.shader);
        out->overlay.shaderLowRes = ToXenon<IW5Xenon::Material>(in.overlay.shaderLowRes);
        out->overlay.shaderEMP = ToXenon<IW5Xenon::Material>(in.overlay.shaderEMP);
        out->overlay.shaderEMPLowRes = ToXenon<IW5Xenon::Material>(in.overlay.shaderEMPLowRes);
        out->overlay.reticle = static_cast<std::uint32_t>(in.overlay.reticle);
        out->overlay.width = in.overlay.width;
        out->overlay.height = in.overlay.height;
        out->overlay.widthSplitscreen = in.overlay.widthSplitscreen;
        out->overlay.heightSplitscreen = in.overlay.heightSplitscreen;
        out->overlay.interfaceType = static_cast<std::uint32_t>(in.overlayInterface);
        out->physCollmap = ToXenon<IW5Xenon::PhysCollmap>(in.physCollmap);
        out->projectileModel = ToXenon<IW5Xenon::XModel>(in.projectileModel);
        out->projExplosionEffect = ToXenon<IW5Xenon::FxEffectDef>(in.projExplosionEffect);
        out->projDudEffect = ToXenon<IW5Xenon::FxEffectDef>(in.projDudEffect);
        out->projExplosionSound = Sound(in.projExplosionSound, memory);
        out->projDudSound = Sound(in.projDudSound, memory);
        out->parallelBounce = in.parallelBounce;
        out->perpendicularBounce = in.perpendicularBounce;
        out->projTrailEffect = ToXenon<IW5Xenon::FxEffectDef>(in.projTrailEffect);
        out->projBeaconEffect = ToXenon<IW5Xenon::FxEffectDef>(in.projBeaconEffect);
        out->projIgnitionEffect = ToXenon<IW5Xenon::FxEffectDef>(in.projIgnitionEffect);
        out->projIgnitionSound = Sound(in.projIgnitionSound, memory);
        out->aiVsAiAccuracyGraphName = in.aiVsAiAccuracyGraphName;
        out->aiVsPlayerAccuracyGraphName = in.aiVsPlayerAccuracyGraphName;
        out->originalAiVsAiAccuracyGraphKnots = in.originalAiVsAiAccuracyGraphKnots;
        out->originalAiVsPlayerAccuracyGraphKnots = in.originalAiVsPlayerAccuracyGraphKnots;
        out->szUseHintString = in.szUseHintString;
        out->dropHintString = in.dropHintString;
        out->szScript = in.szScript;
        out->locationDamageMultipliers = in.locationDamageMultipliers;
        out->fireRumble = in.fireRumble;
        out->meleeImpactRumble = in.meleeImpactRumble;
        out->tracerType = ToXenon<IW5Xenon::TracerDef>(in.tracerType);
        out->turretOverheatSound = Sound(in.turretOverheatSound, memory);
        out->turretOverheatEffect = ToXenon<IW5Xenon::FxEffectDef>(in.turretOverheatEffect);
        out->turretBarrelSpinRumble = in.turretBarrelSpinRumble;
        out->turretBarrelSpinMaxSnd = Sound(in.turretBarrelSpinMaxSnd, memory);
        for (auto i = 0uz; i < std::extent_v<decltype(WeaponDef::turretBarrelSpinUpSnd)>; i++)
            out->turretBarrelSpinUpSnd[i] = Sound(in.turretBarrelSpinUpSnd[i], memory);
        for (auto i = 0uz; i < std::extent_v<decltype(WeaponDef::turretBarrelSpinDownSnd)>; i++)
            out->turretBarrelSpinDownSnd[i] = Sound(in.turretBarrelSpinDownSnd[i], memory);
        out->missileConeSoundAlias = Sound(in.missileConeSoundAlias, memory);
        out->missileConeSoundAliasAtBase = Sound(in.missileConeSoundAliasAtBase, memory);
        out->stowOffsetModel = ToXenon<IW5Xenon::XModel>(in.stowOffsetModel);

        return out;
    }

    IW5Xenon::WeaponCompleteDef* ConvertToXenon(WeaponFullDef& weaponFullDef, MemoryManager& memory)
    {
        auto& in = weaponFullDef.weapCompleteDef;
        auto* out = memory.Alloc<IW5Xenon::WeaponCompleteDef>();
        IW5Xenon::scalar_fields::WriteScalars(in, out->source.data());

        out->szInternalName = in.szInternalName;
        out->weapDef = ConvertWeaponDef(weaponFullDef.weapDef, memory);
        out->szDisplayName = in.szDisplayName;
        out->hideTags = in.hideTags;
        out->scopes = reinterpret_cast<IW5Xenon::WeaponAttachment**>(in.scopes);
        out->underBarrels = reinterpret_cast<IW5Xenon::WeaponAttachment**>(in.underBarrels);
        out->others = reinterpret_cast<IW5Xenon::WeaponAttachment**>(in.others);
        out->szXAnims = in.szXAnims;

        // Stock weapons point at their override arrays also when they are empty, except a weapon of type none, which has
        // none of them (the only stock one is code_post_gfx's "none").
        const auto bareRecord = weaponFullDef.weapDef.weapType == WEAPTYPE_NONE;

        out->numAnimOverrides = in.numAnimOverrides;
        out->animOverrides = memory.Alloc<IW5Xenon::AnimOverrideEntry>(in.numAnimOverrides);
        for (auto i = 0u; i < in.numAnimOverrides; i++)
        {
            const auto& entry = in.animOverrides[i];
            auto& result = out->animOverrides[i];
            result.attachment1.fields = entry.attachment1.fields;
            result.attachment2.fields = entry.attachment2.fields;
            result.overrideAnim = entry.overrideAnim;
            result.altmodeAnim = entry.altmodeAnim;
            result.animTreeType = static_cast<std::uint32_t>(entry.animTreeType);
            result.animTime = entry.animTime;
            result.altTime = entry.altTime;
        }

        out->numSoundOverrides = in.numSoundOverrides;
        out->soundOverrides = memory.Alloc<IW5Xenon::SoundOverrideEntry>(in.numSoundOverrides);
        for (auto i = 0u; i < in.numSoundOverrides; i++)
        {
            const auto& entry = in.soundOverrides[i];
            auto& result = out->soundOverrides[i];
            result.attachment1.fields = entry.attachment1.fields;
            result.attachment2.fields = entry.attachment2.fields;
            result.overrideSound = Sound(entry.overrideSound, memory);
            result.altmodeSound = Sound(entry.altmodeSound, memory);
            result.soundType = static_cast<std::uint32_t>(entry.soundType);
        }

        out->numFxOverrides = in.numFxOverrides;
        out->fxOverrides = memory.Alloc<IW5Xenon::FxOverrideEntry>(in.numFxOverrides);
        for (auto i = 0u; i < in.numFxOverrides; i++)
        {
            const auto& entry = in.fxOverrides[i];
            auto& result = out->fxOverrides[i];
            result.attachment1.fields = entry.attachment1.fields;
            result.attachment2.fields = entry.attachment2.fields;
            result.overrideFx = ToXenon<IW5Xenon::FxEffectDef>(entry.overrideFx);
            result.altmodeFx = ToXenon<IW5Xenon::FxEffectDef>(entry.altmodeFx);
            result.fxType = static_cast<std::uint32_t>(entry.fxType);
        }

        out->numReloadStateTimerOverrides = in.numReloadStateTimerOverrides;
        out->reloadOverrides = memory.Alloc<IW5Xenon::ReloadStateTimerEntry>(in.numReloadStateTimerOverrides);
        for (auto i = 0u; i < in.numReloadStateTimerOverrides; i++)
        {
            const auto& entry = in.reloadOverrides[i];
            auto& result = out->reloadOverrides[i];
            SetCombinationInt(entry.attachment, result.attachment, result.opaque);
            result.reloadAddTime = entry.reloadAddTime;
            result.reloadStartAddTime = entry.reloadStartAddTime;
        }

        out->numNotetrackOverrides = in.numNotetrackOverrides;
        out->notetrackOverrides = memory.Alloc<IW5Xenon::NoteTrackToSoundEntry>(in.numNotetrackOverrides);
        for (auto i = 0u; i < in.numNotetrackOverrides; i++)
        {
            const auto& entry = in.notetrackOverrides[i];
            auto& result = out->notetrackOverrides[i];
            SetCombinationInt(entry.attachment, result.attachment, result.opaque);
            result.notetrackSoundMapKeys = entry.notetrackSoundMapKeys;
            result.notetrackSoundMapValues = entry.notetrackSoundMapValues;
        }

        if (bareRecord)
        {
            if (out->numAnimOverrides == 0u)
                out->animOverrides = nullptr;
            if (out->numSoundOverrides == 0u)
                out->soundOverrides = nullptr;
            if (out->numFxOverrides == 0u)
                out->fxOverrides = nullptr;
            if (out->numReloadStateTimerOverrides == 0u)
                out->reloadOverrides = nullptr;
            if (out->numNotetrackOverrides == 0u)
                out->notetrackOverrides = nullptr;
        }

        out->aiVsAiAccuracyGraphKnotCount = in.aiVsAiAccuracyGraphKnotCount;
        out->aiVsPlayerAccuracyGraphKnotCount = in.aiVsPlayerAccuracyGraphKnotCount;
        out->aiVsAiAccuracyGraphKnots = in.aiVsAiAccuracyGraphKnots;
        out->aiVsPlayerAccuracyGraphKnots = in.aiVsPlayerAccuracyGraphKnots;
        out->killIcon = ToXenon<IW5Xenon::Material>(in.killIcon);
        out->dpadIcon = ToXenon<IW5Xenon::Material>(in.dpadIcon);
        out->szAltWeaponName = in.szAltWeaponName;

        return out;
    }

    // The game's linker writes the sound alias record of a sound name once: weapons of a zone naming the same sound point
    // at one record, also for two sounds of one weapon.
    class WeaponSoundSharing
    {
    public:
        void Share(IW5Xenon::WeaponCompleteDef& weapon)
        {
            for (auto i = 0u; weapon.soundOverrides && i < weapon.numSoundOverrides; i++)
            {
                ShareSound(weapon.soundOverrides[i].overrideSound);
                ShareSound(weapon.soundOverrides[i].altmodeSound);
            }

            if (!weapon.weapDef)
                return;
            auto& def = *weapon.weapDef;
            for (auto& sound : def.sounds)
                ShareSound(sound);
            for (auto i = 0u; def.bounceSound && i < SURF_TYPE_COUNT; i++)
                ShareSound(def.bounceSound[i]);
            for (auto i = 0u; def.rollingSound && i < SURF_TYPE_COUNT; i++)
                ShareSound(def.rollingSound[i]);
            ShareSound(def.projExplosionSound);
            ShareSound(def.projDudSound);
            ShareSound(def.projIgnitionSound);
            ShareSound(def.turretOverheatSound);
            ShareSound(def.turretBarrelSpinMaxSnd);
            for (auto& sound : def.turretBarrelSpinUpSnd)
                ShareSound(sound);
            for (auto& sound : def.turretBarrelSpinDownSnd)
                ShareSound(sound);
            ShareSound(def.missileConeSoundAlias);
            ShareSound(def.missileConeSoundAliasAtBase);
        }

    private:
        void ShareSound(IW5Xenon::WeaponSoundAlias& sound)
        {
            if (!sound.name || !sound.name->soundName)
                return;

            sound.name = m_records.try_emplace(sound.name->soundName, sound.name).first->second;
        }

        std::unordered_map<std::string, IW5Xenon::WeaponSoundAliasName*> m_records;
    };

    // The game's linker writes equal weapon arrays once: arrays of the weapons of a zone that have the same element type,
    // the same length and equal values are one array, also within a weapon (the left-handed animations of most weapons
    // are its right-handed ones, its notetrack sound values its keys). Accuracy graph knots are read for each weapon and
    // are not shared.
    class WeaponArraySharing
    {
    public:
        void Share(IW5Xenon::WeaponCompleteDef& weapon)
        {
            ShareArray(weapon.hideTags, std::extent_v<decltype(WeaponFullDef::hideTags)>, 'c', AppendValue<ScriptString>);
            ShareArray(weapon.scopes, std::extent_v<decltype(WeaponFullDef::scopes)>, 'a', AppendValue<IW5Xenon::WeaponAttachment*>);
            ShareArray(weapon.underBarrels, std::extent_v<decltype(WeaponFullDef::underBarrels)>, 'a', AppendValue<IW5Xenon::WeaponAttachment*>);
            ShareArray(weapon.others, std::extent_v<decltype(WeaponFullDef::others)>, 'a', AppendValue<IW5Xenon::WeaponAttachment*>);
            ShareArray(weapon.szXAnims, WEAP_ANIM_COUNT, 's', AppendString);
            for (auto i = 0u; weapon.notetrackOverrides && i < weapon.numNotetrackOverrides; i++)
            {
                auto& entry = weapon.notetrackOverrides[i];
                ShareArray(entry.notetrackSoundMapKeys, NOTETRACK_SOUND_MAP_COUNT, 'c', AppendValue<ScriptString>);
                ShareArray(entry.notetrackSoundMapValues, NOTETRACK_SOUND_MAP_COUNT, 'c', AppendValue<ScriptString>);
            }

            if (!weapon.weapDef)
                return;
            auto& def = *weapon.weapDef;
            ShareArray(def.gunXModel, std::extent_v<decltype(WeaponFullDef::gunXModel)>, 'm', AppendValue<IW5Xenon::XModel*>);
            ShareArray(def.szXAnimsRightHanded, WEAP_ANIM_COUNT, 's', AppendString);
            ShareArray(def.szXAnimsLeftHanded, WEAP_ANIM_COUNT, 's', AppendString);
            ShareArray(def.notetrackSoundMapKeys, NOTETRACK_SOUND_MAP_COUNT, 'c', AppendValue<ScriptString>);
            ShareArray(def.notetrackSoundMapValues, NOTETRACK_SOUND_MAP_COUNT, 'c', AppendValue<ScriptString>);
            ShareArray(def.notetrackRumbleMapKeys, NOTETRACK_RUMBLE_MAP_COUNT, 'c', AppendValue<ScriptString>);
            ShareArray(def.notetrackRumbleMapValues, NOTETRACK_RUMBLE_MAP_COUNT, 'c', AppendValue<ScriptString>);
            ShareArray(def.bounceSound, SURF_TYPE_COUNT, 'n', AppendSound);
            ShareArray(def.rollingSound, SURF_TYPE_COUNT, 'n', AppendSound);
            ShareArray(def.worldModel, std::extent_v<decltype(WeaponFullDef::worldModel)>, 'm', AppendValue<IW5Xenon::XModel*>);
            ShareArray(def.parallelBounce, SURF_TYPE_COUNT, 'f', AppendValue<float>);
            ShareArray(def.perpendicularBounce, SURF_TYPE_COUNT, 'f', AppendValue<float>);
            ShareArray(def.locationDamageMultipliers, HITLOC_COUNT, 'f', AppendValue<float>);
        }

    private:
        static constexpr auto NOTETRACK_SOUND_MAP_COUNT = std::extent_v<decltype(WeaponFullDef::notetrackSoundMapKeys)>;
        static constexpr auto NOTETRACK_RUMBLE_MAP_COUNT = std::extent_v<decltype(WeaponFullDef::notetrackRumbleMapKeys)>;

        template<typename T> static void AppendValue(std::string& key, const T& value)
        {
            key.append(reinterpret_cast<const char*>(&value), sizeof(value));
        }

        static void AppendString(std::string& key, const char* value)
        {
            if (!value)
            {
                key += '\0';
                return;
            }
            key += '\1';
            key += value;
            key += '\0';
        }

        static void AppendSound(std::string& key, const IW5Xenon::WeaponSoundAlias& sound)
        {
            AppendString(key, sound.name ? sound.name->soundName : nullptr);
        }

        template<typename T, typename Append> void ShareArray(T*& values, const size_t count, const char kind, Append&& append)
        {
            if (!values)
                return;

            std::string key{kind};
            key += std::to_string(count);
            key += ':';
            for (auto i = 0uz; i < count; i++)
                append(key, values[i]);

            const auto [existing, added] = m_arrays.try_emplace(std::move(key), values);
            if (!added)
                values = static_cast<T*>(existing->second);
        }

        std::unordered_map<std::string, void*> m_arrays;
    };

    // The game's linker writes equal weapon definitions once: weapons whose WeaponDef records hold the same values (two
    // turrets of castle, for example) point at one definition. Its arrays are compared as the arrays they point at once
    // shared, its strings and sound aliases by name; accuracy graph knots are per weapon, so definitions with knots are
    // never equal.
    class WeaponDefSharing
    {
    public:
        void Share(IW5Xenon::WeaponCompleteDef& weapon)
        {
            if (!weapon.weapDef)
                return;

            const auto& def = *weapon.weapDef;
            std::string key(reinterpret_cast<const char*>(def.source.data()), def.source.size());
            const auto str = [&key](const char* value)
            {
                if (!value)
                {
                    key += '\0';
                    return;
                }
                key += '\1';
                key += value;
                key += '\0';
            };
            const auto ptr = [&key](const void* value)
            {
                key.append(reinterpret_cast<const char*>(&value), sizeof(value));
            };
            const auto sound = [&str](const IW5Xenon::WeaponSoundAlias& value)
            {
                str(value.name ? value.name->soundName : nullptr);
            };

            str(def.szOverlayName);
            ptr(def.gunXModel);
            ptr(def.handXModel);
            ptr(def.szXAnimsRightHanded);
            ptr(def.szXAnimsLeftHanded);
            str(def.szModeName);
            ptr(def.notetrackSoundMapKeys);
            ptr(def.notetrackSoundMapValues);
            ptr(def.notetrackRumbleMapKeys);
            ptr(def.notetrackRumbleMapValues);
            ptr(def.viewFlashEffect);
            ptr(def.worldFlashEffect);
            for (const auto& value : def.sounds)
                sound(value);
            ptr(def.bounceSound);
            ptr(def.rollingSound);
            ptr(def.viewShellEjectEffect);
            ptr(def.worldShellEjectEffect);
            ptr(def.viewLastShotEjectEffect);
            ptr(def.worldLastShotEjectEffect);
            ptr(def.reticleCenter);
            ptr(def.reticleSide);
            ptr(def.worldModel);
            ptr(def.worldClipModel);
            ptr(def.rocketModel);
            ptr(def.knifeModel);
            ptr(def.worldKnifeModel);
            ptr(def.hudIcon);
            ptr(def.pickupIcon);
            ptr(def.ammoCounterIcon);
            str(def.szAmmoName);
            str(def.szClipName);
            str(def.szSharedAmmoCapName);
            ptr(def.overlay.shader);
            ptr(def.overlay.shaderLowRes);
            ptr(def.overlay.shaderEMP);
            ptr(def.overlay.shaderEMPLowRes);
            ptr(def.physCollmap);
            ptr(def.projectileModel);
            ptr(def.projExplosionEffect);
            ptr(def.projDudEffect);
            sound(def.projExplosionSound);
            sound(def.projDudSound);
            ptr(def.parallelBounce);
            ptr(def.perpendicularBounce);
            ptr(def.projTrailEffect);
            ptr(def.projBeaconEffect);
            ptr(def.projIgnitionEffect);
            sound(def.projIgnitionSound);
            str(def.aiVsAiAccuracyGraphName);
            str(def.aiVsPlayerAccuracyGraphName);
            ptr(def.originalAiVsAiAccuracyGraphKnots);
            ptr(def.originalAiVsPlayerAccuracyGraphKnots);
            str(def.szUseHintString);
            str(def.dropHintString);
            str(def.szScript);
            ptr(def.locationDamageMultipliers);
            str(def.fireRumble);
            str(def.meleeImpactRumble);
            ptr(def.tracerType);
            sound(def.turretOverheatSound);
            ptr(def.turretOverheatEffect);
            str(def.turretBarrelSpinRumble);
            sound(def.turretBarrelSpinMaxSnd);
            for (const auto& value : def.turretBarrelSpinUpSnd)
                sound(value);
            for (const auto& value : def.turretBarrelSpinDownSnd)
                sound(value);
            sound(def.missileConeSoundAlias);
            sound(def.missileConeSoundAliasAtBase);
            ptr(def.stowOffsetModel);

            const auto [existing, added] = m_definitions.try_emplace(std::move(key), weapon.weapDef);
            if (!added)
                weapon.weapDef = existing->second;
        }

    private:
        std::unordered_map<std::string, IW5Xenon::WeaponDef*> m_definitions;
    };

    IW5Xenon::InfoStringAssetCreator CreateWeapon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
    {
        auto soundSharing = std::make_shared<WeaponSoundSharing>();
        auto sharing = std::make_shared<WeaponArraySharing>();
        auto definitionSharing = std::make_shared<WeaponDefSharing>();
        return [&memory, &searchPath, &zone, soundSharing, sharing, definitionSharing](
                   const std::string& assetName, const InfoString& infoString, AssetCreationContext& context)
        {
            auto* weaponFullDef = memory.Alloc<WeaponFullDef>();
            InitWeaponFullDef(*weaponFullDef);
            weaponFullDef->weapCompleteDef.szInternalName = memory.Dup(assetName.c_str());

            AssetRegistration<IW5Xenon::AssetWeapon> registration(assetName);
            InfoStringToWeaponConverter converter(
                infoString, *weaponFullDef, zone.m_script_strings, memory, context, registration, weapon_fields, std::extent_v<decltype(weapon_fields)>);
            if (!converter.Convert())
            {
                con::error("Failed to parse weapon: \"{}\"", assetName);
                return AssetCreationResult::Failure();
            }

            CalculateWeaponFields(*weaponFullDef);
            ClearHandedAltAdjustAnims(*weaponFullDef);
            SetFireAnimLengths(*weaponFullDef, infoString, zone);

            if (!LoadAccuracyGraphs(*weaponFullDef, memory, searchPath))
            {
                con::error("Failed to load the accuracy graphs of weapon \"{}\"", assetName);
                return AssetCreationResult::Failure();
            }

            auto* weapon = ConvertToXenon(*weaponFullDef, memory);
            soundSharing->Share(*weapon);
            sharing->Share(*weapon);
            definitionSharing->Share(*weapon);
            registration.SetAsset(weapon);
            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        };
    }
} // namespace

namespace weapon
{
    std::unique_ptr<AssetCreator<IW5Xenon::AssetWeapon>> CreateRawLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
    {
        return std::make_unique<IW5Xenon::RawInfoStringLoader<IW5Xenon::AssetWeapon>>(
            searchPath, GetFileNameForAssetName, INFO_STRING_PREFIX_WEAPON, CreateWeapon(memory, searchPath, zone));
    }

    std::unique_ptr<AssetCreator<IW5Xenon::AssetWeapon>> CreateGdtLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, IGdtQueryable& gdt, Zone& zone)
    {
        return std::make_unique<IW5Xenon::GdtInfoStringLoader<IW5Xenon::AssetWeapon>>(gdt, GDF_FILENAME_WEAPON, CreateWeapon(memory, searchPath, zone));
    }
} // namespace weapon
