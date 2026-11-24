#include "StructuredDataDefDumperIW5Xenon.h"

#include "Game/IW5Xenon/StructuredDataDef/StructuredDataDefValuesIW5Xenon.h"
#include "StructuredDataDef/CommonStructuredDataDef.h"
#include "StructuredDataDef/StructuredDataDefDumper.h"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <sstream>

using namespace IW5;
using namespace IW5Xenon;
using namespace std::string_literals;

namespace
{
    CommonStructuredDataType ConvertType(const CommonStructuredDataDef* def, const StructuredDataType in)
    {
        CommonStructuredDataType out;

        switch (in.type)
        {
        case DATA_INT:
            out.m_category = CommonStructuredDataTypeCategory::INT;
            break;
        case DATA_BYTE:
            out.m_category = CommonStructuredDataTypeCategory::BYTE;
            break;
        case DATA_BOOL:
            out.m_category = CommonStructuredDataTypeCategory::BOOL;
            break;
        case DATA_FLOAT:
            out.m_category = CommonStructuredDataTypeCategory::FLOAT;
            break;
        case DATA_SHORT:
            out.m_category = CommonStructuredDataTypeCategory::SHORT;
            break;
        case DATA_STRING:
            out.m_category = CommonStructuredDataTypeCategory::STRING;
            out.m_info.string_length = in.u.stringDataLength;
            break;
        case DATA_ENUM:
            assert(!def->m_enums.empty());
            out.m_category = CommonStructuredDataTypeCategory::ENUM;
            out.m_info.type_index = std::max(std::min(static_cast<size_t>(in.u.enumIndex), def->m_enums.size() - 1uz), 0uz);
            break;
        case DATA_STRUCT:
            assert(!def->m_structs.empty());
            out.m_category = CommonStructuredDataTypeCategory::STRUCT;
            out.m_info.type_index = std::max(std::min(static_cast<size_t>(in.u.structIndex), def->m_structs.size() - 1uz), 0uz);
            break;
        case DATA_INDEXED_ARRAY:
            assert(!def->m_indexed_arrays.empty());
            out.m_category = CommonStructuredDataTypeCategory::INDEXED_ARRAY;
            out.m_info.type_index = std::max(std::min(static_cast<size_t>(in.u.indexedArrayIndex), def->m_indexed_arrays.size() - 1uz), 0uz);
            break;
        case DATA_ENUM_ARRAY:
            assert(!def->m_enumed_arrays.empty());
            out.m_category = CommonStructuredDataTypeCategory::ENUM_ARRAY;
            out.m_info.type_index = std::max(std::min(static_cast<size_t>(in.u.enumedArrayIndex), def->m_enumed_arrays.size() - 1uz), 0uz);
            break;
        case DATA_COUNT:
        default:
            assert(false);
            break;
        }

        return out;
    }

    void ConvertEnum(CommonStructuredDataEnum* out, const StructuredDataEnum* in, const size_t enumIndex)
    {
        out->m_name = "ENUM_" + std::to_string(enumIndex);

        if (in->reservedEntryCount > 0 && in->reservedEntryCount != in->entryCount)
            out->m_reserved_entry_count = std::max(in->reservedEntryCount, 0);
        else
            out->m_reserved_entry_count = -1;

        out->m_entries.resize(static_cast<size_t>(std::max(in->entryCount, 0)));
        for (auto i = 0u; i < out->m_entries.size(); i++)
        {
            auto& outEntry = out->m_entries[i];
            const auto& inEntry = in->entries[i];

            outEntry.m_name = std::string(inEntry.string);
            outEntry.m_value = inEntry.index;
        }

        out->SortEntriesByOffset();
    }

    void ConvertStruct(const CommonStructuredDataDef* def,
                       const StructuredDataDef* gameDef,
                       CommonStructuredDataStruct* out,
                       const StructuredDataStruct* in,
                       const size_t structIndex)
    {
        if (gameDef->rootType.type == DATA_STRUCT && structIndex == static_cast<size_t>(gameDef->rootType.u.structIndex))
        {
            out->m_name = "root";
            out->m_size_in_byte = gameDef->size;
        }
        else
        {
            out->m_name = "STRUCT_" + std::to_string(structIndex);
            out->m_size_in_byte = static_cast<size_t>(std::max(in->size, 0));
        }

        out->m_bit_offset = in->bitOffset;

        out->m_properties.resize(static_cast<size_t>(std::max(in->propertyCount, 0)));
        for (auto i = 0u; i < out->m_properties.size(); i++)
        {
            auto& outProperty = out->m_properties[i];
            const auto& inProperty = in->properties[i];

            outProperty.m_name = std::string(inProperty.name);
            outProperty.m_type = ConvertType(def, inProperty.type);

            if (inProperty.type.type == DATA_BOOL)
                outProperty.m_offset_in_bits = inProperty.offset;
            else
                outProperty.m_offset_in_bits = inProperty.offset * 8;
        }

        out->SortPropertiesByOffset();
    }

