#include "MenuDumperIW5Xenon.h"

#include "Game/IW5/Menu/MenuListDumperIW5.h"
#include "Game/IW5/Menu/MenuWriterIW5.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "MenuListDumperIW5Xenon.h"
#include "ObjWriting.h"

#include <cstdint>
#include <format>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

using namespace IW5;

namespace
{
    std::string GetPathForMenu(menu::MenuDumpingZoneState* zoneState, const XAssetInfo<menuDef_t>& asset)
    {
        const auto menuDumpingState = zoneState->m_menu_dumping_state_map.find(asset.Asset());

        if (menuDumpingState == zoneState->m_menu_dumping_state_map.end())
            return std::format("ui_mp/{}.menu", asset.Asset()->window.name);

        return menuDumpingState->second.m_path;
    }

    // The menu source keeps no parent word of an item: a menu whose items hold one names the words in a file of its own.
    void DumpItemParentWords(AssetDumpingContext& context, const menuDef_t& menu)
    {
        std::vector<std::string> words;
        auto anyWord = false;
        for (auto i = 0; menu.items && i < menu.itemCount; i++)
        {
            const auto word = menu.items[i] ? IW5Xenon::menu_item_parent::StoredWord(*menu.items[i], menu) : 0u;
            anyWord = anyWord || word != 0u;
            words.emplace_back(std::format("{:08x}", word));
        }
        if (!anyWord)
            return;

        const auto file = context.OpenAssetFile(IW5Xenon::menu_item_parent::GetFileNameForMenu(menu.window.name));
        if (!file)
            return;

        nlohmann::ordered_json j;
        j["_type"] = "menuItemParents";
        j["_game"] = "iw5xenon";
        j["_version"] = 1;
        j["words"] = words;
        *file << std::setw(4) << j << "\n";
    }
} // namespace

namespace menu
{
    void MenuDumperIW5Xenon::DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetMenu::Type>& asset)
    {
        const auto* menu = asset.Asset();
        auto* zoneState = context.GetZoneAssetDumperState<MenuDumpingZoneState>();

        if (menu->window.name && menu->window.name[0] != ',')
            DumpItemParentWords(context, *menu);

        if (ObjWriting::ShouldHandleAssetType(IW5Xenon::ASSET_TYPE_MENULIST))
        {
            // Make sure menu paths based on menu lists are created
            for (const auto* menuList : MenuListsInNamingOrder(context.m_zone))
                CreateDumpingStateForMenuListIW5(zoneState, menuList);

            // A menu dumped to the file of its menu list is written inside that file by the menu list dumper; writing
            // it again on its own would replace the menu list with the menu.
            const auto state = zoneState->m_menu_dumping_state_map.find(menu);
            if (state != zoneState->m_menu_dumping_state_map.end() && state->second.m_alias_menu_list)
                return;
        }

        const auto menuFilePath = GetPathForMenu(zoneState, asset);
        const auto assetFile = context.OpenAssetFile(menuFilePath);

        if (!assetFile)
            return;

        const auto menuWriter = CreateMenuWriterIW5(*assetFile, true);

        menuWriter->Start();
        menuWriter->WriteMenu(*menu);
        menuWriter->End();
    }
} // namespace menu
