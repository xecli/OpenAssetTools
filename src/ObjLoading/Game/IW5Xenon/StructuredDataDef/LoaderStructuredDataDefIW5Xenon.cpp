#include "LoaderStructuredDataDefIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/StructuredDataDef/StructuredDataDefValuesIW5Xenon.h"
#include "StructuredDataDef/StructuredDataDefReader.h"
#include "Utils/Alignment.h"
#include "Utils/Logging/Log.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <nlohmann/json.hpp>
#include <optional>
#include <vector>

using namespace IW5;
using namespace IW5Xenon;

namespace
{
    // Reads a structured data definition set from the common text form the IW5 Xbox 360 dumper writes, as the IW4 loader
    // does; the IW5 Xbox 360 build stores IW5::StructuredDataDefSet.
    class StructuredDataDefLoader final : public AssetCreator<AssetStructuredDataDefSet>
    {
    public:
        StructuredDataDefLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto file = m_search_path.Open(assetName);
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            StructuredDataDefReader reader(*file.m_stream, assetName, m_search_path);

            bool readingDefsSuccessful;
            const auto defs = reader.ReadStructureDataDefs(readingDefsSuccessful);

            if (!readingDefsSuccessful)
                return AssetCreationResult::Failure();

            auto* set = ConvertSet(assetName, defs);
            if (!ApplyValues(assetName, *set))
                return AssetCreationResult::Failure();

            return AssetCreationResult::Success(context.AddAsset<AssetStructuredDataDefSet>(assetName, set));
        }

    private:
        // The game's linker allocates every array of a definition, an empty one included (stock definitions point at
        // empty arrays, as stock string tables do).
        template<typename T> T* AllocArray(const size_t count) const
        {
            return m_memory.Alloc<T>(std::max(count, static_cast<size_t>(1u)));
        }

        // Applies the optional values file the dumper writes next to the definition (StructuredDataDefValuesIW5Xenon.h).
        bool ApplyValues(const std::string& assetName, StructuredDataDefSet& set) const
        {
            const auto fileName = structured_data_def::GetValuesFileNameForAssetIW5Xenon(assetName);
            const auto file = m_search_path.Open(fileName);
            if (!file.IsOpen())
                return true;

            const auto jRoot = nlohmann::json::parse(*file.m_stream, nullptr, false);
            if (jRoot.is_discarded() || !jRoot.is_object() || jRoot.value("_type", "") != "structureddatadefvalues" || jRoot.value("_version", 0) != 1)
            {
                con::error("Invalid structured data definition values file \"{}\"", fileName);
                return false;
            }

            const auto typeData = [](const nlohmann::json& jEntry, StructuredDataType& type)
            {
                if (jEntry.contains("typeData") && structured_data_def::TypeDataIsUnusedIW5Xenon(type.type))
                    type.u.stringDataLength = jEntry["typeData"].get<unsigned>();
            };

            for (const auto& jDef : jRoot.value("defs", nlohmann::json::array()))
            {
                const auto defIndex = jDef.value("def", -1);
                if (defIndex < 0 || static_cast<unsigned>(defIndex) >= set.defCount)
                {
                    con::error("{}: no definition {}", fileName, defIndex);
                    return false;
                }
                auto& def = set.defs[defIndex];

                if (!RebuildArrays(fileName, def, jDef))
                    return false;

                for (const auto& jStruct : jDef.value("structs", nlohmann::json::array()))
                {
                    const auto structIndex = jStruct.value("index", -1);
                    if (structIndex < 0 || structIndex >= def.structCount)
                    {
                        con::error("{}: no struct {}", fileName, structIndex);
                        return false;
                    }
                    def.structs[structIndex].bitOffset = jStruct.value("bitOffset", 0u);
                }

                for (const auto& jProperty : jDef.value("properties", nlohmann::json::array()))
                {
                    const auto structIndex = jProperty.value("struct", -1);
                    const auto name = jProperty.value("name", std::string());
                    if (structIndex < 0 || structIndex >= def.structCount)
                    {
                        con::error("{}: no struct {}", fileName, structIndex);
                        return false;
                    }
                    auto& gameStruct = def.structs[structIndex];
                    StructuredDataStructProperty* property = nullptr;
                    for (auto i = 0; i < gameStruct.propertyCount; i++)
                    {
                        if (gameStruct.properties[i].name == name)
                            property = &gameStruct.properties[i];
                    }
                    if (!property)
                    {
                        con::error("{}: struct {} has no property \"{}\"", fileName, structIndex, name);
                        return false;
                    }

                    if (jProperty.contains("validation"))
                    {
                        const auto& jValidation = jProperty["validation"];
                        const auto validation = jValidation.is_string() ? structured_data_def::GetValidationByNameIW5Xenon(jValidation.get<std::string>())
                                                                        : std::optional(static_cast<StructuredDataValidationType>(jValidation.get<int>()));
                        if (!validation)
                        {
                            con::error("{}: unknown validation of property \"{}\"", fileName, name);
                            return false;
                        }
                        property->validation = *validation;
                    }
                    typeData(jProperty, property->type);

                    if (jProperty.contains("array"))
                    {
                        const auto array = jProperty["array"].get<int>();
                        const auto arrayCount = property->type.type == DATA_INDEXED_ARRAY ? def.indexedArrayCount
                                                : property->type.type == DATA_ENUM_ARRAY  ? def.enumedArrayCount
                                                                                          : 0;
                        if (array < 0 || array >= arrayCount)
                        {
                            con::error("{}: property \"{}\" names no array {}", fileName, name, array);
                            return false;
                        }
                        property->type.u.indexedArrayIndex = array;
                    }
                }

                const auto applyArrays = [&](const char* key, auto* arrays, const int count)
                {
                    for (const auto& jArray : jDef.value(key, nlohmann::json::array()))
                    {
                        const auto index = jArray.value("index", -1);
                        if (index < 0 || index >= count)
                        {
                            con::error("{}: no {} entry {}", fileName, key, index);
                            return false;
                        }
                        typeData(jArray, arrays[index].elementType);
                    }
                    return true;
                };
                if (!applyArrays("indexedArrays", def.indexedArrays, def.indexedArrayCount)
                    || !applyArrays("enumedArrays", def.enumedArrays, def.enumedArrayCount))
                    return false;

                if (jDef.contains("rootTypeData") && structured_data_def::TypeDataIsUnusedIW5Xenon(def.rootType.type))
                    def.rootType.u.stringDataLength = jDef["rootTypeData"].get<unsigned>();
            }

            return true;
        }

