#include "soundcurve_load_db.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Loading/Exception/InvalidAssetLengthException.h"

#include <cassert>
#include <cstddef>
#include <cstring>
#include <limits>

using namespace IW5Xenon;

Loader_SoundCurve::Loader_SoundCurve(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_SOUND_CURVE, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<SoundCurve>* Loader_SoundCurve::Load(SoundCurve** asset)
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
            m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_SOUND_CURVE, *asset);
        }
    }
    m_stream.PopBlock();
    return m_asset_info;
}

void Loader_SoundCurve::LoadInline(SoundCurve** asset)
{
    auto* loaded = m_stream.AllocOutOfBlock<SoundCurve>(4u);
    const auto fill = m_stream.LoadWithFill(sizeof(SoundCurveWire));
    fill.FillPtr(loaded->name, 0u);
    EndianSwap(loaded->name);
    m_stream.AddPointerLookup(&loaded->name, fill.BlockBuffer(0u));
    fill.Fill(loaded->knotCount, offsetof(SoundCurveWire, knotCount));
    fill.FillArray(loaded->pad06, offsetof(SoundCurveWire, pad06));
    fill.FillArray(loaded->knots, offsetof(SoundCurveWire, knots));
    EndianSwapSoundCurveValues(*loaded);
    if (!loaded->name)
        throw InvalidAssetLengthException(ASSET_TYPE_SOUND_CURVE, "SoundCurve name pointer", 0);

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);
    varXString = &loaded->name;
    LoadXString(false);
    m_stream.PopBlock();

    auto* copy = m_memory.Alloc<SoundCurve>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info = static_cast<XAssetInfo<SoundCurve>*>(LinkAsset(copy->name, copy, {}, {}, {}));
    *asset = m_asset_info->Asset();
}
