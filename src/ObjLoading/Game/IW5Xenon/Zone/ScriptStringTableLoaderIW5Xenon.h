#pragma once

#include "SearchPath/ISearchPath.h"
#include "Zone/Zone.h"

namespace script_string_table
{
    // Starts the zone's script string table with the table dumped for a zone of its name, or else with the table of a
    // loaded zone of its name, when there is one. Returns false when the dumped file is not a valid table.
    bool LoadIW5Xenon(Zone& zone, ISearchPath& searchPath);
} // namespace script_string_table
