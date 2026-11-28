#include "LoaderXModelGltfIW5Xenon.h"

#include "Game/IW5/XModel/JsonXModelIW5.h"
#include "Game/IW5/XModel/XModelConstantsIW5.h"
#include "Utils/Logging/Log.h"
#include "Utils/Pack.h"
#include "Utils/QuatInt16.h"
#include "Utils/StringUtils.h"
#include "XModel/CollisionTreeCreator.h"
#include "XModel/Gltf/GltfBinInput.h"
#include "XModel/Gltf/GltfLoader.h"
#include "XModel/Gltf/GltfTextInput.h"
#include "XModel/PartClassificationState.h"
#include "XModel/TangentData.h"
#include "XModel/XModelCommon.h"

#pragma warning(push, 0)
#include <Eigen>
#include <nlohmann/json.hpp>
#pragma warning(pop)

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <format>
#include <limits>
#include <numeric>
#include <optional>
#include <ranges>
#include <span>
#include <unordered_map>
#include <vector>

using namespace IW5Xenon;

namespace
{
    constexpr auto MAX_LODS = XMODEL_LOD_COUNT;

    // XSurface (128 bytes): +0x00 tileMode, +0x01 flags, +0x02 vertex count, +0x04 triangle count, +0x08 quantize
    // scale, +0x10 blend vertex counts, +0x20 D3DVertexBuffer and +0x48 D3DIndexBuffer (set up by the game when it
    // loads the surface; stored as 0), +0x40 rigid vertex list count, +0x68 part bits.
    constexpr size_t SURFACE_FLAGS = 0x01u;
    constexpr size_t SURFACE_VERTEX_COUNT = 0x02u;
    constexpr size_t SURFACE_TRIANGLE_COUNT = 0x04u;
    constexpr size_t SURFACE_QUANTIZE_SCALE = 0x08u;
    constexpr size_t SURFACE_BLEND_COUNTS = 0x10u;
    constexpr size_t SURFACE_RIGID_COUNT = 0x40u;
    constexpr size_t SURFACE_PART_BITS = 0x68u;

    constexpr std::uint8_t SURFACE_FLAG_NO_COLOR = 0x10u;
    constexpr std::uint8_t SURFACE_FLAG_QUANTIZED = 0x20u;
    constexpr std::uint8_t SURFACE_FLAG_DEFORMED = 0x40u;

    constexpr unsigned SKEL_MAT_SIZE = 64u; // DObjSkelMat: bone offsets in blends and rigid lists count these
    constexpr std::uint16_t COLLISION_NODE_HAS_LEAFS = 0x8000u;
    constexpr std::uint16_t COLLISION_LEAF_TWO_TRIANGLES = 0x8000u;
    constexpr auto PART_BIT_WORDS = 6u;
    constexpr auto PART_CLASSIFICATION_FILE_MP = "partclassification_mp.csv";

    void PutBe16(std::uint8_t* p, const std::uint16_t value)
    {
        p[0] = static_cast<std::uint8_t>(value >> 8u);
        p[1] = static_cast<std::uint8_t>(value);
    }

    void PutBe32(std::uint8_t* p, const std::uint32_t value)
    {
        p[0] = static_cast<std::uint8_t>(value >> 24u);
        p[1] = static_cast<std::uint8_t>(value >> 16u);
        p[2] = static_cast<std::uint8_t>(value >> 8u);
        p[3] = static_cast<std::uint8_t>(value);
    }

    void PutBeFloat(std::uint8_t* p, const float value)
    {
        PutBe32(p, std::bit_cast<std::uint32_t>(value));
    }

    // Xbox 360 DEC3N: three signed ten-bit components, x in the low bits.
    std::uint32_t PackDec3N(const float (&in)[3])
    {
        std::uint32_t packed = 0u;
        for (auto i = 0u; i < 3u; i++)
        {
            const auto component = std::clamp(static_cast<int>(std::lround(std::clamp(in[i], -1.0f, 1.0f) * 511.0f)), -511, 511);
            packed |= (static_cast<std::uint32_t>(component) & 0x3FFu) << (i * 10u);
        }
        return packed;
    }

    std::uint32_t PackColor(const float (&color)[4])
    {
        std::uint32_t packed = 0u;
        for (auto i = 0u; i < 4u; i++)
            packed = packed << 8u | static_cast<std::uint32_t>(std::lround(std::clamp(color[i], 0.0f, 1.0f) * 255.0f));
        return packed;
    }

