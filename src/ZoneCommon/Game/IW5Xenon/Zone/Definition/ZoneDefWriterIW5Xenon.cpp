#include "ZoneDefWriterIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Localize/LocalizeCommon.h"

#include <format>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace IW5Xenon;

namespace
{
    // Only images with their pixels in the fastfile are dumped: a streamed image keeps them in imagefile<n>.pak and
    // the game fills a runtime image itself. A streamed image stores no texture fetch constant (type 2 in the low bits
    // of its first dword, kept in the GPU's little-endian order at +0x1C).
    bool ImageHasStoredPixels(const Image& image)
    {
        constexpr size_t FETCH_CONSTANT_OFFSET = 0x1Cu;
        constexpr std::uint8_t RUNTIME_PIXELS_SELECTOR = 11u;

        const auto fetchType = image.opaque00To38[FETCH_CONSTANT_OFFSET] & 3u;
        return fetchType == 2u && image.pixels && image.selectorBytePlus39 != RUNTIME_PIXELS_SELECTOR;
    }

    // The image a water texture samples: the game fills its pixels at run time, and the material loader creates it with
    // the water material.
    bool IsWaterImage(const XAssetInfoGeneric& asset)
    {
        constexpr std::uint8_t RUNTIME_PIXELS_SELECTOR = 11u;
        constexpr std::uint8_t WATER_TEXTURE_SEMANTIC = 11u;

        if (asset.m_type != ASSET_TYPE_IMAGE || !asset.m_zone)
            return false;
        const auto* image = static_cast<const Image*>(asset.m_ptr);
        if (image->selectorBytePlus39 != RUNTIME_PIXELS_SELECTOR)
            return false;
        for (const auto* material : asset.m_zone->m_pools.PoolAssets<AssetMaterial>())
        {
            const auto* def = material->Asset();
            for (auto i = 0u; def->textures && i < def->textureCount; i++)
            {
                const auto& texture = def->textures[i];
                if (texture.semantic == WATER_TEXTURE_SEMANTIC && texture.u.water && texture.u.water->image == image)
                    return true;
            }
        }
        return false;
    }

    // Whether the IW5 Xbox 360 ObjLoader creates the asset from the files the dumpers write for it. Menus are created
    // with their menu list, localized strings from the zone's string file.
    bool CreatedFromDumpedFiles(const XAssetInfoGeneric& asset)
    {
        switch (asset.m_type)
        {
        case ASSET_TYPE_IMAGE:
        {
            // A streamed image is created from its stream file, a water image with its material.
            const auto& image = *static_cast<const Image*>(asset.m_ptr);
            return ImageHasStoredPixels(image) || (image.streamFileNames && !image.pixels) || IsWaterImage(asset);
        }

        // The dumper writes every rawfile, an empty one as an empty file, except the empty rawfile every zone carries
        // named after itself, which the loader creates without a file.
        case ASSET_TYPE_RAWFILE:
        case ASSET_TYPE_MATERIAL:
        case ASSET_TYPE_PHYSPRESET:
        case ASSET_TYPE_PHYSCOLLMAP:
        case ASSET_TYPE_XANIMPARTS:
        case ASSET_TYPE_XMODEL_SURFS:
        case ASSET_TYPE_XMODEL:
        case ASSET_TYPE_PIXELSHADER:
        case ASSET_TYPE_TECHNIQUE_SET:
        case ASSET_TYPE_SOUND:
        case ASSET_TYPE_LOADED_SOUND:
        case ASSET_TYPE_SOUND_CURVE:
        case ASSET_TYPE_SNDDRIVER_GLOBALS:
        case ASSET_TYPE_LIGHT_DEF:
        case ASSET_TYPE_FONT:
        case ASSET_TYPE_LOCALIZE_ENTRY:
        case ASSET_TYPE_ATTACHMENT:
        case ASSET_TYPE_WEAPON:
        case ASSET_TYPE_FX:
        case ASSET_TYPE_IMPACT_FX:
        case ASSET_TYPE_SURFACE_FX:
        case ASSET_TYPE_SCRIPTFILE:
        case ASSET_TYPE_STRINGTABLE:
        case ASSET_TYPE_LEADERBOARD:
        case ASSET_TYPE_STRUCTURED_DATA_DEF:
        case ASSET_TYPE_MENULIST:
        case ASSET_TYPE_TRACER:
        case ASSET_TYPE_VEHICLE:
        case ASSET_TYPE_CLIPMAP:
        case ASSET_TYPE_COMWORLD:
        case ASSET_TYPE_GLASSWORLD:
        case ASSET_TYPE_FXWORLD:
        case ASSET_TYPE_GFXWORLD:
        case ASSET_TYPE_PATHDATA:
        case ASSET_TYPE_VEHICLE_TRACK:
        // Addon map entities are created from their entity text and, when they have brushes, their collision file.
        case ASSET_TYPE_ADDON_MAP_ENTS:
            return true;

        default:
            return false;
        }
    }

