#include "InfoStringFromStructConverter.h"

#include <cassert>
#include <cmath>
#include <cstdlib>
#include <format>
#include <limits>
#include <string>

using namespace IW5;

namespace
{
    // The shortest text that the loader of this game links as the given speed: that loader multiplies the parsed miles per
    // hour by 17.6 in single precision. Not every speed is the product of a float, the nearest miles per hour are written
    // for one that is not.
    std::string MphTextInSinglePrecision(const float inchesPerSec)
    {
        const auto mph = inchesPerSec / 17.6f;
        const float nearest[]{
            mph,
            std::nextafter(mph, -std::numeric_limits<float>::infinity()),
            std::nextafter(mph, std::numeric_limits<float>::infinity()),
        };

        for (auto precision = 1; precision <= 9; precision++)
        {
            for (const auto value : nearest)
            {
                const auto candidate = std::strtof(std::format("{:.{}g}", value, precision).c_str(), nullptr);
                if (candidate * 17.6f == inchesPerSec)
                    return std::format("{}", candidate);
            }
        }

        return std::format("{}", mph);
    }

    // The shortest text that is linked as the given speed by a loader that multiplies the parsed miles per hour by 17.6 in
    // double precision.
    std::string MphTextInDoublePrecision(const float inchesPerSec)
    {
        const auto mph = static_cast<double>(inchesPerSec) / 17.6;
        for (auto precision = 1; precision <= 17; precision++)
        {
            const auto candidate = std::strtod(std::format("{:.{}g}", mph, precision).c_str(), nullptr);
            if (static_cast<float>(candidate * 17.6) == inchesPerSec)
                return std::format("{}", candidate);
        }

        return std::format("{}", mph);
    }
} // namespace

void InfoStringFromStructConverter::FillFromBaseField(const cspField_t& field)
{
    switch (static_cast<csParseFieldType_t>(field.iFieldType))
    {
    case CSPFT_STRING:
        FillFromString(std::string(field.szName), field.iOffset);
        break;

    case CSPFT_STRING_MAX_STRING_CHARS:
        FillFromStringBuffer(std::string(field.szName), field.iOffset, 1024);
        break;

    case CSPFT_STRING_MAX_QPATH:
        FillFromStringBuffer(std::string(field.szName), field.iOffset, 64);
        break;

    case CSPFT_STRING_MAX_OSPATH:
        FillFromStringBuffer(std::string(field.szName), field.iOffset, 256);
        break;

    case CSPFT_INT:
        FillFromInt(std::string(field.szName), field.iOffset);
        break;

    case CSPFT_QBOOLEAN:
        FillFromQBoolean(std::string(field.szName), field.iOffset);
        break;

    case CSPFT_BOOL:
        FillFromBool(std::string(field.szName), field.iOffset);
        break;

    case CSPFT_FLOAT:
        FillFromFloat(std::string(field.szName), field.iOffset);
        break;

    case CSPFT_MPH_TO_INCHES_PER_SEC:
    {
        const auto num = *reinterpret_cast<float*>(reinterpret_cast<uintptr_t>(m_structure) + field.iOffset);
        m_info_string.SetValueForKey(std::string(field.szName), m_mph_in_double_precision ? MphTextInDoublePrecision(num) : MphTextInSinglePrecision(num));
        break;
    }

    case CSPFT_MILLISECONDS:
        FillFromMilliseconds(std::string(field.szName), field.iOffset);
        break;

    case CSPFT_FX:
    {
        const auto* fx = *reinterpret_cast<FxEffectDef**>(reinterpret_cast<uintptr_t>(m_structure) + field.iOffset);

        if (fx)
            m_info_string.SetValueForKey(std::string(field.szName), std::string(AssetName(fx->name)));
        else
            m_info_string.SetValueForKey(std::string(field.szName), "");
        break;
    }

    case CSPFT_XMODEL:
    {
        const auto* model = *reinterpret_cast<XModel**>(reinterpret_cast<uintptr_t>(m_structure) + field.iOffset);

        if (model)
            m_info_string.SetValueForKey(std::string(field.szName), std::string(AssetName(model->name)));
        else
            m_info_string.SetValueForKey(std::string(field.szName), "");
        break;
    }

    case CSPFT_MATERIAL:
    {
        const auto* material = *reinterpret_cast<Material**>(reinterpret_cast<uintptr_t>(m_structure) + field.iOffset);

        if (material)
            m_info_string.SetValueForKey(std::string(field.szName), std::string(AssetName(material->info.name)));
        else
            m_info_string.SetValueForKey(std::string(field.szName), "");
        break;
    }

    case CSPFT_PHYS_COLLMAP:
    {
        const auto* physCollMap = *reinterpret_cast<PhysCollmap**>(reinterpret_cast<uintptr_t>(m_structure) + field.iOffset);

        if (physCollMap)
            m_info_string.SetValueForKey(std::string(field.szName), std::string(AssetName(physCollMap->name)));
        else
            m_info_string.SetValueForKey(std::string(field.szName), "");
        break;
    }

    case CSPFT_SOUND:
    {
        const auto* sndAlias = reinterpret_cast<SndAliasCustom*>(reinterpret_cast<uintptr_t>(m_structure) + field.iOffset);

        if (sndAlias->name)
            m_info_string.SetValueForKey(std::string(field.szName), std::string(sndAlias->name->soundName));
        else
            m_info_string.SetValueForKey(std::string(field.szName), "");
        break;
    }

    case CSPFT_TRACER:
    {
        const auto* tracer = *reinterpret_cast<TracerDef**>(reinterpret_cast<uintptr_t>(m_structure) + field.iOffset);

        if (tracer)
            m_info_string.SetValueForKey(std::string(field.szName), std::string(AssetName(tracer->name)));
        else
            m_info_string.SetValueForKey(std::string(field.szName), "");
        break;
    }

    case CSPFT_SCRIPT_STRING:
        FillFromScriptString(std::string(field.szName), field.iOffset);
        break;

    case CSPFT_NUM_BASE_FIELD_TYPES:
    default:
        assert(false);
        break;
    }
}

void InfoStringFromStructConverter::FillInfoString()
{
    for (auto fieldIndex = 0u; fieldIndex < m_field_count; fieldIndex++)
    {
        const auto& field = m_fields[fieldIndex];
        assert(field.iFieldType >= 0);

        if (field.iFieldType < CSPFT_NUM_BASE_FIELD_TYPES)
            FillFromBaseField(field);
        else
            FillFromExtensionField(field);
    }
}

InfoStringFromStructConverter::InfoStringFromStructConverter(const void* structure, const cspField_t* fields, const size_t fieldCount)
    : InfoStringFromStructConverterBase(structure),
      m_fields(fields),
      m_field_count(fieldCount),
      m_mph_in_double_precision(false)
{
}

InfoStringFromStructConverter::InfoStringFromStructConverter(const void* structure,
                                                             const cspField_t* fields,
                                                             const size_t fieldCount,
                                                             std::function<std::string(scr_string_t)> scriptStringValueCallback)
    : InfoStringFromStructConverterBase(structure, std::move(scriptStringValueCallback)),
      m_fields(fields),
      m_field_count(fieldCount),
      m_mph_in_double_precision(false)
{
}

void InfoStringFromStructConverter::SetMphInDoublePrecision(const bool mphInDoublePrecision)
{
    m_mph_in_double_precision = mphInDoublePrecision;
}
