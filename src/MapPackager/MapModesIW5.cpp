#include "MapModesIW5.h"

#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <map>
#include <string>
#include <utility>

namespace
{
    // Entity keys are either names ("classname") or, in the entity text of the stock Xbox 360 maps, the game's script
    // string number for the name. classname is 708 and targetname 713 in every stock map; they are the indices of the
    // game's built-in script strings and do not change between maps.
    bool IsClassnameKey(const std::string& key)
    {
        return key == "classname" || key == "708";
    }

    bool IsTargetnameKey(const std::string& key)
    {
        return key == "targetname" || key == "713";
    }

    struct EntityNames
    {
        std::map<std::string, unsigned> classnames;
        std::map<std::string, unsigned> targetnames;

        [[nodiscard]] unsigned Classes(const char* name) const
        {
            const auto found = classnames.find(name);
            return found != classnames.end() ? found->second : 0u;
        }

        [[nodiscard]] unsigned Targets(const char* name) const
        {
            const auto found = targetnames.find(name);
            return found != targetnames.end() ? found->second : 0u;
        }
    };

    // Reads a token: a quoted string, or a run of characters up to white space or a brace.
    bool NextToken(const std::string& text, size_t& pos, std::string& token, bool& brace)
    {
        while (pos < text.size() && std::isspace(static_cast<unsigned char>(text[pos])))
            pos++;
        if (pos >= text.size())
            return false;
        brace = text[pos] == '{' || text[pos] == '}';
        if (brace)
        {
            token.assign(1u, text[pos++]);
            return true;
        }
        if (text[pos] == '"')
        {
            const auto end = text.find('"', pos + 1u);
            const auto stop = end == std::string::npos ? text.size() : end;
            token = text.substr(pos + 1u, stop - pos - 1u);
            pos = end == std::string::npos ? text.size() : end + 1u;
            return true;
        }
        const auto start = pos;
        while (pos < text.size() && !std::isspace(static_cast<unsigned char>(text[pos])) && text[pos] != '{' && text[pos] != '}')
            pos++;
        token = text.substr(start, pos - start);
        return true;
    }

    // Counts the classname and targetname values of the entities: { key value ... } blocks.
    EntityNames ReadEntityNames(const std::string& text)
    {
        EntityNames names;
        size_t pos = 0;
        std::string key, value;
        bool brace = false;
        while (NextToken(text, pos, key, brace))
        {
            if (brace)
                continue;
            if (!NextToken(text, pos, value, brace) || brace)
                continue;
            if (IsClassnameKey(key))
                names.classnames[value]++;
            else if (IsTargetnameKey(key))
                names.targetnames[value]++;
        }
        return names;
    }

    using Rule = bool (*)(const EntityNames& names);

    bool Has(const EntityNames& names, std::initializer_list<const char*> classnames, std::initializer_list<const char*> targetnames = {})
    {
        return std::ranges::all_of(classnames,
                                   [&names](const char* name)
                                   {
                                       return names.Classes(name) > 0u;
                                   })
               && std::ranges::all_of(targetnames,
                                      [&names](const char* name)
                                      {
                                          return names.Targets(name) > 0u;
                                      });
    }

    // The rules are the TU24 game mode scripts (maps/mp/gametypes/<mode>.gsc). Spawn points are looked up by classname:
    // a classname given to placeSpawnPoints, or to addSpawnPoints without its optional flag, ends the level when the map
    // has none (_spawnlogic.gsc, AbortLevel). Objective entities are looked up by targetname; without them the script
    // stops setting up the mode or aborts the level.
    bool TeamStarts(const EntityNames& names, const char* mode)
    {
        const auto prefix = std::string("mp_") + mode + "_spawn_";
        return names.Classes((prefix + "allies_start").c_str()) > 0u && names.Classes((prefix + "axis_start").c_str()) > 0u;
    }

    bool FreeForAll(const EntityNames& names)
    {
        // dm.gsc, gun.gsc, oic.gsc: addSpawnPoints("allies"/"axis", "mp_dm_spawn").
        return Has(names, {"mp_dm_spawn"});
    }

    bool TeamSpawnsOnly(const EntityNames& names)
    {
        // infect.gsc, jugg.gsc: addSpawnPoints("allies"/"axis", "mp_tdm_spawn").
        return Has(names, {"mp_tdm_spawn"});
    }

    bool TeamDeathmatch(const EntityNames& names)
    {
        // war.gsc, conf.gsc, tdef.gsc, tjugg.gsc: placeSpawnPoints of both tdm start classnames, then addSpawnPoints of
        // mp_tdm_spawn. tdef's minefield and radiation triggers are optional.
        return TeamStarts(names, "tdm") && Has(names, {"mp_tdm_spawn"});
    }

