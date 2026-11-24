#include "menudef_load_db.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/material/material_load_db.h"
#include "Game/IW5Xenon/XAssets/sound/sound_load_db.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <type_traits>

using namespace IW5Xenon;
using namespace IW5;

namespace
{
    constexpr size_t MENUDEF_WIRE_SIZE = 188u;
    constexpr size_t MENUDATA_WIRE_SIZE = 512u;
    constexpr size_t WINDOWDEF_WIRE_SIZE = 176u;
    constexpr size_t ITEMDEF_WIRE_SIZE = 468u;
    constexpr size_t STATEMENT_WIRE_SIZE = 80u;
    constexpr size_t EXPRESSION_ENTRY_WIRE_SIZE = 12u;
    constexpr size_t EXPRESSION_SUPPORTING_DATA_WIRE_SIZE = 24u;
    constexpr size_t UI_FUNCTION_LIST_WIRE_SIZE = 8u;
    constexpr size_t STATIC_DVAR_LIST_WIRE_SIZE = 8u;
    constexpr size_t STATIC_DVAR_WIRE_SIZE = 8u;
    constexpr size_t STRING_LIST_WIRE_SIZE = 8u;
    constexpr size_t EVENT_HANDLER_SET_WIRE_SIZE = 8u;
    constexpr size_t EVENT_HANDLER_WIRE_SIZE = 8u;
    constexpr size_t CONDITIONAL_SCRIPT_WIRE_SIZE = 8u;
    constexpr size_t SET_LOCAL_VAR_DATA_WIRE_SIZE = 8u;
    constexpr size_t ITEM_KEY_HANDLER_WIRE_SIZE = 12u;
    constexpr size_t LISTBOX_WIRE_SIZE = 476u;
    constexpr size_t EDITFIELD_WIRE_SIZE = 32u;
    constexpr size_t MULTIDEF_WIRE_SIZE = 392u;
    constexpr size_t NEWS_TICKER_WIRE_SIZE = 12u;
    constexpr size_t TEXT_SCROLL_WIRE_SIZE = 4u;
    constexpr size_t ITEM_FLOAT_EXPRESSION_WIRE_SIZE = 8u;
} // namespace

Loader_menuDef_t::Loader_menuDef_t(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_MENU, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<menuDef_t>* Loader_menuDef_t::Load(menuDef_t** pAsset)
{
    assert(pAsset);
    m_asset_info = nullptr;
    LoadPointer(pAsset);
    if (!m_asset_info && *pAsset)
        m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_MENU, *pAsset);
    return m_asset_info;
}

void Loader_menuDef_t::LoadPointer(menuDef_t** pAsset)
{
    m_stream.PushBlock(IW5Xenon::XFILE_BLOCK_TEMP);
    if (*pAsset)
    {
        const auto kind = GetZonePointerType(*pAsset);
        if (kind == ZonePointerType::FOLLOWING || kind == ZonePointerType::INSERT)
        {
            uintptr_t insertEntry = 0;
            if (kind == ZonePointerType::INSERT)
                insertEntry = m_stream.InsertPointerAliasLookup();
            LoadInline(pAsset);
            if (kind == ZonePointerType::INSERT)
                m_stream.SetInsertedPointerAliasLookup(insertEntry, *pAsset);
        }
        else
        {
            *pAsset = m_stream.ConvertOffsetToAliasLookup(*pAsset);
        }
    }
    m_stream.PopBlock();
}

void Loader_menuDef_t::LoadInline(menuDef_t** pAsset)
{
    auto* loaded = m_stream.AllocOutOfBlock<menuDef_t>(4u);
    const auto fill = m_stream.LoadWithFill(MENUDEF_WIRE_SIZE);

    fill.FillPtr(loaded->data, 0u);
    EndianSwap(loaded->data);

    // Embedded windowDef_t at wire offset 4, size 176 (Xenon: dynamicFlags[4])
    fill.FillPtr(loaded->window.name, 4u);
    fill.Fill(loaded->window.rect, 8u);
    fill.Fill(loaded->window.rectClient, 28u);
    fill.FillPtr(loaded->window.group, 48u);
    fill.Fill(loaded->window.style, 52u);
    fill.Fill(loaded->window.border, 56u);
    fill.Fill(loaded->window.ownerDraw, 60u);
    fill.Fill(loaded->window.ownerDrawFlags, 64u);
    fill.Fill(loaded->window.borderSize, 68u);
    fill.Fill(loaded->window.staticFlags, 72u);
    fill.FillArray(loaded->window.dynamicFlags, 76u);
    fill.Fill(loaded->window.nextTime, 92u);
    fill.FillArray(loaded->window.foreColor, 96u);
    fill.FillArray(loaded->window.backColor, 112u);
    fill.FillArray(loaded->window.borderColor, 128u);
    fill.FillArray(loaded->window.outlineColor, 144u);
    fill.FillArray(loaded->window.disableColor, 160u);
    fill.FillPtr(loaded->window.background, 176u);

    EndianSwap(loaded->window.name);
    EndianSwap(loaded->window.rect.x);
    EndianSwap(loaded->window.rect.y);
    EndianSwap(loaded->window.rect.w);
    EndianSwap(loaded->window.rect.h);
    EndianSwap(loaded->window.rectClient.x);
    EndianSwap(loaded->window.rectClient.y);
    EndianSwap(loaded->window.rectClient.w);
    EndianSwap(loaded->window.rectClient.h);
    EndianSwap(loaded->window.group);
    EndianSwap(loaded->window.style);
    EndianSwap(loaded->window.border);
    EndianSwap(loaded->window.ownerDraw);
    EndianSwap(loaded->window.ownerDrawFlags);
    EndianSwap(loaded->window.borderSize);
    EndianSwap(loaded->window.staticFlags);
    EndianSwap(loaded->window.dynamicFlags[0]);
    EndianSwap(loaded->window.nextTime);
    for (auto& c : loaded->window.foreColor)
        EndianSwap(c);
    for (auto& c : loaded->window.backColor)
        EndianSwap(c);
    for (auto& c : loaded->window.borderColor)
        EndianSwap(c);
    for (auto& c : loaded->window.outlineColor)
        EndianSwap(c);
    for (auto& c : loaded->window.disableColor)
        EndianSwap(c);
    EndianSwap(loaded->window.background);

    m_stream.AddPointerLookup(&loaded->window.background, fill.BlockBuffer(176u));

    fill.Fill(loaded->itemCount, 180u);
    fill.FillPtr(loaded->items, 184u);
    EndianSwap(loaded->itemCount);
    EndianSwap(loaded->items);

    *pAsset = loaded;
    LoadBody(*loaded);

    auto* copy = m_memory.Alloc<menuDef_t>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info = static_cast<XAssetInfo<menuDef_t>*>(LinkAsset(copy->window.name ? copy->window.name : "", copy, {}, {}, {}));
    *pAsset = m_asset_info->Asset();
}

