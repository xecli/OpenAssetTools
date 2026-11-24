#include "xmodel_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/material/material_load_db.h"
#include "Game/IW5Xenon/XAssets/physcollmap/physcollmap_load_db.h"
#include "Game/IW5Xenon/XAssets/physpreset/physpreset_load_db.h"
#include "Game/IW5Xenon/XAssets/xmodelsurfs/xmodelsurfs_load_db.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <limits>
using namespace IW5Xenon;

namespace
{
    std::uint32_t U32(const std::uint8_t* p)
    {
        return (std::uint32_t(p[0]) << 24u) | (std::uint32_t(p[1]) << 16u) | (std::uint32_t(p[2]) << 8u) | p[3];
    }

    template<typename T> T* Pointer(const std::uint8_t* p)
    {
        return reinterpret_cast<T*>(std::uintptr_t(U32(p)));
    }

    [[noreturn]] void Reject(const char* text)
    {
        throw InvalidAssetLengthException(ASSET_TYPE_XMODEL, text, -1);
    }

    size_t Bytes(size_t count, size_t stride)
    {
        if (count > std::numeric_limits<size_t>::max() / stride)
            Reject("model array overflow");
        return count * stride;
    }

    void Dependency(std::vector<XAssetInfoGeneric*>& list, XAssetInfoGeneric* info)
    {
        if (info && std::find(list.begin(), list.end(), info) == list.end())
            list.push_back(info);
    }
} // namespace

Loader_XModel::Loader_XModel(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_XMODEL, zone, stream, context)
{
}

XAssetInfo<XModel>* Loader_XModel::Load(XModel** asset)
{
    assert(asset);
    XAssetInfo<XModel>* info = nullptr;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto kind = GetZonePointerType(*asset);
        if (kind == ZonePointerType::FOLLOWING || kind == ZonePointerType::INSERT)
        {
            const auto inserted = kind == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : std::uintptr_t{0u};
            std::vector<XAssetInfoGeneric*> dependencies;
            auto* loaded = LoadInline(dependencies);
            auto* copy = m_memory.Alloc<XModel>();
            std::memcpy(copy, loaded, sizeof(*copy));
            std::vector<scr_string_t> strings;
            if (copy->boneData[0])
                for (size_t i = 0; i < copy->boneCount; ++i)
                {
                    const auto id = copy->BoneName(i);
                    if (std::find(strings.begin(), strings.end(), id) == strings.end())
                        strings.push_back(id);
                }
            info = static_cast<XAssetInfo<XModel>*>(LinkAsset(copy->name, copy, std::move(dependencies), std::move(strings), {}));
            *asset = info->Asset();
            if (kind == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_XMODEL, *asset);
        }
    }
    m_stream.PopBlock();
    return info;
}

void Loader_XModel::LoadBuffer(std::uint8_t*& pointer, size_t count, size_t stride, unsigned alignment, unsigned kind, bool followingOnly)
{
    if (!pointer)
        return;
    const auto bytes = Bytes(count, stride);
    auto* pools = &m_context;
    auto& ranges = pools->m_model_buffer_extents;
    if (followingOnly && GetZonePointerType(pointer) != ZonePointerType::FOLLOWING)
    {
        auto* resolved = m_stream.ConvertOffsetToPointerNative(pointer);
        const auto address = reinterpret_cast<std::uintptr_t>(resolved);
        auto found = ranges.upper_bound(address);
        if (found == ranges.begin())
            Reject("model buffer alias type");
        --found;
        const auto delta = address - found->first;
        const auto& extent = found->second;
        if (extent.kind != kind || extent.stride != stride || delta > extent.bytes || delta % stride || bytes > extent.bytes - delta)
            Reject("model buffer alias extent");
        pointer = resolved;
        return;
    }
    pointer = m_stream.Alloc<std::uint8_t>(alignment);
    m_stream.Load(pointer, bytes);
    ranges[reinterpret_cast<std::uintptr_t>(pointer)] = {bytes, stride, kind};
}

