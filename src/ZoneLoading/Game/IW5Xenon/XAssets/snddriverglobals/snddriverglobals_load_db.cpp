#include "snddriverglobals_load_db.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <cassert>
#include <cstring>

using namespace IW5Xenon;

namespace
{
    constexpr size_t SNDDRIVERGLOBALS_WIRE_SIZE = 8u;
} // namespace

Loader_SndDriverGlobals::Loader_SndDriverGlobals(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_SNDDRIVER_GLOBALS, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<SndDriverGlobals>* Loader_SndDriverGlobals::Load(SndDriverGlobals** asset)
{
    assert(asset);
    m_asset_info = nullptr;
    m_stream.PushBlock(XFILE_BLOCK_TEMP);
    if (*asset)
    {
        const auto type = GetZonePointerType(*asset);
        if (type == ZonePointerType::FOLLOWING || type == ZonePointerType::INSERT)
        {
            const auto inserted = type == ZonePointerType::INSERT ? m_stream.InsertPointerAliasLookup() : std::uintptr_t{0u};
            LoadInline(asset);
            if (type == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(inserted, *asset);
        }
        else
        {
            *asset = m_stream.ConvertOffsetToAliasLookup(*asset);
            m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_SNDDRIVER_GLOBALS, *asset);
        }
    }
    m_stream.PopBlock();
    return m_asset_info;
}

void Loader_SndDriverGlobals::LoadInline(SndDriverGlobals** asset)
{
    auto* loaded = m_stream.AllocOutOfBlock<SndDriverGlobals>(4u);
    const auto root = m_stream.LoadWithFill(SNDDRIVERGLOBALS_WIRE_SIZE);
    root.FillPtr(loaded->reverbSettings, 0u);
    root.FillPtr(loaded->name, 4u);
    EndianSwap(loaded->reverbSettings);
    EndianSwap(loaded->name);
    m_stream.AddPointerLookup(&loaded->reverbSettings, root.BlockBuffer(0u));
    m_stream.AddPointerLookup(&loaded->name, root.BlockBuffer(4u));

    if (!loaded->name)
        throw InvalidAssetLengthException(ASSET_TYPE_SNDDRIVER_GLOBALS, "SndDriverGlobals name pointer", 0);

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);

    if (loaded->reverbSettings)
    {
        if (GetZonePointerType(loaded->reverbSettings) != ZonePointerType::FOLLOWING)
            throw InvalidAssetLengthException(ASSET_TYPE_SNDDRIVER_GLOBALS,
                                              "SndDriverGlobals reverb settings pointer class",
                                              static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(loaded->reverbSettings)));

        auto* stored = m_stream.Alloc<XaReverbSettings>(4u);
        m_stream.Load<XaReverbSettings>(stored, SND_DRIVER_GLOBALS_REVERB_SETTINGS_COUNT);
        // Decode a copy so the block keeps the bytes as the fastfile stores them.
        loaded->reverbSettings = m_memory.Alloc<XaReverbSettings>(SND_DRIVER_GLOBALS_REVERB_SETTINGS_COUNT);
        std::memcpy(loaded->reverbSettings, stored, sizeof(XaReverbSettings) * SND_DRIVER_GLOBALS_REVERB_SETTINGS_COUNT);
        for (auto i = 0u; i < SND_DRIVER_GLOBALS_REVERB_SETTINGS_COUNT; ++i)
            EndianSwapXaReverbSettings(loaded->reverbSettings[i]);
    }

    varXString = &loaded->name;
    LoadXString(false);
    m_stream.PopBlock();

    auto* copy = m_memory.Alloc<SndDriverGlobals>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info = static_cast<XAssetInfo<SndDriverGlobals>*>(LinkAsset(copy->name, copy, {}, {}, {}));
    *asset = m_asset_info->Asset();
}
