#include "LoaderXModelIW5Xenon.h"

#include "Game/IW5Xenon/ConsoleFile/ConsoleFileReaderIW5Xenon.h"
#include "Game/IW5Xenon/XModel/XModelFileIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/Zone/ScriptStringOrderIW5Xenon.h"
#include "Utils/Logging/Log.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <optional>
#include <string>
#include <vector>

using namespace IW5Xenon;
using namespace IW5Xenon::xmodel_file;

namespace
{
    std::size_t BoneArrayCount(const XModel& model, const std::size_t array)
    {
        const auto nonRoots = static_cast<std::size_t>(model.boneCount - model.rootBoneCount);
        return BONE_ARRAY_PER_NON_ROOT[array] ? nonRoots : model.boneCount;
    }

    // Reads an IW5 Xbox 360 XModel from its console model file (see XModelFileIW5Xenon.h).
    class ModelReader
    {
    public:
        ModelReader(ConsoleFileReader& in,
                    MemoryManager& memory,
                    ZoneScriptStrings& scriptStrings,
                    AssetCreationContext& context,
                    AssetRegistration<AssetXModel>& registration,
                    XModel& model)
            : m_in(in),
              m_memory(memory),
              m_script_strings(scriptStrings),
              m_context(context),
              m_registration(registration),
              m_model(model)
        {
        }

        void Read()
        {
            m_in.Magic(XMODEL_MAGIC, VERSION);
            std::uint8_t record[XMODEL_RECORD_SIZE];
            static_assert(sizeof(record) == xmodel_record::RECORD_SIZE);
            m_in.Bytes(record, sizeof(record));
            xmodel_record::ReadValues(record, m_model);
            if (m_model.rootBoneCount > m_model.boneCount)
                throw ConsoleFileError("more root bones than bones");

            for (auto array = 0uz; array < BONE_ARRAY_COUNT; array++)
                m_model.boneData[array] = ReadBoneArray(array);

            if (m_in.U8() != 0u)
            {
                m_model.materials = m_memory.Alloc<Material*>(std::max<std::size_t>(m_model.surfaceCount, 1u));
                for (auto i = 0u; i < m_model.surfaceCount; i++)
                    m_model.materials[i] = Dependency<AssetMaterial>(m_in.String());
            }
            for (auto& lod : m_model.lodInfo)
                lod.modelSurfs = Dependency<AssetXModelSurfs>(m_in.String());

            m_model.collisionSurfaces = ReadData(static_cast<std::size_t>(m_model.collisionCount) * COLLISION_SURFACE_SIZE);
            m_model.boneInfo = ReadData(static_cast<std::size_t>(m_model.boneCount) * BONE_INFO_SIZE);
            m_model.surfaceInfo = ReadData(static_cast<std::size_t>(m_model.surfaceCount) * SURFACE_INFO_SIZE);
            m_model.physPreset = Dependency<AssetPhysPreset>(m_in.String());
            m_model.physCollmap = Dependency<AssetPhysCollMap>(m_in.String());
            m_in.End();
        }

    private:
        template<AssetDefinition Asset_t> typename Asset_t::Type* Dependency(const std::optional<std::string>& name)
        {
            if (!name)
                return nullptr;
            auto* info = m_context.LoadDependency<Asset_t>(*name);
            if (!info)
                throw ConsoleFileError(std::format("could not load \"{}\"", *name));
            m_registration.AddDependency(info);
            return info->Asset();
        }

        std::uint8_t* ReadData(const std::size_t bytes)
        {
            const auto kind = static_cast<Kind>(m_in.U8());
            if (kind == Kind::NONE)
                return nullptr;
            if (kind != Kind::DATA || m_in.U32() != bytes)
                throw ConsoleFileError("a model buffer does not have the size of its count");
            auto* data = static_cast<std::uint8_t*>(m_memory.AllocRaw(std::max<std::size_t>(bytes, 1u)));
            m_in.Bytes(data, bytes);
            return data;
        }

