#include "XModelToCommonConverterIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Utils/Logging/Log.h"
#include "Utils/Pack.h"
#include "Utils/QuatInt16.h"

#include <algorithm>
#include <bit>
#include <format>
#include <limits>
#include <utility>

using namespace IW5Xenon;

namespace
{
    // XSurface root (128 bytes): +0x01 flags, +0x02 vertex count, +0x04 triangle count, +0x08 quantize
    // scale, +0x10 blend vertex counts (four BE16). Vertices are GfxPackedVertex (32 bytes: three floats,
    // binormal sign, colour, texture coordinates, normal, tangent) or, when quantized, GfxQuantizedVertex
    // (24 bytes: three BE16 positions scaled by the quantize scale, binormal sign, normal, tangent, texture
    // coordinates, colour) or GfxQuantizedNoColorVertex (20 bytes, without the colour).
    constexpr size_t SURFACE_QUANTIZE_SCALE_OFFSET = 0x08u;
    constexpr unsigned SKEL_MAT_SIZE = 64u; // DObjSkelMat: bone offsets in blends and rigid lists count these

    std::uint16_t Be16(const std::uint8_t* p)
    {
        return static_cast<std::uint16_t>((p[0] << 8u) | p[1]);
    }

    std::uint32_t Be32(const std::uint8_t* p)
    {
        return (static_cast<std::uint32_t>(p[0]) << 24u) | (static_cast<std::uint32_t>(p[1]) << 16u) | (static_cast<std::uint32_t>(p[2]) << 8u) | p[3];
    }

    float BeFloat(const std::uint8_t* p)
    {
        return std::bit_cast<float>(Be32(p));
    }

    // Normals are stored as three signed ten-bit components (x in the low bits), the Xbox 360 DEC3N vertex
    // element type.
    void UnpackDec3N(const std::uint32_t packed, float (&out)[3])
    {
        for (auto i = 0u; i < 3u; i++)
        {
            auto component = static_cast<int>((packed >> (i * 10u)) & 0x3FFu);
            if (component & 0x200)
                component -= 0x400;
            out[i] = std::max(static_cast<float>(component) / 511.0f, -1.0f);
        }
    }

    const char* AssetName(const char* input)
    {
        if (input && input[0] == ',')
            return &input[1];
        return input;
    }

    unsigned LodCount(const XModel& model)
    {
        return std::min<unsigned>(model.numLods, XMODEL_LOD_COUNT);
    }

    // Material texture semantics shared with the PC build.
    constexpr std::uint8_t TS_COLOR_MAP = 2u;
    constexpr std::uint8_t TS_NORMAL_MAP = 5u;
    constexpr std::uint8_t TS_SPECULAR_MAP = 8u;

    const char* MaterialImageName(const Material* material, const std::uint8_t semantic)
    {
        if (!material || !material->textures)
            return nullptr;
        for (auto i = 0u; i < material->textureCount; i++)
        {
            const auto& texture = material->textures[i];
            if (texture.semantic == semantic && texture.u.image && texture.u.image->name)
                return AssetName(texture.u.image->name);
        }
        return nullptr;
    }

    void AddMaterials(XModelCommon& out, DistinctMapper<Material*>& mapper, const XModel& model)
    {
        for (auto i = 0u; i < model.surfaceCount; i++)
        {
            auto* material = model.materials ? model.materials[i] : nullptr;
            if (!mapper.Add(material))
                continue;

            XModelMaterial xMaterial;
            xMaterial.ApplyDefaults();
            xMaterial.name = material && material->name ? AssetName(material->name) : "default";
            if (const auto* name = MaterialImageName(material, TS_COLOR_MAP))
                xMaterial.colorMapName = name;
            if (const auto* name = MaterialImageName(material, TS_NORMAL_MAP))
                xMaterial.normalMapName = name;
            if (const auto* name = MaterialImageName(material, TS_SPECULAR_MAP))
                xMaterial.specularMapName = name;
            out.m_materials.emplace_back(std::move(xMaterial));
        }
    }

    // A LOD's surfaces use the model's materials from the sum of the preceding LODs' surface counts on.
    unsigned LodSurfaceBase(const XModel& model, const unsigned lod)
    {
        unsigned base = 0u;
        for (auto i = 0u; i < lod; i++)
            base += model.lodInfo[i].numsurfs;
        return base;
    }

