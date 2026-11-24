#include "mapents_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <cassert>
#include <cstring>
#include <limits>

using namespace IW5Xenon;

namespace
{
    constexpr std::size_t MAPENTS_ROOT_WIRE_SIZE = 0x60u;
    constexpr std::size_t TRIGGER_MODEL_WIRE_SIZE = 8u;
    constexpr std::size_t TRIGGER_HULL_WIRE_SIZE = 32u;
    constexpr std::size_t TRIGGER_SLAB_WIRE_SIZE = 20u;

    std::uint32_t U32(const std::uint8_t* value)
    {
        return (std::uint32_t(value[0]) << 24u) | (std::uint32_t(value[1]) << 16u) | (std::uint32_t(value[2]) << 8u) | value[3];
    }

    std::uint16_t U16(const std::uint8_t* value)
    {
        return static_cast<std::uint16_t>((std::uint16_t(value[0]) << 8u) | value[1]);
    }

    float F32(const std::uint8_t* value)
    {
        const auto bits = U32(value);
        float result;
        std::memcpy(&result, &bits, sizeof(result));
        return result;
    }

    template<typename T> T* Pointer(const std::uint32_t value)
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(value));
    }

    [[noreturn]] void Reject(const char* message)
    {
        throw InvalidAssetLengthException(ASSET_TYPE_MAP_ENTS, message, -1);
    }

    std::size_t Bytes(const std::size_t count, const std::size_t stride)
    {
        if (stride != 0u && count > std::numeric_limits<std::size_t>::max() / stride)
            Reject("MapEnts array overflow");
        return count * stride;
    }

    bool InlineSelector(const std::uint32_t selector)
    {
        return selector == 0xFFFFFFFFu || selector == 0xFFFFFFFEu;
    }

    bool FollowingSelector(const std::uint32_t selector)
    {
        return selector == 0xFFFFFFFFu;
    }

    void Bounds(IW5::Bounds& bounds, const std::uint8_t* wire)
    {
        for (std::size_t index = 0u; index < 3u; ++index)
        {
            bounds.midPoint.v[index] = F32(wire + index * 4u);
            bounds.halfSize.v[index] = F32(wire + 12u + index * 4u);
        }
    }
} // namespace

Loader_MapEnts::Loader_MapEnts(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_MAP_ENTS, zone, stream, context)
{
}

XAssetInfo<IW5::MapEnts>* Loader_MapEnts::Load(IW5::MapEnts** asset)
{
    assert(asset);
    XAssetInfo<IW5::MapEnts>* result = nullptr;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);

    if (*asset)
    {
        const auto kind = GetZonePointerType(*asset);
        if (kind == ZonePointerType::FOLLOWING || kind == ZonePointerType::INSERT)
        {
            const auto inserted = kind == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : std::uintptr_t{0u};
            *asset = LoadInline();
            auto* copy = m_memory.Alloc<IW5::MapEnts>();
            std::memcpy(copy, *asset, sizeof(*copy));
            result = static_cast<XAssetInfo<IW5::MapEnts>*>(LinkAsset(copy->name, copy, {}, {}, {}));
            *asset = result->Asset();
            if (inserted)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            result = FindAssetInfoByPointer(m_zone, ASSET_TYPE_MAP_ENTS, *asset);
        }
    }

    m_stream.PopBlock();
    return result;
}

void Loader_MapEnts::LoadEmbedded(IW5::MapEnts*& asset, const std::uint32_t selector)
{
    asset = Pointer<IW5::MapEnts>(selector);
    if (!selector)
        return;
    if (!InlineSelector(selector))
    {
        asset = m_stream.ConvertOffsetToAliasLookup(asset);
        return;
    }

    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    const auto inserted = selector == 0xFFFFFFFEu ? m_stream.InsertPointerAliasLookup() : std::uintptr_t{0u};
    asset = LoadInline();
    m_stream.PopBlock();
    if (inserted)
        m_stream.SetInsertedPointerAliasLookup(inserted, asset);
}

