#include "StructuredDataDefValuesIW5Xenon.h"

#include <array>
#include <format>

using namespace IW5;

namespace
{
    constexpr std::array<const char*, VALIDATION_COUNT> VALIDATION_NAMES{
        "none",
        "constant",
        "increaseclamp",
        "increasestrict",
        "deltaclamp",
        "deltastrict",
        "xp",
    };
} // namespace

namespace structured_data_def
{
    std::string GetValuesFileNameForAssetIW5Xenon(const std::string& assetName)
    {
        return std::format("{}.json", assetName);
    }

    const char* GetValidationNameIW5Xenon(const StructuredDataValidationType validation)
    {
        if (validation < 0 || validation >= VALIDATION_COUNT)
            return nullptr;

        return VALIDATION_NAMES[validation];
    }

    std::optional<StructuredDataValidationType> GetValidationByNameIW5Xenon(const std::string& name)
    {
        for (auto i = 0u; i < VALIDATION_NAMES.size(); i++)
        {
            if (name == VALIDATION_NAMES[i])
                return static_cast<StructuredDataValidationType>(i);
        }

        return std::nullopt;
    }

    bool TypeDataIsUnusedIW5Xenon(const StructuredDataTypeCategory type)
    {
        switch (type)
        {
        case DATA_STRING:
        case DATA_ENUM:
        case DATA_STRUCT:
        case DATA_INDEXED_ARRAY:
        case DATA_ENUM_ARRAY:
            return false;
        default:
            return true;
        }
    }
} // namespace structured_data_def