    void AddBones(XModelCommon& out, const ZoneScriptStrings& scriptStrings, const XModel& model)
    {
        const auto* parents = model.boneData[1];
        const auto* quats = model.boneData[2];
        const auto* trans = model.boneData[3];
        const auto* baseMat = model.boneData[5];

        for (auto boneNum = 0u; boneNum < model.boneCount; boneNum++)
        {
            XModelBone bone;
            const auto nameIndex = model.boneData[0] ? model.BoneName(boneNum) : std::numeric_limits<std::uint16_t>::max();
            bone.name = nameIndex < scriptStrings.Count() ? scriptStrings[nameIndex] : "INVALID_BONE_NAME";

            bone.parentIndex = std::nullopt;
            if (boneNum >= model.rootBoneCount && parents)
            {
                const auto parentIndex = static_cast<int>(boneNum) - static_cast<int>(parents[boneNum - model.rootBoneCount]);
                if (parentIndex >= 0 && std::cmp_less(parentIndex, model.boneCount))
                    bone.parentIndex = static_cast<unsigned>(parentIndex);
            }

            bone.scale[0] = bone.scale[1] = bone.scale[2] = 1.0f;

            // DObjAnimMat: quaternion, translation, translation weight.
            if (baseMat)
            {
                const auto* mat = baseMat + boneNum * 32u;
                bone.globalRotation = {.x = BeFloat(mat), .y = BeFloat(mat + 4u), .z = BeFloat(mat + 8u), .w = BeFloat(mat + 12u)};
                bone.globalOffset[0] = BeFloat(mat + 16u);
                bone.globalOffset[1] = BeFloat(mat + 20u);
                bone.globalOffset[2] = BeFloat(mat + 24u);
            }
            else
            {
                bone.globalRotation = {.x = 0, .y = 0, .z = 0, .w = 1};
                bone.globalOffset[0] = bone.globalOffset[1] = bone.globalOffset[2] = 0.0f;
            }

            if (boneNum < model.rootBoneCount || !quats || !trans)
            {
                bone.localOffset[0] = bone.localOffset[1] = bone.localOffset[2] = 0.0f;
                bone.localRotation = {.x = 0, .y = 0, .z = 0, .w = 1};
            }
            else
            {
                const auto child = boneNum - model.rootBoneCount;
                const auto* t = trans + child * 12u;
                bone.localOffset[0] = BeFloat(t);
                bone.localOffset[1] = BeFloat(t + 4u);
                bone.localOffset[2] = BeFloat(t + 8u);
                const auto* q = quats + child * 8u;
                bone.localRotation = {
                    .x = QuatInt16::ToFloat(static_cast<std::int16_t>(Be16(q))),
                    .y = QuatInt16::ToFloat(static_cast<std::int16_t>(Be16(q + 2u))),
                    .z = QuatInt16::ToFloat(static_cast<std::int16_t>(Be16(q + 4u))),
                    .w = QuatInt16::ToFloat(static_cast<std::int16_t>(Be16(q + 6u))),
                };
            }

            out.m_bones.emplace_back(std::move(bone));
        }
    }

    void AddVertices(XModelCommon& out, const XModelSurfs& surfs)
    {
        for (auto surfIndex = 0u; surfIndex < surfs.count; surfIndex++)
        {
            const auto& surface = surfs.surfaces[surfIndex];
            const auto stride = surface.vertexStride;
            const auto quantizeScale = BeFloat(surface.source + SURFACE_QUANTIZE_SCALE_OFFSET);

            for (auto vertexIndex = 0u; vertexIndex < surface.vertexCount; vertexIndex++)
            {
                const auto* v = surface.vertices + static_cast<size_t>(vertexIndex) * stride;
                XModelVertex vertex{};
                std::uint32_t color = 0xFFFFFFFFu;
                std::uint32_t texCoord;
                std::uint32_t normal;
                if (stride == 32u)
                {
                    vertex.coordinates[0] = BeFloat(v);
                    vertex.coordinates[1] = BeFloat(v + 4u);
                    vertex.coordinates[2] = BeFloat(v + 8u);
                    color = Be32(v + 16u);
                    texCoord = Be32(v + 20u);
                    normal = Be32(v + 24u);
                }
                else
                {
                    vertex.coordinates[0] = static_cast<float>(static_cast<std::int16_t>(Be16(v))) * quantizeScale;
                    vertex.coordinates[1] = static_cast<float>(static_cast<std::int16_t>(Be16(v + 2u))) * quantizeScale;
                    vertex.coordinates[2] = static_cast<float>(static_cast<std::int16_t>(Be16(v + 4u))) * quantizeScale;
                    normal = Be32(v + 8u);
                    texCoord = Be32(v + 16u);
                    if (stride == 24u)
                        color = Be32(v + 20u);
                }

                // GfxColor bytes are stored in memory order R, G, B, A.
                vertex.color[0] = static_cast<float>(color >> 24u) / 255.0f;
                vertex.color[1] = static_cast<float>((color >> 16u) & 0xFFu) / 255.0f;
                vertex.color[2] = static_cast<float>((color >> 8u) & 0xFFu) / 255.0f;
                vertex.color[3] = static_cast<float>(color & 0xFFu) / 255.0f;
                pack32::Vec2UnpackTexCoordsVU(texCoord, vertex.uv);
                UnpackDec3N(normal, vertex.normal);

                out.m_vertices.emplace_back(vertex);
            }
        }
    }