IW5::MapEnts* Loader_MapEnts::LoadInline()
{
    // MapEnts roots are aligned in the source temp block; their decoded host
    // object remains an out-of-block allocation.
    m_stream.Alloc(4u);
    const auto root = m_stream.LoadWithFill(MAPENTS_ROOT_WIRE_SIZE);
    const auto* wire = static_cast<const std::uint8_t*>(root.BlockBuffer(0u));
    const auto entityCharCount = U32(wire + 8u);
    if (entityCharCount > static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max()))
        Reject("MapEnts negative entity character count");
    const auto numEntityChars = static_cast<std::int32_t>(entityCharCount);
    auto* asset = m_stream.AllocOutOfBlock<IW5::MapEnts>(4u);
    *asset = {};
    asset->name = Pointer<const char>(U32(wire));
    const auto entitySelector = U32(wire + 4u);
    asset->numEntityChars = numEntityChars;

    const auto bind = [&](void* destination, const std::size_t offset)
    {
        m_stream.AddPointerLookup(destination, root.BlockBuffer(offset));
    };
    bind(&asset->name, 0u);
    bind(&asset->entityString, 4u);
    BindTriggerPointers(asset->trigger, static_cast<const std::uint8_t*>(root.BlockBuffer(0x0Cu)));
    BindTriggerPointers(asset->clientTrigger.trigger, static_cast<const std::uint8_t*>(root.BlockBuffer(0x24u)));
    BindClientTriggerPointers(asset->clientTrigger, static_cast<const std::uint8_t*>(root.BlockBuffer(0x24u)));

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset->name;
    LoadXString(false);
    if (entitySelector)
    {
        asset->entityString = m_stream.Alloc<char>(1u);
        m_stream.Load(asset->entityString, static_cast<std::size_t>(asset->numEntityChars));
        m_stream.AddPointerLookup(&asset->entityString, asset->entityString);
    }
    LoadTriggers(asset->trigger, wire + 0x0Cu);
    LoadClientTriggers(asset->clientTrigger, wire + 0x24u);
    m_stream.PopBlock();
    return asset;
}

void* Loader_MapEnts::ResolveAlias(const std::uint32_t selector)
{
    if (!selector)
        return nullptr;
    return m_stream.ConvertOffsetToAliasLookup(Pointer<void>(selector));
}

void Loader_MapEnts::BindTriggerPointers(IW5::MapTriggers& triggers, const std::uint8_t* wire)
{
    m_stream.AddPointerLookup(&triggers.models, wire + 4u);
    m_stream.AddPointerLookup(&triggers.hulls, wire + 12u);
    m_stream.AddPointerLookup(&triggers.slabs, wire + 20u);
}

void Loader_MapEnts::BindClientTriggerPointers(IW5::ClientTriggers& triggers, const std::uint8_t* wire)
{
    m_stream.AddPointerLookup(&triggers.clientTriggerAabbTree, wire + 0x1Cu);
    m_stream.AddPointerLookup(&triggers.triggerString, wire + 0x24u);
    m_stream.AddPointerLookup(&triggers.triggerStringOffsets, wire + 0x28u);
    m_stream.AddPointerLookup(&triggers.triggerType, wire + 0x2Cu);
    m_stream.AddPointerLookup(&triggers.origins, wire + 0x30u);
    m_stream.AddPointerLookup(&triggers.scriptDelay, wire + 0x34u);
    m_stream.AddPointerLookup(&triggers.audioTriggers, wire + 0x38u);
}

