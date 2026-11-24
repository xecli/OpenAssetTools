#include "localizeentry_load_db.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <cassert>
#include <cstring>

using namespace IW5Xenon;

Loader_LocalizeEntry::Loader_LocalizeEntry(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_LOCALIZE_ENTRY, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<IW5::LocalizeEntry>* Loader_LocalizeEntry::Load(IW5::LocalizeEntry** asset)
{
    assert(asset);
    m_asset_info = nullptr;
    LoadPointer(asset);

    if (!m_asset_info && *asset)
        m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_LOCALIZE_ENTRY, *asset);

    return m_asset_info;
}

void Loader_LocalizeEntry::LoadStructure(IW5::LocalizeEntry& asset)
{
#ifdef ARCH_x86
    m_stream.Load(&asset);
#else
    const auto fill = m_stream.LoadWithFill(8u);
    fill.FillPtr(asset.value, 0u);
    fill.FillPtr(asset.name, 4u);
#endif
    EndianSwapLocalizeEntry(asset);
    if (!asset.name)
        throw InvalidAssetLengthException(ASSET_TYPE_LOCALIZE_ENTRY, "name pointer", 0);
}

void Loader_LocalizeEntry::LoadBody(IW5::LocalizeEntry& asset)
{
    // TU24's base loader reads both root strings while block 3 is active.
    // Offset 0 is value and offset 4 is the pool key, matching the native
    // LocalizeEntry layout and the machine's two field call sites.
    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &asset.value;
    LoadXString(false);
    varXString = &asset.name;
    LoadXString(false);
    m_stream.PopBlock();
}

void Loader_LocalizeEntry::LoadPointer(IW5::LocalizeEntry** asset)
{
    m_stream.PushBlock(XFILE_BLOCK_TEMP);

    if (*asset)
    {
        const auto pointerType = GetZonePointerType(*asset);
        if (pointerType == ZonePointerType::FOLLOWING || pointerType == ZonePointerType::INSERT)
        {
#ifdef ARCH_x86
            *asset = m_stream.Alloc<IW5::LocalizeEntry>(4u);
#else
            *asset = m_stream.AllocOutOfBlock<IW5::LocalizeEntry>(4u);
#endif

            IW5::LocalizeEntry** inserted = nullptr;
#ifndef ARCH_x86
            uintptr_t insertedLookup = 0u;
#endif
            if (pointerType == ZonePointerType::INSERT)
#ifdef ARCH_x86
                inserted = m_stream.InsertPointerNative<IW5::LocalizeEntry>();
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

XAssetInfo<IW5::LocalizeEntry>* Loader_LocalizeEntry::Link(IW5::LocalizeEntry** asset)
{
    auto* copy = m_zone.Memory().Alloc<IW5::LocalizeEntry>();
    std::memcpy(copy, *asset, sizeof(*copy));

    m_asset_info = reinterpret_cast<XAssetInfo<IW5::LocalizeEntry>*>(LinkAsset(copy->name, copy, {}, {}, {}));
    *asset = m_asset_info->Asset();
    return m_asset_info;
}
