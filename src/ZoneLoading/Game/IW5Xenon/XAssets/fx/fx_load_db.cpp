#include "fx_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/XAssets/lightdef/lightdef_load_db.h"
#include "Game/IW5Xenon/XAssets/material/material_load_db.h"
#include "Game/IW5Xenon/XAssets/xmodel/xmodel_load_db.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <limits>
using namespace IW5Xenon;

namespace
{
    std::uint32_t U32(const void* raw)
    {
        const auto* p = static_cast<const std::uint8_t*>(raw);
        return (std::uint32_t(p[0]) << 24u) | (std::uint32_t(p[1]) << 16u) | (std::uint32_t(p[2]) << 8u) | p[3];
    }

    template<typename T> T* Pointer(std::uint32_t p)
    {
        return reinterpret_cast<T*>(std::uintptr_t(p));
    }

    [[noreturn]] void Reject(const char* text)
    {
        throw InvalidAssetLengthException(ASSET_TYPE_FX, text, -1);
    }

    size_t Bytes(size_t count, size_t stride)
    {
        if (count > std::numeric_limits<size_t>::max() / stride)
            Reject("FX array overflow");
        return count * stride;
    }
} // namespace

Loader_FxEffectDef::Loader_FxEffectDef(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_FX, zone, stream, context)
{
}

XAssetInfo<FxEffectDef>* Loader_FxEffectDef::Load(FxEffectDef** asset)
{
    assert(asset);
    m_dependencies.clear();
    m_names.clear();
    XAssetInfo<FxEffectDef>* info = nullptr;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto kind = GetZonePointerType(*asset);
        if (kind == ZonePointerType::FOLLOWING || kind == ZonePointerType::INSERT)
        {
            const auto inserted = kind == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : std::uintptr_t{0u};
            auto* value = LoadInline();
            auto* copy = m_memory.Alloc<FxEffectDef>();
            std::memcpy(copy, value, sizeof(*copy));
            info = static_cast<XAssetInfo<FxEffectDef>*>(LinkAsset(copy->name, copy, std::move(m_dependencies), {}, std::move(m_names)));
            *asset = info->Asset();
            if (kind == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_FX, *asset);
        }
    }
    m_stream.PopBlock();
    return info;
}

void Loader_FxEffectDef::AddDependency(XAssetInfoGeneric* info)
{
    if (info && std::find(m_dependencies.begin(), m_dependencies.end(), info) == m_dependencies.end())
        m_dependencies.push_back(info);
}

void Loader_FxEffectDef::LoadName(const char*& name, asset_type_t type)
{
    varXString = &name;
    LoadXString(false);
    if (name)
    {
        IndirectAssetReference reference(type, name);
        if (std::find(m_names.begin(), m_names.end(), reference) == m_names.end())
            m_names.push_back(std::move(reference));
    }
}

void Loader_FxEffectDef::LoadBuffer(std::uint8_t*& pointer, size_t bytes, unsigned alignment)
{
    if (!pointer)
        return;
    pointer = m_stream.Alloc<std::uint8_t>(alignment);
    m_stream.Load(pointer, bytes);
}

void Loader_FxEffectDef::LoadVisual(FxVisual& visual, std::uint32_t selector, const void* wire, unsigned type)
{
    visual = {};
    visual.sourceSelector = selector;
    if (type == 8u)
        return;
    if (type == 10u || type == 12u)
    {
        visual.name = Pointer<const char>(selector);
        m_stream.AddPointerLookup(&visual.name, wire);
        LoadName(visual.name, type == 10u ? ASSET_TYPE_SOUND : ASSET_TYPE_FX);
    }
    else if (type == 7u)
    {
        visual.model = Pointer<XModel>(selector);
        m_stream.AddPointerLookup(&visual.model, wire);
        Loader_XModel loader(m_zone, m_stream, m_context);
        AddDependency(loader.Load(&visual.model));
    }
    else if (type == 9u)
    {
        visual.light = Pointer<LightDef>(selector);
        m_stream.AddPointerLookup(&visual.light, wire);
        Loader_LightDef loader(m_zone, m_stream, m_context);
        AddDependency(loader.Load(&visual.light));
    }
    else
    {
        visual.material = Pointer<Material>(selector);
        m_stream.AddPointerLookup(&visual.material, wire);
        Loader_Material loader(m_zone, m_stream, m_context);
        AddDependency(loader.Load(&visual.material));
    }
}

