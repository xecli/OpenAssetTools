#pragma once

#include "Game/GameLanguage.h"
#include "Game/IGame.h"
#include "Pool/AssetPool.h"
#include "Zone/ZoneTypes.h"
#include "ZoneMemory.h"
#include "ZoneScriptStrings.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Zone
{
public:
    Zone(std::string name, zone_priority_t priority, GameId gameId, GamePlatform platform);
    ~Zone();
    Zone(const Zone& other) = delete;
    Zone(Zone&& other) noexcept = delete;
    Zone& operator=(const Zone& other) = delete;
    Zone& operator=(Zone&& other) noexcept = delete;

    void Register();

    [[nodiscard]] ZoneMemory& Memory() const;

    std::string m_name;
    zone_priority_t m_priority;
    GameLanguage m_language;
    GameId m_game_id;
    GamePlatform m_platform;
    ZoneScriptStrings m_script_strings;
    ZoneAssetPools m_pools;

    // When the zone was built (a Windows FILETIME), for fastfile formats that record it. A writer of such a format takes
    // this time when it is set and the current time otherwise.
    std::optional<std::uint64_t> m_build_time;

    // The assets of the zone's asset list in list order, when it is known. Assets of the pools that are not listed are
    // written within the assets that use them. Empty: every asset of the pools is listed.
    std::vector<XAssetInfoGeneric*> m_listed_assets;

private:
    std::unique_ptr<ZoneMemory> m_memory;

    bool m_registered;
};
