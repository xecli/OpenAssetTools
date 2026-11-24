#include "fxworld_load_db.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/XAssets/material/material_load_db.h"
#include "Game/IW5Xenon/XAssets/physpreset/physpreset_load_db.h"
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
        throw InvalidAssetLengthException(ASSET_TYPE_FXWORLD, text, -1);
    }
} // namespace

Loader_FxWorld::Loader_FxWorld(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_FXWORLD, zone, stream, context)
{
}

XAssetInfo<FxWorld>* Loader_FxWorld::Load(FxWorld** asset)
{
    assert(asset);
    m_dependencies.clear();
    XAssetInfo<FxWorld>* info = nullptr;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto kind = GetZonePointerType(*asset);
        if (kind == ZonePointerType::FOLLOWING || kind == ZonePointerType::INSERT)
        {
            const auto inserted = kind == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : std::uintptr_t{0u};
            auto* value = LoadInline();
            auto* copy = m_memory.Alloc<FxWorld>();
            std::memcpy(copy, value, sizeof(*copy));
            info = static_cast<XAssetInfo<FxWorld>*>(LinkAsset(copy->name, copy, std::move(m_dependencies), {}, {}));
            *asset = info->Asset();
            if (kind == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_FXWORLD, *asset);
        }
    }
    m_stream.PopBlock();
    return info;
}

void Loader_FxWorld::AddDependency(XAssetInfoGeneric* info)
{
    if (info && std::find(m_dependencies.begin(), m_dependencies.end(), info) == m_dependencies.end())
        m_dependencies.push_back(info);
}

void Loader_FxWorld::LoadBuffer(GlassBuffer& buffer, std::uint32_t selector, std::uint64_t bytes, unsigned alignment)
{
    buffer = {};
    if (!selector)
        return;
    if (bytes > 0x7FFFFFFFu || bytes > std::numeric_limits<size_t>::max())
        Reject("glass buffer length");
    buffer.size = static_cast<size_t>(bytes);
    buffer.data = m_stream.Alloc<std::uint8_t>(alignment);
    m_stream.Load(buffer.data, buffer.size);
}

FxWorld* Loader_FxWorld::LoadInline()
{
    auto* value = m_stream.AllocOutOfBlock<FxWorld>(4u);
    const auto root = m_stream.LoadWithFill(116u);
    std::memcpy(StoredBytes(value->source), root.BlockBuffer(0u), 116u);
    value->name = Pointer<const char>(value->source.name.Get());
    if (!value->name)
        Reject("FxWorld name");
    const auto& system = value->source.glassSys;
    value->definitionCount = system.defCount.Get();
    value->definitions = nullptr;
    m_stream.AddPointerLookup(&value->name, root.BlockBuffer(0u));
    m_stream.AddPointerLookup(&value->definitions, root.BlockBuffer(0x34u));
    // Root pointer fields belong to TEMP; register while that block is active.
    for (size_t i = 0; i < 9u; ++i)
        m_stream.AddPointerLookup(&value->runtime[i].data, root.BlockBuffer(0x38u + i * 4u));
    for (size_t i = 0; i < 3u; ++i)
        m_stream.AddPointerLookup(&value->initial[i].data, root.BlockBuffer(0x5Cu + i * 4u));
    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &value->name;
    LoadXString(false);
    if (system.defs.Get())
    {
        const auto count = static_cast<size_t>(value->definitionCount);
        if (count > 0x7FFFFFFFu / 44u || count > std::numeric_limits<size_t>::max() / sizeof(GlassDefinition))
            Reject("glass definition count");
        m_stream.Alloc(4u);
        const auto roots = m_stream.LoadWithFill(count * 44u);
        value->definitions = m_memory.Alloc<GlassDefinition>(count ? count : 1u);
        m_stream.AddPointerLookup(value->definitions, roots.BlockBuffer(0u));
        for (size_t i = 0; i < count; ++i)
        {
            auto& def = value->definitions[i];
            std::memcpy(StoredBytes(def.source), roots.BlockBuffer(i * 44u), 44u);
            def.physics = Pointer<IW5::PhysPreset>(def.source.physPreset.Get());
            def.material = Pointer<Material>(def.source.material.Get());
            def.shatteredMaterial = Pointer<Material>(def.source.materialShattered.Get());
            m_stream.AddPointerLookup(&def, roots.BlockBuffer(i * 44u));
            m_stream.AddPointerLookup(&def.physics, roots.BlockBuffer(i * 44u + 0x20u));
            m_stream.AddPointerLookup(&def.material, roots.BlockBuffer(i * 44u + 0x18u));
            m_stream.AddPointerLookup(&def.shatteredMaterial, roots.BlockBuffer(i * 44u + 0x1Cu));
        }
        for (size_t i = 0; i < count; ++i)
        {
            auto& def = value->definitions[i];
            Loader_PhysPreset physics(m_zone, m_stream, m_context);
            AddDependency(physics.Load(&def.physics));
            Loader_Material material(m_zone, m_stream, m_context);
            AddDependency(material.Load(&def.material));
            Loader_Material shattered(m_zone, m_stream, m_context);
            AddDependency(shattered.Load(&def.shatteredMaterial));
        }
    }
    const std::uint64_t pieces = system.pieceLimit.Get(), words = system.pieceWordCount.Get(), cells = system.cellCount.Get();
    // Check the product before multiplying by four, including on the 64-bit host.
    if (system.cellBits.Get() && words * cells > 0x7FFFFFFFu / 4u)
        Reject("glass cell-bit count");
    const std::uint64_t extents[9] = {pieces * 32u,
                                      pieces * 32u,
                                      pieces * 36u,
                                      std::uint64_t(system.geoDataLimit.Get()) * 4u,
                                      words * 4u,
                                      words * cells * 4u,
                                      (pieces + 15u) & ~std::uint64_t(15u),
                                      pieces * 12u,
                                      ((pieces + 3u) * 4u) & ~std::uint64_t(15u)};
    for (size_t i = 0; i < 9u; ++i)
    {

        m_stream.PushBlock(XFILE_BLOCK_RUNTIME);
        LoadBuffer(
            value->runtime[i], U32(StoredBytes(system) + offsetof(FxGlassSystemRecord, piecePlaces) + i * 4u), extents[i], i == 6u || i == 8u ? 16u : 4u);
        m_stream.PopBlock();
    }
    const std::uint64_t initial = system.initPieceCount.Get();
    const std::uint64_t tails[3] = {initial * 2u, initial * 52u, std::uint64_t(system.initGeoDataCount.Get()) * 4u};
    for (size_t i = 0; i < 3u; ++i)
    {

        LoadBuffer(value->initial[i], U32(StoredBytes(system) + offsetof(FxGlassSystemRecord, lightingHandles) + i * 4u), tails[i], i == 0u ? 2u : 4u);
    }
    m_stream.PopBlock();
    return value;
}