    void ConvertIndexedArray(const CommonStructuredDataDef* def, CommonStructuredDataIndexedArray* out, const StructuredDataIndexedArray* in)
    {
        out->m_element_count = static_cast<size_t>(std::max(in->arraySize, 0));
        out->m_element_size_in_bits = in->elementType.type == DATA_BOOL ? 1 : in->elementSize * 8;
        out->m_array_type = ConvertType(def, in->elementType);
    }

    void ConvertEnumedArray(const CommonStructuredDataDef* def, CommonStructuredDataEnumedArray* out, const StructuredDataEnumedArray* in)
    {
        assert(!def->m_enums.empty());
        out->m_element_size_in_bits = in->elementType.type == DATA_BOOL ? 1 : in->elementSize * 8;
        out->m_array_type = ConvertType(def, in->elementType);
        out->m_enum_index = std::max(std::min(static_cast<size_t>(in->enumIndex), def->m_enums.size() - 1uz), 0uz);

        if (def->m_enums.empty())
        {
            assert(false);
            return;
        }

        out->m_element_count = def->m_enums[out->m_enum_index]->ElementCount();
    }

    // The type word of a type that uses none, when it is not zero (see StructuredDataDefValuesIW5Xenon.h).
    void AddTypeData(nlohmann::ordered_json& jEntry, const StructuredDataType& type)
    {
        if (structured_data_def::TypeDataIsUnusedIW5Xenon(type.type) && type.u.stringDataLength != 0u)
            jEntry["typeData"] = type.u.stringDataLength;
    }

    // The values of a definition the text form has no field for, or an empty object when there are none.
    nlohmann::ordered_json CreateDefValues(const StructuredDataDef& def)
    {
        nlohmann::ordered_json jDef = nlohmann::ordered_json::object();

        nlohmann::ordered_json jProperties = nlohmann::ordered_json::array();
        for (auto structIndex = 0; def.structs && structIndex < def.structCount; structIndex++)
        {
            const auto& gameStruct = def.structs[structIndex];
            for (auto propertyIndex = 0; gameStruct.properties && propertyIndex < gameStruct.propertyCount; propertyIndex++)
            {
                const auto& property = gameStruct.properties[propertyIndex];
                nlohmann::ordered_json jProperty;
                if (property.validation != VALIDATION_NONE)
                {
                    const auto* validationName = structured_data_def::GetValidationNameIW5Xenon(property.validation);
                    if (validationName)
                        jProperty["validation"] = validationName;
                    else
                        jProperty["validation"] = static_cast<int>(property.validation);
                }
                AddTypeData(jProperty, property.type);
                if ((property.type.type == DATA_INDEXED_ARRAY && def.indexedArrayCount >= 2)
                    || (property.type.type == DATA_ENUM_ARRAY && def.enumedArrayCount >= 2))
                    jProperty["array"] = property.type.u.indexedArrayIndex;
                if (jProperty.empty())
                    continue;

                nlohmann::ordered_json jEntry;
                jEntry["struct"] = structIndex;
                jEntry["name"] = property.name ? property.name : "";
                jEntry.update(jProperty);
                jProperties.emplace_back(std::move(jEntry));
            }
        }
        if (!jProperties.empty())
            jDef["properties"] = std::move(jProperties);

        const auto addArrays = [&jDef](const char* key, const auto* arrays, const int count)
        {
            nlohmann::ordered_json jArrays = nlohmann::ordered_json::array();
            for (auto i = 0; arrays && i < count; i++)
            {
                nlohmann::ordered_json jArray;
                AddTypeData(jArray, arrays[i].elementType);
                if (jArray.empty())
                    continue;

                nlohmann::ordered_json jEntry;
                jEntry["index"] = i;
                jEntry.update(jArray);
                jArrays.emplace_back(std::move(jEntry));
            }
            if (!jArrays.empty())
                jDef[key] = std::move(jArrays);
        };
        addArrays("indexedArrays", def.indexedArrays, def.indexedArrayCount);
        addArrays("enumedArrays", def.enumedArrays, def.enumedArrayCount);

        // The text form declares arrays where properties use them and its reader makes one array of each shape, numbered in
        // the order they first appear; stock definitions can hold several arrays of one shape, numbered in their own order.
        // Each table as stored: element type, type word, array size (indexed) or enum index (enumed) and element size.
        const auto addOrder = [&jDef](const char* key, const auto* arrays, const int count, const auto& countOf)
        {
            if (!arrays || count < 2)
                return;
            nlohmann::ordered_json jOrder = nlohmann::ordered_json::array();
            for (auto i = 0; i < count; i++)
                jOrder.push_back(
                    {static_cast<int>(arrays[i].elementType.type), arrays[i].elementType.u.stringDataLength, countOf(arrays[i]), arrays[i].elementSize});
            jDef[key] = std::move(jOrder);
        };
        addOrder("indexedArrayOrder",
                 def.indexedArrays,
                 def.indexedArrayCount,
                 [](const StructuredDataIndexedArray& array)
                 {
                     return array.arraySize;
                 });
        addOrder("enumedArrayOrder",
                 def.enumedArrays,
                 def.enumedArrayCount,
                 [](const StructuredDataEnumedArray& array)
                 {
                     return array.enumIndex;
                 });

        // The bit offset of a struct, which the text form has no field for.
        nlohmann::ordered_json jStructs = nlohmann::ordered_json::array();
        for (auto i = 0; def.structs && i < def.structCount; i++)
        {
            if (def.structs[i].bitOffset != 0u)
                jStructs.push_back({
                    {"index",     i                       },
                    {"bitOffset", def.structs[i].bitOffset}
                });
        }
        if (!jStructs.empty())
            jDef["structs"] = std::move(jStructs);

        nlohmann::ordered_json jRoot;
        AddTypeData(jRoot, def.rootType);
        if (!jRoot.empty())
            jDef["rootTypeData"] = jRoot["typeData"];

        return jDef;
    }