    bool SearchAndDestroy(const EntityNames& names)
    {
        // sd.gsc: placeSpawnPoints of the attacker and defender classnames; the bomb is the sd_bomb_pickup_trig trigger
        // and the targets are the bombzone triggers.
        return Has(names, {"mp_sd_spawn_attacker", "mp_sd_spawn_defender"}, {"sd_bomb_pickup_trig", "bombzone"});
    }

    bool Domination(const EntityNames& names)
    {
        // dom.gsc: tdm-like starts and mp_dom_spawn; the level is aborted with fewer than two flags (flag_primary and
        // flag_secondary together).
        return TeamStarts(names, "dom") && Has(names, {"mp_dom_spawn"}) && names.Targets("flag_primary") + names.Targets("flag_secondary") >= 2u;
    }

    bool Headquarters(const EntityNames& names)
    {
        // koth.gsc: addSpawnPoints of mp_tdm_spawn; the map check aborts the level with fewer than two hq_hardpoint
        // radios or a radio outside every radiotrigger.
        return Has(names, {"mp_tdm_spawn"}, {"radiotrigger"}) && names.Targets("hq_hardpoint") >= 2u;
    }

    bool Sabotage(const EntityNames& names)
    {
        // sab.gsc: placeSpawnPoints of the sab starts, addSpawnPoints of mp_sab_spawn_allies/axis (the _planted sets are
        // optional); the bomb is sab_bomb_pickup_trig and the targets sab_bomb_axis and sab_bomb_allies.
        return TeamStarts(names, "sab")
               && Has(names, {"mp_sab_spawn_allies", "mp_sab_spawn_axis"}, {"sab_bomb_pickup_trig", "sab_bomb_axis", "sab_bomb_allies"});
    }

    bool CaptureTheFlag(const EntityNames& names)
    {
        // ctf.gsc: placeSpawnPoints of the ctf starts, addSpawnPoints of mp_ctf_spawn_allies/axis; each team's flag is
        // the ctf_zone_<team> trigger with the ctf_flag_<team> model.
        return TeamStarts(names, "ctf")
               && Has(names, {"mp_ctf_spawn_allies", "mp_ctf_spawn_axis"}, {"ctf_zone_allies", "ctf_zone_axis", "ctf_flag_allies", "ctf_flag_axis"});
    }

    bool Demolition(const EntityNames& names)
    {
        // dd.gsc: addSpawnPoints of mp_dd_spawn_defender/attacker (the _a and _b sets are optional), placeSpawnPoints of
        // the two dd starts; the targets are the dd_bombzone triggers.
        return Has(names, {"mp_dd_spawn_defender", "mp_dd_spawn_attacker", "mp_dd_spawn_defender_start", "mp_dd_spawn_attacker_start"}, {"dd_bombzone"});
    }

    bool DropZone(const EntityNames& names)
    {
        // grnd.gsc: placeSpawnPoints of the sab starts, addSpawnPoints of mp_tdm_spawn, the map centre is the sab_bomb
        // entity, and the drop zones are the grnd_dropZone entities. Without them the script falls back to drop zones
        // written into it for stock maps only.
        return TeamStarts(names, "sab") && Has(names, {"mp_tdm_spawn"}, {"sab_bomb", "grnd_dropZone"});
    }

    // The game modes with a mode script in TU24, in the order the menu lists them.
    const std::pair<const char*, Rule> MODES[]{
        {"dm",     FreeForAll      },
        {"war",    TeamDeathmatch  },
        {"sd",     SearchAndDestroy},
        {"dom",    Domination      },
        {"koth",   Headquarters    },
        {"sab",    Sabotage        },
        {"ctf",    CaptureTheFlag  },
        {"dd",     Demolition      },
        {"conf",   TeamDeathmatch  },
        {"grnd",   DropZone        },
        {"tdef",   TeamDeathmatch  },
        {"infect", TeamSpawnsOnly  },
        {"gun",    FreeForAll      },
        {"oic",    FreeForAll      },
        {"jugg",   TeamSpawnsOnly  },
        {"tjugg",  TeamDeathmatch  },
    };
} // namespace

namespace map_packager
{
    std::vector<std::string> SupportedModesIW5(const std::string& entityText)
    {
        const auto names = ReadEntityNames(entityText);
        std::vector<std::string> modes;
        for (const auto& [mode, rule] : MODES)
        {
            if (rule(names))
                modes.emplace_back(mode);
        }
        return modes;
    }

    const std::vector<std::string>& KnownModesIW5()
    {
        static const auto modes = []
        {
            std::vector<std::string> result;
            for (const auto& mode : MODES)
                result.emplace_back(mode.first);
            return result;
        }();
        return modes;
    }
} // namespace map_packager
