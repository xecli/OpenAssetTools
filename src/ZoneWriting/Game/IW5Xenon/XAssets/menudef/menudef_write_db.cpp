#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterCommonIW5Xenon.h"
#include "Game/IW5Xenon/ContentWriterIW5Xenon.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/XModelRecordIW5Xenon.h"
#include "Game/IW5Xenon/ZoneConstantsIW5Xenon.h"

#include <cstring>

using namespace IW5Xenon;
using namespace IW5Xenon::WriterCommon;

// ============================================================
// Menus (menuDef_t, MenuList). Mirrors Loader_menuDef_t field by field: the
// loader keeps PC (IW5) host structs and no source bytes, and keeps only the
// first element of the Xenon per-local-client arrays (dynamicFlags, cursor,
// transitions, textRect, startPos/endPos); every stock zone stores the same
// value for each of the four local clients, so the first one is written to
// all four (split-screen players 2 to 4 read their own copy). Other
// run-time fields are written as zero, an item's parent word as MenuItemParentIW5Xenon.h describes. Every struct is preceded by Align(4) where the loader
// calls AllocOutOfBlock(4). Statements and their supporting data may alias
// (the loader registers lookups for them); everything else is inline.
// ============================================================

namespace
{
    constexpr size_t MENUDEF_WIRE = 188u;
    constexpr size_t MENUDATA_WIRE = 512u;
    constexpr size_t ITEMDEF_WIRE = 468u;
    constexpr size_t STATEMENT_WIRE = 80u;
    constexpr size_t EXPRESSION_ENTRY_WIRE = 12u;
    constexpr size_t SUPPORTING_DATA_WIRE = 24u;
    constexpr size_t LISTBOX_WIRE = 476u;
    constexpr size_t EDITFIELD_WIRE = 32u;
    constexpr size_t MULTIDEF_WIRE = 392u;

    void WriteRect(uint8_t* d, const size_t offset, const IW5::rectDef_s& rect)
    {
        WriteBEFloat(d, offset, rect.x);
        WriteBEFloat(d, offset + 4, rect.y);
        WriteBEFloat(d, offset + 8, rect.w);
        WriteBEFloat(d, offset + 12, rect.h);
        d[offset + 16] = rect.horzAlign;
        d[offset + 17] = rect.vertAlign;
    }

    void WriteColor(uint8_t* d, const size_t offset, const float (&color)[4])
    {
        for (size_t i = 0; i < 4; ++i)
            WriteBEFloat(d, offset + i * 4, color[i]);
    }

    // windowDef_t, 176 bytes; pointers (name, group, background) are written by WriteWindowChildren.
    void WriteWindowRoot(uint8_t* d, const size_t base, const IW5::windowDef_t& window)
    {
        WriteRect(d, base + 4, window.rect);
        WriteRect(d, base + 24, window.rectClient);
        WriteBE32S(d, base + 48, window.style);
        WriteBE32S(d, base + 52, window.border);
        WriteBE32S(d, base + 56, window.ownerDraw);
        WriteBE32(d, base + 60, window.ownerDrawFlags);
        WriteBEFloat(d, base + 64, window.borderSize);
        WriteBE32(d, base + 68, window.staticFlags);
        for (size_t client = 0; client < 4u; ++client)
            WriteBE32(d, base + 72 + client * 4u, window.dynamicFlags[0]);
        WriteBE32S(d, base + 88, window.nextTime);
        WriteColor(d, base + 92, window.foreColor);
        WriteColor(d, base + 108, window.backColor);
        WriteColor(d, base + 124, window.borderColor);
        WriteColor(d, base + 140, window.outlineColor);
        WriteColor(d, base + 156, window.disableColor);
    }

    void WriteTransition(uint8_t* d, const size_t offset, const IW5::menuTransition& t)
    {
        WriteBE32S(d, offset, t.transitionType);
        WriteBE32S(d, offset + 4, t.startTime);
        WriteBEFloat(d, offset + 8, t.startVal);
        WriteBEFloat(d, offset + 12, t.endVal);
        WriteBEFloat(d, offset + 16, t.time);
        WriteBE32S(d, offset + 20, t.endTriggerType);
    }