    std::uint16_t BoneWeight16(const float value)
    {
        return static_cast<std::uint16_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * static_cast<float>(std::numeric_limits<std::uint16_t>::max())));
    }

    void AddPartBit(std::uint32_t (&partBits)[PART_BIT_WORDS], const size_t boneIndex)
    {
        partBits[boneIndex / 32u] |= 1u << (31u - boneIndex % 32u);
    }

    struct Bounds
    {
        Eigen::Vector3f mins{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
        Eigen::Vector3f maxs{-std::numeric_limits<float>::max(), -std::numeric_limits<float>::max(), -std::numeric_limits<float>::max()};

        void Add(const float (&point)[3])
        {
            for (auto i = 0; i < 3; i++)
            {
                mins[i] = std::min(mins[i], point[i]);
                maxs[i] = std::max(maxs[i], point[i]);
            }
        }

        [[nodiscard]] bool Empty() const
        {
            return mins.x() > maxs.x();
        }
    };

    // The vertices and triangles of one surface, in surface order.
    struct SurfaceGeometry
    {
        std::vector<size_t> vertices; // common vertex indices
        std::vector<std::array<std::uint16_t, 3>> triangles;
    };

    class RigidListAccessor final : public xmodel::IRigidVertListAccessor
    {
    public:
        RigidListAccessor(const XModelCommon& common, const SurfaceGeometry& geometry, const size_t triOffset, const size_t triCount)
            : m_common(common),
              m_geometry(geometry),
              m_tri_offset(triOffset),
              m_tri_count(triCount)
        {
        }

        [[nodiscard]] size_t GetTriOffset() const override
        {
            return m_tri_offset;
        }

        [[nodiscard]] size_t GetTriCount() const override
        {
            return m_tri_count;
        }

        [[nodiscard]] std::array<Eigen::Vector3f, 3> GetCoordinatesForTri(const size_t triIndex) const override
        {
            std::array<Eigen::Vector3f, 3> result;
            for (auto i = 0u; i < 3u; i++)
            {
                const auto& vertex = m_common.m_vertices[m_geometry.vertices[m_geometry.triangles[triIndex][i]]];
                result[i] = Eigen::Vector3f(vertex.coordinates[0], vertex.coordinates[1], vertex.coordinates[2]);
            }
            return result;
        }

    private:
        const XModelCommon& m_common;
        const SurfaceGeometry& m_geometry;
        size_t m_tri_offset;
        size_t m_tri_count;
    };

    // What the console needs beyond the IW5 model JSON: per LOD the XModelSurfs it uses (its name; for surfaces of
    // another zone, which have no geometry file here, also the material of each surface) and, for a model with such a
    // LOD, the bounds, radius and quantization its geometry files cannot give.
    struct ConsoleLod
    {
        std::optional<std::string> surfaces;
        std::vector<std::string> materials;
    };

    struct ConsoleModel
    {
        std::vector<ConsoleLod> lods;
        std::optional<std::array<float, 3>> center;
        std::optional<std::array<float, 3>> halfSize;
        std::optional<float> radius;
        std::optional<float> quantization;
    };

    // Takes the console keys out of the model JSON. A LOD without a file (surfaces of another zone) gets an empty one.
    ConsoleModel TakeConsoleModel(nlohmann::json& jRoot)
    {
        ConsoleModel result;
        if (const auto lods = jRoot.find("lods"); lods != jRoot.end() && lods->is_array())
        {
            for (auto& jLod : *lods)
            {
                ConsoleLod lod;
                if (const auto surfaces = jLod.find("surfaces"); surfaces != jLod.end())
                    lod.surfaces = surfaces->get<std::string>();
                if (const auto materials = jLod.find("materials"); materials != jLod.end())
                    lod.materials = materials->get<std::vector<std::string>>();
                if (!jLod.contains("file"))
                    jLod["file"] = "";
                result.lods.emplace_back(std::move(lod));
            }
        }
        if (const auto bounds = jRoot.find("bounds"); bounds != jRoot.end())
        {
            result.center = bounds->at("center").get<std::array<float, 3>>();
            result.halfSize = bounds->at("halfSize").get<std::array<float, 3>>();
        }
        if (const auto radius = jRoot.find("radius"); radius != jRoot.end())
            result.radius = radius->get<float>();
        if (const auto quantization = jRoot.find("quantization"); quantization != jRoot.end())
            result.quantization = quantization->get<float>();
        return result;
    }

    // A model that shows the surfaces of another model of the zone with other materials, as the stock weapon camo
    // models do: "surfacesFrom" names that model, "materials" changes its materials, either by name (an object of
    // base material to new material) or as the whole list (one material per surface of all LODs, in order). The new
    // model points at the base model's XModelSurfs and bone arrays, so the zone stores them once.
    struct SharedSurfacesModel
    {
        std::string base;
        std::unordered_map<std::string, std::string> materialsByName;
        std::optional<std::vector<std::string>> materialList;
    };

    std::optional<SharedSurfacesModel> TakeSharedSurfacesModel(const nlohmann::json& jRoot, const std::string& assetName)
    {
        SharedSurfacesModel result;
        jRoot.at("surfacesFrom").get_to(result.base);
        for (const auto& [key, value] : jRoot.items())
        {
            if (key != "surfacesFrom" && key != "materials" && !key.starts_with('_') && !key.starts_with('$'))
            {
                con::error("xmodel \"{}\": a model with \"surfacesFrom\" takes everything but its materials from the base model, so \"{}\" is not allowed",
                           assetName,
                           key);
                return std::nullopt;
            }
        }

        if (const auto materials = jRoot.find("materials"); materials != jRoot.end())
        {
            if (materials->is_object())
                result.materialsByName = materials->get<std::unordered_map<std::string, std::string>>();
            else
                result.materialList = materials->get<std::vector<std::string>>();
        }
        return result;
    }

    class XModelGltfLoader final : public AssetCreator<AssetXModel>
    {
    public:
        XModelGltfLoader(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
            : m_memory(memory),
              m_search_path(searchPath),
              m_zone(zone),
              m_script_strings(zone.m_script_strings)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto file = m_search_path.Open(xmodel::GetJsonFileNameForAssetName(assetName));
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            IW5::JsonXModel jXModel;
            ConsoleModel console;
            std::optional<SharedSurfacesModel> shared;
            bool badRotationFormulas = false;
            try
            {
                auto jRoot = nlohmann::json::parse(*file.m_stream);
                std::string type;
                unsigned version;
                jRoot.at("_type").get_to(type);
                jRoot.at("_version").get_to(version);
                if (type != "xmodel" || version < 1u || version > 2u)
                {
                    con::error("Tried to load xmodel \"{}\" but did not find expected type xmodel of version 1 or 2", assetName);
                    return AssetCreationResult::Failure();
                }
                if (jRoot.contains("surfacesFrom"))
                {
                    shared = TakeSharedSurfacesModel(jRoot, assetName);
                    if (!shared)
                        return AssetCreationResult::Failure();
                }
                else
                {
                    badRotationFormulas = version == 1u;
                    console = TakeConsoleModel(jRoot);
                    jXModel = jRoot.get<IW5::JsonXModel>();
                }
            }
            catch (const nlohmann::json::exception& e)
            {
                con::error("Failed to parse json of xmodel \"{}\": {}", assetName, e.what());
                return AssetCreationResult::Failure();
            }

            if (shared)
                return CreateSharedSurfacesModel(assetName, *shared, context);

            auto* model = m_memory.Alloc<XModel>();
            model->name = m_memory.Dup(assetName.c_str());
            AssetRegistration<AssetXModel> registration(assetName, model);
            if (!CreateModel(jXModel, console, *model, badRotationFormulas, context, registration))
            {
                con::error("Failed to load xmodel \"{}\"", assetName);
                return AssetCreationResult::Failure();
            }

            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        }

    private:
        static std::string MaterialName(const Material* material)
        {
            if (!material || !material->name)
                return {};
            return material->name[0] == ',' ? &material->name[1] : material->name;
        }

        // The base model's record with the new name and materials. Its bone arrays and XModelSurfs stay shared (the
        // zone writes a buffer and an asset once and points every later user at it), as in the stock camo models.
        AssetCreationResult CreateSharedSurfacesModel(const std::string& assetName, const SharedSurfacesModel& shared, AssetCreationContext& context)
        {
            auto* baseInfo = context.LoadDependency<AssetXModel>(shared.base);
            if (!baseInfo)
            {
                con::error("xmodel \"{}\": could not load the model \"{}\" it takes its surfaces from", assetName, shared.base);
                return AssetCreationResult::Failure();
            }
            if (baseInfo->IsReference())
            {
                con::error("xmodel \"{}\": the model \"{}\" it takes its surfaces from must be built in the same zone", assetName, shared.base);
                return AssetCreationResult::Failure();
            }

            const auto& base = *baseInfo->Asset();
            if (shared.materialList && shared.materialList->size() != base.surfaceCount)
            {
                con::error("xmodel \"{}\": \"materials\" has {} entries, the model \"{}\" has {} surfaces",
                           assetName,
                           shared.materialList->size(),
                           shared.base,
                           base.surfaceCount);
                return AssetCreationResult::Failure();
            }
            for (const auto& name : shared.materialsByName | std::views::keys)
            {
                const auto used = std::ranges::any_of(std::span(base.materials, base.surfaceCount),
                                                      [&name](const Material* material)
                                                      {
                                                          return MaterialName(material) == name;
                                                      });
                if (!used)
                {
                    con::error("xmodel \"{}\": the model \"{}\" has no material \"{}\"", assetName, shared.base, name);
                    return AssetCreationResult::Failure();
                }
            }

            auto* model = m_memory.Alloc<XModel>();
            *model = base;
            model->name = m_memory.Dup(assetName.c_str());
            AssetRegistration<AssetXModel> registration(assetName, model);
            registration.AddDependency(baseInfo);
            for (auto* dependency : baseInfo->m_dependencies)
            {
                if (dependency->m_type != AssetMaterial::EnumEntry)
                    registration.AddDependency(dependency);
            }
            for (const auto scriptString : baseInfo->m_used_script_strings)
                registration.AddScriptString(scriptString);

            model->materials = m_memory.Alloc<Material*>(std::max<size_t>(base.surfaceCount, 1u));
            for (auto i = 0u; i < base.surfaceCount; i++)
            {
                std::string name;
                if (shared.materialList)
                    name = (*shared.materialList)[i];
                else
                {
                    name = MaterialName(base.materials[i]);
                    if (const auto replaced = shared.materialsByName.find(name); replaced != shared.materialsByName.end())
                        name = replaced->second;
                }
                if (name.empty())
                    continue;

                auto* material = context.LoadDependency<AssetMaterial>(name);
                if (!material)
                    return AssetCreationResult::Failure();
                registration.AddDependency(material);
                model->materials[i] = material->Asset();
            }

            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        }

        std::unique_ptr<XModelCommon> LoadLodFile(const std::string& fileName, const bool badRotationFormulas) const
        {
            const auto file = m_search_path.Open(fileName);
            if (!file.IsOpen())
                return nullptr;

            auto extension = std::filesystem::path(fileName).extension().string();
            utils::MakeStringLowerCase(extension);
            if (extension == ".glb")
            {
                gltf::BinInput input;
                if (!input.ReadGltfData(*file.m_stream))
                    return nullptr;
                return gltf::Loader::CreateLoader(input, badRotationFormulas)->Load();
            }
            if (extension == ".gltf")
            {
                gltf::TextInput input;
                if (!input.ReadGltfData(*file.m_stream))
                    return nullptr;
                return gltf::Loader::CreateLoader(input, badRotationFormulas)->Load();
            }
            return nullptr;
        }

        static void AutoGenerateArmature(XModelCommon& common, const IW5::JsonXModel& jXModel)
        {
            common.m_bones.emplace_back(XModelBone{
                .name = jXModel.rootBoneName.value_or(xmodel::DEFAULT_XMODEL_ROOT_BONE_NAME),
                .parentIndex = std::nullopt,
                .scale = {1.0f, 1.0f, 1.0f},
                .globalOffset = {0.0f, 0.0f, 0.0f},
                .localOffset = {0.0f, 0.0f, 0.0f},
                .globalRotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f},
                .localRotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f, .w = 1.0f},
            });
            common.m_bone_weight_data.weights.emplace_back(XModelBoneWeight{.boneIndex = 0u, .weight = 1.0f});
            for (auto& weights : common.m_vertex_bone_weights)
                weights = {.weightOffset = 0u, .weightCount = 1u};
        }

        template<typename T> T* AllocBytes(const size_t bytes)
        {
            return static_cast<T*>(m_memory.AllocRaw(std::max<size_t>(bytes, 1u)));
        }

        // Bone arrays as the game stores them: names, parents, local quaternions and translations, part
        // classification, base pose; and the per-bone bounds.
        bool ApplyBones(const IW5::JsonXModel& jXModel, XModel& model, const XModelCommon& common, AssetRegistration<AssetXModel>& registration)
        {
            const auto boneCount = common.m_bones.size();
            if (boneCount > std::numeric_limits<std::uint8_t>::max())
            {
                con::error("Model has too many bones ({} -> max={})", boneCount, std::numeric_limits<std::uint8_t>::max());
                return false;
            }

            const auto& partClassifications = PartClassifications(model.name);

            auto rootCount = 0u;
            for (const auto& bone : common.m_bones)
            {
                if (bone.parentIndex)
                    break;
                rootCount++;
            }
            for (auto i = rootCount; i < boneCount; i++)
            {
                if (!common.m_bones[i].parentIndex || *common.m_bones[i].parentIndex >= i)
                {
                    con::error("Bone \"{}\": root bones must come first and parents before their children", common.m_bones[i].name);
                    return false;
                }
            }

            model.boneCount = static_cast<std::uint8_t>(boneCount);
            model.rootBoneCount = static_cast<std::uint8_t>(rootCount);
            const auto nonRoots = boneCount - rootCount;
            const auto viewHands = jXModel.type.value_or(IW5::JsonXModelType::RIGID) == IW5::JsonXModelType::VIEWHANDS;

            auto* names = AllocBytes<std::uint8_t>(boneCount * 2u);
            auto* parents = nonRoots ? AllocBytes<std::uint8_t>(nonRoots) : nullptr;
            auto* quats = nonRoots ? AllocBytes<std::uint8_t>(nonRoots * 8u) : nullptr;
            auto* trans = nonRoots ? AllocBytes<std::uint8_t>(nonRoots * 12u) : nullptr;
            auto* partClassification = AllocBytes<std::uint8_t>(boneCount);
            auto* baseMat = AllocBytes<std::uint8_t>(boneCount * 32u);
            auto* boneInfo = AllocBytes<std::uint8_t>(boneCount * 28u);

            for (auto boneIndex = 0u; boneIndex < boneCount; boneIndex++)
            {
                const auto& bone = common.m_bones[boneIndex];
                const auto name = m_script_strings.AddOrGetScriptString(bone.name);
                registration.AddScriptString(name);
                PutBe16(names + boneIndex * 2u, static_cast<std::uint16_t>(name));
                partClassification[boneIndex] = viewHands ? std::uint8_t{0u} : PartClassification(partClassifications, common, partClassification, boneIndex);

                // DObjAnimMat: quaternion, translation, translation weight.
                auto* mat = baseMat + boneIndex * 32u;
                const float quat[4]{bone.globalRotation.x, bone.globalRotation.y, bone.globalRotation.z, bone.globalRotation.w};
                const auto normSquared = quat[0] * quat[0] + quat[1] * quat[1] + quat[2] * quat[2] + quat[3] * quat[3];
                const auto zeroQuat = std::abs(normSquared) < std::numeric_limits<float>::epsilon();
                for (auto i = 0u; i < 4u; i++)
                    PutBeFloat(mat + i * 4u, zeroQuat && i == 3u ? 1.0f : quat[i]);
                for (auto i = 0u; i < 3u; i++)
                    PutBeFloat(mat + 16u + i * 4u, bone.globalOffset[i]);
                PutBeFloat(mat + 28u, zeroQuat ? 2.0f : 2.0f / normSquared);

                WriteBoneInfo(boneInfo + boneIndex * 28u, boneIndex, common);

                if (boneIndex >= rootCount)
                {
                    const auto child = boneIndex - rootCount;
                    parents[child] = static_cast<std::uint8_t>(boneIndex - *bone.parentIndex);
                    for (auto i = 0u; i < 3u; i++)
                        PutBeFloat(trans + child * 12u + i * 4u, viewHands ? 0.0f : bone.localOffset[i]);
                    const float local[4]{bone.localRotation.x, bone.localRotation.y, bone.localRotation.z, bone.localRotation.w};
                    for (auto i = 0u; i < 4u; i++)
                        PutBe16(quats + child * 8u + i * 2u, static_cast<std::uint16_t>(QuatInt16::ToInt16(local[i])));
                }
            }

            model.boneData[0] = names;
            model.boneData[1] = parents;
            model.boneData[2] = quats;
            model.boneData[3] = trans;
            model.boneData[4] = partClassification;
            model.boneData[5] = baseMat;
            model.boneInfo = boneInfo;
            return true;
        }

        // The hit location table of the model: stock multiplayer models (named mp_...) use the multiplayer table, all
        // others the single-player table, as the stock Xbox 360 data shows.
        const PartClassificationState& PartClassifications(const std::string& modelName)
        {
            constexpr auto hitLocCount = std::extent_v<decltype(IW5::HITLOC_NAMES)>;
            if (modelName.starts_with("mp_"))
            {
                m_part_classification_state_mp.Load(IW5::HITLOC_NAMES, hitLocCount, m_search_path, PART_CLASSIFICATION_FILE_MP);
                return m_part_classification_state_mp;
            }
            m_part_classification_state.Load(IW5::HITLOC_NAMES, hitLocCount, m_search_path);
            return m_part_classification_state;
        }

        // A bone the table names gets its hit location; any other bone that of its parent, as in the stock models (the
        // upstream loaders leave such bones at none). Stock first-person arms have none at all; ApplyBones keeps them so.
        static std::uint8_t PartClassification(const PartClassificationState& table,
                                               const XModelCommon& common,
                                               const std::uint8_t* classified,
                                               const unsigned boneIndex)
        {
            const auto& bone = common.m_bones[boneIndex];
            const auto own = table.GetPartClassificationForBoneName(bone.name);
            if (own != 0u || !bone.parentIndex)
                return static_cast<std::uint8_t>(own);
            return classified[*bone.parentIndex];
        }

        // XBoneInfo: bounds (mid point, half size) of the vertices the bone influences, radius squared.
        static void WriteBoneInfo(std::uint8_t* out, const unsigned boneIndex, const XModelCommon& common)
        {
            Bounds bounds;
            bounds.mins.setZero();
            bounds.maxs.setZero();
            for (auto vertexIndex = 0u; vertexIndex < common.m_vertex_bone_weights.size(); vertexIndex++)
            {
                const auto& vertexWeights = common.m_vertex_bone_weights[vertexIndex];
                for (auto i = 0u; i < vertexWeights.weightCount; i++)
                {
                    if (common.m_bone_weight_data.weights[vertexWeights.weightOffset + i].boneIndex == boneIndex)
                        bounds.Add(common.m_vertices[vertexIndex].coordinates);
                }
            }
            const Eigen::Vector3f center = (bounds.mins + bounds.maxs) * 0.5f;
            const Eigen::Vector3f halfSize = bounds.maxs - center;
            for (auto i = 0; i < 3; i++)
            {
                PutBeFloat(out + i * 4u, center[i]);
                PutBeFloat(out + 12u + i * 4u, halfSize[i]);
            }
            PutBeFloat(out + 24u, halfSize.squaredNorm());
        }

        [[nodiscard]] bool VerifyBones(const XModel& model, const XModelCommon& common, const unsigned lod) const
        {
            if (common.m_bones.size() != model.boneCount)
            {
                con::error("Lod {} has a different bone count than lod 0 ({} != {})", lod, common.m_bones.size(), model.boneCount);
                return false;
            }
            for (auto i = 0u; i < model.boneCount; i++)
            {
                if (m_script_strings[model.BoneName(i)] != common.m_bones[i].name)
                {
                    con::error(
                        "Lod {} has different bone names than lod 0 (index {}: {} != {})", lod, i, m_script_strings[model.BoneName(i)], common.m_bones[i].name);
                    return false;
                }
            }
            return true;
        }

        static unsigned WeightCount(const XModelCommon& common, const size_t vertex)
        {
            return common.m_vertex_bone_weights[vertex].weightCount;
        }

        static unsigned RigidBone(const XModelCommon& common, const size_t vertex)
        {
            const auto& weights = common.m_vertex_bone_weights[vertex];
            return weights.weightCount ? common.m_bone_weight_data.weights[weights.weightOffset].boneIndex : 0u;
        }

        // The vertices of a surface in the order of the file (the order the dumper writes and the game uses),
        // and its triangles. Vertices are put in the order the game needs only where the file does not have it
        // already: rigid vertices by bone, blended vertices by weight count.
        static SurfaceGeometry CreateGeometry(const XModelObject& object, const XModelCommon& common)
        {
            SurfaceGeometry geometry;
            for (const auto& face : object.m_faces)
                for (const auto index : face.vertexIndex)
                    geometry.vertices.push_back(index);
            std::ranges::sort(geometry.vertices);
            const auto [first, last] = std::ranges::unique(geometry.vertices);
            geometry.vertices.erase(first, last);

            const auto maxWeights = std::ranges::max(geometry.vertices
                                                     | std::views::transform(
                                                         [&common](const size_t v)
                                                         {
                                                             return WeightCount(common, v);
                                                         }));
            if (maxWeights <= 1u)
                std::ranges::stable_sort(geometry.vertices,
                                         {},
                                         [&common](const size_t v)
                                         {
                                             return RigidBone(common, v);
                                         });
            else
                std::ranges::stable_sort(geometry.vertices,
                                         {},
                                         [&common](const size_t v)
                                         {
                                             return std::max(WeightCount(common, v), 1u);
                                         });

            std::unordered_map<size_t, std::uint16_t> local;
            for (auto i = 0uz; i < geometry.vertices.size(); i++)
                local.emplace(geometry.vertices[i], static_cast<std::uint16_t>(i));
            for (const auto& face : object.m_faces)
                geometry.triangles.push_back({local[face.vertexIndex[0]], local[face.vertexIndex[1]], local[face.vertexIndex[2]]});

            // Rigid triangles are grouped by the bone of their vertices.
            if (maxWeights <= 1u)
            {
                std::ranges::stable_sort(geometry.triangles,
                                         {},
                                         [&common, &geometry](const std::array<std::uint16_t, 3>& tri)
                                         {
                                             return RigidBone(common, geometry.vertices[tri[0]]);
                                         });
            }
            return geometry;
        }

        SurfaceCollisionTree* CreateTree(const XModelCommon& common, const SurfaceGeometry& geometry, const size_t triOffset, const size_t triCount)
        {
            const RigidListAccessor accessor(common, geometry, triOffset, triCount);
            const auto commonTree = xmodel::CreateCollisionTree(accessor);

            auto* tree = m_memory.Alloc<SurfaceCollisionTree>();
            for (auto i = 0; i < 3; i++)
            {
                PutBeFloat(tree->source + i * 4u, commonTree->trans[i]);
                PutBeFloat(tree->source + 12u + i * 4u, commonTree->scale[i]);
            }
            tree->nodeCount = static_cast<std::uint32_t>(commonTree->nodes.size());
            tree->leafCount = static_cast<std::uint32_t>(commonTree->leafs.size());
            PutBe32(tree->source + 0x18u, tree->nodeCount);
            PutBe32(tree->source + 0x20u, tree->leafCount);

            tree->nodes = AllocBytes<std::uint8_t>(tree->nodeCount * 16u);
            for (auto i = 0u; i < tree->nodeCount; i++)
            {
                const auto& node = commonTree->nodes[i];
                auto* out = tree->nodes + i * 16u;
                for (auto j = 0u; j < 3u; j++)
                {
                    PutBe16(out + j * 2u, node.aabb.mins[j]);
                    PutBe16(out + 6u + j * 2u, node.aabb.maxs[j]);
                }
                PutBe16(out + 12u, node.childBeginIndex);
                PutBe16(out + 14u, static_cast<std::uint16_t>(node.childCount | (node.childrenAreLeafs ? COLLISION_NODE_HAS_LEAFS : 0u)));
            }
            tree->leaves = AllocBytes<std::uint8_t>(tree->leafCount * 2u);
            for (auto i = 0u; i < tree->leafCount; i++)
            {
                const auto& leaf = commonTree->leafs[i];
                PutBe16(tree->leaves + i * 2u, static_cast<std::uint16_t>(leaf.triangleBeginIndex | (leaf.twoTriangles ? COLLISION_LEAF_TWO_TRIANGLES : 0u)));
            }
            return tree;
        }

        void CreateRigidLists(XSurface& surface, const XModelCommon& common, const SurfaceGeometry& geometry, std::uint32_t (&partBits)[PART_BIT_WORDS])
        {
            struct Run
            {
                unsigned bone;
                size_t vertexOffset, vertexCount, triOffset, triCount;
            };

            std::vector<Run> runs;
            for (auto v = 0uz; v < geometry.vertices.size(); v++)
            {
                const auto bone = RigidBone(common, geometry.vertices[v]);
                if (runs.empty() || runs.back().bone != bone)
                    runs.push_back({bone, v, 0u, 0u, 0u});
                runs.back().vertexCount++;
            }
            auto tri = 0uz;
            for (auto& run : runs)
            {
                run.triOffset = tri;
                while (tri < geometry.triangles.size() && RigidBone(common, geometry.vertices[geometry.triangles[tri][0]]) == run.bone)
                    tri++;
                run.triCount = tri - run.triOffset;
            }

            surface.rigidCount = static_cast<std::uint32_t>(runs.size());
            surface.rigidLists = m_memory.Alloc<SurfaceRigidList>(std::max<size_t>(runs.size(), 1u));
            for (auto i = 0uz; i < runs.size(); i++)
            {
                const auto& run = runs[i];
                auto& list = surface.rigidLists[i];
                PutBe16(list.source, static_cast<std::uint16_t>(run.bone * SKEL_MAT_SIZE));
                PutBe16(list.source + 2u, static_cast<std::uint16_t>(run.vertexCount));
                PutBe16(list.source + 4u, static_cast<std::uint16_t>(run.triOffset));
                PutBe16(list.source + 6u, static_cast<std::uint16_t>(run.triCount));
                list.tree = CreateTree(common, geometry, run.triOffset, run.triCount);
                AddPartBit(partBits, run.bone);
            }
        }

        void CreateBlends(XSurface& surface, const XModelCommon& common, const SurfaceGeometry& geometry, std::uint32_t (&partBits)[PART_BIT_WORDS])
        {
            std::vector<std::uint16_t> blends;
            for (const auto vertex : geometry.vertices)
            {
                const auto& vertexWeights = common.m_vertex_bone_weights[vertex];
                const auto count = std::max(vertexWeights.weightCount, 1u);
                surface.blendCounts[count - 1u]++;
                const auto* weights = &common.m_bone_weight_data.weights[vertexWeights.weightOffset];
                blends.push_back(static_cast<std::uint16_t>((vertexWeights.weightCount ? weights[0].boneIndex : 0u) * SKEL_MAT_SIZE));
                AddPartBit(partBits, vertexWeights.weightCount ? weights[0].boneIndex : 0u);
                for (auto i = 1u; i < vertexWeights.weightCount; i++)
                {
                    blends.push_back(static_cast<std::uint16_t>(weights[i].boneIndex * SKEL_MAT_SIZE));
                    blends.push_back(BoneWeight16(weights[i].weight));
                    AddPartBit(partBits, weights[i].boneIndex);
                }
            }
            surface.blends = AllocBytes<std::uint8_t>(blends.size() * 2u);
            for (auto i = 0uz; i < blends.size(); i++)
                PutBe16(surface.blends + i * 2u, blends[i]);
            for (auto i = 0u; i < 4u; i++)
                PutBe16(surface.source + SURFACE_BLEND_COUNTS + i * 2u, static_cast<std::uint16_t>(surface.blendCounts[i]));
        }

        void
            WriteVertices(XSurface& surface, const XModelCommon& common, const SurfaceGeometry& geometry, const TangentData& tangents, const float quantization)
        {
            const auto stride = surface.vertexStride;
            surface.vertices = AllocBytes<std::uint8_t>(geometry.vertices.size() * stride);
            for (auto i = 0uz; i < geometry.vertices.size(); i++)
            {
                const auto index = geometry.vertices[i];
                const auto& vertex = common.m_vertices[index];
                const auto& tangent = tangents.m_tangents[index];
                const auto& binormal = tangents.m_binormals[index];
                const float tangentArray[3]{tangent[0], tangent[1], tangent[2]};
                const Eigen::Vector3f normalVector(vertex.normal[0], vertex.normal[1], vertex.normal[2]);
                const auto binormalSign =
                    normalVector.cross(Eigen::Vector3f(tangent[0], tangent[1], tangent[2])).dot(Eigen::Vector3f(binormal[0], binormal[1], binormal[2])) < 0.0f
                        ? -1.0f
                        : 1.0f;

                auto* out = surface.vertices + i * stride;
                if (stride == 32u)
                {
                    for (auto c = 0u; c < 3u; c++)
                        PutBeFloat(out + c * 4u, vertex.coordinates[c]);
                    PutBeFloat(out + 12u, binormalSign);
                    PutBe32(out + 16u, PackColor(vertex.color));
                    PutBe32(out + 20u, pack32::Vec2PackTexCoordsVU(vertex.uv));
                    PutBe32(out + 24u, PackDec3N(vertex.normal));
                    PutBe32(out + 28u, PackDec3N(tangentArray));
                    continue;
                }

                for (auto c = 0u; c < 3u; c++)
                {
                    const auto quantized = std::clamp(std::lround(vertex.coordinates[c] / quantization), -32767l, 32767l);
                    PutBe16(out + c * 2u, static_cast<std::uint16_t>(static_cast<std::int16_t>(quantized)));
                }
                PutBe16(out + 6u, static_cast<std::uint16_t>(binormalSign < 0.0f ? 0xFFFFu : 0x0001u));
                PutBe32(out + 8u, PackDec3N(vertex.normal));
                PutBe32(out + 12u, PackDec3N(tangentArray));
                PutBe32(out + 16u, pack32::Vec2PackTexCoordsVU(vertex.uv));
                if (stride == 24u)
                    PutBe32(out + 20u, PackColor(vertex.color));
            }
        }

        static bool AllWhite(const XModelCommon& common, const SurfaceGeometry& geometry)
        {
            return std::ranges::all_of(geometry.vertices,
                                       [&common](const size_t v)
                                       {
                                           return PackColor(common.m_vertices[v].color) == 0xFFFFFFFFu;
                                       });
        }

        bool CreateSurface(XSurface& surface,
                           const XModelObject& object,
                           const XModelCommon& common,
                           const TangentData& tangents,
                           const float quantization,
                           std::uint32_t (&partBits)[PART_BIT_WORDS])
        {
            if (object.m_faces.empty())
            {
                con::error("Surface \"{}\" has no triangles", object.name);
                return false;
            }
            if (object.m_faces.size() > std::numeric_limits<std::uint16_t>::max())
            {
                con::error("Surface cannot have more than {} triangles", std::numeric_limits<std::uint16_t>::max());
                return false;
            }

            const auto geometry = CreateGeometry(object, common);
            if (geometry.vertices.size() > std::numeric_limits<std::uint16_t>::max())
            {
                con::error("Surface cannot have more than {} vertices", std::numeric_limits<std::uint16_t>::max());
                return false;
            }

            const auto maxWeights = WeightCount(common, geometry.vertices.back());
            if (maxWeights > 4u)
            {
                con::error("Models must not have vertices that are influenced by more than 4 bones");
                return false;
            }

            std::uint8_t flags = SURFACE_FLAG_QUANTIZED;
            if (AllWhite(common, geometry))
                flags |= SURFACE_FLAG_NO_COLOR;
            if (maxWeights > 1u)
                flags |= SURFACE_FLAG_DEFORMED;

            surface.flags = flags;
            surface.vertexStride = (flags & SURFACE_FLAG_QUANTIZED) ? ((flags & SURFACE_FLAG_NO_COLOR) ? 20u : 24u) : 32u;
            surface.vertexCount = static_cast<std::uint16_t>(geometry.vertices.size());
            surface.triangleCount = static_cast<std::uint16_t>(geometry.triangles.size());
            surface.source[SURFACE_FLAGS] = flags;
            PutBe16(surface.source + SURFACE_VERTEX_COUNT, surface.vertexCount);
            PutBe16(surface.source + SURFACE_TRIANGLE_COUNT, surface.triangleCount);
            PutBeFloat(surface.source + SURFACE_QUANTIZE_SCALE, quantization);

            std::uint32_t surfacePartBits[PART_BIT_WORDS]{};
            if (maxWeights > 1u)
                CreateBlends(surface, common, geometry, surfacePartBits);
            else
                CreateRigidLists(surface, common, geometry, surfacePartBits);
            PutBe32(surface.source + SURFACE_RIGID_COUNT, surface.rigidCount);
            for (auto i = 0u; i < PART_BIT_WORDS; i++)
            {
                PutBe32(surface.source + SURFACE_PART_BITS + i * 4u, surfacePartBits[i]);
                partBits[i] |= surfacePartBits[i];
            }

            WriteVertices(surface, common, geometry, tangents, quantization);

            surface.triangles = AllocBytes<std::uint8_t>(geometry.triangles.size() * 6u);
            for (auto i = 0uz; i < geometry.triangles.size(); i++)
                for (auto j = 0u; j < 3u; j++)
                    PutBe16(surface.triangles + i * 6u + j * 2u, geometry.triangles[i][j]);
            return true;
        }

        // Quantized positions are 16-bit multiples of one scale per model: the largest coordinate of the model over
        // the largest 16-bit value.
        static float Quantization(const std::vector<std::unique_ptr<XModelCommon>>& lods)
        {
            auto largest = 0.0f;
            for (const auto& lod : lods)
            {
                if (!lod)
                    continue;
                for (const auto& vertex : lod->m_vertices)
                    for (const auto coordinate : vertex.coordinates)
                        largest = std::max(largest, std::abs(coordinate));
            }
            return largest > 0.0f ? largest / 32767.0f : 1.0f;
        }

        // A LOD whose surfaces are of another zone: the XModelSurfs by name, the material of each surface from the JSON.
        static bool UseOtherZoneSurfaces(const ConsoleLod& lod,
                                         const unsigned lodIndex,
                                         XModel& model,
                                         std::vector<Material*>& materials,
                                         AssetCreationContext& context,
                                         AssetRegistration<AssetXModel>& registration)
        {
            if (!lod.surfaces || lod.materials.empty())
            {
                con::error("Lod {} has neither a file nor the surfaces and materials of another zone", lodIndex);
                return false;
            }
            auto* surfs = context.LoadDependency<AssetXModelSurfs>(*lod.surfaces);
            if (!surfs)
                return false;
            if (!surfs->IsReference() && surfs->Asset()->surfaces && surfs->Asset()->count != lod.materials.size())
            {
                con::error("Lod {}: surfaces \"{}\" have {} surfaces, not {}", lodIndex, *lod.surfaces, surfs->Asset()->count, lod.materials.size());
                return false;
            }
            registration.AddDependency(surfs);
            for (const auto& name : lod.materials)
            {
                auto* material = context.LoadDependency<AssetMaterial>(name);
                if (!material)
                    return false;
                registration.AddDependency(material);
                materials.push_back(material->Asset());
            }
            model.lodInfo[lodIndex].modelSurfs = surfs->Asset();
            return true;
        }

        bool CreateModel(const IW5::JsonXModel& jXModel,
                         const ConsoleModel& console,
                         XModel& model,
                         const bool badRotationFormulas,
                         AssetCreationContext& context,
                         AssetRegistration<AssetXModel>& registration)
        {
            if (jXModel.lods.empty() || jXModel.lods.size() > MAX_LODS)
            {
                con::error("Model must have between 1 and {} lods", MAX_LODS);
                return false;
            }

            std::vector<std::unique_ptr<XModelCommon>> lods;
            const XModelCommon* boneSource = nullptr;
            for (const auto& jLod : jXModel.lods)
            {
                if (jLod.file.empty())
                {
                    lods.emplace_back();
                    continue;
                }
                auto common = LoadLodFile(jLod.file, badRotationFormulas);
                if (!common)
                {
                    con::error("Failed to load model file \"{}\"", jLod.file);
                    return false;
                }
                if (common->m_bones.empty())
                    AutoGenerateArmature(*common, jXModel);
                lods.emplace_back(std::move(common));
                if (!boneSource)
                    boneSource = lods.back().get();
            }

            // A model whose LODs all use surfaces of another zone takes its bones from the JSON's root bone.
            XModelCommon armature;
            if (!boneSource)
            {
                AutoGenerateArmature(armature, jXModel);
                boneSource = &armature;
            }
            if (!ApplyBones(jXModel, model, *boneSource, registration))
                return false;

            const auto quantization = console.quantization.value_or(Quantization(lods));
            std::vector<Material*> materials;
            Bounds modelBounds;
            auto modelRadius = 0.0f;

            for (auto lodIndex = 0u; lodIndex < MAX_LODS; lodIndex++)
            {
                auto& lodInfo = model.lodInfo[lodIndex];
                if (lodIndex >= lods.size())
                {
                    lodInfo.dist = 1000000.0f;
                    continue;
                }

                const auto consoleLod = lodIndex < console.lods.size() ? console.lods[lodIndex] : ConsoleLod{};
                if (!lods[lodIndex])
                {
                    const auto first = materials.size();
                    if (!UseOtherZoneSurfaces(consoleLod, lodIndex, model, materials, context, registration))
                        return false;
                    lodInfo.dist = jXModel.lods[lodIndex].distance;
                    lodInfo.numsurfs = static_cast<std::uint16_t>(materials.size() - first);
                    lodInfo.surfIndex = static_cast<std::uint16_t>(first);
                    continue;
                }

                const auto& common = *lods[lodIndex];
                if (&common != boneSource && !VerifyBones(model, common, lodIndex))
                    return false;

                std::vector<Material*> lodMaterials;
                for (const auto& commonMaterial : common.m_materials)
                {
                    auto* material = context.LoadDependency<AssetMaterial>(commonMaterial.name);
                    if (!material)
                        return false;
                    registration.AddDependency(material);
                    lodMaterials.push_back(material->Asset());
                }

                TangentData tangents;
                tangents.CreateTangentData(common);

                // The surfaces the JSON names (by default <model>_lod<n>); an XModelSurfs of that name the zone already
                // holds (built for another model from the same geometry, or listed earlier) is used as it is.
                const auto surfsName = consoleLod.surfaces.value_or(std::format("{}_lod{}", model.name, lodIndex));
                if (auto* existing = m_zone.m_pools.GetAsset<AssetXModelSurfs>(surfsName); existing && existing->Asset()->surfaces)
                {
                    if (existing->Asset()->count != common.m_objects.size())
                    {
                        con::error(
                            "Lod {}: surfaces \"{}\" have {} surfaces, the file {}", lodIndex, surfsName, existing->Asset()->count, common.m_objects.size());
                        return false;
                    }
                    for (const auto& object : common.m_objects)
                        materials.push_back(object.materialIndex < lodMaterials.size() ? lodMaterials[object.materialIndex] : nullptr);
                    if (lodIndex == 0u)
                        AddBounds(modelBounds, modelRadius, common);
                    lodInfo.dist = jXModel.lods[lodIndex].distance;
                    lodInfo.numsurfs = existing->Asset()->count;
                    lodInfo.surfIndex = static_cast<std::uint16_t>(materials.size() - existing->Asset()->count);
                    lodInfo.modelSurfs = existing->Asset();
                    registration.AddDependency(existing);
                    continue;
                }

                auto* surfs = m_memory.Alloc<XModelSurfs>();
                surfs->name = m_memory.Dup(surfsName.c_str());
                surfs->count = static_cast<std::uint16_t>(common.m_objects.size());
                surfs->surfaces = m_memory.Alloc<XSurface>(std::max<size_t>(surfs->count, 1u));
                PutBe16(surfs->source + 8u, surfs->count);

                std::uint32_t partBits[PART_BIT_WORDS]{};
                for (auto i = 0u; i < surfs->count; i++)
                {
                    const auto& object = common.m_objects[i];
                    if (!CreateSurface(surfs->surfaces[i], object, common, tangents, quantization, partBits))
                        return false;
                    materials.push_back(object.materialIndex < lodMaterials.size() ? lodMaterials[object.materialIndex] : nullptr);
                }
                for (auto i = 0u; i < PART_BIT_WORDS; i++)
                    PutBe32(surfs->source + 12u + i * 4u, partBits[i]);

                if (lodIndex == 0u)
                    AddBounds(modelBounds, modelRadius, common);

                lodInfo.dist = jXModel.lods[lodIndex].distance;
                lodInfo.numsurfs = surfs->count;
                lodInfo.surfIndex = static_cast<std::uint16_t>(materials.size() - surfs->count);

                lodInfo.modelSurfs = surfs;
                registration.AddDependency(context.AddAsset<AssetXModelSurfs>(surfsName, surfs));
            }

            if (materials.size() > std::numeric_limits<std::uint8_t>::max())
            {
                con::error("Model cannot have more than {} surfaces across all lods", std::numeric_limits<std::uint8_t>::max());
                return false;
            }
            model.surfaceCount = static_cast<std::uint8_t>(materials.size());
            model.materials = m_memory.Alloc<Material*>(std::max<size_t>(materials.size(), 1u));
            std::ranges::copy(materials, model.materials);

            model.scale = 1.0f;
            model.numLods = static_cast<std::uint8_t>(lods.size());
            if (jXModel.collLod && *jXModel.collLod >= 0)
            {
                if (static_cast<size_t>(*jXModel.collLod) >= lods.size())
                {
                    con::error("Collision lod is not a valid lod");
                    return false;
                }
                model.collLod = static_cast<std::uint8_t>(*jXModel.collLod);
            }
            else
                model.collLod = 0xFFu;
            model.flags = static_cast<std::uint8_t>(jXModel.flags);

            if (console.center && console.halfSize && console.radius)
            {
                for (auto i = 0u; i < 3u; i++)
                {
                    model.bounds.midPoint.v[i] = (*console.center)[i];
                    model.bounds.halfSize.v[i] = (*console.halfSize)[i];
                }
                model.radius = *console.radius;
            }
            else if (!modelBounds.Empty())
            {
                const Eigen::Vector3f center = (modelBounds.mins + modelBounds.maxs) * 0.5f;
                const Eigen::Vector3f halfSize = modelBounds.maxs - center;
                for (auto i = 0; i < 3; i++)
                {
                    model.bounds.midPoint.v[i] = center[i];
                    model.bounds.halfSize.v[i] = halfSize[i];
                }
                // As the stock models: the largest distance of a vertex from the origin, not the half size of the
                // bounds the upstream loaders use.
                model.radius = modelRadius;
            }
            model.quantization = quantization;

            if (jXModel.physPreset)
            {
                auto* physPreset = context.LoadDependency<AssetPhysPreset>(*jXModel.physPreset);
                if (!physPreset)
                {
                    con::error("Could not find phys preset \"{}\"", *jXModel.physPreset);
                    return false;
                }
                registration.AddDependency(physPreset);
                model.physPreset = physPreset->Asset();
            }
            if (jXModel.physCollmap)
            {
                auto* physCollmap = context.LoadDependency<AssetPhysCollMap>(*jXModel.physCollmap);
                if (!physCollmap)
                {
                    con::error("Could not find phys collmap \"{}\"", *jXModel.physCollmap);
                    return false;
                }
                registration.AddDependency(physCollmap);
                model.physCollmap = physCollmap->Asset();
            }
            return true;
        }

        // The bounds of the LOD's vertices and, in radius, the largest distance of a vertex from the model origin.
        static void AddBounds(Bounds& bounds, float& radius, const XModelCommon& common)
        {
            for (const auto& object : common.m_objects)
            {
                for (const auto& face : object.m_faces)
                {
                    for (const auto index : face.vertexIndex)
                    {
                        const auto& coordinates = common.m_vertices[index].coordinates;
                        bounds.Add(coordinates);
                        radius = std::max(radius, Eigen::Vector3f(coordinates[0], coordinates[1], coordinates[2]).norm());
                    }
                }
            }
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
        Zone& m_zone;
        ZoneScriptStrings& m_script_strings;
        PartClassificationState m_part_classification_state;
        PartClassificationState m_part_classification_state_mp;
    };
} // namespace

namespace xmodel
{
    std::unique_ptr<AssetCreator<AssetXModel>> CreateGltfLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, Zone& zone)
    {
        return std::make_unique<XModelGltfLoader>(memory, searchPath, zone);
    }
} // namespace xmodel