    // A map zone holds the world of its map. It is written as the assets the zone lists, its other assets created as their
    // dependencies; linked with its fastfile loaded (-l), the fastfile's assets stand in for every asset there is no file
    // for.
    bool IsMapZone(const Zone& zone)
    {
        for (const auto* asset : zone.m_pools)
        {
            if (asset->m_type == ASSET_TYPE_CLIPMAP || asset->m_type == ASSET_TYPE_COMWORLD || asset->m_type == ASSET_TYPE_GFXWORLD)
                return true;
        }
        return false;
    }

    std::unordered_map<const IW5::menuDef_t*, XAssetInfoGeneric*> GetMenuListOfMenus(const Zone& zone)
    {
        std::unordered_map<const IW5::menuDef_t*, XAssetInfoGeneric*> menuListOfMenu;
        for (auto* menuList : zone.m_pools.PoolAssets<AssetMenuList>())
        {
            const auto* list = menuList->Asset();
            for (auto i = 0; list->menus && i < list->menuCount; i++)
            {
                if (list->menus[i])
                    menuListOfMenu.emplace(list->menus[i], menuList);
            }
        }
        return menuListOfMenu;
    }

    bool IsCreatedFromFiles(const XAssetInfoGeneric& asset, const std::unordered_map<const IW5::menuDef_t*, XAssetInfoGeneric*>& menuListOfMenu)
    {
        return asset.m_type == ASSET_TYPE_MENU ? menuListOfMenu.contains(static_cast<const IW5::menuDef_t*>(asset.m_ptr)) : CreatedFromDumpedFiles(asset);
    }

    // The game's linker writes the assets a listed asset uses within it. Only the listed assets are written when the zone
    // can be linked from them, its other assets then created as their dependencies from their files or the loaded
    // fastfile; a zone linked from its files alone that holds an asset without a file lists every asset, those as
    // references.
    bool WritesListedAssetsOnly(const Zone& zone)
    {
        if (zone.m_listed_assets.empty())
            return false;
        if (IsMapZone(zone))
            return true;

        const auto menuListOfMenu = GetMenuListOfMenus(zone);
        const std::unordered_set<const XAssetInfoGeneric*> listed(zone.m_listed_assets.begin(), zone.m_listed_assets.end());
        for (const auto* asset : zone.m_pools)
        {
            if (!listed.contains(asset) && !asset->IsReference() && !IsCreatedFromFiles(*asset, menuListOfMenu))
                return false;
        }
        return true;
    }
} // namespace

AssetList ZoneDefWriter::GetExternalAssets(const Zone& zone) const
{
    // Weapons and vehicles name their sounds and animations; many of them are in other zones (common's sounds).
    AssetList externalAssets;
    std::unordered_set<IndirectAssetReference> seen;
    for (const auto* asset : zone.m_pools)
    {
        for (const auto& reference : asset->m_indirect_asset_references)
        {
            if (!zone.m_pools.GetAssetOrAssetReference(reference.m_type, reference.m_name) && seen.emplace(reference).second)
                externalAssets.m_entries.emplace_back(reference.m_type, reference.m_name, false);
        }
    }

    // A reference that is not listed is written within the asset that uses it: it is named here so that it is linked as
    // a reference again.
    if (WritesListedAssetsOnly(zone))
    {
        const std::unordered_set<const XAssetInfoGeneric*> listed(zone.m_listed_assets.begin(), zone.m_listed_assets.end());
        std::unordered_set<IndirectAssetReference> seenReferences;
        for (const auto* asset : zone.m_pools)
        {
            if (asset->IsReference() && !listed.contains(asset))
            {
                IndirectAssetReference reference(asset->m_type, asset->ReferencedAssetName());
                if (seenReferences.emplace(reference).second && !seen.contains(reference))
                    externalAssets.m_entries.emplace_back(reference.m_type, reference.m_name, false);
            }
        }
    }
    return externalAssets;
}