        std::uint8_t* ReadBoneArray(const std::size_t array)
        {
            const auto count = BoneArrayCount(m_model, array);
            const auto bytes = count * BONE_ARRAY_STRIDES[array];
            const auto kind = static_cast<Kind>(m_in.U8());
            if (kind == Kind::NONE)
                return nullptr;

            if (kind == Kind::ALIAS)
                return ReadBoneArrayAlias(array, count, bytes);
            if (kind != Kind::DATA)
                throw ConsoleFileError("unknown bone array kind");

            auto* data = static_cast<std::uint8_t*>(m_memory.AllocRaw(std::max<std::size_t>(bytes, 1u)));
            if (array != 0u)
            {
                if (m_in.U32() != bytes)
                    throw ConsoleFileError("a bone array does not have the size of its count");
                m_in.Bytes(data, bytes);
                return data;
            }

            // Bone names: the zone's script string indices of the names, big-endian.
            if (m_in.U16() != count)
                throw ConsoleFileError("the bone names do not have the count of the bones");
            std::vector<std::optional<std::string>> names;
            for (auto bone = 0uz; bone < count; bone++)
                names.emplace_back(m_in.String());
            const auto indices = AddScriptStringsSortedByValue(m_script_strings, names);
            for (auto bone = 0uz; bone < count; bone++)
            {
                data[bone * 2u] = static_cast<std::uint8_t>(indices[bone] >> 8u);
                data[bone * 2u + 1u] = static_cast<std::uint8_t>(indices[bone]);
            }
            AddUsedScriptStrings(data, count);
            return data;
        }

        // A bone array that points into the array of an earlier model of the zone.
        std::uint8_t* ReadBoneArrayAlias(const std::size_t array, const std::size_t count, const std::size_t bytes)
        {
            const auto ownerName = m_in.String();
            const auto offset = static_cast<std::size_t>(m_in.U32());
            if (!ownerName)
                throw ConsoleFileError("a bone array alias names no model");
            auto* owner = m_context.LoadDependency<AssetXModel>(*ownerName);
            if (!owner || owner->IsReference() || !owner->Asset()->boneData[array])
                throw ConsoleFileError(std::format("the bone array of \"{}\" it points into is not loaded", *ownerName));
            m_registration.AddDependency(owner);

            const auto& ownerModel = *owner->Asset();
            const auto ownerBytes = BoneArrayCount(ownerModel, array) * BONE_ARRAY_STRIDES[array];
            if (offset % BONE_ARRAY_STRIDES[array] != 0u || offset > ownerBytes || bytes > ownerBytes - offset)
                throw ConsoleFileError(std::format("a bone array alias is outside the array of \"{}\"", *ownerName));

            auto* data = ownerModel.boneData[array] + offset;
            if (array == 0u)
                AddUsedScriptStrings(data, count);
            return data;
        }

        // The model uses the script strings of its bone names, each once.
        void AddUsedScriptStrings(const std::uint8_t* names, const std::size_t count)
        {
            std::vector<scr_string_t> used;
            for (auto bone = 0uz; bone < count; bone++)
            {
                const auto index = static_cast<scr_string_t>(names[bone * 2u] << 8u | names[bone * 2u + 1u]);
                if (std::ranges::find(used, index) == used.end())
                    used.emplace_back(index);
            }
            for (const auto index : used)
                m_registration.AddScriptString(index);
        }

        ConsoleFileReader& m_in;
        MemoryManager& m_memory;
        ZoneScriptStrings& m_script_strings;
        AssetCreationContext& m_context;
        AssetRegistration<AssetXModel>& m_registration;
        XModel& m_model;
    };

    class XModelLoader final : public AssetCreator<AssetXModel>
    {
    public:
        XModelLoader(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
            : m_memory(memory),
              m_search_path(searchPath),
              m_script_strings(zone.m_script_strings)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto file = m_search_path.Open(GetXModelFileName(assetName));
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            auto* model = m_memory.Alloc<XModel>();
            model->name = m_memory.Dup(assetName.c_str());
            AssetRegistration<AssetXModel> registration(assetName, model);
            try
            {
                ConsoleFileReader in(*file.m_stream);
                ModelReader(in, m_memory, m_script_strings, context, registration, *model).Read();
            }
            catch (const ConsoleFileError& e)
            {
                con::error("Failed to load xmodel \"{}\" from its console file: {}", assetName, e.what());
                return AssetCreationResult::Failure();
            }

            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        }

    private:
        MemoryManager& m_memory;
        ISearchPath& m_search_path;
        ZoneScriptStrings& m_script_strings;
    };
} // namespace

namespace xmodel
{
    std::unique_ptr<AssetCreator<AssetXModel>> CreateLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
    {
        return std::make_unique<XModelLoader>(memory, searchPath, zone);
    }
} // namespace xmodel
