#include "glassworld_load_db_xenon.h"

#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <cassert>
#include <cstring>
#include <limits>

using namespace IW5Xenon;

namespace
{
    std::uint16_t U16(const std::uint8_t* raw)
    {
        return static_cast<std::uint16_t>((static_cast<std::uint16_t>(raw[0]) << 8u) | raw[1]);
    }

    std::uint32_t U32(const std::uint8_t* raw)
    {
        return (static_cast<std::uint32_t>(raw[0]) << 24u) | (static_cast<std::uint32_t>(raw[1]) << 16u) | (static_cast<std::uint32_t>(raw[2]) << 8u) | raw[3];
    }

    template<typename T> T* Pointer(const std::uint32_t value)
    {
        return reinterpret_cast<T*>(std::uintptr_t{value});
    }

    [[noreturn]] void Reject(const char* text)
    {
        throw InvalidAssetLengthException(ASSET_TYPE_GLASSWORLD, text, -1);
    }

    size_t CheckedBytes(const std::uint32_t count, const size_t stride, const char* what)
    {
        if (count > 0x7FFFFFFFu / stride || static_cast<std::uint64_t>(count) * stride > std::numeric_limits<size_t>::max())
            Reject(what);
        return static_cast<size_t>(count) * stride;
    }
} // namespace

Loader_GlassWorld::Loader_GlassWorld(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_GLASSWORLD, zone, stream, context)
{
}

XAssetInfo<GlassWorld>* Loader_GlassWorld::Load(GlassWorld** asset)
{
    assert(asset);
    XAssetInfo<GlassWorld>* info = nullptr;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);

    if (*asset)
    {
        const auto pointerType = GetZonePointerType(*asset);
        if (pointerType == ZonePointerType::FOLLOWING || pointerType == ZonePointerType::INSERT)
        {
            const auto inserted = pointerType == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : std::uintptr_t{0u};
            auto* value = LoadInline();
            auto* copy = m_memory.Alloc<GlassWorld>();
            std::memcpy(copy, value, sizeof(*copy));
            info = static_cast<XAssetInfo<GlassWorld>*>(LinkAsset(copy->name, copy, {}, {}, {}));
            *asset = info->Asset();
            if (pointerType == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_GLASSWORLD, *asset);
        }
    }

    m_stream.PopBlock();
    return info;
}

