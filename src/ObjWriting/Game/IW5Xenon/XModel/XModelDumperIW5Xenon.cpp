#include "XModelDumperIW5Xenon.h"

#include "Game/IW5/XModel/JsonXModelIW5.h"
#include "Game/IW5Xenon/ConsoleFile/ConsoleFileWriterIW5Xenon.h"
#include "Game/IW5Xenon/XModel/XModelFileIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "ObjWriting.h"
#include "XModel/Export/XModelBinWriter.h"
#include "XModel/Export/XModelExportWriter.h"
#include "XModel/Gltf/GltfBinOutput.h"
#include "XModel/Gltf/GltfTextOutput.h"
#include "XModel/Gltf/GltfWriter.h"
#include "XModel/Obj/ObjWriter.h"
#include "XModelToCommonConverterIW5Xenon.h"

#include <algorithm>
#include <bit>
#include <cassert>
#include <format>
#include <iomanip>
#include <iterator>

using namespace IW5Xenon;

namespace
{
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

    const char* GetExtensionForModelByConfig()
    {
        switch (ObjWriting::Configuration.ModelOutputFormat)
        {
        case ModelOutputFormat_e::XMODEL_EXPORT:
            return ".xmodel_export";
        case ModelOutputFormat_e::XMODEL_BIN:
            return ".xmodel_bin";
        case ModelOutputFormat_e::OBJ:
            return ".obj";
        case ModelOutputFormat_e::GLTF:
            return ".gltf";
        case ModelOutputFormat_e::GLB:
            return ".glb";
        default:
            assert(false);
            return "";
        }
    }

    std::string GetFileNameForLod(const std::string& modelName, const unsigned lod, const std::string& extension)
    {
        return std::format("model_export/{}_lod{}{}", modelName, lod, extension);
    }

    bool IsAnimated(const XModel& model)
    {
        for (auto lod = 0u; lod < LodCount(model); lod++)
        {
            const auto* surfs = model.lodInfo[lod].modelSurfs;
            if (!surfs || !surfs->surfaces)
                continue;
            for (auto i = 0u; i < surfs->count; i++)
            {
                if (surfs->surfaces[i].blends)
                    return true;
            }
        }
        return false;
    }

    float BeFloat(const std::uint8_t* p)
    {
        return std::bit_cast<float>((static_cast<std::uint32_t>(p[0]) << 24u) | (static_cast<std::uint32_t>(p[1]) << 16u)
                                    | (static_cast<std::uint32_t>(p[2]) << 8u) | p[3]);
    }

    // The local translations of the non-root bones (boneData[3], three BE floats each) are all zero.
    bool HasNulledTrans(const XModel& model)
    {
        const auto* trans = model.boneData[3];
        if (!trans || model.boneCount <= model.rootBoneCount)
            return true;

        const auto transCount = (model.boneCount - model.rootBoneCount) * 3u;
        for (auto i = 0u; i < transCount; i++)
        {
            if (BeFloat(trans + i * 4u) != 0.0f)
                return false;
        }
        return true;
    }

    bool HasNonNullBoneInfoTrans(const XModel& model)
    {
        if (!model.boneInfo)
            return false;

        for (auto bone = 0u; bone < model.boneCount; bone++)
        {
            // XBoneInfo: bounds mid point and half size, radius squared.
            const auto* midPoint = model.boneInfo + bone * xmodel_file::BONE_INFO_SIZE;
            if (BeFloat(midPoint) != 0.0f || BeFloat(midPoint + 4u) != 0.0f || BeFloat(midPoint + 8u) != 0.0f)
                return true;
        }
        return false;
    }

    // As the upstream XModelDumper: viewhands store no local bone translations but do have bone bounds. The loader
    // writes the translations as zero again for this type.
    IW5::JsonXModelType GetType(const XModel& model)
    {
        if (!IsAnimated(model))
            return IW5::JsonXModelType::RIGID;
        if (HasNulledTrans(model) && HasNonNullBoneInfoTrans(model))
            return IW5::JsonXModelType::VIEWHANDS;
        return IW5::JsonXModelType::ANIMATED;
    }

