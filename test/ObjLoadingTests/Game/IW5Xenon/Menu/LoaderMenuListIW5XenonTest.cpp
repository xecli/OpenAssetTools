#include "Game/IW5Xenon/Menu/LoaderMenuListIW5Xenon.h"

#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "SearchPath/MockSearchPath.h"
#include "Utils/Logging/Log.h"

#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

using namespace IW5Xenon;

namespace
{
    Material* AddMaterial(Zone& zone, const std::string& name)
    {
        auto* material = zone.Memory().Alloc<Material>();
        material->name = zone.Memory().Dup(name.c_str());
        zone.m_pools.AddAsset<AssetMaterial>(std::make_unique<XAssetInfo<Material>>(ASSET_TYPE_MATERIAL, name, material));
        return material;
    }

    Sound* AddSound(Zone& zone, const std::string& name)
    {
        auto* sound = zone.Memory().Alloc<Sound>();
        sound->name = zone.Memory().Dup(name.c_str());
        zone.m_pools.AddAsset<AssetSound>(std::make_unique<XAssetInfo<Sound>>(ASSET_TYPE_SOUND, name, sound));
        return sound;
    }
} // namespace

TEST_CASE("LoaderMenuListIW5Xenon: Menus link from menu source with Xbox 360 assets", "[iw5xenon][menu][converting]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    auto* background = AddMaterial(zone, "white");
    auto* focusSound = AddSound(zone, "mouse_over");

    MockSearchPath searchPath;
    searchPath.AddFileData("ui_mp/test.txt", R"MENU({ loadMenu { "ui_mp/test.menu" } })MENU");
    searchPath.AddFileData("ui_mp/test.menu", R"MENU({
    menuDef
    {
        name "test"
        rect 0 0 640 480
        background "white"
        itemDef
        {
            name "label"
            rect 10 20 100 30
            text "edited label"
            focusSound "mouse_over"
            visible 1
        }
    }
})MENU");

    const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);

    const auto result = creator->CreateAsset("ui_mp/test.txt", context);
    REQUIRE(result.HasBeenSuccessful());

    // Menus and menu lists are registered under the Xbox 360 asset type numbers.
    const auto* menuListInfo = zone.m_pools.GetAsset(ASSET_TYPE_MENULIST, "ui_mp/test.txt");
    REQUIRE(menuListInfo);
    const auto* menuInfo = zone.m_pools.GetAsset(ASSET_TYPE_MENU, "test");
    REQUIRE(menuInfo);

    const auto* menuList = static_cast<const IW5::MenuList*>(menuListInfo->m_ptr);
    REQUIRE(menuList->menuCount == 1);
    const auto* menu = static_cast<const IW5::menuDef_t*>(menuInfo->m_ptr);
    REQUIRE(menuList->menus[0] == menu);

    // Material and sound fields hold the Xbox 360 assets, as the zone loader and writer expect.
    CHECK(reinterpret_cast<const void*>(menu->window.background) == background);
    REQUIRE(menu->itemCount == 1);
    const auto* item = menu->items[0];
    REQUIRE(item->text);
    CHECK(std::string(item->text) == "edited label");
    CHECK(reinterpret_cast<const void*>(item->focusSound) == focusSound);
}

TEST_CASE("LoaderMenuListIW5Xenon: A missing material fails the menu list", "[iw5xenon][menu][converting]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("ui_mp/test.txt", R"MENU({ menuDef { name "test" background "missing" } })MENU");

    const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);

    CHECK(creator->CreateAsset("ui_mp/test.txt", context).HasFailed());
    CHECK(!zone.m_pools.GetAsset(ASSET_TYPE_MENU, "test"));
}

namespace
{
    const IW5::Statement_s* LinkItemExpression(Zone& zone, const std::string& property)
    {
        MockSearchPath searchPath;
        searchPath.AddFileData("ui_mp/test.txt", "{ menuDef { name \"test\" itemDef { name \"label\" " + property + " } } }");

        const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
        AssetCreatorCollection creators(zone);
        IgnoredAssetLookup ignored;
        AssetCreationContext context(zone, &creators, &ignored);
        REQUIRE(creator->CreateAsset("ui_mp/test.txt", context).HasBeenSuccessful());

        const auto* menu = static_cast<const IW5::menuDef_t*>(zone.m_pools.GetAsset(ASSET_TYPE_MENU, "test")->m_ptr);
        REQUIRE(menu->itemCount == 1);
        return property.starts_with("visible") ? menu->items[0]->visibleExp : menu->items[0]->textExp;
    }

