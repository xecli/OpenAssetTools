#pragma once

#include "Asset/IAssetPostProcessor.h"
#include "Zone/Zone.h"

#include <memory>

namespace zone_check
{
    // Warns when a map zone (mp_<name>, mp_<name>_load ...) ships an asset every install already shares, which the
    // game would take in place of its own while the map is loaded.
    std::unique_ptr<IAssetPostProcessor> CreateSharedAssetCheckIW5Xenon(Zone& zone);
} // namespace zone_check
