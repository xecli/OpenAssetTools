#pragma once

#include "Zone/ZoneScriptStrings.h"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace IW5Xenon
{
    // Adds the script strings an asset read from files uses to the zone's table sorted by value (no string first), as
    // the script strings of an asset taken from a loaded zone are added, so the table does not depend on where an asset
    // was read from. Returns the index of every given string, in the given order.
    inline std::vector<scr_string_t> AddScriptStringsSortedByValue(ZoneScriptStrings& scriptStrings, const std::vector<std::optional<std::string>>& values)
    {
        auto sorted = values;
        std::ranges::sort(sorted);
        sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
        for (const auto& value : sorted)
            scriptStrings.AddOrGetScriptString(value ? value->c_str() : nullptr);

        std::vector<scr_string_t> indices;
        indices.reserve(values.size());
        for (const auto& value : values)
            indices.emplace_back(scriptStrings.AddOrGetScriptString(value ? value->c_str() : nullptr));
        return indices;
    }
} // namespace IW5Xenon