    bool IsEditFieldType(const int type)
    {
        return type == IW5::ITEM_TYPE_TEXT || type == IW5::ITEM_TYPE_EDITFIELD || type == IW5::ITEM_TYPE_NUMERICFIELD || type == IW5::ITEM_TYPE_SLIDER
               || type == IW5::ITEM_TYPE_YESNO || type == IW5::ITEM_TYPE_BIND || type == IW5::ITEM_TYPE_VALIDFILEFIELD || type == IW5::ITEM_TYPE_DECIMALFIELD
               || type == IW5::ITEM_TYPE_UPREDITFIELD || type == IW5::ITEM_TYPE_EMAILFIELD || type == IW5::ITEM_TYPE_PASSWORDFIELD;
    }

    // Whether an item type has type data; the loader reads the word of any other type as it is stored.
    bool ItemTypeHasTypeData(const int type)
    {
        return type == IW5::ITEM_TYPE_LISTBOX || IsEditFieldType(type) || type == IW5::ITEM_TYPE_MULTI || type == IW5::ITEM_TYPE_DVARENUM
               || type == IW5::ITEM_TYPE_NEWS_TICKER || type == IW5::ITEM_TYPE_TEXT_SCROLL;
    }
} // namespace

void ContentWriter::WriteMenuString(const char* const& value, ZoneOutputOffset ptrWritten)
{
    varXString = const_cast<const char**>(&value);
    varXStringWritten = ptrWritten;
    WriteXString(false);
}

void ContentWriter::WriteWindowChildren(const IW5::windowDef_t& window, ZoneOutputOffset windowOffset)
{
    WriteMenuString(window.name, windowOffset);
    WriteMenuString(window.group, windowOffset.AtOffset(44));
    WriteAssetPtr_Material(reinterpret_cast<Material*>(window.background), windowOffset.AtOffset(172));
}

void ContentWriter::WriteStatementPtr(IW5::Statement_s* statement, ZoneOutputOffset ptrWritten)
{
    if (!statement || !m_stream->ReusableShouldWrite(statement, ptrWritten))
        return;
    m_stream->Align(4);
    m_stream->ReusableAddOffset(statement);
    m_stream->MarkFollowing(ptrWritten);
    const auto fill = m_stream->WriteWithFill(STATEMENT_WIRE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, STATEMENT_WIRE);
    WriteBE32S(d, 0, statement->numEntries);
    // persistentState, as the loader reads it: flags, per-client player data keys, times and results.
    const auto& state = statement->persistentState;
    WriteBE32S(d, 12, state.flags);
    for (size_t client = 0; client < 4u; ++client)
    {
        WriteBE32S(d, 16 + client * 4u, state.playerDataKey[client]);
        WriteBE32S(d, 32 + client * 4u, state.lastExecuteTime[client]);
        WriteBE32S(d, 48 + client * 8u, state.lastResult[client].dataType);
        WriteBE32S(d, 52 + client * 8u, state.lastResult[client].internals.intVal);
    }

    if (statement->entries && statement->numEntries > 0)
    {
        const auto count = static_cast<size_t>(statement->numEntries);
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(4));
        const auto efill = m_stream->WriteWithFill(count * EXPRESSION_ENTRY_WIRE);
        auto* ed = static_cast<uint8_t*>(efill.Offset().Offset());
        std::memset(ed, 0, count * EXPRESSION_ENTRY_WIRE);
        for (size_t i = 0; i < count; ++i)
        {
            const auto& entry = statement->entries[i];
            const auto o = i * EXPRESSION_ENTRY_WIRE;
            WriteBE32S(ed, o, entry.type);
            if (entry.type == IW5::EET_OPERAND)
            {
                const auto& operand = entry.data.operand;
                WriteBE32S(ed, o + 4, operand.dataType);
                if (operand.dataType == IW5::VAL_INT)
                    WriteBE32S(ed, o + 8, operand.internals.intVal);
                else if (operand.dataType == IW5::VAL_FLOAT)
                    WriteBEFloat(ed, o + 8, operand.internals.floatVal);
            }
            else
                WriteBE32S(ed, o + 4, entry.data.op);
        }
        for (size_t i = 0; i < count; ++i)
        {
            const auto& entry = statement->entries[i];
            if (entry.type != IW5::EET_OPERAND)
                continue;
            if (entry.data.operand.dataType == IW5::VAL_STRING)
                WriteMenuString(entry.data.operand.internals.stringVal.string, efill.Offset().AtOffset(i * EXPRESSION_ENTRY_WIRE + 8));
            else if (entry.data.operand.dataType == IW5::VAL_FUNCTION)
                WriteStatementPtr(entry.data.operand.internals.function, efill.Offset().AtOffset(i * EXPRESSION_ENTRY_WIRE + 8));
        }
    }

    if (statement->supportingData && m_stream->ReusableShouldWrite(statement->supportingData, fill.Offset().AtOffset(8)))
        WriteSupportingData(*statement->supportingData, fill.Offset().AtOffset(8));
}

