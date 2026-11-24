#pragma once

#include <cstddef>
#include <string>

namespace snd_driver_globals
{
    // The sound driver globals of the IW5 Xbox 360 build hold a fixed table of reverb settings (XaReverbSettings, one per
    // reverb preset); the file holds the table as the fastfile stores it (big-endian).
    constexpr std::size_t REVERB_SETTINGS_SIZE_IW5XENON = 0x548u;

    std::string GetFileNameForAssetIW5Xenon(const std::string& assetName);
} // namespace snd_driver_globals
