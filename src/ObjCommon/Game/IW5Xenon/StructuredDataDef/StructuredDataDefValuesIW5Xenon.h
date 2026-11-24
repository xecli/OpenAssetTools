#pragma once

#include "Game/IW5/IW5.h"

#include <optional>
#include <string>

namespace structured_data_def
{
    // The common text form of a structured data definition has no field for a property's validation type, and nothing for
    // the type word of a property or array whose type uses none (stock definitions keep leftover values there). The IW5
    // Xbox 360 dumper writes those that are not zero to this optional file next to the definition; without it the loader
    // gives every property no validation and every unused type word zero.
    std::string GetValuesFileNameForAssetIW5Xenon(const std::string& assetName);

    const char* GetValidationNameIW5Xenon(IW5::StructuredDataValidationType validation);
    std::optional<IW5::StructuredDataValidationType> GetValidationByNameIW5Xenon(const std::string& name);

    // Whether the type word (StructuredDataType::u) of a type is unused: it holds a string length or an index only for
    // strings, enums, structs and arrays.
    bool TypeDataIsUnusedIW5Xenon(IW5::StructuredDataTypeCategory type);
} // namespace structured_data_def
