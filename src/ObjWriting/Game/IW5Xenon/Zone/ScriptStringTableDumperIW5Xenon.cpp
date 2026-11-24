#include "ScriptStringTableDumperIW5Xenon.h"

#include "Game/IW5Xenon/Zone/ScriptStringTableIW5Xenon.h"
#include "Utils/Logging/Log.h"

#include <iomanip>
#include <nlohmann/json.hpp>

using namespace IW5Xenon;

namespace script_string_table
{
    size_t DumperIW5Xenon::GetProgressTotalCount(AssetDumpingContext& /* context */) const
    {
        return 1uz;
    }

    void DumperIW5Xenon::Dump(AssetDumpingContext& context)
    {
        // A zone without script strings has an empty table, which is written as well: a zone that is linked starts with
        // a null entry otherwise.
        const auto& scriptStrings = context.m_zone.m_script_strings;
        const auto count = HasNoStoredScriptStrings(scriptStrings) ? 0uz : scriptStrings.Count();
        auto jStrings = nlohmann::json::array();
        for (auto i = 0uz; i < count; i++)
        {
            const auto* value = scriptStrings.CValue(i);
            if (value)
                jStrings.emplace_back(value);
            else
                jStrings.emplace_back(nullptr);
        }

        const auto file = context.OpenAssetFile(GetScriptStringTableFileName(context.m_zone.m_name));
        if (!file)
        {
            con::error("Could not create the script string table file of zone \"{}\"", context.m_zone.m_name);
            return;
        }

        nlohmann::json jRoot;
        jRoot["_type"] = SCRIPT_STRING_TABLE_TYPE;
        jRoot["_version"] = SCRIPT_STRING_TABLE_VERSION;
        jRoot["_game"] = "iw5xenon";
        jRoot["strings"] = std::move(jStrings);
        *file << std::setw(4) << jRoot << "\n";

        context.IncrementProgress();
    }
} // namespace script_string_table
