#include "SndDriverGlobalsDumperIW5Xenon.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/Sound/SndDriverGlobalsCommonIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;

namespace snd_driver_globals
{
    void DumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<AssetSndDriverGlobals::Type>& asset)
    {
        const auto* globals = asset.Asset();
        if (!globals->reverbSettings)
            return;

        const auto assetFile = context.OpenAssetFile(GetFileNameForAssetIW5Xenon(asset.m_name));
        if (!assetFile)
            return;

        // The table is written big-endian, as the fastfile stores it.
        XaReverbSettings stored[SND_DRIVER_GLOBALS_REVERB_SETTINGS_COUNT];
        static_assert(sizeof(stored) == REVERB_SETTINGS_SIZE_IW5XENON);
        std::memcpy(stored, globals->reverbSettings, sizeof(stored));
        for (auto& settings : stored)
            EndianSwapXaReverbSettings(settings);
        assetFile->write(reinterpret_cast<const char*>(stored), static_cast<std::streamsize>(sizeof(stored)));
    }
} // namespace snd_driver_globals
