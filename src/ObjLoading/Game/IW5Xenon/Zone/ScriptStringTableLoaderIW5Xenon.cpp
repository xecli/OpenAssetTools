#include "ScriptStringTableLoaderIW5Xenon.h"

#include "Game/IW5Xenon/Zone/ScriptStringTableIW5Xenon.h"
#include "Utils/Logging/Log.h"
#include "Zone/ZoneRegistry.h"

#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace script_string_table
{
    bool LoadIW5Xenon(Zone& zone, ISearchPath& searchPath)
    {
        const auto file = searchPath.Open(GetScriptStringTableFileName(zone.m_name));
        if (!file.IsOpen())
        {
            // The game's linker starts a zone's table empty, without the null string other games put first; a null
            // string an asset uses is added like any other. A zone linked again from its own fastfile (loaded with -l)
            // keeps that fastfile's table.
            zone.m_script_strings.InitializeForExistingZone(nullptr, 0u);
            for (const auto* loadedZone : ZoneRegistry::GetRegistryForGame(zone.m_game_id)->Zones())
            {
                if (loadedZone == &zone || loadedZone->m_name != zone.m_name)
                    continue;

                const auto count = HasNoStoredScriptStrings(loadedZone->m_script_strings) ? 0uz : loadedZone->m_script_strings.Count();
                std::vector<const char*> table;
                table.reserve(count);
                for (auto i = 0uz; i < count; i++)
                    table.emplace_back(loadedZone->m_script_strings.CValue(i));
                zone.m_script_strings.InitializeForExistingZone(table.data(), table.size());
                break;
            }
            return true;
        }

        std::vector<std::optional<std::string>> values;
        try
        {
            const auto jRoot = nlohmann::json::parse(*file.m_stream);
            if (jRoot.value("_type", "") != SCRIPT_STRING_TABLE_TYPE || jRoot.value("_version", 0) != SCRIPT_STRING_TABLE_VERSION)
            {
                con::error("Zone \"{}\": the script string table file is not a script string table of version {}", zone.m_name, SCRIPT_STRING_TABLE_VERSION);
                return false;
            }

            const auto& jStrings = jRoot.at("strings");
            if (!jStrings.is_array())
            {
                con::error("Zone \"{}\": the script strings of the table file are not an array", zone.m_name);
                return false;
            }

            auto nullEntries = 0u;
            for (const auto& jString : jStrings)
            {
                if (jString.is_null())
                {
                    values.emplace_back(std::nullopt);
                    nullEntries++;
                }
                else
                    values.emplace_back(jString.get<std::string>());
            }

            if (nullEntries > 1u)
            {
                con::error("Zone \"{}\": the script string table holds {} null entries; a table holds at most one", zone.m_name, nullEntries);
                return false;
            }
        }
        catch (const nlohmann::json::exception& e)
        {
            con::error("Zone \"{}\": the script string table file is not valid: {}", zone.m_name, e.what());
            return false;
        }

        std::vector<const char*> table;
        table.reserve(values.size());
        for (const auto& value : values)
            table.emplace_back(value ? value->c_str() : nullptr);

        zone.m_script_strings.InitializeForExistingZone(table.data(), table.size());
        return true;
    }
} // namespace script_string_table
