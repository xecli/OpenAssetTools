#include "rawfile_load_db.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <cassert>
#include <cstring>

using namespace IW5Xenon;

Loader_RawFile::Loader_RawFile(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_RAWFILE, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<IW5::RawFile>* Loader_RawFile::Load(IW5::RawFile** asset)
{
    assert(asset);
    m_asset_info = nullptr;
    LoadPointer(asset);

    if (!m_asset_info && *asset)
        m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_RAWFILE, *asset);

    return m_asset_info;
}

void Loader_RawFile::LoadStructure(IW5::RawFile& asset)
{
#ifdef ARCH_x86
    m_stream.Load(&asset);
#else
    const auto fill = m_stream.LoadWithFill(16u);
    fill.FillPtr(asset.name, 0u);
    fill.Fill(asset.compressedLen, 4u);
    fill.Fill(asset.len, 8u);
    fill.FillPtr(asset.buffer, 12u);
#endif

    EndianSwapRawFile(asset);

    if (asset.compressedLen < 0)
        throw InvalidAssetLengthException(ASSET_TYPE_RAWFILE, "compressed length", asset.compressedLen);
    if (asset.len < 0)
        throw InvalidAssetLengthException(ASSET_TYPE_RAWFILE, "uncompressed length", asset.len);
}

void Loader_RawFile::LoadBody(IW5::RawFile& asset)
{
    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);

    varXString = &asset.name;
    LoadXString(false);

    if (asset.buffer)
    {
        asset.buffer = m_stream.Alloc<const char>(1u);
        m_stream.Load(asset.buffer, static_cast<size_t>(asset.compressedLen));
    }

    m_stream.PopBlock();
}

void Loader_RawFile::LoadPointer(IW5::RawFile** asset)
{
    m_stream.PushBlock(XFILE_BLOCK_TEMP);

    if (*asset)
    {
        const auto pointerType = GetZonePointerType(*asset);
        if (pointerType == ZonePointerType::FOLLOWING || pointerType == ZonePointerType::INSERT)
        {
#ifdef ARCH_x86
            *asset = m_stream.Alloc<IW5::RawFile>(4u);
#else
            *asset = m_stream.AllocOutOfBlock<IW5::RawFile>(4u);
#endif

            IW5::RawFile** inserted = nullptr;
#ifndef ARCH_x86
            uintptr_t insertedLookup = 0;
#endif
            if (pointerType == ZonePointerType::INSERT)
#ifdef ARCH_x86
                inserted = m_stream.InsertPointerNative<IW5::RawFile>();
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

XAssetInfo<IW5::RawFile>* Loader_RawFile::Link(IW5::RawFile** asset)
{
    auto* copy = m_zone.Memory().Alloc<IW5::RawFile>();
    std::memcpy(copy, *asset, sizeof(*copy));

    m_asset_info = reinterpret_cast<XAssetInfo<IW5::RawFile>*>(LinkAsset(copy->name, copy, {}, {}, {}));
    *asset = m_asset_info->Asset();
    return m_asset_info;
}