        template<typename T> T* StoreArrays(const std::vector<T>& arrays) const
        {
            auto* out = AllocArray<T>(arrays.size());
            std::ranges::copy(arrays, out);
            return out;
        }

        struct StoredArray
        {
            StructuredDataTypeCategory type;
            unsigned typeData;
            int count;
            unsigned elementSize;
        };

        static std::optional<std::vector<StoredArray>> ReadArrayOrder(const nlohmann::json& jDef, const char* key)
        {
            std::vector<StoredArray> order;
            if (!jDef.contains(key))
                return order;
            for (const auto& jArray : jDef[key])
            {
                if (!jArray.is_array() || jArray.size() != 4u)
                    return std::nullopt;
                order.push_back({static_cast<StructuredDataTypeCategory>(jArray[0].get<int>()),
                                 jArray[1].get<unsigned>(),
                                 jArray[2].get<int>(),
                                 jArray[3].get<unsigned>()});
            }
            return order;
        }

        // Replaces the array tables of a definition by the stored ones the values file gives; each property that uses an
        // array then names its stored array ("array"), which the values file gives for every such property.
        bool RebuildArrays(const std::string& fileName, StructuredDataDef& def, const nlohmann::json& jDef) const
        {
            const auto indexedOrder = ReadArrayOrder(jDef, "indexedArrayOrder");
            const auto enumedOrder = ReadArrayOrder(jDef, "enumedArrayOrder");
            if (!indexedOrder || !enumedOrder)
            {
                con::error("{}: invalid array order", fileName);
                return false;
            }

            const auto isArrayIndex = [&](const StoredArray& array)
            {
                if (array.type == DATA_INDEXED_ARRAY)
                    return array.typeData < (indexedOrder->empty() ? static_cast<size_t>(def.indexedArrayCount) : indexedOrder->size());
                if (array.type == DATA_ENUM_ARRAY)
                    return array.typeData < (enumedOrder->empty() ? static_cast<size_t>(def.enumedArrayCount) : enumedOrder->size());
                return true;
            };

            if (!indexedOrder->empty())
            {
                if (!std::ranges::all_of(*indexedOrder, isArrayIndex))
                {
                    con::error("{}: an indexed array names an array that does not exist", fileName);
                    return false;
                }
                def.indexedArrayCount = static_cast<int>(indexedOrder->size());
                std::vector<StructuredDataIndexedArray> arrays;
                for (const auto& stored : *indexedOrder)
                    arrays.push_back({
                        .arraySize = stored.count, .elementType = {.type = stored.type, .u = {stored.typeData}},
                             .elementSize = stored.elementSize
                    });
                def.indexedArrays = StoreArrays(arrays);
            }

            if (!enumedOrder->empty())
            {
                if (!std::ranges::all_of(*enumedOrder, isArrayIndex))
                {
                    con::error("{}: an enumed array names an array that does not exist", fileName);
                    return false;
                }
                def.enumedArrayCount = static_cast<int>(enumedOrder->size());
                std::vector<StructuredDataEnumedArray> arrays;
                for (const auto& stored : *enumedOrder)
                    arrays.push_back({
                        .enumIndex = stored.count, .elementType = {.type = stored.type, .u = {stored.typeData}},
                             .elementSize = stored.elementSize
                    });
                def.enumedArrays = StoreArrays(arrays);
            }

            return true;
        }

