#include "comworld_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <utility>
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
        throw InvalidAssetLengthException(ASSET_TYPE_COMWORLD, text, -1);
    }
} // namespace

Loader_ComWorld::Loader_ComWorld(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_COMWORLD, zone, stream, context)
{
}

XAssetInfo<ComWorld>* Loader_ComWorld::Load(ComWorld** asset)
{
    assert(asset);
    XAssetInfo<ComWorld>* info = nullptr;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto kind = GetZonePointerType(*asset);
        if (kind == ZonePointerType::FOLLOWING || kind == ZonePointerType::INSERT)
        {
            const auto inserted = kind == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : std::uintptr_t{0u};
            auto* value = LoadInline();
            auto* copy = m_memory.Alloc<ComWorld>();
            std::memcpy(copy, value, sizeof(*copy));
            info = static_cast<XAssetInfo<ComWorld>*>(LinkAsset(copy->name, copy, {}, {}, {}));
            *asset = info->Asset();
            if (kind == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_COMWORLD, *asset);
        }
    }
    m_stream.PopBlock();
    return info;
}

ComWorld* Loader_ComWorld::LoadInline()
{
    auto* world = m_stream.AllocOutOfBlock<ComWorld>(4u);
    const auto root = m_stream.LoadWithFill(16u);
    std::memcpy(world->source, root.BlockBuffer(0u), 16u);
    world->name = Pointer<const char>(U32(world->source));
    world->inUse = U32(world->source + 4u);
    world->primaryLightCount = U32(world->source + 8u);
    world->primaryLights = Pointer<PrimaryLight>(U32(world->source + 12u));
    if (!world->name)
        Reject("ComWorld name");
    if (world->primaryLightCount > 0x7FFFFFFFu || !std::in_range<size_t>(static_cast<std::uint64_t>(world->primaryLightCount) * sizeof(PrimaryLight)))
        Reject("primary-light count");
    m_stream.AddPointerLookup(&world->name, root.BlockBuffer(0u));
    m_stream.AddPointerLookup(&world->primaryLights, root.BlockBuffer(12u));
    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &world->name;
    LoadXString(false);
    if (world->primaryLights)
    {
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(size_t(world->primaryLightCount) * 80u);
        world->primaryLights = m_memory.Alloc<PrimaryLight>(world->primaryLightCount ? world->primaryLightCount : 1u);
        m_stream.AddPointerLookup(world->primaryLights, roots.BlockBuffer(0u));
        for (size_t i = 0; i < world->primaryLightCount; ++i)
        {
            auto& light = world->primaryLights[i];
            std::memcpy(light.source, roots.BlockBuffer(i * 80u), 80u);
            light.definitionName = Pointer<const char>(U32(light.source + 76u));
            m_stream.AddPointerLookup(&light, roots.BlockBuffer(i * 80u));
            m_stream.AddPointerLookup(&light.definitionName, roots.BlockBuffer(i * 80u + 76u));
        }
        for (size_t i = 0; i < world->primaryLightCount; ++i)
        {
            varXString = &world->primaryLights[i].definitionName;
            LoadXString(false);
        }
    }
    m_stream.PopBlock();
    return world;
}