void Loader_menuDef_t::LoadBody(menuDef_t& asset)
{
    m_stream.PushBlock(IW5Xenon::XFILE_BLOCK_VIRTUAL);

    if (asset.data)
    {
        if (GetZonePointerType(asset.data) != ZonePointerType::FOLLOWING)
        {
            asset.data = static_cast<menuData_t*>(m_stream.ConvertOffsetToPointerLookup(asset.data).Expect());
        }
        else
        {
            asset.data = m_stream.AllocOutOfBlock<menuData_t>(4u);
            LoadMenuData(*asset.data);
        }
    }

    LoadWindow(asset.window);

    if (asset.items)
    {
        if (GetZonePointerType(asset.items) != ZonePointerType::FOLLOWING)
        {
            asset.items = static_cast<itemDef_s**>(m_stream.ConvertOffsetToPointerLookup(asset.items).Expect());
        }
        else
        {
            const auto count = static_cast<size_t>(asset.itemCount);
            asset.items = m_stream.AllocOutOfBlock<itemDef_s*>(4u, count);
            const auto ptrFill = m_stream.LoadWithFill(4u * count);
            for (size_t i = 0; i < count; ++i)
            {
                ptrFill.FillPtr(asset.items[i], 4u * i);
                EndianSwap(asset.items[i]);
            }
            for (size_t i = 0; i < count; ++i)
            {
                if (asset.items[i])
                {
                    asset.items[i] = m_stream.AllocOutOfBlock<itemDef_s>(4u);
                    LoadItemDef(*asset.items[i]);
                }
            }
        }
    }

    m_stream.PopBlock();
}

void Loader_menuDef_t::LoadMenuData(menuData_t& data)
{
    const auto fill = m_stream.LoadWithFill(MENUDATA_WIRE_SIZE);

    fill.Fill(data.fullScreen, 0u);
    fill.Fill(data.fadeCycle, 4u);
    fill.Fill(data.fadeClamp, 8u);
    fill.Fill(data.fadeAmount, 12u);
    fill.Fill(data.fadeInAmount, 16u);
    fill.Fill(data.blurRadius, 20u);
    fill.FillPtr(data.onOpen, 24u);
    fill.FillPtr(data.onCloseRequest, 28u);
    fill.FillPtr(data.onClose, 32u);
    fill.FillPtr(data.onESC, 36u);
    fill.FillPtr(data.onFocusDueToClose, 40u);
    fill.FillPtr(data.onKey, 44u);
    fill.FillPtr(data.visibleExp, 48u);
    fill.FillPtr(data.allowedBinding, 52u);
    fill.FillPtr(data.soundName, 56u);
    fill.FillArray(data.focusColor, 60u);
    fill.FillPtr(data.rectXExp, 76u);
    fill.FillPtr(data.rectYExp, 80u);
    fill.FillPtr(data.rectWExp, 84u);
    fill.FillPtr(data.rectHExp, 88u);
    fill.FillPtr(data.openSoundExp, 92u);
    fill.FillPtr(data.closeSoundExp, 96u);
    fill.FillPtr(data.soundLoopExp, 100u);
    fill.FillArray(data.cursorItem, 104u);
    // Xenon: cursorItem[4]=16 bytes, transitions each [4]=96 bytes
    fill.FillArray(data.scaleTransition, 120u);
    fill.FillArray(data.alphaTransition, 216u);
    fill.FillArray(data.xTransition, 312u);
    fill.FillArray(data.yTransition, 408u);
    fill.FillPtr(data.expressionData, 504u);
    fill.Fill(data.priority, 508u);

    EndianSwap(data.fullScreen);
    EndianSwap(data.fadeCycle);
    EndianSwap(data.fadeClamp);
    EndianSwap(data.fadeAmount);
    EndianSwap(data.fadeInAmount);
    EndianSwap(data.blurRadius);
    EndianSwap(data.onOpen);
    EndianSwap(data.onCloseRequest);
    EndianSwap(data.onClose);
    EndianSwap(data.onESC);
    EndianSwap(data.onFocusDueToClose);
    EndianSwap(data.onKey);
    EndianSwap(data.visibleExp);
    EndianSwap(data.allowedBinding);
    EndianSwap(data.soundName);
    for (auto& c : data.focusColor)
        EndianSwap(c);
    EndianSwap(data.rectXExp);
    EndianSwap(data.rectYExp);
    EndianSwap(data.rectWExp);
    EndianSwap(data.rectHExp);
    EndianSwap(data.openSoundExp);
    EndianSwap(data.closeSoundExp);
    EndianSwap(data.soundLoopExp);
    EndianSwap(data.cursorItem[0]);
    for (auto& t : data.scaleTransition)
    {
        EndianSwap(t.transitionType);
        EndianSwap(t.startTime);
        EndianSwap(t.startVal);
        EndianSwap(t.endVal);
        EndianSwap(t.time);
        EndianSwap(t.endTriggerType);
    }
    for (auto& t : data.alphaTransition)
    {
        EndianSwap(t.transitionType);
        EndianSwap(t.startTime);
        EndianSwap(t.startVal);
        EndianSwap(t.endVal);
        EndianSwap(t.time);
        EndianSwap(t.endTriggerType);
    }
    for (auto& t : data.xTransition)
    {
        EndianSwap(t.transitionType);
        EndianSwap(t.startTime);
        EndianSwap(t.startVal);
        EndianSwap(t.endVal);
        EndianSwap(t.time);
        EndianSwap(t.endTriggerType);
    }
    for (auto& t : data.yTransition)
    {
        EndianSwap(t.transitionType);
        EndianSwap(t.startTime);
        EndianSwap(t.startVal);
        EndianSwap(t.endVal);
        EndianSwap(t.time);
        EndianSwap(t.endTriggerType);
    }
    EndianSwap(data.expressionData);

    m_stream.AddPointerLookup(&data.expressionData, fill.BlockBuffer(504u));
    m_stream.AddPointerLookup(&data.visibleExp, fill.BlockBuffer(48u));
    m_stream.AddPointerLookup(&data.rectXExp, fill.BlockBuffer(76u));
    m_stream.AddPointerLookup(&data.rectYExp, fill.BlockBuffer(80u));
    m_stream.AddPointerLookup(&data.rectWExp, fill.BlockBuffer(84u));
    m_stream.AddPointerLookup(&data.rectHExp, fill.BlockBuffer(88u));
    m_stream.AddPointerLookup(&data.openSoundExp, fill.BlockBuffer(92u));
    m_stream.AddPointerLookup(&data.closeSoundExp, fill.BlockBuffer(96u));
    m_stream.AddPointerLookup(&data.soundLoopExp, fill.BlockBuffer(100u));

    if (data.expressionData)
    {
        const auto ptrType = GetZonePointerType(data.expressionData);
        if (ptrType == ZonePointerType::FOLLOWING)
        {
            data.expressionData = m_stream.AllocOutOfBlock<ExpressionSupportingData>(4u);
            LoadExpressionSupportingData(*data.expressionData);
        }
        else
        {
            data.expressionData = m_stream.ConvertOffsetToPointerLookup(data.expressionData).Expect();
        }
    }

    LoadEventHandlerSetPtr(data.onOpen);
    LoadEventHandlerSetPtr(data.onCloseRequest);
    LoadEventHandlerSetPtr(data.onClose);
    LoadEventHandlerSetPtr(data.onESC);
    LoadEventHandlerSetPtr(data.onFocusDueToClose);

    if (data.onKey)
    {
        data.onKey = m_stream.AllocOutOfBlock<ItemKeyHandler>(4u);
        LoadItemKeyHandler(*data.onKey);
    }

    LoadStatementPtr(data.visibleExp);

    varXString = &data.allowedBinding;
    LoadXString(false);
    varXString = &data.soundName;
    LoadXString(false);

    LoadStatementPtr(data.rectXExp);
    LoadStatementPtr(data.rectYExp);
    LoadStatementPtr(data.rectWExp);
    LoadStatementPtr(data.rectHExp);
    LoadStatementPtr(data.openSoundExp);
    LoadStatementPtr(data.closeSoundExp);
    LoadStatementPtr(data.soundLoopExp);
}

