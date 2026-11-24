#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5Xenon/World/WorldFileIW5Xenon.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/Logging/Log.h"
#include "Utils/MemoryManager.h"

#include <cstring>
#include <format>
#include <nlohmann/json.hpp>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace IW5Xenon
{
    // A mistake in a world file: the loader reports it with the asset's name and fails the asset.
    class WorldFileError final : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    // The JSON file and blobs of a world asset.
    class WorldFile
    {
    public:
        // Opens <folder>/<name>.json; std::nullopt when there is no such file. Throws WorldFileError for a file that is not
        // valid JSON of the given type and version 1.
        static std::optional<WorldFile> Open(ISearchPath& searchPath, const char* folder, const std::string& assetName, const char* type)
        {
            const auto file = searchPath.Open(GetWorldJsonFileName(folder, assetName));
            if (!file.IsOpen())
                return std::nullopt;

            WorldFile world(searchPath, folder, assetName);
            try
            {
                world.m_json = nlohmann::json::parse(*file.m_stream);
            }
            catch (const nlohmann::json::exception& e)
            {
                throw WorldFileError(std::format("the file is not valid: {}", e.what()));
            }
            if (!world.m_json.is_object() || world.m_json.value("_type", "") != type || world.m_json.value("_version", 0) != 1)
                throw WorldFileError(std::format("the file is not a {} file of version 1", type));
            return world;
        }

        [[nodiscard]] const nlohmann::json& Json() const
        {
            return m_json;
        }

        // The bytes of a blob reference, copied to zone memory (null for a reference of size 0). The size must be a whole
        // number of records of the given size.
        std::uint8_t* Copy(MemoryManager& memory, const nlohmann::json& ref, size_t& size, const char* what, const size_t recordSize = 1u)
        {
            const auto bytes = Get(ref, what, recordSize);
            size = bytes.second;
            if (!size)
                return nullptr;
            auto* copy = memory.Alloc<std::uint8_t>(size);
            std::memcpy(copy, bytes.first, size);
            return copy;
        }

        // The bytes of a blob reference in the .bin file.
        std::pair<const std::uint8_t*, size_t> Get(const nlohmann::json& ref, const char* what, const size_t recordSize = 1u)
        {
            if (!m_blobs)
            {
                const auto file = m_search_path.Open(GetWorldBinFileName(m_folder, m_asset_name));
                if (!file.IsOpen())
                    throw WorldFileError(std::format("{} is in the .bin file, which is missing", what));
                std::vector<std::uint8_t> data(static_cast<size_t>(file.m_length));
                file.m_stream->read(reinterpret_cast<char*>(data.data()), file.m_length);
                if (file.m_stream->gcount() != file.m_length)
                    throw WorldFileError("the .bin file cannot be read");
                m_blobs.emplace(std::move(data));
            }
            const auto bytes = m_blobs->Get(ref, recordSize);
            if (!bytes)
                throw WorldFileError(std::format("{} is not a blob reference inside the .bin file of a whole number of {}-byte records", what, recordSize));
            return *bytes;
        }

    private:
        WorldFile(ISearchPath& searchPath, const char* folder, std::string assetName)
            : m_search_path(searchPath),
              m_folder(folder),
              m_asset_name(std::move(assetName))
        {
        }

        ISearchPath& m_search_path;
        const char* m_folder;
        std::string m_asset_name;
        nlohmann::json m_json;
        std::optional<WorldBlobReader> m_blobs;
    };

    // A member of an object, or null when it is missing.
    inline const nlohmann::json& WorldMember(const nlohmann::json& object, const char* name)
    {
        static const nlohmann::json NULL_JSON;
        if (!object.is_object())
            return NULL_JSON;
        const auto it = object.find(name);
        return it == object.end() ? NULL_JSON : *it;
    }

    template<typename T> T WorldNumber(const nlohmann::json& object, const char* name, const T defaultValue = T{})
    {
        const auto& j = WorldMember(object, name);
        if (j.is_null())
            return defaultValue;
        if (!j.is_number_integer())
            throw WorldFileError(std::format("\"{}\" is not an integer", name));
        if constexpr (std::is_signed_v<T>)
        {
            const auto value = j.get<std::int64_t>();
            if (value < std::numeric_limits<T>::min() || value > std::numeric_limits<T>::max())
                throw WorldFileError(std::format("\"{}\" is out of range", name));
            return static_cast<T>(value);
        }
        else
        {
            if (!j.is_number_unsigned())
                throw WorldFileError(std::format("\"{}\" is out of range", name));
            const auto value = j.get<std::uint64_t>();
            if (value > std::numeric_limits<T>::max())
                throw WorldFileError(std::format("\"{}\" is out of range", name));
            return static_cast<T>(value);
        }
    }

    inline float WorldFloat(const nlohmann::json& object, const char* name)
    {
        const auto& j = WorldMember(object, name);
        if (j.is_null())
            return 0.0f;
        float value;
        if (!WorldFloatFromJson(j, value))
            throw WorldFileError(std::format("\"{}\" is not a number", name));
        return value;
    }

    // A string member duplicated to zone memory; null when missing.
    inline const char* WorldString(MemoryManager& memory, const nlohmann::json& object, const char* name)
    {
        const auto& j = WorldMember(object, name);
        if (j.is_null())
            return nullptr;
        if (!j.is_string())
            throw WorldFileError(std::format("\"{}\" is not a string", name));
        return memory.Dup(j.get_ref<const std::string&>().c_str());
    }

    inline const char* WorldStringValue(MemoryManager& memory, const nlohmann::json& j, const char* what)
    {
        if (j.is_null())
            return nullptr;
        if (!j.is_string())
            throw WorldFileError(std::format("{} is not a string", what));
        return memory.Dup(j.get_ref<const std::string&>().c_str());
    }

    // A record given as hex digits.
    inline void WorldRecord(const nlohmann::json& object, const char* name, std::uint8_t* record, const size_t size)
    {
        const auto& j = WorldMember(object, name);
        if (j.is_null())
        {
            std::memset(record, 0, size);
            return;
        }
        if (!WorldUnhex(j, record, size))
            throw WorldFileError(std::format("\"{}\" is not {} bytes of hex digits", name, size));
    }

    inline const nlohmann::json& WorldArray(const nlohmann::json& object, const char* name)
    {
        const auto& j = WorldMember(object, name);
        if (!j.is_null() && !j.is_array())
            throw WorldFileError(std::format("\"{}\" is not an array", name));
        return j;
    }

    // Opens the asset's file and creates it: no action without a file, a failure (reported with the asset's name) for a
    // file with a mistake.
    template<typename Create>
    AssetCreationResult
        CreateWorldAsset(ISearchPath& searchPath, const char* folder, const char* type, const char* typeName, const std::string& assetName, Create&& create)
    {
        try
        {
            auto file = WorldFile::Open(searchPath, folder, assetName, type);
            if (!file)
                return AssetCreationResult::NoAction();
            return create(*file);
        }
        catch (const WorldFileError& e)
        {
            con::error("{} \"{}\": {}", typeName, assetName, e.what());
            return AssetCreationResult::Failure();
        }
    }

    // A dependency named in a file.
    template<typename AssetType>
    typename AssetType::Type*
        WorldDependency(AssetCreationContext& context, GenericAssetRegistration& registration, const nlohmann::json& jName, const char* what)
    {
        if (jName.is_null())
            return nullptr;
        if (!jName.is_string())
            throw WorldFileError(std::format("a {} name is not a string", what));
        const auto& name = jName.get_ref<const std::string&>();
        auto* asset = context.LoadDependency<AssetType>(name);
        if (!asset)
            throw WorldFileError(std::format("cannot load {} \"{}\"", what, name));
        registration.AddDependency(asset);
        return asset->Asset();
    }
} // namespace IW5Xenon
