#include "MenuListDumperIW5Xenon.h"

#include "Game/IW5/Menu/MenuListDumperIW5.h"
#include "Game/IW5/Menu/MenuWriterIW5.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/MenuSupportingDataIW5Xenon.h"
#include "Menu/AbstractMenuWriter.h"
#include "ObjWriting.h"

#include <algorithm>
#include <cassert>
#include <format>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <string_view>
#include <unordered_set>

using namespace IW5;

namespace menu
{
    std::vector<const MenuList*> MenuListsInNamingOrder(const Zone& zone)
    {
        std::vector<const MenuList*> menuLists;
        for (const auto* asset : zone.m_pools)
        {
            if (asset->m_type == IW5Xenon::ASSET_TYPE_MENULIST && static_cast<const MenuList*>(asset->m_ptr)->name)
                menuLists.emplace_back(static_cast<const MenuList*>(asset->m_ptr));
        }

        // A menu's file is named after the first menu list holding it: a menu file that is itself a menu list (such as
        // ui_mp/scriptmenus/splash.menu) before a list file (ui_mp/ingame.txt), then by name. This depends on neither
        // the order of the zone's assets nor that of its pool, so a zone and a zone linked again from its dump (which
        // lists each menu list before its menus) name their menu files alike.
        std::ranges::sort(menuLists,
                          [](const MenuList* a, const MenuList* b)
                          {
                              const std::string_view nameA(a->name), nameB(b->name);
                              const auto aIsMenuFile = nameA.ends_with(".menu"), bIsMenuFile = nameB.ends_with(".menu");
                              if (aIsMenuFile != bIsMenuFile)
                                  return aIsMenuFile;
                              return nameA < nameB;
                          });
        return menuLists;
    }
} // namespace menu

namespace
{
    std::vector<const ExpressionSupportingData*> GetAllUniqueExpressionSupportingData(const MenuList* menuList)
    {
        std::vector<const ExpressionSupportingData*> result;
        std::unordered_set<const ExpressionSupportingData*> alreadyAddedSupportingData;

        if (!menuList->menus)
            return result;

        for (auto i = 0; i < menuList->menuCount; i++)
        {
            if (!menuList->menus[i])
                continue;

            const auto* menu = menuList->menus[i];

            if (!menu->data || !menu->data->expressionData)
                continue;

            if (!alreadyAddedSupportingData.contains(menu->data->expressionData))
            {
                result.emplace_back(menu->data->expressionData);
                alreadyAddedSupportingData.emplace(menu->data->expressionData);
            }
        }

        return result;
    }

    void DumpFunctions(menu::IWriterIW5& menuDumper, const MenuList* menuList)
    {
        const auto allSupportingData = GetAllUniqueExpressionSupportingData(menuList);

        assert(allSupportingData.size() <= 1);

        for (const auto* supportingData : allSupportingData)
        {
            if (supportingData->uifunctions.functions == nullptr)
                continue;

            for (auto i = 0; i < supportingData->uifunctions.totalFunctions; i++)
            {
                const auto* function = supportingData->uifunctions.functions[i];
                if (!function)
                    continue;

                menuDumper.WriteFunctionDef(std::format("FUNC_{}", i), function);
            }
        }
    }

    // Names the static dvars and strings of the zone's expression supporting data in their order (see
    // MenuSupportingDataIW5Xenon.h).
    void DumpSupportingData(AssetDumpingContext& context)
    {
        const ExpressionSupportingData* data = nullptr;
        for (const auto* menu : context.m_zone.m_pools.PoolAssets<IW5Xenon::AssetMenu>())
        {
            if (menu->Asset()->data && menu->Asset()->data->expressionData)
            {
                data = menu->Asset()->data->expressionData;
                break;
            }
        }
        if (!data)
            return;

        auto staticDvars = nlohmann::ordered_json::array();
        for (auto i = 0; data->staticDvarList.staticDvars && i < data->staticDvarList.numStaticDvars; i++)
        {
            const auto* dvar = data->staticDvarList.staticDvars[i];
            staticDvars.push_back(dvar && dvar->dvarName ? dvar->dvarName : "");
        }
        auto strings = nlohmann::ordered_json::array();
        for (auto i = 0; data->uiStrings.strings && i < data->uiStrings.totalStrings; i++)
            strings.push_back(data->uiStrings.strings[i] ? data->uiStrings.strings[i] : "");

        const auto file = context.OpenAssetFile(IW5Xenon::menu_supporting_data::FILE_NAME);
        if (!file)
            return;

        nlohmann::ordered_json j;
        j["_type"] = "menuSupportingData";
        j["_game"] = "iw5xenon";
        j["_version"] = 1;
        j["staticDvars"] = std::move(staticDvars);
        j["strings"] = std::move(strings);
        j["functionCount"] = data->uifunctions.totalFunctions;
        *file << std::setw(4) << j << '\n';
    }

    void DumpMenus(menu::IWriterIW5& menuDumper, menu::MenuDumpingZoneState* zoneState, const MenuList* menuList)
    {
        for (auto menuNum = 0; menuNum < menuList->menuCount; menuNum++)
        {
            const auto* menu = menuList->menus[menuNum];
            if (!menu)
                continue;

            const auto menuDumpingState = zoneState->m_menu_dumping_state_map.find(menu);
            if (menuDumpingState == zoneState->m_menu_dumping_state_map.end())
                continue;

            const auto* menuAssetName = menu->window.name;
            const auto isReference = menuAssetName && menuAssetName[0] == ',';

            // If the menu was embedded directly as menu list write its data in the menu list file
            if (!isReference && menuDumpingState->second.m_alias_menu_list == menuList)
                menuDumper.WriteMenu(*menu);
            else
                menuDumper.IncludeMenu(menuDumpingState->second.m_path);
        }
    }
} // namespace

namespace menu
{
    void MenuListDumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetMenuList::Type>& asset)
    {
        const auto* menuList = asset.Asset();
        const auto assetFile = context.OpenAssetFile(asset.m_name);

        if (!assetFile)
            return;

        auto* zoneState = context.GetZoneAssetDumperState<MenuDumpingZoneState>();

        const auto menuWriter = CreateMenuWriterIW5(*assetFile, true);

        menuWriter->Start();
        if (!ObjWriting::Configuration.MenuLegacyMode)
            DumpFunctions(*menuWriter, menuList);
        DumpMenus(*menuWriter, zoneState, menuList);
        menuWriter->End();
    }

    void MenuListDumperIW5Xenon::Dump(AssetDumpingContext& context)
    {
        auto* zoneState = context.GetZoneAssetDumperState<MenuDumpingZoneState>();

        for (const auto* menuList : MenuListsInNamingOrder(context.m_zone))
            CreateDumpingStateForMenuListIW5(zoneState, menuList);

        DumpSupportingData(context);

        AbstractAssetDumper::Dump(context);
    }
} // namespace menu