void Loader_menuDef_t::LoadWindow(windowDef_t& window)
{
    varXString = &window.name;
    LoadXString(false);
    varXString = &window.group;
    LoadXString(false);

    if (window.background)
    {
        Loader_Material matLoader(m_zone, m_stream, m_context);
        matLoader.Load(reinterpret_cast<IW5Xenon::Material**>(&window.background));
    }
}

void Loader_menuDef_t::LoadItemDef(itemDef_s& item)
{
    const auto fill = m_stream.LoadWithFill(ITEMDEF_WIRE_SIZE);

    // Embedded windowDef_t at offset 0, 176 bytes (Xenon: dynamicFlags[4])
    fill.FillPtr(item.window.name, 0u);
    fill.Fill(item.window.rect, 4u);
    fill.Fill(item.window.rectClient, 24u);
    fill.FillPtr(item.window.group, 44u);
    fill.Fill(item.window.style, 48u);
    fill.Fill(item.window.border, 52u);
    fill.Fill(item.window.ownerDraw, 56u);
    fill.Fill(item.window.ownerDrawFlags, 60u);
    fill.Fill(item.window.borderSize, 64u);
    fill.Fill(item.window.staticFlags, 68u);
    fill.FillArray(item.window.dynamicFlags, 72u);
    fill.Fill(item.window.nextTime, 88u);
    fill.FillArray(item.window.foreColor, 92u);
    fill.FillArray(item.window.backColor, 108u);
    fill.FillArray(item.window.borderColor, 124u);
    fill.FillArray(item.window.outlineColor, 140u);
    fill.FillArray(item.window.disableColor, 156u);
    fill.FillPtr(item.window.background, 172u);

    // Xenon: textRect[4] at 176 (80 bytes; host [1] reads first element)
    fill.FillArray(item.textRect, 176u);

    fill.Fill(item.type, 256u);
    fill.Fill(item.dataType, 260u);
    fill.Fill(item.alignment, 264u);
    fill.Fill(item.fontEnum, 268u);
    fill.Fill(item.textAlignMode, 272u);
    fill.Fill(item.textalignx, 276u);
    fill.Fill(item.textaligny, 280u);
    fill.Fill(item.textscale, 284u);
    fill.Fill(item.textStyle, 288u);
    fill.Fill(item.gameMsgWindowIndex, 292u);
    fill.Fill(item.gameMsgWindowMode, 296u);
    fill.FillPtr(item.text, 300u);
    fill.Fill(item.itemFlags, 304u);
    // wire offset 308 = parent pointer: its word is kept, see MenuItemParentIW5Xenon.h
    fill.FillPtr(item.mouseEnterText, 312u);
    fill.FillPtr(item.mouseExitText, 316u);
    fill.FillPtr(item.mouseEnter, 320u);
    fill.FillPtr(item.mouseExit, 324u);
    fill.FillPtr(item.action, 328u);
    fill.FillPtr(item.onAccept, 332u);
    fill.FillPtr(item.onFocus, 336u);
    fill.FillPtr(item.hasFocus, 340u);
    fill.FillPtr(item.leaveFocus, 344u);
    fill.FillPtr(item.dvar, 348u);
    fill.FillPtr(item.dvarTest, 352u);
    fill.FillPtr(item.onKey, 356u);
    fill.FillPtr(item.enableDvar, 360u);
    fill.FillPtr(item.localVar, 364u);
    fill.Fill(item.dvarFlags, 368u);
    fill.FillPtr(item.focusSound, 372u);
    fill.Fill(item.special, 376u);
    fill.FillArray(item.cursorPos, 380u);

    // Xenon: cursorPos[4]=16 bytes; typeData at 396
    fill.FillPtr(item.typeData.data, 396u);

    fill.Fill(item.floatExpressionCount, 400u);
    fill.FillPtr(item.floatExpressions, 404u);
    fill.FillPtr(item.visibleExp, 408u);
    fill.FillPtr(item.disabledExp, 412u);
    fill.FillPtr(item.textExp, 416u);
    fill.FillPtr(item.materialExp, 420u);
    fill.FillArray(item.glowColor, 424u);
    fill.Fill(item.decayActive, 440u);
    fill.Fill(item.fxBirthTime, 444u);
    fill.Fill(item.fxLetterTime, 448u);
    fill.Fill(item.fxDecayStartTime, 452u);
    fill.Fill(item.fxDecayDuration, 456u);
    fill.Fill(item.lastSoundPlayedTime, 460u);
    fill.FillPtr(item.textAlignYExp, 464u);

    // EndianSwap all fields
    EndianSwap(item.window.name);
    EndianSwap(item.window.rect.x);
    EndianSwap(item.window.rect.y);
    EndianSwap(item.window.rect.w);
    EndianSwap(item.window.rect.h);
    EndianSwap(item.window.rectClient.x);
    EndianSwap(item.window.rectClient.y);
    EndianSwap(item.window.rectClient.w);
    EndianSwap(item.window.rectClient.h);
    EndianSwap(item.window.group);
    EndianSwap(item.window.style);
    EndianSwap(item.window.border);
    EndianSwap(item.window.ownerDraw);
    EndianSwap(item.window.ownerDrawFlags);
    EndianSwap(item.window.borderSize);
    EndianSwap(item.window.staticFlags);
    EndianSwap(item.window.dynamicFlags[0]);
    EndianSwap(item.window.nextTime);
    for (auto& c : item.window.foreColor)
        EndianSwap(c);
    for (auto& c : item.window.backColor)
        EndianSwap(c);
    for (auto& c : item.window.borderColor)
        EndianSwap(c);
    for (auto& c : item.window.outlineColor)
        EndianSwap(c);
    for (auto& c : item.window.disableColor)
        EndianSwap(c);
    EndianSwap(item.window.background);

    // textRect fields
    for (auto& tr : item.textRect)
    {
        EndianSwap(tr.x);
        EndianSwap(tr.y);
        EndianSwap(tr.w);
        EndianSwap(tr.h);
    }

    EndianSwap(item.type);
    EndianSwap(item.dataType);
    EndianSwap(item.alignment);
    EndianSwap(item.fontEnum);
    EndianSwap(item.textAlignMode);
    EndianSwap(item.textalignx);
    EndianSwap(item.textaligny);
    EndianSwap(item.textscale);
    EndianSwap(item.textStyle);
    EndianSwap(item.gameMsgWindowIndex);
    EndianSwap(item.gameMsgWindowMode);
    EndianSwap(item.text);
    EndianSwap(item.itemFlags);
    EndianSwap(item.mouseEnterText);
    EndianSwap(item.mouseExitText);
    EndianSwap(item.mouseEnter);
    EndianSwap(item.mouseExit);
    EndianSwap(item.action);
    EndianSwap(item.onAccept);
    EndianSwap(item.onFocus);
    EndianSwap(item.hasFocus);
    EndianSwap(item.leaveFocus);
    EndianSwap(item.dvar);
    EndianSwap(item.dvarTest);
    EndianSwap(item.onKey);
    EndianSwap(item.enableDvar);
    EndianSwap(item.localVar);
    EndianSwap(item.dvarFlags);
    EndianSwap(item.focusSound);
    EndianSwap(item.special);
    EndianSwap(item.cursorPos[0]);
    EndianSwap(item.typeData.data);
    EndianSwap(item.floatExpressionCount);
    EndianSwap(item.floatExpressions);
    EndianSwap(item.visibleExp);
    EndianSwap(item.disabledExp);
    EndianSwap(item.textExp);
    EndianSwap(item.materialExp);
    for (auto& c : item.glowColor)
        EndianSwap(c);
    EndianSwap(item.fxBirthTime);
    EndianSwap(item.fxLetterTime);
    EndianSwap(item.fxDecayStartTime);
    EndianSwap(item.fxDecayDuration);
    EndianSwap(item.lastSoundPlayedTime);
    EndianSwap(item.textAlignYExp);

    m_stream.AddPointerLookup(&item.window.background, fill.BlockBuffer(172u));
    m_stream.AddPointerLookup(&item.focusSound, fill.BlockBuffer(372u));
    m_stream.AddPointerLookup(&item.visibleExp, fill.BlockBuffer(408u));
    m_stream.AddPointerLookup(&item.disabledExp, fill.BlockBuffer(412u));
    m_stream.AddPointerLookup(&item.textExp, fill.BlockBuffer(416u));
    m_stream.AddPointerLookup(&item.materialExp, fill.BlockBuffer(420u));
    m_stream.AddPointerLookup(&item.textAlignYExp, fill.BlockBuffer(464u));

    const auto* parentWord = static_cast<const std::uint8_t*>(fill.BlockBuffer(308u));
    IW5Xenon::menu_item_parent::SetStoredWord(item,
                                              (static_cast<std::uint32_t>(parentWord[0]) << 24u) | (static_cast<std::uint32_t>(parentWord[1]) << 16u)
                                                  | (static_cast<std::uint32_t>(parentWord[2]) << 8u) | parentWord[3]);

    // Follow pointers
    LoadWindow(item.window);

    varXString = &item.text;
    LoadXString(false);

    LoadEventHandlerSetPtr(item.mouseEnterText);
    LoadEventHandlerSetPtr(item.mouseExitText);
    LoadEventHandlerSetPtr(item.mouseEnter);
    LoadEventHandlerSetPtr(item.mouseExit);
    LoadEventHandlerSetPtr(item.action);
    LoadEventHandlerSetPtr(item.onAccept);
    LoadEventHandlerSetPtr(item.onFocus);
    LoadEventHandlerSetPtr(item.hasFocus);
    LoadEventHandlerSetPtr(item.leaveFocus);

    varXString = &item.dvar;
    LoadXString(false);
    varXString = &item.dvarTest;
    LoadXString(false);

    if (item.onKey)
    {
        item.onKey = m_stream.AllocOutOfBlock<ItemKeyHandler>(4u);
        LoadItemKeyHandler(*item.onKey);
    }

    varXString = &item.enableDvar;
    LoadXString(false);
    varXString = &item.localVar;
    LoadXString(false);

    if (item.focusSound)
    {
        Loader_Sound soundLoader(m_zone, m_stream, m_context);
        soundLoader.Load(reinterpret_cast<Sound**>(&item.focusSound));
    }

    LoadItemDefData(item.typeData, item.type);

    if (item.floatExpressions)
    {
        item.floatExpressions = m_stream.AllocOutOfBlock<ItemFloatExpression>(4u, item.floatExpressionCount);
        LoadItemFloatExpressions(item.floatExpressions, item.floatExpressionCount);
    }

    LoadStatementPtr(item.visibleExp);
    LoadStatementPtr(item.disabledExp);
    LoadStatementPtr(item.textExp);
    LoadStatementPtr(item.materialExp);
    LoadStatementPtr(item.textAlignYExp);
}