    int Op(const IW5::Statement_s* statement, const int index)
    {
        return statement->entries[index].type == IW5::EET_OPERATOR ? statement->entries[index].data.op : -1;
    }
} // namespace

TEST_CASE("LoaderMenuListIW5Xenon: Empty parentheses after a function call are kept as stored", "[iw5xenon][menu][converting]")
{
    // Stock ui_mp stores ( getprofiledata "x" ) ( ) == "a" for some conditions; the dumped text is
    // getprofiledata("x") () == "a" and links back to the same entries.
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    const auto* visible = LinkItemExpression(zone, R"(visible when(getprofiledata("gpadButtonsConfig") () == "buttons_default"))");
    REQUIRE(visible);
    REQUIRE(visible->numEntries == 7);
    CHECK(Op(visible, 0) == 177); // getprofiledata (OP_GETPLAYERPROFILEDATA)
    CHECK(visible->entries[1].type == IW5::EET_OPERAND);
    CHECK(Op(visible, 2) == IW5::OP_RIGHTPAREN);
    CHECK(Op(visible, 3) == IW5::OP_LEFTPAREN);
    CHECK(Op(visible, 4) == IW5::OP_RIGHTPAREN);
    CHECK(Op(visible, 5) == IW5::OP_EQUALS);
    CHECK(visible->entries[6].type == IW5::EET_OPERAND);
}

TEST_CASE("LoaderMenuListIW5Xenon: A parenthesized group after a call without arguments is kept as stored", "[iw5xenon][menu][converting]")
{
    // Stock ui_mp stores ( int ) ( value / 10 ) for some casts; the dumped text is (int() (value / 10)). The parentheses
    // of the text are kept and the closing one at its end is left out, as the game's menu compiler stored it.
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    const auto* text = LinkItemExpression(zone, R"(exp text (int() (getplayerdata("kdRatio") / 10));)");
    REQUIRE(text);
    REQUIRE(text->numEntries >= 7);
    CHECK(Op(text, 0) == IW5::OP_LEFTPAREN);
    CHECK(Op(text, 1) == 27); // int (OP_TOINT)
    CHECK(Op(text, 2) == IW5::OP_RIGHTPAREN);
    CHECK(Op(text, 3) == IW5::OP_LEFTPAREN);
    CHECK(Op(text, text->numEntries - 1) == IW5::OP_RIGHTPAREN); // the group's own; the statement's last one is left out
}

TEST_CASE("LoaderMenuListIW5Xenon: An empty if body is kept in front of its else", "[iw5xenon][menu][converting]")
{
    // Stock ui_mp stores if (...) { } else { ... } with an empty event handler set for the if.
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("ui_mp/test.txt", R"MENU({
    menuDef
    {
        name "test"
        onOpen
        {
            if (localvarbool("ui_vault_browse"))
            {
            }
            else
            {
                open popup_recent_list_actions;
            }
        }
    }
})MENU");

    const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    REQUIRE(creator->CreateAsset("ui_mp/test.txt", context).HasBeenSuccessful());

    const auto* menu = static_cast<const IW5::menuDef_t*>(zone.m_pools.GetAsset(ASSET_TYPE_MENU, "test")->m_ptr);
    const auto* onOpen = menu->data->onOpen;
    REQUIRE(onOpen);
    REQUIRE(onOpen->eventHandlerCount == 2);
    REQUIRE(onOpen->eventHandlers[0]->eventType == IW5::EVENT_IF);
    const auto* body = onOpen->eventHandlers[0]->eventData.conditionalScript->eventHandlerSet;
    REQUIRE(body);
    CHECK(body->eventHandlerCount == 0);
    CHECK(onOpen->eventHandlers[1]->eventType == IW5::EVENT_ELSE);
    CHECK(onOpen->eventHandlers[1]->eventData.elseScript);
}