    void DumpLod(const XModelCommon& common, const AssetDumpingContext& context, const XModel& model, const unsigned lod)
    {
        const auto* game = IGame::GetGameById(context.m_zone.m_game_id);
        const std::string modelName = AssetName(model.name);
        const auto assetFile = context.OpenAssetFile(GetFileNameForLod(modelName, lod, GetExtensionForModelByConfig()));
        if (!assetFile)
            return;

        switch (ObjWriting::Configuration.ModelOutputFormat)
        {
        case ModelOutputFormat_e::OBJ:
            obj::CreateObjWriter(*assetFile, std::format("{}.mtl", modelName), game->GetShortName(), context.m_zone.m_name)->Write(common);
            if (lod == 0u)
            {
                if (const auto mtlFile = context.OpenAssetFile(std::format("model_export/{}.mtl", modelName)))
                    obj::CreateMtlWriter(*mtlFile, game->GetShortName(), context.m_zone.m_name)->Write(common);
            }
            break;
        case ModelOutputFormat_e::XMODEL_EXPORT:
            xmodel_export::CreateWriterForVersion6(*assetFile, game->GetShortName(), context.m_zone.m_name)->Write(common);
            break;
        case ModelOutputFormat_e::XMODEL_BIN:
            xmodel_bin::CreateWriterForVersion7(*assetFile, game->GetShortName(), context.m_zone.m_name)->Write(common);
            break;
        case ModelOutputFormat_e::GLTF:
        {
            const auto output = std::make_unique<gltf::TextOutput>(*assetFile);
            gltf::Writer::CreateWriter(output.get(), game->GetShortName(), context.m_zone.m_name)->Write(common);
            break;
        }
        case ModelOutputFormat_e::GLB:
        {
            const auto output = std::make_unique<gltf::BinOutput>(*assetFile);
            gltf::Writer::CreateWriter(output.get(), game->GetShortName(), context.m_zone.m_name)->Write(common);
            break;
        }
        default:
            assert(false);
            break;
        }
    }

    // The console keys of the model JSON (read by the IW5 Xbox 360 model loader): each LOD names its XModelSurfs. A LOD
    // whose surfaces are of another zone has no geometry file here: it lists the material of each surface instead, and
    // the model keeps the bounds, radius and quantization it holds, which the files cannot give. A model with no LOD file
    // takes its single bone from rootBoneName.
    void AddConsoleKeys(nlohmann::json& jRoot, const XAssetInfo<XModel>& asset)
    {
        const auto& model = *asset.Asset();
        auto otherZone = false;
        auto anyFile = false;
        auto firstSurface = 0u;
        for (auto lod = 0u; lod < LodCount(model); lod++)
        {
            const auto surfaceCount = model.lodInfo[lod].numsurfs;
            auto& jLod = jRoot["lods"][lod];
            const auto* surfs = model.lodInfo[lod].modelSurfs;
            if (surfs && surfs->name)
                jLod["surfaces"] = AssetName(surfs->name);
            if (surfs && !surfs->surfaces)
            {
                otherZone = true;
                jLod.erase("file");
                auto materials = nlohmann::json::array();
                for (auto i = 0u; i < surfaceCount; i++)
                {
                    const auto* material = model.materials && firstSurface + i < model.surfaceCount ? model.materials[firstSurface + i] : nullptr;
                    materials.emplace_back(material && material->name ? AssetName(material->name) : "");
                }
                jLod["materials"] = std::move(materials);
            }
            else
                anyFile = true;
            firstSurface += surfaceCount;
        }

        if (otherZone)
        {
            jRoot["bounds"] = {
                {"center",   {model.bounds.midPoint.v[0], model.bounds.midPoint.v[1], model.bounds.midPoint.v[2]}},
                {"halfSize", {model.bounds.halfSize.v[0], model.bounds.halfSize.v[1], model.bounds.halfSize.v[2]}},
            };
            jRoot["radius"] = model.radius;
            jRoot["quantization"] = model.quantization;
        }
        if (!anyFile && LodCount(model) > 0u)
        {
            const auto& scriptStrings = asset.m_zone->m_script_strings;
            const auto rootName = model.boneCount > 0u && model.boneData[0] ? model.BoneName(0) : scriptStrings.Count();
            if (model.boneCount == 1u && rootName < scriptStrings.Count() && scriptStrings.CValue(rootName))
                jRoot["rootBoneName"] = scriptStrings.CValue(rootName);
            else
                con::warn(
                    "XModel \"{}\" has no LOD geometry in this zone and {} bones: it links again only with its console file", asset.m_name, model.boneCount);
        }
    }