void Loader_menuDef_t::LoadItemDefData(itemDefData_t& typeData, const int itemType)
{
    if (itemType == ITEM_TYPE_LISTBOX)
    {
        if (typeData.listBox)
        {
            typeData.listBox = m_stream.AllocOutOfBlock<listBoxDef_s>(4u);
            LoadListBox(*typeData.listBox);
        }
    }
    else if (itemType == ITEM_TYPE_TEXT || itemType == ITEM_TYPE_EDITFIELD || itemType == ITEM_TYPE_NUMERICFIELD || itemType == ITEM_TYPE_SLIDER
             || itemType == ITEM_TYPE_YESNO || itemType == ITEM_TYPE_BIND || itemType == ITEM_TYPE_VALIDFILEFIELD || itemType == ITEM_TYPE_DECIMALFIELD
             || itemType == ITEM_TYPE_UPREDITFIELD || itemType == ITEM_TYPE_EMAILFIELD || itemType == ITEM_TYPE_PASSWORDFIELD)
    {
        if (typeData.editField)
        {
            typeData.editField = m_stream.AllocOutOfBlock<editFieldDef_s>(4u);
            const auto fill = m_stream.LoadWithFill(EDITFIELD_WIRE_SIZE);
            fill.Fill(typeData.editField->minVal, 0u);
            fill.Fill(typeData.editField->maxVal, 4u);
            fill.Fill(typeData.editField->stepVal, 8u);
            fill.Fill(typeData.editField->range, 12u);
            fill.Fill(typeData.editField->maxChars, 16u);
            fill.Fill(typeData.editField->maxCharsGotoNext, 20u);
            fill.Fill(typeData.editField->maxPaintChars, 24u);
            fill.Fill(typeData.editField->paintOffset, 28u);
            EndianSwap(typeData.editField->minVal);
            EndianSwap(typeData.editField->maxVal);
            EndianSwap(typeData.editField->stepVal);
            EndianSwap(typeData.editField->range);
            EndianSwap(typeData.editField->maxChars);
            EndianSwap(typeData.editField->maxCharsGotoNext);
            EndianSwap(typeData.editField->maxPaintChars);
            EndianSwap(typeData.editField->paintOffset);
        }
    }
    else if (itemType == ITEM_TYPE_MULTI)
    {
        if (typeData.multi)
        {
            typeData.multi = m_stream.AllocOutOfBlock<multiDef_s>(4u);
            LoadMultiDef(*typeData.multi);
        }
    }
    else if (itemType == ITEM_TYPE_DVARENUM)
    {
        varXString = &typeData.enumDvarName;
        LoadXString(false);
    }
    else if (itemType == ITEM_TYPE_NEWS_TICKER)
    {
        if (typeData.ticker)
        {
            typeData.ticker = m_stream.AllocOutOfBlock<newsTickerDef_s>(4u);
            const auto fill = m_stream.LoadWithFill(NEWS_TICKER_WIRE_SIZE);
            fill.Fill(typeData.ticker->feedId, 0u);
            fill.Fill(typeData.ticker->speed, 4u);
            fill.Fill(typeData.ticker->spacing, 8u);
            EndianSwap(typeData.ticker->feedId);
            EndianSwap(typeData.ticker->speed);
            EndianSwap(typeData.ticker->spacing);
        }
    }
    else if (itemType == ITEM_TYPE_TEXT_SCROLL)
    {
        if (typeData.scroll)
        {
            typeData.scroll = m_stream.AllocOutOfBlock<textScrollDef_s>(4u);
            const auto fill = m_stream.LoadWithFill(TEXT_SCROLL_WIRE_SIZE);
            fill.Fill(typeData.scroll->startTime, 0u);
            EndianSwap(typeData.scroll->startTime);
        }
    }
}