TEST_CASE("LoaderMenuListIW5Xenon: Equal expressions share one statement", "[iw5xenon][menu][converting]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("ui_mp/test.txt", R"MENU({
    menuDef
    {
        name "test"
        itemDef { name "a" visible when(dvarbool("wideScreen")) }
        itemDef { name "b" visible when(dvarbool("wideScreen")) }
        itemDef { name "c" visible when(!dvarbool("wideScreen")) }
    }
})MENU");

    const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    REQUIRE(creator->CreateAsset("ui_mp/test.txt", context).HasBeenSuccessful());

    const auto* menu = static_cast<const IW5::menuDef_t*>(zone.m_pools.GetAsset(ASSET_TYPE_MENU, "test")->m_ptr);
    REQUIRE(menu->itemCount == 3);
    REQUIRE(menu->items[0]->visibleExp);
    CHECK(menu->items[0]->visibleExp == menu->items[1]->visibleExp);
    CHECK(menu->items[0]->visibleExp != menu->items[2]->visibleExp);
}

TEST_CASE("LoaderMenuListIW5Xenon: Menu priority, cursor and stored statement state link as stock menus have them", "[iw5xenon][menu][converting]")
{
    // Menus_Open orders the open menu stack by menuData_t::priority: a menu linked without its priority (0) opens under the
    // menus it was meant to cover and is never drawn. Stock menus also start without a cursor item and with each
    // statement's persistent state flags set from its operations.
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("ui_mp/test.txt", R"MENU({
    menuDef
    {
        name "test"
        rect 0 0 640 480 2 1
        priority 64
        itemDef { name "constant" rect 0 0 10 10 visible when((1)); exp text ("a" + "b"); }
        itemDef { name "dvar" rect 0 0 10 10 0 3 visible when(dvarbool(wideScreen)); exp text (getplayerdata("kdRatio")); }
    }
})MENU");

    const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    REQUIRE(creator->CreateAsset("ui_mp/test.txt", context).HasBeenSuccessful());

    const auto* menu = static_cast<const IW5::menuDef_t*>(zone.m_pools.GetAsset(ASSET_TYPE_MENU, "test")->m_ptr);
    CHECK(menu->data->priority == 64);
    CHECK(menu->data->cursorItem[0] == -1);
    CHECK(menu->window.rectClient.w == 0.0f); // stock menus leave rectClient empty
    REQUIRE(menu->itemCount == 2);

    // "visible when((1))" is the statement (1) (the flag alone is "visible 1"); its text ends with a closing parenthesis,
    // which the game's menu compiler leaves out: ( 1
    const auto* constant = menu->items[0]->visibleExp;
    REQUIRE(constant);
    REQUIRE(constant->numEntries == 2);
    CHECK(Op(constant, 0) == IW5::OP_LEFTPAREN);
    CHECK(constant->persistentState.flags == static_cast<int>(0x80000000u));
    CHECK(constant->persistentState.lastExecuteTime[0] == -1);
    CHECK(constant->persistentState.playerDataKey[3] == -1);
    CHECK(menu->items[0]->textExp->persistentState.flags == static_cast<int>(0x80000000u));

    // A static dvar is dynamic for the evaluator; player data is evaluated again only when it changes.
    CHECK(menu->items[1]->visibleExp->persistentState.flags == 0);
    CHECK(menu->items[1]->textExp->persistentState.flags == 1);
    // An item without an alignment of its own takes the menu's for its screen rect, each direction on its own.
    CHECK(menu->items[0]->window.rect.horzAlign == 2);
    CHECK(menu->items[0]->window.rect.vertAlign == 1);
    CHECK(menu->items[1]->window.rect.horzAlign == 2);
    CHECK(menu->items[1]->window.rect.vertAlign == 3);
}

TEST_CASE("LoaderMenuListIW5Xenon: Stored scripts keep their quoting and empty statements", "[iw5xenon][menu][converting]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("ui_mp/test.txt", R"MENU({
    menuDef
    {
        name "test"
        onOpen
        {
            setLocalVarInt ui_a 0;
            ;
            "lerp" x "from" - "460" "to" 0;
            scriptBreak;
            "close" self;
        }
    }
})MENU");

    const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    REQUIRE(creator->CreateAsset("ui_mp/test.txt", context).HasBeenSuccessful());

    const auto* onOpen = static_cast<const IW5::menuDef_t*>(zone.m_pools.GetAsset(ASSET_TYPE_MENU, "test")->m_ptr)->data->onOpen;
    REQUIRE(onOpen);
    REQUIRE(onOpen->eventHandlerCount == 3);
    CHECK(onOpen->eventHandlers[0]->eventType == IW5::EVENT_SET_LOCAL_VAR_INT); // a constant value stays a set local var event
    REQUIRE(onOpen->eventHandlers[1]->eventType == IW5::EVENT_UNCONDITIONAL);
    CHECK(std::string(onOpen->eventHandlers[1]->eventData.unconditionalScript) == R"(; "lerp" x "from" - "460" "to" 0 ; )");
    REQUIRE(onOpen->eventHandlers[2]->eventType == IW5::EVENT_UNCONDITIONAL);
    CHECK(std::string(onOpen->eventHandlers[2]->eventData.unconditionalScript) == R"("close" self ; )");
}

