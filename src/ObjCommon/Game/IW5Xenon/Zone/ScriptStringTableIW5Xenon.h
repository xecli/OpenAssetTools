#pragma once

#include "Zone/ZoneScriptStrings.h"

#include <format>
#include <string>

namespace IW5Xenon
{
    // A zone's script string table follows the order in which the game's linker met the strings while it loaded the
    // zone source, which the assets do not record. The dump writes the table to scriptstrings/<zone>.json, a JSON
    // object with "_type" "scriptStrings", "_version" 1, "_game" "iw5xenon" and "strings", the table in order (null for
    // a null entry), so the zone is linked again with the same indices.
    inline constexpr auto SCRIPT_STRING_TABLE_TYPE = "scriptStrings";
    inline constexpr auto SCRIPT_STRING_TABLE_VERSION = 1;

    // A zone without script strings keeps the one null entry every zone starts with; it is not part of a stored table.
    inline bool HasNoStoredScriptStrings(const ZoneScriptStrings& scriptStrings)
    {
        return scriptStrings.Empty() || (scriptStrings.Count() == 1u && scriptStrings.CValue(0) == nullptr);
    }

    inline std::string GetScriptStringTableFileName(const std::string& zoneName)
    {
        return std::format("scriptstrings/{}.json", zoneName);
    }
} // namespace IW5Xenon