    void AddObjectsAndFaces(XModelCommon& out, const XModel& model, const XModelSurfs& surfs, const unsigned lod, const DistinctMapper<Material*>& mapper)
    {
        const auto surfaceBase = LodSurfaceBase(model, lod);
        auto vertexOffset = 0u;
        for (auto surfIndex = 0u; surfIndex < surfs.count; surfIndex++)
        {
            const auto& surface = surfs.surfaces[surfIndex];
            XModelObject object;
            object.name = std::format("surf{}", surfIndex);
            object.materialIndex = static_cast<int>(mapper.GetDistinctPositionByInputPosition(surfIndex + surfaceBase));
            object.m_faces.reserve(surface.triangleCount);
            for (auto tri = 0u; tri < surface.triangleCount; tri++)
            {
                const auto* t = surface.triangles + static_cast<size_t>(tri) * 6u;
                XModelFace face{};
                face.vertexIndex[0] = Be16(t) + vertexOffset;
                face.vertexIndex[1] = Be16(t + 2u) + vertexOffset;
                face.vertexIndex[2] = Be16(t + 4u) + vertexOffset;
                object.m_faces.emplace_back(face);
            }
            vertexOffset += surface.vertexCount;
            out.m_objects.emplace_back(std::move(object));
        }
    }

    float BoneWeight16(const std::uint16_t value)
    {
        return static_cast<float>(value) / static_cast<float>(std::numeric_limits<std::uint16_t>::max());
    }

    void AddBoneWeights(XModelCommon& out, const XModelSurfs& surfs)
    {
        auto& weights = out.m_bone_weight_data.weights;
        for (auto surfIndex = 0u; surfIndex < surfs.count; surfIndex++)
        {
            const auto& surface = surfs.surfaces[surfIndex];
            auto handled = 0u;

            // Rigid vertex lists (12 bytes: BE16 bone offset, vertex count, triangle offset, triangle count).
            if (surface.rigidLists)
            {
                for (auto i = 0u; i < surface.rigidCount; i++)
                {
                    const auto* list = surface.rigidLists[i].source;
                    const auto offset = static_cast<unsigned>(weights.size());
                    weights.push_back({.boneIndex = Be16(list) / SKEL_MAT_SIZE, .weight = 1.0f});
                    const auto count = Be16(list + 2u);
                    for (auto v = 0u; v < count; v++)
                        out.m_vertex_bone_weights.emplace_back(offset, 1u);
                    handled += count;
                }
            }

            // Blended vertices: per vertex a bone offset, then a (bone offset, weight) pair per further bone.
            if (surface.blends)
            {
                size_t blend = 0u;
                for (auto boneCount = 1u; boneCount <= 4u; boneCount++)
                {
                    for (auto v = 0; v < surface.blendCounts[boneCount - 1u]; v++)
                    {
                        const auto offset = static_cast<unsigned>(weights.size());
                        auto weight0 = 1.0f;
                        weights.push_back({.boneIndex = Be16(surface.blends + blend * 2u) / SKEL_MAT_SIZE, .weight = 1.0f});
                        for (auto b = 1u; b < boneCount; b++)
                        {
                            const auto bone = Be16(surface.blends + (blend + 2u * b - 1u) * 2u) / SKEL_MAT_SIZE;
                            const auto weight = BoneWeight16(Be16(surface.blends + (blend + 2u * b) * 2u));
                            weight0 -= weight;
                            weights.push_back({.boneIndex = bone, .weight = weight});
                        }
                        weights[offset].weight = weight0;
                        blend += 2u * boneCount - 1u;
                        out.m_vertex_bone_weights.emplace_back(offset, boneCount);
                        handled++;
                    }
                }
            }

            for (; handled < surface.vertexCount; handled++)
                out.m_vertex_bone_weights.emplace_back(0u, 0u);
        }
    }
} // namespace

namespace xmodel
{
    std::optional<XModelCommon> ToCommonConverterIW5Xenon::Convert(const XAssetInfoGeneric& assetInfo, const unsigned lod)
    {
        const auto& model = *static_cast<const XModel*>(assetInfo.m_ptr);
        if (lod >= LodCount(model))
            return std::nullopt;

        const auto* surfs = model.lodInfo[lod].modelSurfs;
        if (!surfs || !surfs->surfaces)
            return std::nullopt;

        XModelCommon result;
        result.m_name = std::format("{}_lod{}", AssetName(model.name), lod);
        DistinctMapper<Material*> mapper(model.surfaceCount);
        AddMaterials(result, mapper, model);
        AddObjectsAndFaces(result, model, *surfs, lod, mapper);
        AddVertices(result, *surfs);
        AddBones(result, assetInfo.m_zone->m_script_strings, model);
        AddBoneWeights(result, *surfs);
        return result;
    }
} // namespace xmodel