namespace
{
    void GivenSplashMenuFiles(MockSearchPath& searchPath)
    {
        // As common_mp's ui_mp/ingame.txt loads ui_mp/scriptmenus/splash.menu, which is also a menu list of its own.
        searchPath.AddFileData("ui_mp/ingame.txt", R"MENU({
    loadMenu { "ui_mp/splash.menu" }
    loadMenu { "ui_mp/playercard.menu" }
})MENU");
        searchPath.AddFileData("ui_mp/splash.menu", R"MENU({
    menuDef
    {
        name "splash"
        rect 0 0 640 480
    }
    loadMenu { "ui_mp/playercard.menu" }
})MENU");
        searchPath.AddFileData("ui_mp/playercard.menu", R"MENU({
    menuDef
    {
        name "playercard"
        rect 0 0 640 480
    }
})MENU");
    }

    const IW5::MenuList* GetMenuList(const Zone& zone, const std::string& name)
    {
        const auto* info = zone.m_pools.GetAsset(ASSET_TYPE_MENULIST, name);
        REQUIRE(info);
        return static_cast<const IW5::MenuList*>(info->m_ptr);
    }
} // namespace

TEST_CASE("LoaderMenuListIW5Xenon: A menu file another list loads keeps its menus to load for its own menu list", "[iw5xenon][menu][converting]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    MockSearchPath searchPath;
    GivenSplashMenuFiles(searchPath);

    const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);

    const auto warningsBefore = con::warning_count();
    REQUIRE(creator->CreateAsset("ui_mp/ingame.txt", context).HasBeenSuccessful());
    REQUIRE(creator->CreateAsset("ui_mp/splash.menu", context).HasBeenSuccessful());
    creator->FinalizeZone(context);

    // The menus to load of splash.menu belong to its own menu list, so nothing is ignored.
    CHECK(con::warning_count() == warningsBefore);

    const auto* splash = zone.m_pools.GetAsset(ASSET_TYPE_MENU, "splash")->m_ptr;
    const auto* playercard = zone.m_pools.GetAsset(ASSET_TYPE_MENU, "playercard")->m_ptr;
    const auto* ingame = GetMenuList(zone, "ui_mp/ingame.txt");
    REQUIRE(ingame->menuCount == 2);
    CHECK(ingame->menus[0] == splash);
    CHECK(ingame->menus[1] == playercard);
    const auto* splashList = GetMenuList(zone, "ui_mp/splash.menu");
    REQUIRE(splashList->menuCount == 2);
    CHECK(splashList->menus[0] == splash);
    CHECK(splashList->menus[1] == playercard);
}

TEST_CASE("LoaderMenuListIW5Xenon: The menus to load of a menu file are ignored with a warning when it is no menu list", "[iw5xenon][menu][converting]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    MockSearchPath searchPath;
    GivenSplashMenuFiles(searchPath);

    const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);

    const auto warningsBefore = con::warning_count();
    REQUIRE(creator->CreateAsset("ui_mp/ingame.txt", context).HasBeenSuccessful());
    creator->FinalizeZone(context);

    CHECK(con::warning_count() == warningsBefore + 1u);
    CHECK(GetMenuList(zone, "ui_mp/ingame.txt")->menuCount == 2);
}

TEST_CASE("LoaderMenuListIW5Xenon: An item with a decode effect has it active", "[iw5xenon][menu][converting]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    // As the items of common_mp's daily_challenge menu
    MockSearchPath searchPath;
    searchPath.AddFileData("ui_mp/test.txt", R"MENU({ loadMenu { "ui_mp/test.menu" } })MENU");
    searchPath.AddFileData("ui_mp/test.menu", R"MENU({
    menuDef
    {
        name "test"
        rect 0 0 640 480
        itemDef
        {
            name "decoded"
            rect 10 20 100 30
            decodeEffect 100 3000 500
            visible 1
        }
        itemDef
        {
            name "plain"
            rect 10 60 100 30
            visible 1
        }
    }
})MENU");

    const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);

    REQUIRE(creator->CreateAsset("ui_mp/test.txt", context).HasBeenSuccessful());
    const auto* menu = static_cast<const IW5::menuDef_t*>(zone.m_pools.GetAsset(ASSET_TYPE_MENU, "test")->m_ptr);
    REQUIRE(menu->itemCount == 2);

    const auto* decoded = menu->items[0];
    CHECK(decoded->decayActive);
    CHECK(decoded->fxLetterTime == 100);
    CHECK(decoded->fxDecayStartTime == 3000);
    CHECK(decoded->fxDecayDuration == 500);
    CHECK_FALSE(menu->items[1]->decayActive);
}