FxEffectDef* Loader_FxEffectDef::LoadInline()
{
    auto* value = m_stream.AllocOutOfBlock<FxEffectDef>(4u);
    const auto root = m_stream.LoadWithFill(52u);
    std::memcpy(StoredBytes(value->source), root.BlockBuffer(0u), 52u);
    value->name = Pointer<const char>(value->source.name.Get());
    if (!value->name)
        Reject("FX name");
    value->elementCount = 0;
    for (size_t i = 0; i < 3; ++i)
    {
        value->counts[i] = value->source.elemDefCounts[i].Get();
        if (value->counts[i] > 0x7FFFFFFFu || value->counts[i] > 0x7FFFFFFFu - value->elementCount)
            Reject("FX element count");
        value->elementCount += value->counts[i];
    }
    value->elements = Pointer<FxElement>(value->source.elemDefs.Get());
    m_stream.AddPointerLookup(&value->name, root.BlockBuffer(0u));
    m_stream.AddPointerLookup(&value->elements, root.BlockBuffer(0x30u));
    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &value->name;
    LoadXString(false);
    if (value->elements)
    {
        Bytes(value->elementCount, sizeof(FxElement));
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(Bytes(value->elementCount, 256u));
        value->elements = m_memory.Alloc<FxElement>(value->elementCount ? value->elementCount : 1u);
        m_stream.AddPointerLookup(value->elements, roots.BlockBuffer(0u));
        for (size_t i = 0; i < value->elementCount; ++i)
        {
            auto& e = value->elements[i];
            std::memcpy(StoredBytes(e.source), roots.BlockBuffer(i * 256u), 256u);
            m_stream.AddPointerLookup(&e, roots.BlockBuffer(i * 256u));
        }
        for (size_t i = 0; i < value->elementCount; ++i)
            LoadElement(value->elements[i], roots.BlockBuffer(i * 256u));
    }
    m_stream.PopBlock();
    return value;
}

void Loader_FxEffectDef::LoadElement(FxElement& e, const void* wire)
{
    const auto* fields = static_cast<const std::uint8_t*>(wire);
    e.type = e.source.elemType;
    e.visualCount = e.source.visualCount;
    e.velocityCount = e.source.velIntervalCount;
    e.stateCount = e.source.visStateIntervalCount;
    e.velocity = Pointer<std::uint8_t>(e.source.velSamples.Get());
    e.states = Pointer<std::uint8_t>(e.source.visSamples.Get());
    m_stream.AddPointerLookup(&e.velocity, fields + 0xB4);
    m_stream.AddPointerLookup(&e.states, fields + 0xB8);
    LoadBuffer(e.velocity, 96u * (size_t(e.velocityCount) + 1u), 4u);
    LoadBuffer(e.states, 48u * (size_t(e.stateCount) + 1u), 4u);
    const auto selector = e.source.visuals.Get();
    e.visuals = nullptr;
    e.visualSlots = 0u;
    if (e.type != 11u && e.visualCount <= 1u)
    {
        e.visualSlots = 1u;
        e.visuals = m_memory.Alloc<FxVisual>();
        LoadVisual(*e.visuals, selector, fields + 0xBC, e.type);
    }
    else if (selector)
    {
        e.visualSlots = size_t(e.visualCount) * (e.type == 11u ? 2u : 1u);
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(e.visualSlots * 4u);
        e.visuals = m_memory.Alloc<FxVisual>(e.visualSlots ? e.visualSlots : 1u);
        m_stream.AddPointerLookup(&e.visuals, fields + 0xBC);
        for (size_t i = 0; i < e.visualSlots; ++i)
            LoadVisual(e.visuals[i], U32(roots.BlockBuffer(i * 4u)), roots.BlockBuffer(i * 4u), e.type == 11u ? 0u : e.type);
    }
    for (size_t i = 0; i < 3; ++i)
    {
        e.effectNames[i] = Pointer<const char>(U32(StoredBytes(e.source) + offsetof(FxElemDefRecord, effectOnImpact) + i * 4u));
        m_stream.AddPointerLookup(&e.effectNames[i], fields + 0xD8u + i * 4u);
        LoadName(e.effectNames[i], ASSET_TYPE_FX);
    }
    e.trail = nullptr;
    e.extended = nullptr;
    e.extendedSize = 0u;
    const auto extended = e.source.extended.Get();
    if (!extended)
        return;
    if (e.type == 3u)
    {
        m_stream.AddPointerLookup(&e.trail, fields + 0xF4);
        e.trail = m_stream.AllocOutOfBlock<FxTrail>(4u);
        const auto root = m_stream.LoadWithFill(36u);
        auto& t = *e.trail;
        std::memcpy(StoredBytes(t.source), root.BlockBuffer(0u), 36u);
        m_stream.AddPointerLookup(&t, root.BlockBuffer(0u));
        t.vertexCount = t.source.vertCount.Get();
        t.indexCount = t.source.indCount.Get();
        t.vertices = Pointer<std::uint8_t>(t.source.verts.Get());
        t.indices = Pointer<std::uint8_t>(t.source.inds.Get());
        m_stream.AddPointerLookup(&t.vertices, root.BlockBuffer(0x18));
        m_stream.AddPointerLookup(&t.indices, root.BlockBuffer(0x20));
        LoadBuffer(t.vertices, Bytes(t.vertexCount, 20u), 4u);
        LoadBuffer(t.indices, Bytes(t.indexCount, 2u), 2u);
    }
    else
    {
        e.extendedSize = e.type == 6u ? 52u : e.type == 9u ? 24u : 1u;
        e.extended = Pointer<std::uint8_t>(extended);
        m_stream.AddPointerLookup(&e.extended, fields + 0xF4);
        LoadBuffer(e.extended, e.extendedSize, e.extendedSize == 1u ? 1u : 4u);
    }
}