void Loader_menuDef_t::LoadListBox(listBoxDef_s& lb)
{
    const auto fill = m_stream.LoadWithFill(LISTBOX_WIRE_SIZE);

    // Xenon: no mousePos; startPos[4]=16 bytes, endPos[4]=16 bytes
    lb.mousePos = 0;
    fill.FillArray(lb.startPos, 0u);
    fill.FillArray(lb.endPos, 16u);
    fill.Fill(lb.drawPadding, 32u);
    fill.Fill(lb.elementWidth, 36u);
    fill.Fill(lb.elementHeight, 40u);
    fill.Fill(lb.elementStyle, 44u);
    fill.Fill(lb.numColumns, 48u);
    fill.FillArray(lb.columnInfo, 52u);
    fill.FillPtr(lb.onDoubleClick, 436u);
    fill.Fill(lb.notselectable, 440u);
    fill.Fill(lb.noScrollBars, 444u);
    fill.Fill(lb.usePaging, 448u);
    fill.FillArray(lb.selectBorder, 452u);
    fill.FillPtr(lb.selectIcon, 468u);
    fill.FillPtr(lb.elementHeightExp, 472u);

    EndianSwap(lb.startPos[0]);
    EndianSwap(lb.endPos[0]);
    EndianSwap(lb.drawPadding);
    EndianSwap(lb.elementWidth);
    EndianSwap(lb.elementHeight);
    EndianSwap(lb.elementStyle);
    EndianSwap(lb.numColumns);
    for (auto& col : lb.columnInfo)
    {
        EndianSwap(col.xpos);
        EndianSwap(col.ypos);
        EndianSwap(col.width);
        EndianSwap(col.height);
        EndianSwap(col.maxChars);
        EndianSwap(col.alignment);
    }
    EndianSwap(lb.onDoubleClick);
    EndianSwap(lb.notselectable);
    EndianSwap(lb.noScrollBars);
    EndianSwap(lb.usePaging);
    for (auto& c : lb.selectBorder)
        EndianSwap(c);
    EndianSwap(lb.selectIcon);
    EndianSwap(lb.elementHeightExp);

    m_stream.AddPointerLookup(&lb.selectIcon, fill.BlockBuffer(468u));
    m_stream.AddPointerLookup(&lb.elementHeightExp, fill.BlockBuffer(472u));

    LoadEventHandlerSetPtr(lb.onDoubleClick);

    if (lb.selectIcon)
    {
        Loader_Material matLoader(m_zone, m_stream, m_context);
        matLoader.Load(reinterpret_cast<IW5Xenon::Material**>(&lb.selectIcon));
    }

    LoadStatementPtr(lb.elementHeightExp);
}

