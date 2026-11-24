#pragma once

#include "JsonImpactFxIW5Xenon.h"

#include <cstddef>
#include <string>

namespace IW5Xenon
{
    // A surface effect table (SurfaceFxTable) is written to surfacefx/<name>.json. Its "table" member is an array of the
    // table's six entries, each naming the effect for each surface type by surface name ("default", "bark", ..., "slush",
    // as an impact effect table names them); a surface without an effect is left out. Without a "table" member the table
    // is null. The file is named like an effect's (GetFxFilePathForAssetName); the unnamed table is surfacefx/.json.
    inline constexpr auto SURFACE_FX_FOLDER = "surfacefx/";
    inline constexpr size_t SURFACE_FX_TABLE_ENTRIES = 6u;

    inline std::string GetSurfaceFxJsonFileName(const std::string& assetName)
    {
        return std::string(SURFACE_FX_FOLDER) + GetFxFilePathForAssetName(assetName) + ".json";
    }
} // namespace IW5Xenon