GlassWorld* Loader_GlassWorld::LoadInline()
{
    auto* value = m_stream.AllocOutOfBlock<GlassWorld>(4u);
    *value = {};
    const auto root = m_stream.LoadWithFill(8u);
    std::memcpy(StoredBytes(value->source), root.BlockBuffer(0u), sizeof(value->source));
    value->name = Pointer<const char>(value->source.name.Get());
    value->g_glassData = Pointer<GlassData>(value->source.g_glassData.Get());
    m_stream.AddPointerLookup(&value->name, root.BlockBuffer(0u));
    m_stream.AddPointerLookup(&value->g_glassData, root.BlockBuffer(4u));

    if (!value->name)
        Reject("GlassWorld name");

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &value->name;
    LoadXString(false);

    if (value->g_glassData)
    {
        m_stream.Alloc(4u);
        const auto dataRoot = m_stream.LoadWithFill(128u);
        value->g_glassData = m_memory.Alloc<GlassData>();
        *value->g_glassData = {};
        std::memcpy(StoredBytes(value->g_glassData->source), dataRoot.BlockBuffer(0u), sizeof(value->g_glassData->source));
        value->g_glassData->glassPieces = Pointer<GlassPiece>(value->g_glassData->source.glassPieces.Get());
        value->g_glassData->pieceCount = value->g_glassData->source.pieceCount.Get();
        value->g_glassData->damageToWeaken = value->g_glassData->source.damageToWeaken.Get();
        value->g_glassData->damageToDestroy = value->g_glassData->source.damageToDestroy.Get();
        value->g_glassData->glassNameCount = value->g_glassData->source.glassNameCount.Get();
        value->g_glassData->glassNames = Pointer<GlassName>(value->g_glassData->source.glassNames.Get());
        m_stream.AddPointerLookup(value->g_glassData, dataRoot.BlockBuffer(0u));
        m_stream.AddPointerLookup(&value->g_glassData->glassPieces, dataRoot.BlockBuffer(0u));
        m_stream.AddPointerLookup(&value->g_glassData->glassNames, dataRoot.BlockBuffer(16u));

        if (value->g_glassData->glassPieces)
        {
            const auto bytes = CheckedBytes(value->g_glassData->pieceCount, 12u, "GlassWorld piece array length");
            m_stream.Alloc(4u);
            const auto piecesRoot = m_stream.LoadWithFill(bytes);
            value->g_glassData->glassPieces = m_memory.Alloc<GlassPiece>(value->g_glassData->pieceCount ? value->g_glassData->pieceCount : 1u);
            // An array without elements takes no stream memory: the address belongs to whatever is loaded next.
            if (value->g_glassData->pieceCount)
                m_stream.AddPointerLookup(value->g_glassData->glassPieces, piecesRoot.BlockBuffer(0u));
            for (size_t i = 0; i < value->g_glassData->pieceCount; ++i)
            {
                auto& piece = value->g_glassData->glassPieces[i];
                std::memcpy(StoredBytes(piece.source), piecesRoot.BlockBuffer(i * 12u), sizeof(piece.source));
                piece.damageTaken = piece.source.damageTaken.Get();
                piece.collapseTime = piece.source.collapseTime.Get();
                piece.lastStateChangeTime = piece.source.lastStateChangeTime.Get();
                piece.impactDir = piece.source.impactDir;
                piece.impactPos[0] = piece.source.impactPos[0];
                piece.impactPos[1] = piece.source.impactPos[1];
                m_stream.AddPointerLookup(&piece, piecesRoot.BlockBuffer(i * 12u));
            }
        }

        if (value->g_glassData->glassNames)
        {
            const auto bytes = CheckedBytes(value->g_glassData->glassNameCount, 12u, "GlassWorld name array length");
            m_stream.Alloc(4u);
            const auto namesRoot = m_stream.LoadWithFill(bytes);
            value->g_glassData->glassNames = m_memory.Alloc<GlassName>(value->g_glassData->glassNameCount ? value->g_glassData->glassNameCount : 1u);
            if (value->g_glassData->glassNameCount)
                m_stream.AddPointerLookup(value->g_glassData->glassNames, namesRoot.BlockBuffer(0u));
            for (size_t i = 0; i < value->g_glassData->glassNameCount; ++i)
            {
                auto& name = value->g_glassData->glassNames[i];
                const auto* source = static_cast<const std::uint8_t*>(namesRoot.BlockBuffer(i * 12u));
                std::memcpy(StoredBytes(name.source), source, sizeof(name.source));
                name.nameStr = Pointer<const char>(name.source.nameStr.Get());
                name.name = name.source.name.Get();
                name.pieceCount = name.source.pieceCount.Get();
                name.pieceIndices = Pointer<std::uint16_t>(name.source.pieceIndices.Get());
                m_stream.AddPointerLookup(&name, source);
                m_stream.AddPointerLookup(&name.nameStr, source);
                m_stream.AddPointerLookup(&name.pieceIndices, source + 8u);
            }
            for (size_t i = 0; i < value->g_glassData->glassNameCount; ++i)
            {
                auto& name = value->g_glassData->glassNames[i];
                varXString = &name.nameStr;
                LoadXString(false);
                if (name.pieceIndices)
                {
                    name.pieceIndices = m_stream.Alloc<std::uint16_t>(2u);
                    auto* rawIndices = reinterpret_cast<std::uint8_t*>(name.pieceIndices);
                    m_stream.Load(name.pieceIndices, name.pieceCount);
                    for (size_t j = 0; j < name.pieceCount; ++j)
                        name.pieceIndices[j] = U16(rawIndices + j * 2u);
                }
            }
        }
    }

    m_stream.PopBlock();
    return value;
}
