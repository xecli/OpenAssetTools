#include "physpreset_load_db.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"

#include <array>
#include <cassert>
#include <cstring>

using namespace IW5Xenon;

namespace
{
    std::uint32_t ReadU32(const std::uint8_t* bytes)
    {
        return (static_cast<std::uint32_t>(bytes[0]) << 24u) | (static_cast<std::uint32_t>(bytes[1]) << 16u) | (static_cast<std::uint32_t>(bytes[2]) << 8u)
               | bytes[3];
    }

    float ReadFloat(const std::uint8_t* bytes)
    {
        const auto raw = ReadU32(bytes);
        float value;
        std::memcpy(&value, &raw, sizeof(value));
        return value;
    }

    template<typename T> T* WirePointer(const std::uint8_t* bytes)
    {
        return reinterpret_cast<T*>(static_cast<std::uintptr_t>(ReadU32(bytes)));
    }
} // namespace

Loader_PhysPreset::Loader_PhysPreset(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_PHYSPRESET, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<IW5::PhysPreset>* Loader_PhysPreset::Load(IW5::PhysPreset** asset)
{
    assert(asset);
    m_asset_info = nullptr;
    LoadPointer(asset);
    if (!m_asset_info && *asset)
        m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_PHYSPRESET, *asset);
    return m_asset_info;
}

void Loader_PhysPreset::LoadStructure(IW5::PhysPreset& asset)
{
    // On x86 the asset is allocated in the active TEMP block, so a FillPtr
    // would clear its destination before copying from the same bytes. The
    // direct load is block-aware in this case. On x64 the asset is outside
    // the block and the fill accessor preserves the compact wire layout.
#ifdef ARCH_x86
    m_stream.Load(&asset);
#else
    const auto fill = m_stream.LoadWithFill(PHYSPRESET_WIRE_SIZE);
    fill.FillPtr(asset.name, 0u);
    fill.Fill(asset.type, 4u);
    fill.Fill(asset.mass, 8u);
    fill.Fill(asset.bounce, 12u);
    fill.Fill(asset.friction, 16u);
    fill.Fill(asset.bulletForceScale, 20u);
    fill.Fill(asset.explosiveForceScale, 24u);
    fill.FillPtr(asset.sndAliasPrefix, 28u);
    fill.Fill(asset.piecesSpreadFraction, 32u);
    fill.Fill(asset.piecesUpwardVelocity, 36u);
    fill.Fill(asset.minMomentum, 40u);
    fill.Fill(asset.maxMomentum, 44u);
    fill.Fill(asset.minPitch, 48u);
    fill.Fill(asset.maxPitch, 52u);
    fill.Fill(asset.volumeType, 56u);
    fill.Fill(asset.pitchType, 60u);
    fill.Fill(asset.tempDefaultToCylinder, 64u);
    fill.Fill(asset.perSurfaceSndAlias, 65u);
#endif
    EndianSwapPhysPreset(asset);
}

void Loader_PhysPreset::LoadBody(IW5::PhysPreset& asset)
{
    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset.name;
    LoadXString(false);
    varXString = &asset.sndAliasPrefix;
    LoadXString(false);
    m_stream.PopBlock();
}

void Loader_PhysPreset::LoadPointer(IW5::PhysPreset** asset)
{
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto pointerType = GetZonePointerType(*asset);
        if (pointerType == ZonePointerType::FOLLOWING || pointerType == ZonePointerType::INSERT)
        {
#ifdef ARCH_x86
            *asset = m_stream.Alloc<IW5::PhysPreset>(4u);
#else
            *asset = m_stream.AllocOutOfBlock<IW5::PhysPreset>(4u);
#endif
            IW5::PhysPreset** inserted = nullptr;
#ifndef ARCH_x86
            uintptr_t insertedLookup = 0u;
#endif
            if (pointerType == ZonePointerType::INSERT)
#ifdef ARCH_x86
                inserted = m_stream.InsertPointerNative<IW5::PhysPreset>();
#else
                insertedLookup = m_stream.InsertPointerAliasLookup();
#endif
            LoadStructure(**asset);
            LoadBody(**asset);
            Link(asset);
            if (inserted)
                *inserted = *asset;
#ifndef ARCH_x86
            if (pointerType == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(insertedLookup, *asset);
#endif
        }
        else
        {
#ifdef ARCH_x86
            *asset = m_stream.ConvertOffsetToAliasNative(*asset);
#else
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
#endif
        }
    }
    m_stream.PopBlock();
}

XAssetInfo<IW5::PhysPreset>* Loader_PhysPreset::Link(IW5::PhysPreset** asset)
{
    auto* copy = m_zone.Memory().Alloc<IW5::PhysPreset>();
    std::memcpy(copy, *asset, sizeof(*copy));
    m_asset_info = reinterpret_cast<XAssetInfo<IW5::PhysPreset>*>(LinkAsset(copy->name, copy, {}, {}, {}));
    *asset = m_asset_info->Asset();
    return m_asset_info;
}
