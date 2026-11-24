#include "LoaderSurfaceFxIW5Xenon.h"

#include "Game/IW5Xenon/Fx/JsonSurfaceFxIW5Xenon.h"
#include "Utils/Logging/Log.h"

#include <format>
#include <nlohmann/json.hpp>
#include <optional>

using namespace IW5Xenon;

namespace
{
    std::optional<size_t> SurfaceOf(const std::string& name)
    {
        for (size_t i = 0u; i < std::extent_v<decltype(IMPACT_FX_SURFACE_NAMES)>; i++)
        {
            if (name == IMPACT_FX_SURFACE_NAMES[i])
                return i;
        }
        return std::nullopt;
    }

    class SurfaceFxLoader final : public AssetCreator<AssetSurfaceFx>
    {
    public:
        SurfaceFxLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto file = m_search_path.Open(GetSurfaceFxJsonFileName(assetName));
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            nlohmann::json jRoot;
            try
            {
                jRoot = nlohmann::json::parse(*file.m_stream);
            }
            catch (const nlohmann::json::exception& e)
            {
                con::error("Surface effect table \"{}\": the file is not valid: {}", assetName, e.what());
                return AssetCreationResult::Failure();
            }
            if (!jRoot.is_object() || jRoot.value("_type", "") != "surfacefx" || jRoot.value("_version", 0) != 1)
            {
                con::error("Surface effect table \"{}\": the file is not a surface effect table of version 1", assetName);
                return AssetCreationResult::Failure();
            }

            auto* table = m_memory.Alloc<SurfaceFxTable>();
            table->name = m_memory.Dup(assetName.c_str());
            AssetRegistration<AssetSurfaceFx> registration(assetName, table);
            std::string error;
            if (!CreateTable(jRoot, *table, registration, context, error))
            {
                con::error("Surface effect table \"{}\": {}", assetName, error);
                return AssetCreationResult::Failure();
            }
            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        }

    private:
        bool CreateTable(
            const nlohmann::json& jRoot, SurfaceFxTable& table, GenericAssetRegistration& registration, AssetCreationContext& context, std::string& error)
        {
            const auto jTable = jRoot.find("table");
            if (jTable == jRoot.end() || jTable->is_null())
                return true;
            if (!jTable->is_array() || jTable->size() != SURFACE_FX_TABLE_ENTRIES)
            {
                error = std::format("the table is not an array of {} entries", SURFACE_FX_TABLE_ENTRIES);
                return false;
            }
            table.table = m_memory.Alloc<SurfaceFxEntry>(SURFACE_FX_TABLE_ENTRIES);
            for (size_t entry = 0u; entry < SURFACE_FX_TABLE_ENTRIES; entry++)
            {
                const auto& jEntry = (*jTable)[entry];
                if (!jEntry.is_object())
                {
                    error = "an entry is not an object";
                    return false;
                }
                for (const auto& [surfaceName, jName] : jEntry.items())
                {
                    const auto surface = SurfaceOf(surfaceName);
                    if (!surface)
                    {
                        error = std::format("unknown surface type \"{}\"", surfaceName);
                        return false;
                    }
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
                    table.table[entry].surfaceEffect[*surface] = effect->Asset();
                }
            }
            return true;
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace surface_fx
{
    std::unique_ptr<AssetCreator<AssetSurfaceFx>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<SurfaceFxLoader>(memory, searchPath);
    }
} // namespace surface_fx
