#include "LoaderImpactFxIW5Xenon.h"

#include "Game/IW5/Weapon/WeaponFields.h"
#include "Game/IW5Xenon/Fx/JsonImpactFxIW5Xenon.h"
#include "Utils/Logging/Log.h"

#include <format>
#include <nlohmann/json.hpp>
#include <optional>

using namespace IW5Xenon;

namespace
{
    template<size_t Count> std::optional<size_t> IndexOf(const char* const (&names)[Count], const std::string& name)
    {
        for (size_t i = 0u; i < Count; i++)
        {
            if (name == names[i])
                return i;
        }
        return std::nullopt;
    }

    std::optional<size_t> RowOf(const std::string& name)
    {
        if (const auto row = IndexOf(IW5::impactTypeNames, name))
            return row;
        for (auto row = std::extent_v<decltype(IW5::impactTypeNames)>; row < IMPACT_FX_TABLE_ROWS; row++)
        {
            if (name == std::to_string(row))
                return row;
        }
        return std::nullopt;
    }

    class ImpactFxLoader final : public AssetCreator<AssetImpactFx>
    {
    public:
        ImpactFxLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto file = m_search_path.Open(GetImpactFxJsonFileName(assetName));
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            nlohmann::json jRoot;
            try
            {
                jRoot = nlohmann::json::parse(*file.m_stream);
            }
            catch (const nlohmann::json::exception& e)
            {
                con::error("Impact effect table \"{}\": the file is not valid: {}", assetName, e.what());
                return AssetCreationResult::Failure();
            }
            if (!jRoot.is_object() || jRoot.value("_type", "") != "impactfx" || jRoot.value("_version", 0) != 1)
            {
                con::error("Impact effect table \"{}\": the file is not an impact effect table of version 1", assetName);
                return AssetCreationResult::Failure();
            }

            auto* table = m_memory.Alloc<FxImpactTable>();
            table->name = m_memory.Dup(assetName.c_str());
            AssetRegistration<AssetImpactFx> registration(assetName, table);
            std::string error;
            if (!CreateTable(jRoot, *table, registration, context, error))
            {
                con::error("Impact effect table \"{}\": {}", assetName, error);
                return AssetCreationResult::Failure();
            }
            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        }

    private:
        static bool LoadEffect(
            const nlohmann::json& jName, FxEffectDef*& slot, GenericAssetRegistration& registration, AssetCreationContext& context, std::string& error)
        {
            if (!jName.is_string())
            {
                error = "an effect name is not a string";
                return false;
            }
            const auto name = jName.get<std::string>();
            auto* effect = context.LoadDependency<AssetFx>(name);
            if (!effect)
            {
                error = std::format("cannot load effect \"{}\"", name);
                return false;
            }
            registration.AddDependency(effect);
            slot = effect->Asset();
            return true;
        }

        bool CreateTable(
            const nlohmann::json& jRoot, FxImpactTable& table, GenericAssetRegistration& registration, AssetCreationContext& context, std::string& error)
        {
            table.table = nullptr;
            const auto jTable = jRoot.find("table");
            if (jTable == jRoot.end() || jTable->is_null())
                return true;
            if (!jTable->is_object())
            {
                error = "the table is not an object";
                return false;
            }
            table.table = m_memory.Alloc<FxImpactEntry>(IMPACT_FX_TABLE_ROWS);
            for (const auto& [rowName, jRow] : jTable->items())
            {
                const auto row = RowOf(rowName);
                if (!row || !jRow.is_object())
                {
                    error = std::format("unknown impact type \"{}\"", rowName);
                    return false;
                }
                auto& entry = table.table[*row];
                for (const auto& [key, jColumns] : jRow.items())
                {
                    const auto flesh = key == "flesh";
                    if ((!flesh && key != "nonflesh") || !jColumns.is_object())
                    {
                        error = std::format("impact type \"{}\" has an unknown member \"{}\"", rowName, key);
                        return false;
                    }
                    for (const auto& [column, jName] : jColumns.items())
                    {
                        const auto index = flesh ? IndexOf(IMPACT_FX_FLESH_NAMES, column) : IndexOf(IMPACT_FX_SURFACE_NAMES, column);
                        if (!index)
                        {
                            error = std::format("impact type \"{}\" has an unknown {} type \"{}\"", rowName, flesh ? "flesh" : "surface", column);
                            return false;
                        }
                        if (!LoadEffect(jName, flesh ? entry.flesh[*index] : entry.nonflesh[*index], registration, context, error))
                            return false;
                    }
                }
            }
            return true;
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace impact_fx
{
    std::unique_ptr<AssetCreator<AssetImpactFx>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<ImpactFxLoader>(memory, searchPath);
    }
} // namespace impact_fx
