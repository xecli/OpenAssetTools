#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/XAssets/material/material_load_db.h"
#include "Loading/Exception/InvalidAssetLengthException.h"
#include "tracerdef_load_db.h"

#include <cassert>
#include <cstring>
#include <vector>

using namespace IW5Xenon;

namespace
{
    constexpr std::size_t TRACERDEF_WIRE_SIZE = 112u;

    std::uint32_t ReadU32(const std::uint8_t* bytes)
    {
        return (static_cast<std::uint32_t>(bytes[0]) << 24u) | (static_cast<std::uint32_t>(bytes[1]) << 16u) | (static_cast<std::uint32_t>(bytes[2]) << 8u)
               | bytes[3];
    }

    float ReadFloat(const std::uint8_t* bytes)
    {
        const auto bits = ReadU32(bytes);
        float value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }

    template<typename T> T* ReadPointer(const std::uint8_t* bytes)
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(ReadU32(bytes)));
    }

    class BlockScope final
    {
    public:
        BlockScope(ZoneInputStream& stream, const XFileBlock block)
            : m_stream(stream)
        {
            m_stream.PushBlock(block);
        }

        ~BlockScope()
        {
            if (m_open)
                m_stream.PopBlock();
        }

        void Close()
        {
            if (m_open)
            {
                m_stream.PopBlock();
                m_open = false;
            }
        }

        BlockScope(const BlockScope&) = delete;
        BlockScope& operator=(const BlockScope&) = delete;

    private:
        ZoneInputStream& m_stream;
        bool m_open{true};
    };
} // namespace

Loader_TracerDef::Loader_TracerDef(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_TRACER, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<TracerDef>* Loader_TracerDef::Load(TracerDef** asset)
{
    assert(asset);
    m_asset_info = nullptr;

    BlockScope temp(m_stream, XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto pointerType = GetZonePointerType(*asset);
        if (pointerType == ZonePointerType::FOLLOWING || pointerType == ZonePointerType::INSERT)
        {
            const auto insertedLookup = pointerType == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : uintptr_t{0u};
            LoadInline(asset);
            if (pointerType == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(insertedLookup, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_TRACER, *asset);
        }
    }
    return m_asset_info;
}

void Loader_TracerDef::LoadInline(TracerDef** asset)
{
    // The wire root is aligned in TEMP, while the host object is kept outside
    // that block because its pointer fields are wider on x64.
    m_stream.Alloc<void>(4u);
    auto* loaded = m_stream.AllocOutOfBlock<TracerDef>(4u);
    const auto fill = m_stream.LoadWithFill(TRACERDEF_WIRE_SIZE);
    const auto* bytes = static_cast<const std::uint8_t*>(fill.BlockBuffer(0u));

    std::memcpy(loaded->source.data(), bytes, TRACERDEF_WIRE_SIZE);
    loaded->name = ReadPointer<const char>(bytes + 0u);
    loaded->material = ReadPointer<Material>(bytes + 4u);
    loaded->drawInterval = ReadU32(bytes + 8u);
    loaded->speed = ReadFloat(bytes + 0x0Cu);
    loaded->beamLength = ReadFloat(bytes + 0x10u);
    loaded->beamWidth = ReadFloat(bytes + 0x14u);
    loaded->screwRadius = ReadFloat(bytes + 0x18u);
    loaded->screwDist = ReadFloat(bytes + 0x1Cu);
    for (std::size_t index = 0u; index < 20u; ++index)
        loaded->colors[index / 4u][index % 4u] = ReadFloat(bytes + 0x20u + index * 4u);

    m_stream.AddPointerLookup(&loaded->name, fill.BlockBuffer(0u));
    m_stream.AddPointerLookup(&loaded->material, fill.BlockBuffer(4u));
    if (!loaded->name)
        throw InvalidAssetLengthException(ASSET_TYPE_TRACER, "TracerDef name pointer", 0);

    BlockScope virtualBlock(m_stream, XFILE_BLOCK_VIRTUAL);
    varXString = &loaded->name;
    LoadXString(false);

    std::vector<XAssetInfoGeneric*> dependencies;
    if (loaded->material)
    {
        Loader_Material materialLoader(m_zone, m_stream, m_context);
        auto* materialInfo = materialLoader.Load(&loaded->material);
        if (!loaded->material || !materialInfo)
            throw InvalidAssetLengthException(ASSET_TYPE_TRACER, "unregistered Material dependency", -1);
        dependencies.push_back(materialInfo);
    }
    virtualBlock.Close();

    auto* copy = m_memory.Alloc<TracerDef>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info = static_cast<XAssetInfo<TracerDef>*>(LinkAsset(copy->name, copy, std::move(dependencies), {}, {}));
    *asset = m_asset_info->Asset();
}