    void DumpJson(AssetDumpingContext& context, const XAssetInfo<XModel>& asset)
    {
        const auto& model = *asset.Asset();
        const auto assetFile = context.OpenAssetFile(xmodel::GetJsonFileNameForAssetName(asset.m_name));
        if (!assetFile)
            return;

        IW5::JsonXModel jXModel;
        const auto collLod = static_cast<std::int8_t>(model.collLod);
        if (collLod >= 0)
            jXModel.collLod = collLod;
        jXModel.type = GetType(model);
        for (auto lod = 0u; lod < LodCount(model); lod++)
        {
            IW5::JsonXModelLod jLod;
            jLod.file = GetFileNameForLod(AssetName(model.name), lod, GetExtensionForModelByConfig());
            jLod.distance = model.lodInfo[lod].dist;
            jXModel.lods.emplace_back(std::move(jLod));
        }
        if (model.physPreset && model.physPreset->name)
            jXModel.physPreset = AssetName(model.physPreset->name);
        if (model.physCollmap && model.physCollmap->name)
            jXModel.physCollmap = AssetName(model.physCollmap->name);
        jXModel.flags = model.flags;

        nlohmann::json jRoot = jXModel;
        AddConsoleKeys(jRoot, asset);
        jRoot["$schema"] = "http://openassettools.dev/schema/xmodel.v1.json";
        jRoot["_type"] = "xmodel";
        jRoot["_version"] = 2;
        jRoot["_game"] = "iw5";
        *assetFile << std::setw(4) << jRoot << "\n";
    }
} // namespace

namespace xmodel
{
    // Every bone array of the zone's models, with the model that stores it first: the fastfile stores it there and
    // points later models into it.
    void DumperIW5Xenon::IndexZone(const Zone& zone)
    {
        if (m_indexed_zone == &zone)
            return;
        m_indexed_zone = &zone;
        m_order.clear();
        for (auto& arrays : m_bone_arrays)
            arrays.clear();

        auto order = 0uz;
        // In the order the zone holds its assets (the pool of one type is not ordered).
        for (const auto* generic : zone.m_pools)
        {
            if (generic->m_type != AssetXModel::EnumEntry)
                continue;
            const auto* info = static_cast<const XAssetInfo<XModel>*>(generic);
            const auto& model = *info->Asset();
            m_order.emplace(&model, order);
            if (!info->IsReference())
            {
                const auto nonRoots = static_cast<std::size_t>(model.boneCount > model.rootBoneCount ? model.boneCount - model.rootBoneCount : 0u);
                for (auto i = 0uz; i < xmodel_file::BONE_ARRAY_COUNT; i++)
                {
                    const auto bytes = (xmodel_file::BONE_ARRAY_PER_NON_ROOT[i] ? nonRoots : model.boneCount) * xmodel_file::BONE_ARRAY_STRIDES[i];
                    const auto address = reinterpret_cast<std::uintptr_t>(model.boneData[i]);
                    if (!model.boneData[i] || bytes == 0u)
                        continue;
                    auto found = m_bone_arrays[i].upper_bound(address);
                    if (found != m_bone_arrays[i].begin() && address - std::prev(found)->first < std::prev(found)->second.bytes)
                        continue;
                    m_bone_arrays[i].emplace(address, Range{.bytes = bytes, .order = order, .name = info->m_name.c_str()});
                }
            }
            order++;
        }
    }