void Loader_menuDef_t::LoadMultiDef(multiDef_s& multi)
{
    const auto fill = m_stream.LoadWithFill(MULTIDEF_WIRE_SIZE);

    for (size_t i = 0; i < 32; ++i)
        fill.FillPtr(multi.dvarList[i], static_cast<size_t>(i * 4u));
    for (size_t i = 0; i < 32; ++i)
        fill.FillPtr(multi.dvarStr[i], 128u + i * 4u);
    fill.FillArray(multi.dvarValue, 256u);
    fill.Fill(multi.count, 384u);
    fill.Fill(multi.strDef, 388u);

    for (auto& s : multi.dvarList)
        EndianSwap(s);
    for (auto& s : multi.dvarStr)
        EndianSwap(s);
    for (auto& v : multi.dvarValue)
        EndianSwap(v);
    EndianSwap(multi.count);
    EndianSwap(multi.strDef);

    varXString = multi.dvarList;
    LoadXStringArray(false, 32u);
    varXString = multi.dvarStr;
    LoadXStringArray(false, 32u);
}

void Loader_menuDef_t::LoadStatement(Statement_s& stmt)
{
    const auto fill = m_stream.LoadWithFill(STATEMENT_WIRE_SIZE);

    fill.Fill(stmt.numEntries, 0u);
    fill.FillPtr(stmt.entries, 4u);
    fill.FillPtr(stmt.supportingData, 8u);

    // persistentState (wire 12..79): the flags tell the game's evaluator how far it may reuse the last result
    // (negative: evaluate once; bit 0: again only when player data changed); the per-client keys, times and
    // results are the state it starts from. Results are kept as their 32-bit wire words.
    fill.Fill(stmt.persistentState.flags, 12u);
    fill.FillArray(stmt.persistentState.playerDataKey, 16u);
    fill.FillArray(stmt.persistentState.lastExecuteTime, 32u);
    for (size_t client = 0; client < std::extent_v<decltype(stmt.persistentState.lastResult)>; ++client)
    {
        auto& result = stmt.persistentState.lastResult[client];
        std::int32_t dataType, value;
        fill.Fill(dataType, 48u + client * 8u);
        fill.Fill(value, 52u + client * 8u);
        EndianSwap(dataType);
        EndianSwap(value);
        result.internals = {};
        result.dataType = static_cast<expDataType>(dataType);
        result.internals.intVal = value;
    }

    EndianSwap(stmt.numEntries);
    EndianSwap(stmt.entries);
    EndianSwap(stmt.supportingData);
    EndianSwap(stmt.persistentState.flags);
    for (auto& key : stmt.persistentState.playerDataKey)
        EndianSwap(key);
    for (auto& time : stmt.persistentState.lastExecuteTime)
        EndianSwap(time);

    m_stream.AddPointerLookup(&stmt, fill.BlockBuffer(0u));
    m_stream.AddPointerLookup(&stmt.supportingData, fill.BlockBuffer(8u));

    if (stmt.entries)
    {
        stmt.entries = m_stream.AllocOutOfBlock<expressionEntry>(4u, stmt.numEntries);
        LoadExpressionEntries(stmt.entries, stmt.numEntries);
    }

    if (stmt.supportingData)
    {
        const auto ptrType = GetZonePointerType(stmt.supportingData);
        if (ptrType == ZonePointerType::FOLLOWING)
        {
            stmt.supportingData = m_stream.AllocOutOfBlock<ExpressionSupportingData>(4u);
            LoadExpressionSupportingData(*stmt.supportingData);
        }
        else
        {
            stmt.supportingData = m_stream.ConvertOffsetToPointerLookup(stmt.supportingData).Expect();
        }
    }
}

void Loader_menuDef_t::LoadStatementPtr(Statement_s*& stmt)
{
    if (!stmt)
        return;
    const auto ptrType = GetZonePointerType(stmt);
    if (ptrType == ZonePointerType::FOLLOWING)
    {
        stmt = m_stream.AllocOutOfBlock<Statement_s>(4u);
        LoadStatement(*stmt);
    }
    else
    {
        stmt = m_stream.ConvertOffsetToPointerLookup(stmt).Expect();
    }
}

void Loader_menuDef_t::LoadExpressionEntries(expressionEntry* entries, const int count)
{
    const auto fill = m_stream.LoadWithFill(static_cast<size_t>(count) * EXPRESSION_ENTRY_WIRE_SIZE);

    for (int i = 0; i < count; ++i)
    {
        const auto offset = static_cast<size_t>(i) * EXPRESSION_ENTRY_WIRE_SIZE;
        auto& entry = entries[i];
        fill.Fill(entry.type, offset + 0u);
        EndianSwap(entry.type);

        if (entry.type == EET_OPERAND)
        {
            fill.Fill(entry.data.operand.dataType, offset + 4u);
            EndianSwap(entry.data.operand.dataType);

            if (entry.data.operand.dataType == VAL_INT)
            {
                fill.Fill(entry.data.operand.internals.intVal, offset + 8u);
                EndianSwap(entry.data.operand.internals.intVal);
            }
            else if (entry.data.operand.dataType == VAL_FLOAT)
            {
                fill.Fill(entry.data.operand.internals.floatVal, offset + 8u);
                EndianSwap(entry.data.operand.internals.floatVal);
            }
            else if (entry.data.operand.dataType == VAL_STRING)
            {
                fill.FillPtr(entry.data.operand.internals.stringVal.string, offset + 8u);
                EndianSwap(entry.data.operand.internals.stringVal.string);
            }
            else if (entry.data.operand.dataType == VAL_FUNCTION)
            {
                fill.FillPtr(entry.data.operand.internals.function, offset + 8u);
                EndianSwap(entry.data.operand.internals.function);
                m_stream.AddPointerLookup(&entry.data.operand.internals.function, fill.BlockBuffer(offset + 8u));
            }
        }
        else
        {
            fill.Fill(entry.data.op, offset + 4u);
            EndianSwap(entry.data.op);
        }
    }

    for (int i = 0; i < count; ++i)
    {
        auto& entry = entries[i];
        if (entry.type == EET_OPERAND)
        {
            if (entry.data.operand.dataType == VAL_STRING)
            {
                varXString = &entry.data.operand.internals.stringVal.string;
                LoadXString(false);
            }
            else if (entry.data.operand.dataType == VAL_FUNCTION)
            {
                if (entry.data.operand.internals.function)
                {
                    const auto ptrType = GetZonePointerType(entry.data.operand.internals.function);
                    if (ptrType == ZonePointerType::FOLLOWING)
                    {
                        entry.data.operand.internals.function = m_stream.AllocOutOfBlock<Statement_s>(4u);
                        LoadStatement(*entry.data.operand.internals.function);
                    }
                    else
                    {
                        entry.data.operand.internals.function = m_stream.ConvertOffsetToPointerLookup(entry.data.operand.internals.function).Expect();
                    }
                }
            }
        }
    }
}