TEST_CASE("LoaderMenuListIW5Xenon: A menu list holds its menus in the order of its file", "[iw5xenon][menu][converting]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    // As common_mp's ui_mp/scriptmenus/popup_leavegame.menu: menus it loads come between the menus it defines.
    MockSearchPath searchPath;
    searchPath.AddFileData("ui_mp/popup.menu", R"MENU({
    menuDef
    {
        name "first"
        rect 0 0 640 480
    }
    loadMenu { "ui_mp/loaded.menu" }
    menuDef
    {
        name "last"
        rect 0 0 640 480
    }
})MENU");
    searchPath.AddFileData("ui_mp/loaded.menu", R"MENU({
    menuDef
    {
        name "loaded"
        rect 0 0 640 480
    }
})MENU");

    const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);

    REQUIRE(creator->CreateAsset("ui_mp/popup.menu", context).HasBeenSuccessful());
    const auto* menuList = GetMenuList(zone, "ui_mp/popup.menu");
    REQUIRE(menuList->menuCount == 3);
    CHECK(menuList->menus[0] == zone.m_pools.GetAsset(ASSET_TYPE_MENU, "first")->m_ptr);
    CHECK(menuList->menus[1] == zone.m_pools.GetAsset(ASSET_TYPE_MENU, "loaded")->m_ptr);
    CHECK(menuList->menus[2] == zone.m_pools.GetAsset(ASSET_TYPE_MENU, "last")->m_ptr);
}

TEST_CASE("LoaderMenuListIW5Xenon: A menu list includes a menu of another zone by its own file name", "[iw5xenon][menu][converting]")
{
    // A menu list named after a menu of another zone is dumped with that menu included by the list's own file name.
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);
    auto* reference = zone.Memory().Alloc<IW5::menuDef_t>();
    reference->window.name = ",offensive_skip";
    auto* referenceInfo = zone.m_pools.AddAsset<AssetMenu>(std::make_unique<XAssetInfo<IW5::menuDef_t>>(ASSET_TYPE_MENU, reference->window.name, reference));

    MockSearchPath searchPath;
    searchPath.AddFileData("ui/scriptmenus/offensive_skip.menu", R"MENU({ loadMenu { "ui/scriptmenus/offensive_skip.menu" } })MENU");

    const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);

    const auto result = creator->CreateAsset("ui/scriptmenus/offensive_skip.menu", context);
    REQUIRE(result.HasBeenSuccessful());

    const auto* menuList = static_cast<const IW5::MenuList*>(result.GetAssetInfo()->m_ptr);
    REQUIRE(menuList->menuCount == 1);
    CHECK(menuList->menus[0] == reference);
    CHECK(result.GetAssetInfo()->m_dependencies.size() == 1u);
    CHECK(result.GetAssetInfo()->m_dependencies[0] == referenceInfo);
}

TEST_CASE("LoaderMenuListIW5Xenon: Gives the items the parent words the dump names", "[iw5xenon][menu][converting]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("ui_mp/test.txt", R"MENU({ menuDef { name "test_popup" itemDef { name "a" } itemDef { name "b" } } })MENU");
    searchPath.AddFileData("ui_mp/item_parents/test_popup.json",
                           R"({"_type": "menuItemParents", "_game": "iw5xenon", "_version": 1, "words": ["509c0d63", "00000000"]})");

    const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    REQUIRE(creator->CreateAsset("ui_mp/test.txt", context).HasBeenSuccessful());

    const auto* menu = static_cast<const IW5::menuDef_t*>(zone.m_pools.GetAsset(ASSET_TYPE_MENU, "test_popup")->m_ptr);
    REQUIRE(menu->itemCount == 2);
    CHECK(menu_item_parent::StoredWord(*menu->items[0], *menu) == 0x509C0D63u);
    CHECK(menu_item_parent::StoredWord(*menu->items[1], *menu) == 0u);
}

