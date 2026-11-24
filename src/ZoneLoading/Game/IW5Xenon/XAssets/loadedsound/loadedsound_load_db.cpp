#include "loadedsound_load_db.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <utility>

using namespace IW5Xenon;

Loader_LoadedSound::Loader_LoadedSound(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_LOADED_SOUND, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<LoadedSound>* Loader_LoadedSound::Load(LoadedSound** asset)
{
    assert(asset);
    m_asset_info = nullptr;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto type = GetZonePointerType(*asset);
        if (type == ZonePointerType::FOLLOWING || type == ZonePointerType::INSERT)
        {
            const auto inserted = type == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : uintptr_t{0u};
            LoadInline(asset);
            if (type == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_LOADED_SOUND, *asset);
        }
    }
    m_stream.PopBlock();
    return m_asset_info;
}

void Loader_LoadedSound::LoadInline(LoadedSound** asset)
{
    auto* loaded = m_stream.AllocOutOfBlock<LoadedSound>(4u);
    const auto fill = m_stream.LoadWithFill(sizeof(LoadedSoundWire));
    fill.FillPtr(loaded->name, 0u);
    EndianSwap(loaded->name);
    m_stream.AddPointerLookup(&loaded->name, fill.BlockBuffer(0u));
    fill.FillPtr(loaded->payload, 4u);
    EndianSwap(loaded->payload);
    fill.Fill(loaded->payloadSize, 8u);
    EndianSwap(loaded->payloadSize);
    fill.FillArray(loaded->opaque0C, 0x0Cu);
    fill.FillPtr(loaded->marker, 0x58u);
    EndianSwap(loaded->marker);
    fill.FillArray(loaded->opaque5C, 0x5Cu);
    fill.Fill(loaded->wordCount98, 0x98u);
    EndianSwap(loaded->wordCount98);
    fill.FillPtr(loaded->words9C, 0x9Cu);
    EndianSwap(loaded->words9C);
    m_stream.AddPointerLookup(&loaded->payload, fill.BlockBuffer(4u));
    m_stream.AddPointerLookup(&loaded->marker, fill.BlockBuffer(0x58u));
    m_stream.AddPointerLookup(&loaded->words9C, fill.BlockBuffer(0x9Cu));
    if (!loaded->name)
        throw InvalidAssetLengthException(ASSET_TYPE_LOADED_SOUND, "LoadedSound name pointer", 0);

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &loaded->name;
    LoadXString(false);
    // These fields use any nonnull selector, not the asset-alias convention.
    // All embedded root reads are atStart=0: only these payloads consume bytes.
    if (loaded->payload)
    {
        m_stream.PushBlock(XFILE_BLOCK_LARGE);
        loaded->payload = m_stream.Alloc<std::uint8_t>(2048u);
        m_stream.Load(loaded->payload, static_cast<size_t>(loaded->payloadSize));
        m_stream.PopBlock();
    }
    if (loaded->marker)
    {
        loaded->marker = m_stream.Alloc<std::uint8_t>(1u);
        m_stream.Load(loaded->marker, 1u);
    }
    if (loaded->words9C)
    {
        if (!std::in_range<size_t>(static_cast<std::uint64_t>(loaded->wordCount98) * 4u))
            throw InvalidAssetLengthException(ASSET_TYPE_LOADED_SOUND, "LoadedSound word byte length", -1);
        loaded->words9C = m_stream.Alloc<std::uint32_t>(4u);
        m_stream.Load(loaded->words9C, static_cast<size_t>(loaded->wordCount98));
        for (size_t i = 0u; i < loaded->wordCount98; ++i)
            EndianSwap(loaded->words9C[i]);
    }

    m_stream.PopBlock();

    auto* copy = m_memory.Alloc<LoadedSound>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info = static_cast<XAssetInfo<LoadedSound>*>(LinkAsset(copy->name, copy, {}, {}, {}));
    *asset = m_asset_info->Asset();
}