void ContentWriter::WriteSupportingData(IW5::ExpressionSupportingData& data, ZoneOutputOffset ptrWritten)
{
    m_stream->Align(4);
    m_stream->ReusableAddOffset(&data);
    m_stream->MarkFollowing(ptrWritten);
    const auto fill = m_stream->WriteWithFill(SUPPORTING_DATA_WIRE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, SUPPORTING_DATA_WIRE);
    WriteBE32S(d, 0, data.uifunctions.totalFunctions);
    WriteBE32S(d, 8, data.staticDvarList.numStaticDvars);
    WriteBE32S(d, 16, data.uiStrings.totalStrings);

    if (data.uifunctions.functions && data.uifunctions.totalFunctions > 0)
    {
        const auto count = static_cast<size_t>(data.uifunctions.totalFunctions);
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(4));
        const auto ffill = m_stream->WriteWithFill(count * 4u);
        std::memset(ffill.Offset().Offset(), 0, count * 4u);
        for (size_t i = 0; i < count; ++i)
            WriteStatementPtr(data.uifunctions.functions[i], ffill.Offset().AtOffset(i * 4u));
    }
    if (data.staticDvarList.staticDvars && data.staticDvarList.numStaticDvars > 0)
    {
        const auto count = static_cast<size_t>(data.staticDvarList.numStaticDvars);
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(12));
        const auto pfill = m_stream->WriteWithFill(count * 4u);
        std::memset(pfill.Offset().Offset(), 0, count * 4u);
        for (size_t i = 0; i < count; ++i)
        {
            const auto* dvar = data.staticDvarList.staticDvars[i];
            if (!dvar)
                continue;
            m_stream->Align(4);
            m_stream->MarkFollowing(pfill.Offset().AtOffset(i * 4u));
            const auto dfill = m_stream->WriteWithFill(8u);
            std::memset(dfill.Offset().Offset(), 0, 8u); // dvar pointer is resolved at runtime
            const char* dvarName = dvar->dvarName;
            WriteMenuString(dvarName, dfill.Offset().AtOffset(4));
        }
    }
    if (data.uiStrings.strings && data.uiStrings.totalStrings > 0)
    {
        const auto count = static_cast<size_t>(data.uiStrings.totalStrings);
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(20));
        const auto sfill = m_stream->WriteWithFill(count * 4u);
        std::memset(sfill.Offset().Offset(), 0, count * 4u);
        varXString = data.uiStrings.strings;
        varXStringWritten = sfill.Offset();
        WriteBigEndianXStringArray(false, count);
    }
}