        static StructuredDataType ConvertType(const CommonStructuredDataType inputType)
        {
            switch (inputType.m_category)
            {
            case CommonStructuredDataTypeCategory::INT:
                return {.type = DATA_INT, .u = {}};
            case CommonStructuredDataTypeCategory::BYTE:
                return {.type = DATA_BYTE, .u = {}};
            case CommonStructuredDataTypeCategory::BOOL:
                return {.type = DATA_BOOL, .u = {}};
            case CommonStructuredDataTypeCategory::FLOAT:
                return {.type = DATA_FLOAT, .u = {}};
            case CommonStructuredDataTypeCategory::SHORT:
                return {.type = DATA_SHORT, .u = {}};
            case CommonStructuredDataTypeCategory::STRING:
                return {.type = DATA_STRING, .u = {static_cast<unsigned>(inputType.m_info.string_length)}};
            case CommonStructuredDataTypeCategory::ENUM:
                return {.type = DATA_ENUM, .u = {static_cast<unsigned>(inputType.m_info.type_index)}};
            case CommonStructuredDataTypeCategory::STRUCT:
                return {.type = DATA_STRUCT, .u = {static_cast<unsigned>(inputType.m_info.type_index)}};
            case CommonStructuredDataTypeCategory::INDEXED_ARRAY:
                return {.type = DATA_INDEXED_ARRAY, .u = {static_cast<unsigned>(inputType.m_info.type_index)}};
            case CommonStructuredDataTypeCategory::ENUM_ARRAY:
                return {.type = DATA_ENUM_ARRAY, .u = {static_cast<unsigned>(inputType.m_info.type_index)}};
            case CommonStructuredDataTypeCategory::UNKNOWN:
            default:
                assert(false);
                return {.type = DATA_INT, .u = {0}};
            }
        }

        void ConvertEnum(CommonStructuredDataEnum& inputEnum, StructuredDataEnum& outputEnum) const
        {
            outputEnum.entryCount = static_cast<int>(inputEnum.m_entries.size());
            if (inputEnum.m_reserved_entry_count <= 0)
                outputEnum.reservedEntryCount = outputEnum.entryCount;
            else
                outputEnum.reservedEntryCount = inputEnum.m_reserved_entry_count;

            inputEnum.SortEntriesByName();
            outputEnum.entries = AllocArray<StructuredDataEnumEntry>(inputEnum.m_entries.size());
            for (auto entryIndex = 0u; entryIndex < inputEnum.m_entries.size(); entryIndex++)
            {
                auto& outputEntry = outputEnum.entries[entryIndex];
                const auto& inputEntry = inputEnum.m_entries[entryIndex];

                outputEntry.string = m_memory.Dup(inputEntry.m_name.c_str());
                outputEntry.index = static_cast<uint16_t>(inputEntry.m_value);
            }
        }

        void ConvertStruct(CommonStructuredDataStruct& inputStruct, StructuredDataStruct& outputStruct) const
        {
            outputStruct.size = static_cast<int>(inputStruct.m_size_in_byte);
            outputStruct.bitOffset = static_cast<unsigned>(inputStruct.m_bit_offset);

            outputStruct.propertyCount = static_cast<int>(inputStruct.m_properties.size());
            inputStruct.SortPropertiesByName();
            outputStruct.properties = AllocArray<StructuredDataStructProperty>(inputStruct.m_properties.size());
            for (auto propertyIndex = 0u; propertyIndex < inputStruct.m_properties.size(); propertyIndex++)
            {
                auto& outputProperty = outputStruct.properties[propertyIndex];
                const auto& inputProperty = inputStruct.m_properties[propertyIndex];

                outputProperty.name = m_memory.Dup(inputProperty.m_name.c_str());
                outputProperty.type = ConvertType(inputProperty.m_type);

                if (outputProperty.type.type != DATA_BOOL)
                {
                    assert(inputProperty.m_offset_in_bits % 8 == 0);
                    outputProperty.offset = static_cast<unsigned>(inputProperty.m_offset_in_bits / 8uz);
                }
                else
                    outputProperty.offset = static_cast<unsigned>(inputProperty.m_offset_in_bits);

                // The common text form has no validation type; the game's properties have none.
                outputProperty.validation = VALIDATION_NONE;
            }
        }

