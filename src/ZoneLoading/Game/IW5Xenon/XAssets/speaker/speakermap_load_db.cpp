#include "speakermap_load_db.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <cassert>

using namespace IW5Xenon;

Loader_SpeakerMap::Loader_SpeakerMap(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : ContentLoaderBase(zone, stream),
      m_context(context)
{
}

void Loader_SpeakerMap::Load(SpeakerMap** value)
{
    assert(value);
    if (!*value)
        return;
    auto* pools = &m_context;
    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    if (GetZonePointerType(*value) != ZonePointerType::FOLLOWING)
    {
        auto* resolved = static_cast<SpeakerMap*>(m_stream.ConvertOffsetToPointerLookup(*value).Expect());
        if (!pools->m_speaker_maps.contains(resolved))
            throw InvalidAssetLengthException(ASSET_TYPE_SOUND, "SpeakerMap alias type", -1);
        *value = resolved;
        m_stream.PopBlock();
        return;
    }

    auto* loaded = m_stream.AllocOutOfBlock<SpeakerMap>(4u);
    const auto fill = m_stream.LoadWithFill(sizeof(SpeakerMapWire));
    fill.FillArray(loaded->opaque00, 0u);
    fill.FillPtr(loaded->name, 4u);
    EndianSwap(loaded->name);
    m_stream.AddPointerLookup(loaded, fill.BlockBuffer(0u));
    m_stream.AddPointerLookup(&loaded->name, fill.BlockBuffer(4u));
    for (size_t i = 0u; i < 4u; ++i)
    {
        auto& channel = loaded->channels[i];
        const auto at = 8u + i * 8u;
        fill.Fill(channel.count, at);
        fill.FillArray(channel.opaque01, at + 1u);
        fill.FillPtr(channel.entries, at + 4u);
        EndianSwap(channel.entries);
        m_stream.AddPointerLookup(&channel, fill.BlockBuffer(at));
        m_stream.AddPointerLookup(&channel.entries, fill.BlockBuffer(at + 4u));
    }
    varXString = &loaded->name;
    LoadXString(false);
    for (auto& channel : loaded->channels)
    {
        if (!channel.entries)
            continue;
        channel.entries = m_stream.Alloc<std::uint8_t>(4u);
        m_stream.Load(channel.entries, size_t(channel.count) * 8u);
    }
    pools->m_speaker_maps.insert(loaded);
    *value = loaded;
    m_stream.PopBlock();
}