void ContentWriter::WriteEventHandlerSet(const IW5::MenuEventHandlerSet& set, ZoneOutputOffset ptrWritten)
{
    m_stream->Align(4);
    m_stream->MarkFollowing(ptrWritten);
    const auto fill = m_stream->WriteWithFill(8u);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, 8u);
    WriteBE32S(d, 0, set.eventHandlerCount);
    if (!set.eventHandlers || set.eventHandlerCount <= 0)
        return;

    const auto count = static_cast<size_t>(set.eventHandlerCount);
    m_stream->Align(4);
    m_stream->MarkFollowing(fill.Offset().AtOffset(4));
    const auto pfill = m_stream->WriteWithFill(count * 4u);
    std::memset(pfill.Offset().Offset(), 0, count * 4u);
    for (size_t i = 0; i < count; ++i)
    {
        const auto* handler = set.eventHandlers[i];
        if (!handler)
            continue;
        m_stream->Align(4);
        m_stream->MarkFollowing(pfill.Offset().AtOffset(i * 4u));
        const auto hfill = m_stream->WriteWithFill(8u);
        auto* hd = static_cast<uint8_t*>(hfill.Offset().Offset());
        std::memset(hd, 0, 8u);
        hd[4] = static_cast<uint8_t>(handler->eventType);
        const auto unionOffset = hfill.Offset();
        switch (handler->eventType)
        {
        case IW5::EVENT_UNCONDITIONAL:
            WriteMenuString(handler->eventData.unconditionalScript, unionOffset);
            break;
        case IW5::EVENT_IF:
            if (const auto* script = handler->eventData.conditionalScript)
            {
                m_stream->Align(4);
                m_stream->MarkFollowing(unionOffset);
                const auto cfill = m_stream->WriteWithFill(8u);
                std::memset(cfill.Offset().Offset(), 0, 8u);
                WriteStatementPtr(script->eventExpression, cfill.Offset().AtOffset(4));
                if (script->eventHandlerSet)
                    WriteEventHandlerSet(*script->eventHandlerSet, cfill.Offset());
            }
            break;
        case IW5::EVENT_ELSE:
            if (handler->eventData.elseScript)
                WriteEventHandlerSet(*handler->eventData.elseScript, unionOffset);
            break;
        case IW5::EVENT_SET_LOCAL_VAR_BOOL:
        case IW5::EVENT_SET_LOCAL_VAR_INT:
        case IW5::EVENT_SET_LOCAL_VAR_FLOAT:
        case IW5::EVENT_SET_LOCAL_VAR_STRING:
            if (const auto* local = handler->eventData.setLocalVarData)
            {
                m_stream->Align(4);
                m_stream->MarkFollowing(unionOffset);
                const auto lfill = m_stream->WriteWithFill(8u);
                std::memset(lfill.Offset().Offset(), 0, 8u);
                WriteMenuString(local->localVarName, lfill.Offset());
                WriteStatementPtr(local->expression, lfill.Offset().AtOffset(4));
            }
            break;
        default:
            break;
        }
    }
}

void ContentWriter::WriteEventHandlerSetPtr(const IW5::MenuEventHandlerSet* set, ZoneOutputOffset ptrWritten)
{
    if (set)
        WriteEventHandlerSet(*set, ptrWritten);
}

void ContentWriter::WriteItemKeyHandler(const IW5::ItemKeyHandler& handler, ZoneOutputOffset ptrWritten)
{
    m_stream->Align(4);
    m_stream->MarkFollowing(ptrWritten);
    const auto fill = m_stream->WriteWithFill(12u);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, 12u);
    WriteBE32S(d, 0, handler.key);
    WriteEventHandlerSetPtr(handler.action, fill.Offset().AtOffset(4));
    if (handler.next)
        WriteItemKeyHandler(*handler.next, fill.Offset().AtOffset(8));
}

void ContentWriter::WriteMenuData(const IW5::menuData_t& data, ZoneOutputOffset ptrWritten)
{
    m_stream->Align(4);
    m_stream->MarkFollowing(ptrWritten);
    const auto fill = m_stream->WriteWithFill(MENUDATA_WIRE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, MENUDATA_WIRE);
    WriteBE32S(d, 0, data.fullScreen);
    WriteBE32S(d, 4, data.fadeCycle);
    WriteBEFloat(d, 8, data.fadeClamp);
    WriteBEFloat(d, 12, data.fadeAmount);
    WriteBEFloat(d, 16, data.fadeInAmount);
    WriteBEFloat(d, 20, data.blurRadius);
    WriteColor(d, 60, data.focusColor);
    for (size_t client = 0; client < 4u; ++client)
    {
        WriteBE32S(d, 104 + client * 4u, data.cursorItem[0]);
        WriteTransition(d, 120 + client * 24u, data.scaleTransition[0]);
        WriteTransition(d, 216 + client * 24u, data.alphaTransition[0]);
        WriteTransition(d, 312 + client * 24u, data.xTransition[0]);
        WriteTransition(d, 408 + client * 24u, data.yTransition[0]);
    }
    d[508] = data.priority;

    const auto at = [&](const size_t offset)
    {
        return fill.Offset().AtOffset(offset);
    };
    if (data.expressionData && m_stream->ReusableShouldWrite(data.expressionData, at(504)))
        WriteSupportingData(*data.expressionData, at(504));
    WriteEventHandlerSetPtr(data.onOpen, at(24));
    WriteEventHandlerSetPtr(data.onCloseRequest, at(28));
    WriteEventHandlerSetPtr(data.onClose, at(32));
    WriteEventHandlerSetPtr(data.onESC, at(36));
    WriteEventHandlerSetPtr(data.onFocusDueToClose, at(40));
    if (data.onKey)
        WriteItemKeyHandler(*data.onKey, at(44));
    WriteStatementPtr(data.visibleExp, at(48));
    WriteMenuString(data.allowedBinding, at(52));
    WriteMenuString(data.soundName, at(56));
    WriteStatementPtr(data.rectXExp, at(76));
    WriteStatementPtr(data.rectYExp, at(80));
    WriteStatementPtr(data.rectWExp, at(84));
    WriteStatementPtr(data.rectHExp, at(88));
    WriteStatementPtr(data.openSoundExp, at(92));
    WriteStatementPtr(data.closeSoundExp, at(96));
    WriteStatementPtr(data.soundLoopExp, at(100));
}