    // The console model file (see XModelFileIW5Xenon.h): the stored record and buffers, so the model links again exactly.
    void DumperIW5Xenon::DumpConsoleFile(AssetDumpingContext& context, const XAssetInfo<XModel>& asset)
    {
        using namespace xmodel_file;

        IndexZone(context.m_zone);
        const auto& model = *asset.Asset();
        const auto order = m_order.at(&model);

        const auto file = context.OpenAssetFile(GetXModelFileName(asset.m_name));
        if (!file)
            return;

        ConsoleFileWriter out(*file);
        out.Bytes(XMODEL_MAGIC, sizeof(XMODEL_MAGIC));
        out.U32(VERSION);
        std::uint8_t record[XMODEL_RECORD_SIZE];
        static_assert(sizeof(record) == xmodel_record::RECORD_SIZE);
        xmodel_record::WriteValues(model, record);
        out.Record(record, XMODEL_RECORD_SIZE, XMODEL_POINTERS);

        const auto nonRoots = static_cast<std::size_t>(model.boneCount > model.rootBoneCount ? model.boneCount - model.rootBoneCount : 0u);
        const auto& scriptStrings = asset.m_zone->m_script_strings;
        for (auto i = 0uz; i < BONE_ARRAY_COUNT; i++)
        {
            const auto count = BONE_ARRAY_PER_NON_ROOT[i] ? nonRoots : model.boneCount;
            const auto bytes = count * BONE_ARRAY_STRIDES[i];
            const auto* data = model.boneData[i];
            if (!data || bytes == 0u)
            {
                out.U8(static_cast<std::uint8_t>(Kind::NONE));
                continue;
            }

            const auto address = reinterpret_cast<std::uintptr_t>(data);
            auto found = m_bone_arrays[i].upper_bound(address);
            --found;
            if (found->second.order < order)
            {
                out.U8(static_cast<std::uint8_t>(Kind::ALIAS));
                out.String(found->second.name);
                out.U32(static_cast<std::uint32_t>(address - found->first));
                continue;
            }

            out.U8(static_cast<std::uint8_t>(Kind::DATA));
            if (i == 0u)
            {
                // Bone names: script string indices of the zone, written as the strings.
                out.U16(static_cast<std::uint16_t>(count));
                for (auto bone = 0uz; bone < count; bone++)
                {
                    const auto index = model.BoneName(bone);
                    out.String(index < scriptStrings.Count() ? scriptStrings.CValue(index) : nullptr);
                }
                continue;
            }
            out.U32(static_cast<std::uint32_t>(bytes));
            out.Bytes(data, bytes);
        }

        out.U8(model.materials ? 1u : 0u);
        if (model.materials)
        {
            for (auto i = 0u; i < model.surfaceCount; i++)
                out.String(model.materials[i] ? AssetName(model.materials[i]->name) : nullptr);
        }
        for (const auto& lod : model.lodInfo)
            out.String(lod.modelSurfs ? AssetName(lod.modelSurfs->name) : nullptr);

        const auto writeData = [&out](const std::uint8_t* data, const std::size_t bytes)
        {
            const auto present = data && bytes > 0u;
            out.U8(static_cast<std::uint8_t>(present ? Kind::DATA : Kind::NONE));
            if (present)
            {
                out.U32(static_cast<std::uint32_t>(bytes));
                out.Bytes(data, bytes);
            }
        };
        writeData(model.collisionSurfaces, static_cast<std::size_t>(model.collisionCount) * COLLISION_SURFACE_SIZE);
        writeData(model.boneInfo, static_cast<std::size_t>(model.boneCount) * BONE_INFO_SIZE);
        writeData(model.surfaceInfo, static_cast<std::size_t>(model.surfaceCount) * SURFACE_INFO_SIZE);

        out.String(model.physPreset ? AssetName(model.physPreset->name) : nullptr);
        out.String(model.physCollmap ? AssetName(model.physCollmap->name) : nullptr);
    }

    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetXModel::Type>& asset)
    {
        DumpConsoleFile(context, asset);
        DumpJson(context, asset);

        const auto& model = *asset.Asset();
        for (auto lod = 0u; lod < LodCount(model); lod++)
        {
            // A LOD may use surfaces of another zone (a ",name" reference); they can be exported when that zone
            // is loaded first with --load.
            const auto* surfs = model.lodInfo[lod].modelSurfs;
            if (surfs && !surfs->surfaces)
            {
                con::info("XModel \"{}\" lod {} uses surfaces \"{}\" of another zone; not exported", asset.m_name, lod, AssetName(surfs->name));
                continue;
            }

            const auto common = ToCommonConverterIW5Xenon().Convert(asset, lod);
            if (!common)
            {
                con::warn("Failed to convert xmodel \"{}\" (lod: {})", asset.m_name, lod);
                continue;
            }
            DumpLod(*common, context, model, lod);
        }
    }
} // namespace xmodel