void Loader_MapEnts::LoadTriggers(IW5::MapTriggers& triggers, const std::uint8_t* wire)
{
    triggers = {};
    const auto load = [&](const std::uint32_t count, const std::uint32_t selector, const std::size_t stride) -> void*
    {
        if (!selector)
            return nullptr;
        if (!FollowingSelector(selector))
            return ResolveAlias(selector);
        auto* destination = m_stream.Alloc<std::uint8_t>(4u);
        m_stream.Load(destination, Bytes(count, stride));
        return destination;
    };

    triggers.count = U32(wire);
    triggers.hullCount = U32(wire + 8u);
    triggers.slabCount = U32(wire + 16u);
    const auto models = U32(wire + 4u);
    if (models)
    {
        if (!FollowingSelector(models))
            triggers.models = static_cast<IW5::TriggerModel*>(ResolveAlias(models));
        else
        {
            const auto* roots = static_cast<const std::uint8_t*>(load(triggers.count, models, TRIGGER_MODEL_WIRE_SIZE));
            m_stream.AddPointerLookup(&triggers.models, roots);
            triggers.models = reinterpret_cast<IW5::TriggerModel*>(const_cast<std::uint8_t*>(roots));
            if (triggers.count)
                triggers.models = m_memory.Alloc<IW5::TriggerModel>(triggers.count);
            for (std::size_t index = 0u; index < triggers.count; ++index)
            {
                auto& model = triggers.models[index];
                model.contents = static_cast<std::int32_t>(U32(roots + index * TRIGGER_MODEL_WIRE_SIZE));
                model.hullCount = U16(roots + index * TRIGGER_MODEL_WIRE_SIZE + 4u);
                model.firstHull = U16(roots + index * TRIGGER_MODEL_WIRE_SIZE + 6u);
            }
        }
    }

    const auto hulls = U32(wire + 12u);
    if (hulls)
    {
        if (!FollowingSelector(hulls))
            triggers.hulls = static_cast<IW5::TriggerHull*>(ResolveAlias(hulls));
        else
        {
            const auto* roots = static_cast<const std::uint8_t*>(load(triggers.hullCount, hulls, TRIGGER_HULL_WIRE_SIZE));
            m_stream.AddPointerLookup(&triggers.hulls, roots);
            triggers.hulls = reinterpret_cast<IW5::TriggerHull*>(const_cast<std::uint8_t*>(roots));
            if (triggers.hullCount)
                triggers.hulls = m_memory.Alloc<IW5::TriggerHull>(triggers.hullCount);
            for (std::size_t index = 0u; index < triggers.hullCount; ++index)
            {
                auto& hull = triggers.hulls[index];
                Bounds(hull.bounds, roots + index * TRIGGER_HULL_WIRE_SIZE);
                hull.contents = static_cast<std::int32_t>(U32(roots + index * TRIGGER_HULL_WIRE_SIZE + 24u));
                hull.slabCount = U16(roots + index * TRIGGER_HULL_WIRE_SIZE + 28u);
                hull.firstSlab = U16(roots + index * TRIGGER_HULL_WIRE_SIZE + 30u);
            }
        }
    }

    const auto slabs = U32(wire + 20u);
    if (slabs)
    {
        if (!FollowingSelector(slabs))
            triggers.slabs = static_cast<IW5::TriggerSlab*>(ResolveAlias(slabs));
        else
        {
            const auto* roots = static_cast<const std::uint8_t*>(load(triggers.slabCount, slabs, TRIGGER_SLAB_WIRE_SIZE));
            m_stream.AddPointerLookup(&triggers.slabs, roots);
            triggers.slabs = reinterpret_cast<IW5::TriggerSlab*>(const_cast<std::uint8_t*>(roots));
            if (triggers.slabCount)
                triggers.slabs = m_memory.Alloc<IW5::TriggerSlab>(triggers.slabCount);
            for (std::size_t index = 0u; index < triggers.slabCount; ++index)
            {
                auto& slab = triggers.slabs[index];
                for (std::size_t component = 0u; component < 3u; ++component)
                    slab.dir[component] = F32(roots + index * TRIGGER_SLAB_WIRE_SIZE + component * 4u);
                slab.midPoint = F32(roots + index * TRIGGER_SLAB_WIRE_SIZE + 12u);
                slab.halfSize = F32(roots + index * TRIGGER_SLAB_WIRE_SIZE + 16u);
            }
        }
    }
}