void ContentWriter::WriteItemTypeData(const IW5::itemDef_s& item, ZoneOutputOffset ptrWritten)
{
    const auto& typeData = item.typeData;
    if (item.type == IW5::ITEM_TYPE_LISTBOX)
    {
        const auto* lb = typeData.listBox;
        if (!lb)
            return;
        m_stream->Align(4);
        m_stream->MarkFollowing(ptrWritten);
        const auto fill = m_stream->WriteWithFill(LISTBOX_WIRE);
        auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
        std::memset(d, 0, LISTBOX_WIRE);
        for (size_t client = 0; client < 4u; ++client)
        {
            WriteBE32S(d, client * 4u, lb->startPos[0]);
            WriteBE32S(d, 16 + client * 4u, lb->endPos[0]);
        }
        WriteBE32S(d, 32, lb->drawPadding);
        WriteBEFloat(d, 36, lb->elementWidth);
        WriteBEFloat(d, 40, lb->elementHeight);
        WriteBE32S(d, 44, lb->elementStyle);
        WriteBE32S(d, 48, lb->numColumns);
        for (size_t i = 0; i < 16; ++i)
        {
            const auto& col = lb->columnInfo[i];
            const auto o = 52 + i * 24;
            WriteBE32S(d, o, col.xpos);
            WriteBE32S(d, o + 4, col.ypos);
            WriteBE32S(d, o + 8, col.width);
            WriteBE32S(d, o + 12, col.height);
            WriteBE32S(d, o + 16, col.maxChars);
            WriteBE32S(d, o + 20, col.alignment);
        }
        WriteBE32S(d, 440, lb->notselectable);
        WriteBE32S(d, 444, lb->noScrollBars);
        WriteBE32S(d, 448, lb->usePaging);
        WriteColor(d, 452, lb->selectBorder);
        WriteEventHandlerSetPtr(lb->onDoubleClick, fill.Offset().AtOffset(436));
        WriteAssetPtr_Material(reinterpret_cast<Material*>(lb->selectIcon), fill.Offset().AtOffset(468));
        WriteStatementPtr(lb->elementHeightExp, fill.Offset().AtOffset(472));
    }
    else if (IsEditFieldType(item.type))
    {
        const auto* ef = typeData.editField;
        if (!ef)
            return;
        m_stream->Align(4);
        m_stream->MarkFollowing(ptrWritten);
        const auto fill = m_stream->WriteWithFill(EDITFIELD_WIRE);
        auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
        WriteBEFloat(d, 0, ef->minVal);
        WriteBEFloat(d, 4, ef->maxVal);
        WriteBEFloat(d, 8, ef->stepVal);
        WriteBEFloat(d, 12, ef->range);
        WriteBE32S(d, 16, ef->maxChars);
        WriteBE32S(d, 20, ef->maxCharsGotoNext);
        WriteBE32S(d, 24, ef->maxPaintChars);
        WriteBE32S(d, 28, ef->paintOffset);
    }
    else if (item.type == IW5::ITEM_TYPE_MULTI)
    {
        const auto* multi = typeData.multi;
        if (!multi)
            return;
        m_stream->Align(4);
        m_stream->MarkFollowing(ptrWritten);
        const auto fill = m_stream->WriteWithFill(MULTIDEF_WIRE);
        auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
        std::memset(d, 0, MULTIDEF_WIRE);
        for (size_t i = 0; i < 32; ++i)
            WriteBEFloat(d, 256 + i * 4, multi->dvarValue[i]);
        WriteBE32S(d, 384, multi->count);
        WriteBE32S(d, 388, multi->strDef);
        varXString = const_cast<const char**>(multi->dvarList);
        varXStringWritten = fill.Offset();
        WriteBigEndianXStringArray(false, 32u);
        varXString = const_cast<const char**>(multi->dvarStr);
        varXStringWritten = fill.Offset().AtOffset(128);
        WriteBigEndianXStringArray(false, 32u);
    }
    else if (item.type == IW5::ITEM_TYPE_DVARENUM)
        WriteMenuString(typeData.enumDvarName, ptrWritten);
    else if (item.type == IW5::ITEM_TYPE_NEWS_TICKER)
    {
        const auto* ticker = typeData.ticker;
        if (!ticker)
            return;
        m_stream->Align(4);
        m_stream->MarkFollowing(ptrWritten);
        const auto fill = m_stream->WriteWithFill(12u);
        auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
        WriteBE32S(d, 0, ticker->feedId);
        WriteBE32S(d, 4, ticker->speed);
        WriteBE32S(d, 8, ticker->spacing);
    }
    else if (item.type == IW5::ITEM_TYPE_TEXT_SCROLL)
    {
        const auto* scroll = typeData.scroll;
        if (!scroll)
            return;
        m_stream->Align(4);
        m_stream->MarkFollowing(ptrWritten);
        const auto fill = m_stream->WriteWithFill(4u);
        WriteBE32S(fill.Offset().Offset(), 0, scroll->startTime);
    }
}