TEST_CASE("LoaderMenuListIW5Xenon: A menu list is compiled in the order of its file", "[iw5xenon][menu][converting]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    // The menu the list loads before its own menu is compiled first: its dvar comes first in the static dvar list.
    MockSearchPath searchPath;
    searchPath.AddFileData("ui/scriptmenus/summary.menu", R"MENU({
    loadMenu { "ui/scriptmenus/notify.menu" }
    menuDef { name "summary" itemDef { name "a" visible when(dvarbool(summary_dvar)) } }
})MENU");
    searchPath.AddFileData("ui/scriptmenus/notify.menu", R"MENU({ menuDef { name "notify" itemDef { name "b" visible when(dvarbool(notify_dvar)) } } })MENU");

    const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    REQUIRE(creator->CreateAsset("ui/scriptmenus/summary.menu", context).HasBeenSuccessful());
    creator->FinalizeZone(context);

    const auto* list = static_cast<const IW5::MenuList*>(zone.m_pools.GetAsset(ASSET_TYPE_MENULIST, "ui/scriptmenus/summary.menu")->m_ptr);
    REQUIRE(list->menuCount == 2);
    CHECK(std::string(list->menus[0]->window.name) == "notify");
    CHECK(std::string(list->menus[1]->window.name) == "summary");

    REQUIRE(list->menus[1]->data);
    const auto* data = list->menus[1]->data->expressionData;
    REQUIRE(data);
    REQUIRE(data->staticDvarList.numStaticDvars == 2);
    CHECK(std::string(data->staticDvarList.staticDvars[0]->dvarName) == "notify_dvar");
    CHECK(std::string(data->staticDvarList.staticDvars[1]->dvarName) == "summary_dvar");
}

TEST_CASE("LoaderMenuListIW5Xenon: Registers the static dvars and strings the dump names in their order", "[iw5xenon][menu][converting]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("ui_mp/test.txt",
                           R"MENU({ menuDef { name "test" itemDef { name "a" visible when(dvarbool(first_dvar) && dvarbool(second_dvar)) } } })MENU");
    searchPath.AddFileData(
        "ui_mp/supporting_data.json",
        R"({"_type": "menuSupportingData", "_game": "iw5xenon", "_version": 1, "staticDvars": ["second_dvar", "first_dvar"], "strings": []})");

    const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    REQUIRE(creator->CreateAsset("ui_mp/test.txt", context).HasBeenSuccessful());
    creator->FinalizeZone(context);

    const auto* menu = static_cast<const IW5::menuDef_t*>(zone.m_pools.GetAsset(ASSET_TYPE_MENU, "test")->m_ptr);
    REQUIRE(menu->data);
    const auto* data = menu->data->expressionData;
    REQUIRE(data);
    REQUIRE(data->staticDvarList.numStaticDvars == 2);
    CHECK(std::string(data->staticDvarList.staticDvars[0]->dvarName) == "second_dvar");
    CHECK(std::string(data->staticDvarList.staticDvars[1]->dvarName) == "first_dvar");
}

TEST_CASE("LoaderMenuListIW5Xenon: An item is placed inside the border of its menu, not of itself", "[iw5xenon][menu][converting]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("ui_mp/test.txt", R"MENU({
    menuDef
    {
        name "bordered"
        rect -200 -76 400 152 2 2
        border 1
        borderSize 2
        itemDef { name "plain" rect -2 45 140 22 2 2 }
        itemDef { name "framed" rect 0 44 140 22 2 2 border 1 borderSize 0.5 }
    }
    menuDef
    {
        name "unbordered"
        rect 10 20 100 100 0 0
        borderSize 2
        itemDef { name "plain" rect 1 2 3 4 }
    }
})MENU");

    const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    REQUIRE(creator->CreateAsset("ui_mp/test.txt", context).HasBeenSuccessful());

    const auto* bordered = static_cast<const IW5::menuDef_t*>(zone.m_pools.GetAsset(ASSET_TYPE_MENU, "bordered")->m_ptr);
    REQUIRE(bordered->itemCount == 2);
    CHECK(bordered->items[0]->window.rect.x == -200.0f);
    CHECK(bordered->items[0]->window.rect.y == -29.0f);
    CHECK(bordered->items[0]->window.rect.w == 140.0f);
    CHECK(bordered->items[0]->window.rectClient.x == -2.0f);
    CHECK(bordered->items[1]->window.rect.x == -198.0f);
    CHECK(bordered->items[1]->window.rect.y == -30.0f);

    // A border size without a border moves nothing.
    const auto* unbordered = static_cast<const IW5::menuDef_t*>(zone.m_pools.GetAsset(ASSET_TYPE_MENU, "unbordered")->m_ptr);
    REQUIRE(unbordered->itemCount == 1);
    CHECK(unbordered->items[0]->window.rect.x == 11.0f);
    CHECK(unbordered->items[0]->window.rect.y == 22.0f);
}