void Loader_menuDef_t::LoadExpressionSupportingData(ExpressionSupportingData& data)
{
    const auto fill = m_stream.LoadWithFill(EXPRESSION_SUPPORTING_DATA_WIRE_SIZE);

    fill.Fill(data.uifunctions.totalFunctions, 0u);
    fill.FillPtr(data.uifunctions.functions, 4u);
    fill.Fill(data.staticDvarList.numStaticDvars, 8u);
    fill.FillPtr(data.staticDvarList.staticDvars, 12u);
    fill.Fill(data.uiStrings.totalStrings, 16u);
    fill.FillPtr(data.uiStrings.strings, 20u);

    EndianSwap(data.uifunctions.totalFunctions);
    EndianSwap(data.uifunctions.functions);
    EndianSwap(data.staticDvarList.numStaticDvars);
    EndianSwap(data.staticDvarList.staticDvars);
    EndianSwap(data.uiStrings.totalStrings);
    EndianSwap(data.uiStrings.strings);

    m_stream.AddPointerLookup(&data, fill.BlockBuffer(0u));

    LoadUIFunctionList(data.uifunctions);
    LoadStaticDvarList(data.staticDvarList);
    LoadStringList(data.uiStrings);
}

void Loader_menuDef_t::LoadUIFunctionList(UIFunctionList& list)
{
    if (!list.functions)
        return;

    const auto ptrType = GetZonePointerType(list.functions);
    if (ptrType == ZonePointerType::FOLLOWING)
    {
        const auto count = static_cast<size_t>(list.totalFunctions);
        list.functions = m_stream.AllocOutOfBlock<Statement_s*>(4u, count);
        const auto ptrFill = m_stream.LoadWithFill(4u * count);
        for (size_t i = 0; i < count; ++i)
        {
            ptrFill.FillPtr(list.functions[i], 4u * i);
            EndianSwap(list.functions[i]);
            m_stream.AddPointerLookup(&list.functions[i], ptrFill.BlockBuffer(4u * i));
        }
        for (size_t i = 0; i < count; ++i)
            LoadStatementPtr(list.functions[i]);
    }
    else
    {
        list.functions = static_cast<Statement_s**>(
            m_stream.ConvertOffsetToPointerLookup(list.functions).OrNulled(4u * list.totalFunctions, sizeof(Statement_s*) * list.totalFunctions, m_memory));
    }
}

void Loader_menuDef_t::LoadStaticDvarList(StaticDvarList& list)
{
    if (!list.staticDvars)
        return;

    const auto count = static_cast<size_t>(list.numStaticDvars);
    list.staticDvars = m_stream.AllocOutOfBlock<StaticDvar*>(4u, count);
    const auto ptrFill = m_stream.LoadWithFill(4u * count);
    for (size_t i = 0; i < count; ++i)
    {
        ptrFill.FillPtr(list.staticDvars[i], 4u * i);
        EndianSwap(list.staticDvars[i]);
    }
    for (size_t i = 0; i < count; ++i)
    {
        if (list.staticDvars[i])
        {
            list.staticDvars[i] = m_stream.AllocOutOfBlock<StaticDvar>(4u);
            const auto fill = m_stream.LoadWithFill(STATIC_DVAR_WIRE_SIZE);
            fill.FillPtr(list.staticDvars[i]->dvar, 0u);
            fill.FillPtr(list.staticDvars[i]->dvarName, 4u);
            EndianSwap(list.staticDvars[i]->dvar);
            EndianSwap(list.staticDvars[i]->dvarName);
            varXString = static_cast<const char**>(static_cast<void*>(&list.staticDvars[i]->dvarName));
            LoadXString(false);
        }
    }
}

void Loader_menuDef_t::LoadStringList(StringList& list)
{
    if (!list.strings)
        return;

    const auto count = static_cast<size_t>(list.totalStrings);
    list.strings = m_stream.AllocOutOfBlock<const char*>(4u, count);
    varXString = list.strings;
    // Read the pointer array with endian swap, then resolve strings
    const auto ptrFill = m_stream.LoadWithFill(4u * count);
    for (size_t i = 0; i < count; ++i)
    {
        ptrFill.FillPtr(list.strings[i], 4u * i);
        EndianSwap(list.strings[i]);
        m_stream.AddPointerLookup(&list.strings[i], ptrFill.BlockBuffer(4u * i));
    }
    LoadXStringArray(false, count);
}

void Loader_menuDef_t::LoadEventHandlerSetPtr(MenuEventHandlerSet*& set)
{
    if (!set)
        return;
    set = m_stream.AllocOutOfBlock<MenuEventHandlerSet>(4u);
    LoadEventHandlerSet(*set);
}

void Loader_menuDef_t::LoadEventHandlerSet(MenuEventHandlerSet& set)
{
    const auto fill = m_stream.LoadWithFill(EVENT_HANDLER_SET_WIRE_SIZE);
    fill.Fill(set.eventHandlerCount, 0u);
    fill.FillPtr(set.eventHandlers, 4u);
    EndianSwap(set.eventHandlerCount);
    EndianSwap(set.eventHandlers);

    if (!set.eventHandlers)
        return;

    const auto count = static_cast<size_t>(set.eventHandlerCount);
    set.eventHandlers = m_stream.AllocOutOfBlock<MenuEventHandler*>(4u, count);
    const auto ptrFill = m_stream.LoadWithFill(4u * count);
    for (size_t i = 0; i < count; ++i)
    {
        ptrFill.FillPtr(set.eventHandlers[i], 4u * i);
        EndianSwap(set.eventHandlers[i]);
    }
    for (size_t i = 0; i < count; ++i)
    {
        if (set.eventHandlers[i])
        {
            set.eventHandlers[i] = m_stream.AllocOutOfBlock<MenuEventHandler>(4u);
            LoadEventHandler(*set.eventHandlers[i]);
        }
    }
}