void ContentWriter::WriteItemDef(const IW5::itemDef_s& item, const IW5::menuDef_t& menu, ZoneOutputOffset ptrWritten)
{
    m_stream->Align(4);
    m_stream->MarkFollowing(ptrWritten);
    const auto fill = m_stream->WriteWithFill(ITEMDEF_WIRE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, ITEMDEF_WIRE);
    WriteWindowRoot(d, 0, item.window);
    for (size_t client = 0; client < 4u; ++client)
        WriteRect(d, 176 + client * 20u, item.textRect[0]);
    WriteBE32S(d, 256, item.type);
    WriteBE32S(d, 260, item.dataType);
    WriteBE32S(d, 264, item.alignment);
    WriteBE32S(d, 268, item.fontEnum);
    WriteBE32S(d, 272, item.textAlignMode);
    WriteBEFloat(d, 276, item.textalignx);
    WriteBEFloat(d, 280, item.textaligny);
    WriteBEFloat(d, 284, item.textscale);
    WriteBE32S(d, 288, item.textStyle);
    WriteBE32(d, 308, IW5Xenon::menu_item_parent::StoredWord(item, menu));
    WriteBE32S(d, 292, item.gameMsgWindowIndex);
    WriteBE32S(d, 296, item.gameMsgWindowMode);
    WriteBE32(d, 304, item.itemFlags);
    WriteBE32S(d, 368, item.dvarFlags);
    WriteBEFloat(d, 376, item.special);
    for (size_t client = 0; client < 4u; ++client)
        WriteBE32S(d, 380 + client * 4u, item.cursorPos[0]);
    WriteBE32S(d, 400, item.floatExpressionCount);
    WriteColor(d, 424, item.glowColor);
    d[440] = item.decayActive ? 1u : 0u;
    WriteBE32S(d, 444, item.fxBirthTime);
    WriteBE32S(d, 448, item.fxLetterTime);
    WriteBE32S(d, 452, item.fxDecayStartTime);
    WriteBE32S(d, 456, item.fxDecayDuration);
    WriteBE32S(d, 460, item.lastSoundPlayedTime);
    // An item type without type data keeps the word the loader read there (stock owner draw items hold leftover values).
    if (!ItemTypeHasTypeData(item.type))
        WriteBE32(d, 396, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(item.typeData.data)));

    const auto at = [&](const size_t offset)
    {
        return fill.Offset().AtOffset(offset);
    };
    WriteWindowChildren(item.window, fill.Offset());
    WriteMenuString(item.text, at(300));
    WriteEventHandlerSetPtr(item.mouseEnterText, at(312));
    WriteEventHandlerSetPtr(item.mouseExitText, at(316));
    WriteEventHandlerSetPtr(item.mouseEnter, at(320));
    WriteEventHandlerSetPtr(item.mouseExit, at(324));
    WriteEventHandlerSetPtr(item.action, at(328));
    WriteEventHandlerSetPtr(item.onAccept, at(332));
    WriteEventHandlerSetPtr(item.onFocus, at(336));
    WriteEventHandlerSetPtr(item.hasFocus, at(340));
    WriteEventHandlerSetPtr(item.leaveFocus, at(344));
    WriteMenuString(item.dvar, at(348));
    WriteMenuString(item.dvarTest, at(352));
    if (item.onKey)
        WriteItemKeyHandler(*item.onKey, at(356));
    WriteMenuString(item.enableDvar, at(360));
    WriteMenuString(item.localVar, at(364));
    WriteAssetPtr_Sound(reinterpret_cast<Sound*>(item.focusSound), at(372));
    WriteItemTypeData(item, at(396));
    // Stock items point at their float expression array also when it is empty; the loader reads it the same way.
    if (item.floatExpressions && item.floatExpressionCount <= 0)
    {
        m_stream->Align(4);
        m_stream->MarkFollowing(at(404));
    }
    else if (item.floatExpressions)
    {
        const auto count = static_cast<size_t>(item.floatExpressionCount);
        m_stream->Align(4);
        m_stream->MarkFollowing(at(404));
        const auto efill = m_stream->WriteWithFill(count * 8u);
        auto* ed = static_cast<uint8_t*>(efill.Offset().Offset());
        std::memset(ed, 0, count * 8u);
        for (size_t i = 0; i < count; ++i)
            WriteBE32S(ed, i * 8u, item.floatExpressions[i].target);
        for (size_t i = 0; i < count; ++i)
            WriteStatementPtr(item.floatExpressions[i].expression, efill.Offset().AtOffset(i * 8u + 4));
    }
    WriteStatementPtr(item.visibleExp, at(408));
    WriteStatementPtr(item.disabledExp, at(412));
    WriteStatementPtr(item.textExp, at(416));
    WriteStatementPtr(item.materialExp, at(420));
    WriteStatementPtr(item.textAlignYExp, at(464));
}