void ZoneDefWriter::WriteMetaData(ZoneDefinitionOutputStream& stream, const Zone& zone) const
{
    // Zones without sounds or streamed images need their language declared to be linked again.
    if (zone.m_language != GameLanguage::LANGUAGE_NONE)
        stream.WriteMetaData("language", LocalizeCommon::GetNameOfLanguage(zone.m_language));
    // The build time of the fastfile header (optional when linking: the current time otherwise).
    if (zone.m_build_time)
        stream.WriteMetaData("build_time", std::format("{:016X}", *zone.m_build_time));
}

void ZoneDefWriter::WriteContent(ZoneDefinitionOutputStream& stream, const Zone& zone, const ZoneDefFilter& filter) const
{
    const auto* game = IGame::GetGameById(zone.m_game_id);

    // Localized strings are all collected in the zone's string file; each entry is named where the zone lists it, and the
    // loader takes it from that file.
    // Menus are created from menu source by their menu list. A fastfile stores a menu list after its menus, so write each
    // menu list before the first of its menus: a menu listed ahead of its menu list would have no source to be created from.
    const auto menuListOfMenu = GetMenuListOfMenus(zone);
    std::unordered_set<const XAssetInfoGeneric*> writtenMenuLists;

    // A menu list can hold menus of other zones (references), which have no menu source: they are written before their
    // menu list, which then takes them as they are.
    std::unordered_map<const IW5::menuDef_t*, XAssetInfoGeneric*> menuReferences;
    for (auto* menu : zone.m_pools.PoolAssets<AssetMenu>())
    {
        if (menu->IsReference())
            menuReferences.emplace(menu->Asset(), menu);
    }
    std::unordered_set<const XAssetInfoGeneric*> writtenMenuReferences;

    // A zone that is not a map zone is linked again from its dumped files alone: an asset that cannot be created from
    // them is listed as a reference to the asset of another zone.
    const auto mapZone = IsMapZone(zone);
    const auto writeEntry = [&](const XAssetInfoGeneric& entry)
    {
        const std::string typeName = *game->GetAssetTypeName(entry.m_type);
        // A water image has no file of its own: its material creates it.
        if (!mapZone && IsWaterImage(entry))
            return;
        const auto fromFiles = IsCreatedFromFiles(entry, menuListOfMenu);
        if (mapZone || fromFiles || entry.IsReference())
            stream.WriteEntry(typeName, entry.m_name);
        else if (entry.m_name.empty())
            // An asset without a name (common's impact effects) cannot be referenced; it comes only from its fastfile.
            stream.WriteComment(std::format("{} without a name: link with -l to keep it", typeName));
        else
            stream.WriteEntry(typeName, std::format(",{}", entry.m_name));
    };

    std::vector<XAssetInfoGeneric*> entries;
    if (WritesListedAssetsOnly(zone))
        entries = zone.m_listed_assets;
    else
        entries.assign(zone.m_pools.begin(), zone.m_pools.end());

    for (auto* asset : entries)
    {
        if (!filter.ShouldWriteAsset(*asset))
            continue;

        if (asset->m_type == ASSET_TYPE_MENU)
        {
            const auto menuList = menuListOfMenu.find(static_cast<const IW5::menuDef_t*>(asset->m_ptr));
            if (menuList != menuListOfMenu.end() && filter.ShouldWriteAsset(*menuList->second) && writtenMenuLists.emplace(menuList->second).second)
            {
                const auto* list = static_cast<const IW5::MenuList*>(menuList->second->m_ptr);
                for (auto i = 0; list->menus && i < list->menuCount; i++)
                {
                    const auto reference = menuReferences.find(list->menus[i]);
                    if (reference != menuReferences.end() && filter.ShouldWriteAsset(*reference->second)
                        && writtenMenuReferences.emplace(reference->second).second)
                        writeEntry(*reference->second);
                }
                writeEntry(*menuList->second);
            }
            if (writtenMenuReferences.contains(asset))
                continue;
        }
        else if (asset->m_type == ASSET_TYPE_MENULIST && !writtenMenuLists.emplace(asset).second)
            continue;

        writeEntry(*asset);
    }
}
