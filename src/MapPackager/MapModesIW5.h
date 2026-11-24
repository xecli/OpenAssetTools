#pragma once

#include <string>
#include <vector>

namespace map_packager
{
    // The IW5 multiplayer game modes a map's entities support. A mode is supported when the map has the entities its
    // TU24 game mode script cannot start without: the spawn points it looks up by classname and the objective entities
    // it looks up by targetname.
    std::vector<std::string> SupportedModesIW5(const std::string& entityText);

    // Every game mode with a mode script, in the order the menu lists them.
    const std::vector<std::string>& KnownModesIW5();
} // namespace map_packager