void ContentWriter::WriteAsset_MenuDef(IW5::menuDef_t* asset)
{
    const auto fill = m_stream->WriteWithFill(MENUDEF_WIRE);
    auto* d = static_cast<uint8_t*>(fill.Offset().Offset());
    std::memset(d, 0, MENUDEF_WIRE);
    WriteWindowRoot(d, 4, asset->window);
    WriteBE32S(d, 180, asset->itemCount);

    m_stream->PushBlock(XFILE_BLOCK_VIRTUAL);
    if (asset->data)
        WriteMenuData(*asset->data, fill.Offset());
    WriteWindowChildren(asset->window, fill.Offset().AtOffset(4));
    if (asset->items && asset->itemCount > 0)
    {
        const auto count = static_cast<size_t>(asset->itemCount);
        m_stream->Align(4);
        m_stream->MarkFollowing(fill.Offset().AtOffset(184));
        const auto pfill = m_stream->WriteWithFill(count * 4u);
        std::memset(pfill.Offset().Offset(), 0, count * 4u);
        for (size_t i = 0; i < count; ++i)
            if (asset->items[i])
                WriteItemDef(*asset->items[i], *asset, pfill.Offset().AtOffset(i * 4u));
    }
    m_stream->PopBlock();
}

void ContentWriter::WriteAssetPtr_MenuDef(IW5::menuDef_t* ptr, ZoneOutputOffset ptrWritten)
{
    if (!ptr)
        return;
    ptr = static_cast<IW5::menuDef_t*>(ResolveZoneAsset(ptr, ASSET_TYPE_MENU, ptr->window.name));
    m_stream->PushBlock(XFILE_BLOCK_TEMP);
    if (m_stream->ReusableShouldWrite(ptr, ptrWritten))
    {
        m_stream->Align(4);
        m_stream->ReusableAddOffset(ptr);
        m_stream->MarkFollowing(ptrWritten);
        WriteAsset_MenuDef(ptr);
    }
    m_stream->PopBlock();
}