void Loader_MapEnts::LoadClientTriggers(IW5::ClientTriggers& triggers, const std::uint8_t* wire)
{
    triggers = {};
    LoadTriggers(triggers.trigger, wire);
    const auto count = U16(wire + 0x18u);
    const auto child = [&](const std::uint32_t selector, const std::size_t bytes, const unsigned alignment) -> void*
    {
        if (!selector)
            return nullptr;
        auto* destination = m_stream.Alloc<std::uint8_t>(alignment);
        m_stream.Load(destination, bytes);
        return destination;
    };

    triggers.numClientTriggerNodes = count;
    const auto nodes = U32(wire + 0x1Cu);
    if (nodes)
    {
        const auto* roots = static_cast<const std::uint8_t*>(child(nodes, Bytes(count, 28u), 4u));
        m_stream.AddPointerLookup(&triggers.clientTriggerAabbTree, roots);
        triggers.clientTriggerAabbTree = reinterpret_cast<IW5::ClientTriggerAabbNode*>(const_cast<std::uint8_t*>(roots));
        if (count)
        {
            triggers.clientTriggerAabbTree = m_memory.Alloc<IW5::ClientTriggerAabbNode>(count);
            for (std::size_t index = 0u; index < count; ++index)
            {
                Bounds(triggers.clientTriggerAabbTree[index].bounds, roots + index * 28u);
                triggers.clientTriggerAabbTree[index].firstChild = U16(roots + index * 28u + 24u);
                triggers.clientTriggerAabbTree[index].childCount = U16(roots + index * 28u + 26u);
            }
        }
    }

    triggers.triggerStringLength = U32(wire + 0x20u);
    const auto strings = U32(wire + 0x24u);
    if (strings)
    {
        triggers.triggerString = static_cast<char*>(child(strings, triggers.triggerStringLength, 1u));
        m_stream.AddPointerLookup(&triggers.triggerString, reinterpret_cast<const std::uint8_t*>(triggers.triggerString));
    }
    const auto offsets = U32(wire + 0x28u);
    if (offsets)
    {
        const auto* roots = static_cast<const std::uint8_t*>(child(offsets, Bytes(triggers.trigger.count, 2u), 2u));
        m_stream.AddPointerLookup(&triggers.triggerStringOffsets, roots);
        triggers.triggerStringOffsets = reinterpret_cast<unsigned short*>(const_cast<std::uint8_t*>(roots));
        if (triggers.trigger.count)
        {
            triggers.triggerStringOffsets = m_memory.Alloc<unsigned short>(triggers.trigger.count);
            for (std::size_t index = 0u; index < triggers.trigger.count; ++index)
                triggers.triggerStringOffsets[index] = U16(roots + index * 2u);
        }
    }
    const auto types = U32(wire + 0x2Cu);
    if (types)
    {
        triggers.triggerType = static_cast<unsigned char*>(child(types, triggers.trigger.count, 1u));
        m_stream.AddPointerLookup(&triggers.triggerType, triggers.triggerType);
    }
    const auto origins = U32(wire + 0x30u);
    if (origins)
    {
        const auto* roots = static_cast<const std::uint8_t*>(child(origins, Bytes(triggers.trigger.count, 12u), 4u));
        m_stream.AddPointerLookup(&triggers.origins, roots);
        triggers.origins = reinterpret_cast<IW5::vec3_t*>(const_cast<std::uint8_t*>(roots));
        if (triggers.trigger.count)
        {
            triggers.origins = m_memory.Alloc<IW5::vec3_t>(triggers.trigger.count);
            for (std::size_t index = 0u; index < triggers.trigger.count; ++index)
                for (std::size_t component = 0u; component < 3u; ++component)
                    triggers.origins[index].v[component] = F32(roots + index * 12u + component * 4u);
        }
    }
    const auto delays = U32(wire + 0x34u);
    if (delays)
    {
        const auto* roots = static_cast<const std::uint8_t*>(child(delays, Bytes(triggers.trigger.count, 4u), 4u));
        m_stream.AddPointerLookup(&triggers.scriptDelay, roots);
        triggers.scriptDelay = reinterpret_cast<float*>(const_cast<std::uint8_t*>(roots));
        if (triggers.trigger.count)
        {
            triggers.scriptDelay = m_memory.Alloc<float>(triggers.trigger.count);
            for (std::size_t index = 0u; index < triggers.trigger.count; ++index)
                triggers.scriptDelay[index] = F32(roots + index * 4u);
        }
    }
    const auto audio = U32(wire + 0x38u);
    if (audio)
    {
        const auto* roots = static_cast<const std::uint8_t*>(child(audio, Bytes(triggers.trigger.count, 2u), 2u));
        m_stream.AddPointerLookup(&triggers.audioTriggers, roots);
        triggers.audioTriggers = reinterpret_cast<short*>(const_cast<std::uint8_t*>(roots));
        if (triggers.trigger.count)
        {
            triggers.audioTriggers = m_memory.Alloc<short>(triggers.trigger.count);
            for (std::size_t index = 0u; index < triggers.trigger.count; ++index)
                triggers.audioTriggers[index] = static_cast<short>(U16(roots + index * 2u));
        }
    }
}
