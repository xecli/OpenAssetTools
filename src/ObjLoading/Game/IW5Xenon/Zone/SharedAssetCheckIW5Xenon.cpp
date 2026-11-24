#include "SharedAssetCheckIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Utils/Logging/Log.h"

#include <string>

using namespace IW5Xenon;

namespace
{
    // A map zone holds the assets of one map. The game finds assets by name across every loaded zone, so a map zone
    // that ships one of these replaces the shared one for the whole game while it is loaded. Only kinds that no stock
    // map zone ships are reported (all 72 stock mp_ zones, main and _load): arena files, which are the install's map
    // list (mp/basemaps.arena and the DLC arenas), and fonts. Stock map zones do ship the 2d technique set (every
    // _load zone), menus and menu lists, so those are not reported.
    bool IsMapZone(const std::string& zoneName)
    {
        return zoneName.starts_with("mp_");
    }

    const char* SharedAssetReason(const XAssetInfoGeneric& info)
    {
        if (info.IsReference())
            return nullptr;
        if (info.m_type == ASSET_TYPE_RAWFILE && info.m_name.ends_with(".arena"))
            return "arena files are the install's map list";
        if (info.m_type == ASSET_TYPE_FONT)
            return "fonts draw all menu and HUD text";
        return nullptr;
    }

    class SharedAssetCheck final : public IAssetPostProcessor
    {
    public:
        explicit SharedAssetCheck(Zone& zone)
            : m_zone(zone)
        {
        }

        [[nodiscard]] asset_type_t GetHandlingAssetType() const override
        {
            return ASSET_TYPE_RAWFILE;
        }

        void PostProcessAsset(XAssetInfoGeneric& assetInfo, AssetCreationContext& context) override {}

        void FinalizeZone(AssetCreationContext& context) override
        {
            if (!IsMapZone(m_zone.m_name))
                return;
            for (const auto* info : m_zone.m_pools)
            {
                if (const auto* reason = SharedAssetReason(*info))
                    con::warn("Map zone \"{}\" ships the shared asset \"{}\", which replaces the install's own while the map is loaded: {}",
                              m_zone.m_name,
                              info->m_name,
                              reason);
            }
        }

    private:
        Zone& m_zone;
    };
} // namespace

namespace zone_check
{
    std::unique_ptr<IAssetPostProcessor> CreateSharedAssetCheckIW5Xenon(Zone& zone)
    {
        return std::make_unique<SharedAssetCheck>(zone);
    }
} // namespace zone_check
