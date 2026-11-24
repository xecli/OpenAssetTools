#include "SndDriverGlobalsCommonIW5Xenon.h"

#include <format>

namespace snd_driver_globals
{
    std::string GetFileNameForAssetIW5Xenon(const std::string& assetName)
    {
        return std::format("snddriverglobals/{}.bin", assetName);
    }
} // namespace snd_driver_globals