        static void ConvertIndexedArray(const CommonStructuredDataIndexedArray& inputIndexedArray, StructuredDataIndexedArray& outputIndexedArray)
        {
            outputIndexedArray.arraySize = static_cast<int>(inputIndexedArray.m_element_count);
            outputIndexedArray.elementType = ConvertType(inputIndexedArray.m_array_type);
            outputIndexedArray.elementSize = static_cast<unsigned>(utils::Align(inputIndexedArray.m_element_size_in_bits, 8uz) / 8uz);
        }

        void ConvertEnumedArray(const CommonStructuredDataEnumedArray& inputEnumedArray, StructuredDataEnumedArray& outputEnumedArray)
        {
            outputEnumedArray.enumIndex = static_cast<int>(inputEnumedArray.m_enum_index);
            outputEnumedArray.elementType = ConvertType(inputEnumedArray.m_array_type);
            outputEnumedArray.elementSize = static_cast<unsigned>(utils::Align(inputEnumedArray.m_element_size_in_bits, 8uz) / 8uz);
        }

        void ConvertDef(const CommonStructuredDataDef& inputDef, StructuredDataDef& outputDef)
        {
            outputDef.version = inputDef.m_version;
            outputDef.formatChecksum = static_cast<unsigned>(inputDef.m_checksum);

            outputDef.enumCount = static_cast<int>(inputDef.m_enums.size());
            outputDef.enums = AllocArray<StructuredDataEnum>(inputDef.m_enums.size());
            for (auto enumIndex = 0u; enumIndex < inputDef.m_enums.size(); enumIndex++)
                ConvertEnum(*inputDef.m_enums[enumIndex], outputDef.enums[enumIndex]);

            outputDef.structCount = static_cast<int>(inputDef.m_structs.size());
            outputDef.structs = AllocArray<StructuredDataStruct>(inputDef.m_structs.size());
            for (auto structIndex = 0u; structIndex < inputDef.m_structs.size(); structIndex++)
                ConvertStruct(*inputDef.m_structs[structIndex], outputDef.structs[structIndex]);

            outputDef.indexedArrayCount = static_cast<int>(inputDef.m_indexed_arrays.size());
            outputDef.indexedArrays = AllocArray<StructuredDataIndexedArray>(inputDef.m_indexed_arrays.size());
            for (auto indexedArrayIndex = 0u; indexedArrayIndex < inputDef.m_indexed_arrays.size(); indexedArrayIndex++)
                ConvertIndexedArray(inputDef.m_indexed_arrays[indexedArrayIndex], outputDef.indexedArrays[indexedArrayIndex]);

            outputDef.enumedArrayCount = static_cast<int>(inputDef.m_enumed_arrays.size());
            outputDef.enumedArrays = AllocArray<StructuredDataEnumedArray>(inputDef.m_enumed_arrays.size());
            for (auto enumedArrayIndex = 0u; enumedArrayIndex < inputDef.m_enumed_arrays.size(); enumedArrayIndex++)
                ConvertEnumedArray(inputDef.m_enumed_arrays[enumedArrayIndex], outputDef.enumedArrays[enumedArrayIndex]);

            outputDef.rootType = ConvertType(inputDef.m_root_type);
            outputDef.size = static_cast<unsigned>(inputDef.m_size_in_byte);
        }

        StructuredDataDefSet* ConvertSet(const std::string& assetName, const std::vector<std::unique_ptr<CommonStructuredDataDef>>& commonDefs)
        {
            auto* set = m_memory.Alloc<StructuredDataDefSet>();
            set->name = m_memory.Dup(assetName.c_str());

            set->defCount = static_cast<unsigned>(commonDefs.size());
            set->defs = m_memory.Alloc<StructuredDataDef>(commonDefs.size());

            for (auto defIndex = 0u; defIndex < commonDefs.size(); defIndex++)
                ConvertDef(*commonDefs[defIndex], set->defs[defIndex]);

            return set;
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace structured_data_def
{
    std::unique_ptr<AssetCreator<AssetStructuredDataDefSet>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<StructuredDataDefLoader>(memory, searchPath);
    }
} // namespace structured_data_def
