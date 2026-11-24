#pragma once

#include "JsonFxIW5Xenon.h"

#include <cstddef>
#include <string>

namespace IW5Xenon
{
    // An impact effect table (FxImpactTable) is written to impactfx/<name>.json. Its "table" member names, for each
    // impact type (a weapon's impactType: "none", "bullet_small", ..., "projectile_dud"; the rows after those, which the
    // game's table also has, by their row number "11" to "14"), the effect played on each surface type ("nonflesh", by
    // surface name: "default", "bark", ..., "slush") and on each flesh type ("flesh": "body_nonfatal", "body_fatal",
    // "head_nonfatal", "head_fatal"). A surface without an effect is left out. Without a "table" member the table is
    // null. The file is named like an effect's (GetFxFilePathForAssetName).
    inline constexpr auto IMPACT_FX_FOLDER = "impactfx/";
    inline constexpr size_t IMPACT_FX_TABLE_ROWS = 15u;

    inline constexpr const char* IMPACT_FX_SURFACE_NAMES[]{
        "default", "bark",    "brick",   "carpet", "cloth",   "concrete", "dirt",          "flesh",       "foliage", "glass", "grass",
        "gravel",  "ice",     "metal",   "mud",    "paper",   "plaster",  "rock",          "sand",        "snow",    "water", "wood",
        "asphalt", "ceramic", "plastic", "rubber", "cushion", "fruit",    "painted_metal", "riot_shield", "slush",
    };

    inline constexpr const char* IMPACT_FX_FLESH_NAMES[]{
        "body_nonfatal",
        "body_fatal",
        "head_nonfatal",
        "head_fatal",
    };

    inline std::string GetImpactFxJsonFileName(const std::string& assetName)
    {
        return std::string(IMPACT_FX_FOLDER) + GetFxFilePathForAssetName(assetName) + ".json";
    }
} // namespace IW5Xenon
