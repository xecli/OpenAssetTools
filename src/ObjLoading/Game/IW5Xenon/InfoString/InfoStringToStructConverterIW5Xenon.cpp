#include "InfoStringToStructConverterIW5Xenon.h"

#include "Utils/Logging/Log.h"

#include <cassert>
#include <cstdlib>

using namespace IW5Xenon;

InfoStringToStructConverter::InfoStringToStructConverter(const InfoString& infoString,
                                                         void* structure,
                                                         ZoneScriptStrings& zoneScriptStrings,
                                                         MemoryManager& memory,
                                                         AssetCreationContext& context,
                                                         GenericAssetRegistration& registration,
                                                         const IW5::cspField_t* fields,
                                                         const size_t fieldCount)
    : InfoStringToStructConverterBase(infoString, structure, zoneScriptStrings, memory, context, registration),
      m_fields(fields),
      m_field_count(fieldCount)
{
}

bool InfoStringToStructConverter::ConvertBaseField(const IW5::cspField_t& field, const std::string& value)
{
    switch (static_cast<IW5::csParseFieldType_t>(field.iFieldType))
    {
    case IW5::CSPFT_STRING:
        return ConvertString(value, field.iOffset);

    case IW5::CSPFT_STRING_MAX_STRING_CHARS:
        return ConvertStringBuffer(value, field.iOffset, 1024);

    case IW5::CSPFT_STRING_MAX_QPATH:
        return ConvertStringBuffer(value, field.iOffset, 64);

    case IW5::CSPFT_STRING_MAX_OSPATH:
        return ConvertStringBuffer(value, field.iOffset, 256);

    case IW5::CSPFT_INT:
        return ConvertInt(value, field.iOffset);

    case IW5::CSPFT_BOOL:
        return ConvertBool(value, field.iOffset);

    case IW5::CSPFT_QBOOLEAN:
        return ConvertQBoolean(value, field.iOffset);

    case IW5::CSPFT_FLOAT:
        return ConvertFloat(value, field.iOffset);

    case IW5::CSPFT_MILLISECONDS:
        return ConvertMilliseconds(value, field.iOffset);

    case IW5::CSPFT_FX:
        return ConvertAssetReference<AssetFx>(value, field.iOffset, "fx");

    case IW5::CSPFT_XMODEL:
        return ConvertAssetReference<AssetXModel>(value, field.iOffset, "xmodel");

    case IW5::CSPFT_MATERIAL:
        return ConvertAssetReference<AssetMaterial>(value, field.iOffset, "material");

    case IW5::CSPFT_TRACER:
        return ConvertAssetReference<AssetTracer>(value, field.iOffset, "tracer");

    case IW5::CSPFT_PHYS_COLLMAP:
        return ConvertAssetReference<AssetPhysCollMap>(value, field.iOffset, "collmap");

    case IW5::CSPFT_MPH_TO_INCHES_PER_SEC:
    {
        // The game's linker converts miles per hour to inches per second in double precision.
        char* endPtr;
        *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(m_structure) + field.iOffset) = static_cast<float>(strtod(value.c_str(), &endPtr) * 17.6);

        if (endPtr != &value[value.size()])
        {
            con::error("Failed to parse value \"{}\" as mph", value);
            return false;
        }

        return true;
    }

    case IW5::CSPFT_SOUND:
    {
        auto& sound = *reinterpret_cast<IW5::SndAliasCustom*>(reinterpret_cast<uintptr_t>(m_structure) + field.iOffset);
        if (value.empty())
        {
            sound.name = nullptr;
            return true;
        }

        auto* name = m_memory.Alloc<IW5::snd_alias_list_name>();
        name->soundName = m_memory.Dup(value.c_str());
        sound.name = name;

        m_registration.AddIndirectAssetReference(m_context.LoadIndirectAssetReference<AssetSound>(value));
        return true;
    }

    case IW5::CSPFT_SCRIPT_STRING:
        // Stock assets hold no script string where the file has an empty one.
        if (value.empty())
        {
            *reinterpret_cast<scr_string_t*>(reinterpret_cast<uintptr_t>(m_structure) + field.iOffset) = 0u;
            return true;
        }
        return ConvertScriptString(value, field.iOffset);

    case IW5::CSPFT_NUM_BASE_FIELD_TYPES:
    default:
        assert(false);
        return false;
    }
}

namespace IW5Xenon
{
    SoundAliasCustom ToXenonSound(const IW5::SndAliasCustom& sound, MemoryManager& memory)
    {
        SoundAliasCustom result{};
        if (sound.name && sound.name->soundName)
        {
            result.name = memory.Alloc<SoundAliasCustomName>();
            result.name->soundName = sound.name->soundName;
        }
        return result;
    }

    WeaponSoundAlias ToXenonWeaponSound(const IW5::SndAliasCustom& sound, MemoryManager& memory)
    {
        WeaponSoundAlias result{};
        if (sound.name && sound.name->soundName)
        {
            result.name = memory.Alloc<WeaponSoundAliasName>();
            result.name->soundName = sound.name->soundName;
        }
        return result;
    }
} // namespace IW5Xenon

bool InfoStringToStructConverter::Convert()
{
    for (auto fieldIndex = 0u; fieldIndex < m_field_count; fieldIndex++)
    {
        const auto& field = m_fields[fieldIndex];
        assert(field.iFieldType >= 0);

        auto foundValue = false;
        const auto& value = m_info_string.GetValueForKey(std::string(field.szName), &foundValue);

        if (foundValue)
        {
            if (field.iFieldType < IW5::CSPFT_NUM_BASE_FIELD_TYPES)
            {
                if (!ConvertBaseField(field, value))
                    return false;
            }
            else
            {
                if (!ConvertExtensionField(field, value))
                    return false;
            }
        }
    }

    return true;
}