XModel* Loader_XModel::LoadInline(std::vector<XAssetInfoGeneric*>& dependencies)
{
    auto* model = m_stream.AllocOutOfBlock<XModel>(4u);
    const auto root = m_stream.LoadWithFill(xmodel_record::RECORD_SIZE);
    const auto* stored = static_cast<const std::uint8_t*>(root.BlockBuffer(0u));
    xmodel_record::ReadValues(stored, *model);
    model->name = Pointer<const char>(stored);
    if (!model->name)
        Reject("model name");
    if (model->rootBoneCount > model->boneCount)
        Reject("model root bone count");
    m_stream.AddPointerLookup(&model->name, root.BlockBuffer(0u));
    for (size_t i = 0; i < 6; ++i)
    {
        model->boneData[i] = Pointer<std::uint8_t>(stored + 0x24u + i * 4u);
        m_stream.AddPointerLookup(&model->boneData[i], root.BlockBuffer(0x24u + i * 4u));
    }
    model->materials = Pointer<Material*>(stored + 0x3Cu);
    m_stream.AddPointerLookup(&model->materials, root.BlockBuffer(0x3Cu));
    for (size_t i = 0; i < 4; ++i)
    {
        model->lodInfo[i].modelSurfs = Pointer<XModelSurfs>(stored + 0x48u + i * 40u);
        // A runtime pointer the game's loader does not follow (stored as zero); kept as stored.
        model->lodInfo[i].surfs = Pointer<XSurface>(stored + 0x40u + i * 40u + 0x24u);
        m_stream.AddPointerLookup(&model->lodInfo[i].modelSurfs, root.BlockBuffer(0x48u + i * 40u));
    }
    if (model->collisionCount > 0x7FFFFFFFu)
        Reject("model collision count");
    model->collisionSurfaces = Pointer<std::uint8_t>(stored + 0xE4u);
    model->boneInfo = Pointer<std::uint8_t>(stored + 0xF0u);
    model->surfaceInfo = Pointer<std::uint8_t>(stored + 0x110u);
    model->physPreset = Pointer<IW5::PhysPreset>(stored + 0x118u);
    model->physCollmap = Pointer<PhysCollmap>(stored + 0x11Cu);
    m_stream.AddPointerLookup(&model->collisionSurfaces, root.BlockBuffer(0xE4u));
    m_stream.AddPointerLookup(&model->boneInfo, root.BlockBuffer(0xF0u));
    m_stream.AddPointerLookup(&model->surfaceInfo, root.BlockBuffer(0x110u));
    m_stream.AddPointerLookup(&model->physPreset, root.BlockBuffer(0x118u));
    m_stream.AddPointerLookup(&model->physCollmap, root.BlockBuffer(0x11Cu));
    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &model->name;
    LoadXString(false);
    const size_t nonRoots = model->boneCount - model->rootBoneCount;
    const size_t counts[] = {model->boneCount, nonRoots, nonRoots, nonRoots, model->boneCount, model->boneCount};
    constexpr size_t strides[] = {2u, 1u, 8u, 12u, 1u, 32u};
    constexpr unsigned alignments[] = {2u, 1u, 2u, 4u, 1u, 4u};
    for (unsigned i = 0; i < 6; ++i)
        LoadBuffer(model->boneData[i], counts[i], strides[i], alignments[i], i, true);
    if (model->materials)
    {
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(size_t(model->surfaceCount) * 4u);
        model->materials = m_memory.Alloc<Material*>(model->surfaceCount ? model->surfaceCount : 1u);
        m_stream.AddPointerLookup(model->materials, roots.BlockBuffer(0u));
        for (size_t i = 0; i < model->surfaceCount; ++i)
        {
            model->materials[i] = Pointer<Material>(static_cast<const std::uint8_t*>(roots.BlockBuffer(i * 4u)));
            m_stream.AddPointerLookup(&model->materials[i], roots.BlockBuffer(i * 4u));
        }
        Loader_Material loader(m_zone, m_stream, m_context);
        for (size_t i = 0; i < model->surfaceCount; ++i)
            Dependency(dependencies, loader.Load(&model->materials[i]));
    }
    Loader_XModelSurfs surfaceLoader(m_zone, m_stream, m_context);
    for (auto& lod : model->lodInfo)
        Dependency(dependencies, surfaceLoader.Load(&lod.modelSurfs));
    LoadBuffer(model->collisionSurfaces, model->collisionCount, 36u, 4u, 6u, false);
    LoadBuffer(model->boneInfo, model->boneCount, 28u, 4u, 7u, false);
    LoadBuffer(model->surfaceInfo, model->surfaceCount, 2u, 2u, 8u, false);
    Loader_PhysPreset presetLoader(m_zone, m_stream, m_context);
    Dependency(dependencies, presetLoader.Load(&model->physPreset));
    Loader_PhysCollmap collmapLoader(m_zone, m_stream, m_context);
    Dependency(dependencies, collmapLoader.Load(&model->physCollmap));
    m_stream.PopBlock();
    return model;
}