void Loader_menuDef_t::LoadEventHandler(MenuEventHandler& handler)
{
    const auto fill = m_stream.LoadWithFill(EVENT_HANDLER_WIRE_SIZE);

    // EventData union at offset 0, eventType at offset 4
    // Read eventType first to determine the union
    fill.Fill(handler.eventType, 4u);
    // eventType is unsigned char — no EndianSwap needed for single byte

    if (handler.eventType == EVENT_UNCONDITIONAL)
    {
        fill.FillPtr(handler.eventData.unconditionalScript, 0u);
        EndianSwap(handler.eventData.unconditionalScript);
    }
    else if (handler.eventType == EVENT_IF)
    {
        fill.FillPtr(handler.eventData.conditionalScript, 0u);
        EndianSwap(handler.eventData.conditionalScript);
    }
    else if (handler.eventType == EVENT_ELSE)
    {
        fill.FillPtr(handler.eventData.elseScript, 0u);
        EndianSwap(handler.eventData.elseScript);
    }
    else if (handler.eventType == EVENT_SET_LOCAL_VAR_BOOL || handler.eventType == EVENT_SET_LOCAL_VAR_INT || handler.eventType == EVENT_SET_LOCAL_VAR_FLOAT
             || handler.eventType == EVENT_SET_LOCAL_VAR_STRING)
    {
        fill.FillPtr(handler.eventData.setLocalVarData, 0u);
        EndianSwap(handler.eventData.setLocalVarData);
    }

    // Follow pointers
    if (handler.eventType == EVENT_UNCONDITIONAL)
    {
        varXString = &handler.eventData.unconditionalScript;
        LoadXString(false);
    }
    else if (handler.eventType == EVENT_IF)
    {
        if (handler.eventData.conditionalScript)
        {
            handler.eventData.conditionalScript = m_stream.AllocOutOfBlock<ConditionalScript>(4u);
            LoadConditionalScript(*handler.eventData.conditionalScript);
        }
    }
    else if (handler.eventType == EVENT_ELSE)
    {
        if (handler.eventData.elseScript)
        {
            handler.eventData.elseScript = m_stream.AllocOutOfBlock<MenuEventHandlerSet>(4u);
            LoadEventHandlerSet(*handler.eventData.elseScript);
        }
    }
    else if (handler.eventType == EVENT_SET_LOCAL_VAR_BOOL || handler.eventType == EVENT_SET_LOCAL_VAR_INT || handler.eventType == EVENT_SET_LOCAL_VAR_FLOAT
             || handler.eventType == EVENT_SET_LOCAL_VAR_STRING)
    {
        if (handler.eventData.setLocalVarData)
        {
            handler.eventData.setLocalVarData = m_stream.AllocOutOfBlock<SetLocalVarData>(4u);
            LoadSetLocalVarData(*handler.eventData.setLocalVarData);
        }
    }
}

void Loader_menuDef_t::LoadConditionalScript(ConditionalScript& cond)
{
    const auto fill = m_stream.LoadWithFill(CONDITIONAL_SCRIPT_WIRE_SIZE);
    fill.FillPtr(cond.eventHandlerSet, 0u);
    fill.FillPtr(cond.eventExpression, 4u);
    EndianSwap(cond.eventHandlerSet);
    EndianSwap(cond.eventExpression);
    m_stream.AddPointerLookup(&cond.eventExpression, fill.BlockBuffer(4u));

    LoadStatementPtr(cond.eventExpression);

    if (cond.eventHandlerSet)
    {
        cond.eventHandlerSet = m_stream.AllocOutOfBlock<MenuEventHandlerSet>(4u);
        LoadEventHandlerSet(*cond.eventHandlerSet);
    }
}

void Loader_menuDef_t::LoadSetLocalVarData(SetLocalVarData& data)
{
    const auto fill = m_stream.LoadWithFill(SET_LOCAL_VAR_DATA_WIRE_SIZE);
    fill.FillPtr(data.localVarName, 0u);
    fill.FillPtr(data.expression, 4u);
    EndianSwap(data.localVarName);
    EndianSwap(data.expression);
    m_stream.AddPointerLookup(&data.expression, fill.BlockBuffer(4u));

    varXString = &data.localVarName;
    LoadXString(false);

    LoadStatementPtr(data.expression);
}

void Loader_menuDef_t::LoadItemKeyHandler(ItemKeyHandler& handler)
{
    const auto fill = m_stream.LoadWithFill(ITEM_KEY_HANDLER_WIRE_SIZE);
    fill.Fill(handler.key, 0u);
    fill.FillPtr(handler.action, 4u);
    fill.FillPtr(handler.next, 8u);
    EndianSwap(handler.key);
    EndianSwap(handler.action);
    EndianSwap(handler.next);

    LoadEventHandlerSetPtr(handler.action);

    if (handler.next)
    {
        handler.next = m_stream.AllocOutOfBlock<ItemKeyHandler>(4u);
        LoadItemKeyHandler(*handler.next);
    }
}

void Loader_menuDef_t::LoadItemFloatExpressions(ItemFloatExpression* exprs, const int count)
{
    const auto fill = m_stream.LoadWithFill(static_cast<size_t>(count) * ITEM_FLOAT_EXPRESSION_WIRE_SIZE);

    for (int i = 0; i < count; ++i)
    {
        const auto offset = static_cast<size_t>(i) * ITEM_FLOAT_EXPRESSION_WIRE_SIZE;
        fill.Fill(exprs[i].target, offset + 0u);
        fill.FillPtr(exprs[i].expression, offset + 4u);
        EndianSwap(exprs[i].target);
        EndianSwap(exprs[i].expression);
        m_stream.AddPointerLookup(&exprs[i].expression, fill.BlockBuffer(offset + 4u));
    }

    for (int i = 0; i < count; ++i)
        LoadStatementPtr(exprs[i].expression);
}