    std::unique_ptr<CommonStructuredDataDef> ConvertDef(const StructuredDataDef* in)
    {
        auto out = std::make_unique<CommonStructuredDataDef>();

        out->m_version = in->version;
        out->m_checksum = in->formatChecksum;
        out->m_size_in_byte = in->size;

        out->m_enums.resize(static_cast<size_t>(std::max(in->enumCount, 0)));
        out->m_structs.resize(static_cast<size_t>(std::max(in->structCount, 0)));
        out->m_indexed_arrays.resize(static_cast<size_t>(std::max(in->indexedArrayCount, 0)));
        out->m_enumed_arrays.resize(static_cast<size_t>(std::max(in->enumedArrayCount, 0)));

        for (auto i = 0u; i < out->m_enums.size(); i++)
        {
            auto _enum = std::make_unique<CommonStructuredDataEnum>();
            ConvertEnum(_enum.get(), &in->enums[i], i);
            out->m_enums[i] = std::move(_enum);
        }
        for (auto i = 0u; i < out->m_structs.size(); i++)
        {
            auto _struct = std::make_unique<CommonStructuredDataStruct>();
            ConvertStruct(out.get(), in, _struct.get(), &in->structs[i], i);
            out->m_structs[i] = std::move(_struct);
        }
        for (auto i = 0u; i < out->m_indexed_arrays.size(); i++)
            ConvertIndexedArray(out.get(), &out->m_indexed_arrays[i], &in->indexedArrays[i]);
        for (auto i = 0u; i < out->m_enumed_arrays.size(); i++)
            ConvertEnumedArray(out.get(), &out->m_enumed_arrays[i], &in->enumedArrays[i]);

        out->m_root_type = ConvertType(out.get(), in->rootType);

        return out;
    }
} // namespace

namespace structured_data_def
{
    // The Xbox 360 StructuredDataDefSet has the PC layout. The text form has no field for a property's validation type or
    // the unused type words; those that are not zero go to the optional values file.
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetStructuredDataDefSet::Type>& asset)
    {
        const auto* set = asset.Asset();
        const auto assetFile = context.OpenAssetFile(asset.m_name);

        if (!assetFile || set->defs == nullptr)
            return;

        StructuredDataDefDumper dumper(*assetFile);
        nlohmann::ordered_json jDefs = nlohmann::ordered_json::array();
        for (auto i = 0u; i < set->defCount; i++)
        {
            const auto def = ConvertDef(&set->defs[i]);
            dumper.DumpDef(*def);

            auto jDef = CreateDefValues(set->defs[i]);
            if (!jDef.empty())
            {
                nlohmann::ordered_json jEntry;
                jEntry["def"] = i;
                jEntry.update(jDef);
                jDefs.emplace_back(std::move(jEntry));
            }
        }

        if (jDefs.empty())
            return;

        const auto valuesFile = context.OpenAssetFile(structured_data_def::GetValuesFileNameForAssetIW5Xenon(asset.m_name));
        if (!valuesFile)
            return;

        nlohmann::ordered_json jValues;
        jValues["_type"] = "structureddatadefvalues";
        jValues["_version"] = 1;
        jValues["_game"] = "iw5";
        jValues["defs"] = std::move(jDefs);
        *valuesFile << std::setw(4) << jValues << "\n";
    }
} // namespace structured_data_def