TEST_CASE("LoaderMenuListIW5Xenon: Equal custom functions and later equal statements share one statement", "[iw5xenon][menu][converting]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("ui_mp/test.txt", R"MENU({
    functionDef { name "FUNC_0" value 1; }
    functionDef { name "FUNC_1" value 1; }
    menuDef
    {
        name "test"
        onOpen { setLocalVarBool ui_first 1; }
        itemDef { name "a" visible when(FUNC_0() && FUNC_1()) }
    }
})MENU");

    const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    REQUIRE(creator->CreateAsset("ui_mp/test.txt", context).HasBeenSuccessful());

    const auto* menu = static_cast<const IW5::menuDef_t*>(zone.m_pools.GetAsset(ASSET_TYPE_MENU, "test")->m_ptr);
    REQUIRE(menu->itemCount == 1);
    std::vector<const IW5::Statement_s*> functions;
    const auto* visible = menu->items[0]->visibleExp;
    REQUIRE(visible);
    for (auto i = 0; i < visible->numEntries; i++)
    {
        if (visible->entries[i].type == IW5::EET_OPERAND && visible->entries[i].data.operand.dataType == IW5::VAL_FUNCTION)
            functions.push_back(visible->entries[i].data.operand.internals.function);
    }
    REQUIRE(functions.size() == 2u);
    // Equal functions share one statement (later function slots of the stock ui_mp point to the first one's) ...
    CHECK(functions[0] == functions[1]);

    // ... and a later equal statement takes it.
    const auto* onOpen = menu->data->onOpen;
    REQUIRE(onOpen);
    REQUIRE(onOpen->eventHandlerCount == 1);
    REQUIRE(onOpen->eventHandlers[0]->eventType == IW5::EVENT_SET_LOCAL_VAR_BOOL);
    CHECK(onOpen->eventHandlers[0]->eventData.setLocalVarData->expression == functions[0]);
}

TEST_CASE("LoaderMenuListIW5Xenon: Keeps the number of function slots the supporting data file gives", "[iw5xenon][menu][converting]")
{
    Zone zone("MockZone", 0, GameId::IW5XENON, GamePlatform::XBOX);

    MockSearchPath searchPath;
    searchPath.AddFileData("ui_mp/test.txt", R"MENU({
    functionDef { name "FUNC_1" value 2; }
    menuDef { name "test" itemDef { name "a" visible when(FUNC_1()) } }
})MENU");
    searchPath.AddFileData("ui_mp/supporting_data.json",
                           R"({"_type": "menuSupportingData", "_game": "iw5xenon", "_version": 1, "staticDvars": [], "strings": [], "functionCount": 4})");

    const auto creator = ::menu::CreateMenuListLoaderIW5Xenon(zone.Memory(), searchPath);
    AssetCreatorCollection creators(zone);
    IgnoredAssetLookup ignored;
    AssetCreationContext context(zone, &creators, &ignored);
    REQUIRE(creator->CreateAsset("ui_mp/test.txt", context).HasBeenSuccessful());
    creator->FinalizeZone(context);

    const auto* menu = static_cast<const IW5::menuDef_t*>(zone.m_pools.GetAsset(ASSET_TYPE_MENU, "test")->m_ptr);
    REQUIRE(menu->data);
    const auto* data = menu->data->expressionData;
    REQUIRE(data);
    // Slot 1 holds the function; slots 0, 2 and 3 stay empty.
    REQUIRE(data->uifunctions.totalFunctions == 4);
    CHECK_FALSE(data->uifunctions.functions[0]);
    CHECK(data->uifunctions.functions[1]);
    CHECK_FALSE(data->uifunctions.functions[2]);
    CHECK_FALSE(data->uifunctions.functions[3]);
}
