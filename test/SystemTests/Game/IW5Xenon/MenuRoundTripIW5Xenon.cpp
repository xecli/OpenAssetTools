#include "Game/IW5/Menu/MenuWriterIW5.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Game/IW5Xenon/Menu/LoaderMenuListIW5Xenon.h"
#include "Game/IW5Xenon/Menu/MenuDumperIW5Xenon.h"
#include "Game/IW5Xenon/Menu/MenuListDumperIW5Xenon.h"
#include "OatTestPaths.h"
#include "ObjLoading.h"
#include "SearchPath/MockSearchPath.h"
#include "SearchPath/OutputPathFilesystem.h"
#include "SearchPath/SearchPathFilesystem.h"
#include "ZoneLoading.h"

#include <catch2/catch_test_macros.hpp>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace IW5;

namespace
{
    // Compares two menus field by field: every value the game reads from a menu, with materials, sounds and
    // nested statements followed. Static dvar operands are compared by the dvar name they select in their own
    // statement's list, functions by their content, persistent expression flags by value.
    class MenuComparer
    {
    public:
        std::vector<std::string> m_diffs;
        std::map<std::string, unsigned> m_by_field;
        std::string m_menu;
        unsigned m_total = 0u;

        void Diff(const std::string& path, const std::string& what)
        {
            static const std::regex index(R"(\[\d+\])");
            const auto field = std::regex_replace(path, index, "[]");
            auto& count = m_by_field[field];
            count++;
            if (count <= 3u)
                m_diffs.emplace_back(std::format("{} {}: {}", m_menu, path, what));
            m_total++;
        }

        void Int(const std::string& path, const long long a, const long long b)
        {
            if (a != b)
                Diff(path, std::format("stock {} relinked {}", a, b));
        }

        void Float(const std::string& path, const float a, const float b)
        {
            std::uint32_t x, y;
            std::memcpy(&x, &a, 4u);
            std::memcpy(&y, &b, 4u);
            if (x != y)
                Diff(path, std::format("stock {} ({:08X}) relinked {} ({:08X})", a, x, b, y));
        }

        void Floats(const std::string& path, const float* a, const float* b, const size_t count)
        {
            for (size_t i = 0; i < count; ++i)
                Float(std::format("{}[{}]", path, i), a[i], b[i]);
        }

        void String(const std::string& path, const char* a, const char* b)
        {
            if (!a && !b)
                return;
            if (!a || !b)
                Diff(path, std::format("stock {} relinked {}", a ? std::format("\"{}\"", a) : "null", b ? std::format("\"{}\"", b) : "null"));
            else if (std::strcmp(a, b) != 0)
                Diff(path, std::format("stock \"{}\" relinked \"{}\"", a, b));
        }

        void Pointer(const std::string& path, const void* a, const void* b)
        {
            if (a != b)
                Diff(path, std::format("stock {} relinked {}", a ? "asset" : "null", b ? "other asset" : "null"));
        }

        void Rect(const std::string& path, const rectDef_s& a, const rectDef_s& b)
        {
            Float(path + ".x", a.x, b.x);
            Float(path + ".y", a.y, b.y);
            Float(path + ".w", a.w, b.w);
            Float(path + ".h", a.h, b.h);
            Int(path + ".horzAlign", a.horzAlign, b.horzAlign);
            Int(path + ".vertAlign", a.vertAlign, b.vertAlign);
        }

        static const char* StaticDvarName(const Statement_s& statement, const int index)
        {
            const auto* data = statement.supportingData;
            if (!data || !data->staticDvarList.staticDvars || index < 0 || index >= data->staticDvarList.numStaticDvars)
                return "#invalid";
            const auto* dvar = data->staticDvarList.staticDvars[index];
            return dvar && dvar->dvarName ? dvar->dvarName : "#null";
        }

        static std::string RenderSet(const MenuEventHandlerSet& set)
        {
            std::string text;
            for (int i = 0; i < set.eventHandlerCount; ++i)
            {
                const auto* handler = set.eventHandlers[i];
                if (!handler)
                    continue;
                text += std::format("<{}", static_cast<int>(handler->eventType));
                if (handler->eventType == EVENT_UNCONDITIONAL && handler->eventData.unconditionalScript)
                    text += std::format(" {}", handler->eventData.unconditionalScript);
                else if (handler->eventType >= EVENT_SET_LOCAL_VAR_BOOL && handler->eventData.setLocalVarData)
                    text += std::format(" {}", handler->eventData.setLocalVarData->localVarName);
                text += "> ";
            }
            return text;
        }

        static std::string Render(const Statement_s& statement)
        {
            std::string text;
            for (int i = 0; i < statement.numEntries; ++i)
            {
                const auto& entry = statement.entries[i];
                if (!text.empty())
                    text += ' ';
                if (entry.type == EET_OPERATOR)
                    text += std::format("op{}", entry.data.op);
                else if (entry.data.operand.dataType == VAL_INT)
                    text += std::format("{}", entry.data.operand.internals.intVal);
                else if (entry.data.operand.dataType == VAL_FLOAT)
                    text += std::format("{}f", entry.data.operand.internals.floatVal);
                else if (entry.data.operand.dataType == VAL_STRING)
                    text += std::format("\"{}\"", entry.data.operand.internals.stringVal.string ? entry.data.operand.internals.stringVal.string : "");
                else
                    text += "fn";
            }
            return text;
        }

        void Statement(const std::string& path, const Statement_s* a, const Statement_s* b)
        {
            if (!a && !b)
                return;
            if (!a || !b)
            {
                Diff(path, std::format("stock {} relinked {}", a ? "statement" : "null", b ? "statement" : "null"));
                return;
            }
            if (!m_seen_statements.emplace(a, b).second)
                return;
            Int(path + ".persistentState.flags", a->persistentState.flags, b->persistentState.flags);
            if ((a->supportingData == nullptr) != (b->supportingData == nullptr))
                Diff(path + ".supportingData", std::format("stock {} relinked {}", a->supportingData ? "set" : "null", b->supportingData ? "set" : "null"));
            if (a->numEntries != b->numEntries)
            {
                Diff(path + ".numEntries", std::format("stock {} relinked {}: [{}] [{}]", a->numEntries, b->numEntries, Render(*a), Render(*b)));
                return;
            }
            for (int i = 0; i < a->numEntries; ++i)
            {
                const auto& x = a->entries[i];
                const auto& y = b->entries[i];
                const auto entryPath = std::format("{}.entries[{}]", path, i);
                if (x.type != y.type)
                {
                    Diff(entryPath + ".type", std::format("stock {} relinked {}", x.type, y.type));
                    return;
                }
                if (x.type == EET_OPERATOR)
                {
                    Int(entryPath + ".op", x.data.op, y.data.op);
                    if (x.data.op == y.data.op && x.data.op >= EXP_FUNC_STATIC_DVAR_INT && x.data.op <= EXP_FUNC_STATIC_DVAR_STRING && i + 1 < a->numEntries)
                    {
                        const auto& xi = a->entries[i + 1];
                        const auto& yi = b->entries[i + 1];
                        if (xi.type == EET_OPERAND && yi.type == EET_OPERAND && xi.data.operand.dataType == VAL_INT && yi.data.operand.dataType == VAL_INT)
                        {
                            String(entryPath + ".staticDvar",
                                   StaticDvarName(*a, xi.data.operand.internals.intVal),
                                   StaticDvarName(*b, yi.data.operand.internals.intVal));
                            ++i;
                        }
                    }
                    continue;
                }
                const auto& p = x.data.operand;
                const auto& q = y.data.operand;
                if (p.dataType != q.dataType)
                {
                    Diff(entryPath + ".dataType", std::format("stock {} relinked {}", static_cast<int>(p.dataType), static_cast<int>(q.dataType)));
                    continue;
                }
                switch (p.dataType)
                {
                case VAL_INT:
                    Int(entryPath + ".int", p.internals.intVal, q.internals.intVal);
                    break;
                case VAL_FLOAT:
                    Float(entryPath + ".float", p.internals.floatVal, q.internals.floatVal);
                    break;
                case VAL_STRING:
                    String(entryPath + ".string", p.internals.stringVal.string, q.internals.stringVal.string);
                    break;
                case VAL_FUNCTION:
                    Statement(entryPath + ".function", p.internals.function, q.internals.function);
                    break;
                default:
                    break;
                }
            }
        }

        void EventHandlerSet(const std::string& path, const MenuEventHandlerSet* a, const MenuEventHandlerSet* b)
        {
            if (!a && !b)
                return;
            if (!a || !b)
            {
                Diff(path, std::format("stock {} relinked {}", a ? "set" : "null", b ? "set" : "null"));
                return;
            }
            if (a->eventHandlerCount != b->eventHandlerCount)
            {
                Diff(path + ".eventHandlerCount",
                     std::format("stock {} relinked {}: [{}] [{}]", a->eventHandlerCount, b->eventHandlerCount, RenderSet(*a), RenderSet(*b)));
                return;
            }
            for (int i = 0; i < a->eventHandlerCount; ++i)
            {
                const auto* x = a->eventHandlers[i];
                const auto* y = b->eventHandlers[i];
                const auto handlerPath = std::format("{}.eventHandlers[{}]", path, i);
                if (!x || !y)
                {
                    if (x != y)
                        Diff(handlerPath, "null handler");
                    continue;
                }
                if (x->eventType != y->eventType)
                {
                    Diff(handlerPath + ".eventType", std::format("stock {} relinked {}", static_cast<int>(x->eventType), static_cast<int>(y->eventType)));
                    continue;
                }
                switch (x->eventType)
                {
                case EVENT_UNCONDITIONAL:
                    String(handlerPath + ".unconditionalScript", x->eventData.unconditionalScript, y->eventData.unconditionalScript);
                    break;
                case EVENT_IF:
                    if (!x->eventData.conditionalScript || !y->eventData.conditionalScript)
                    {
                        if (x->eventData.conditionalScript != y->eventData.conditionalScript)
                            Diff(handlerPath + ".conditionalScript", "null");
                        break;
                    }
                    Statement(
                        handlerPath + ".eventExpression", x->eventData.conditionalScript->eventExpression, y->eventData.conditionalScript->eventExpression);
                    EventHandlerSet(
                        handlerPath + ".eventHandlerSet", x->eventData.conditionalScript->eventHandlerSet, y->eventData.conditionalScript->eventHandlerSet);
                    break;
                case EVENT_ELSE:
                    EventHandlerSet(handlerPath + ".elseScript", x->eventData.elseScript, y->eventData.elseScript);
                    break;
                case EVENT_SET_LOCAL_VAR_BOOL:
                case EVENT_SET_LOCAL_VAR_INT:
                case EVENT_SET_LOCAL_VAR_FLOAT:
                case EVENT_SET_LOCAL_VAR_STRING:
                    if (!x->eventData.setLocalVarData || !y->eventData.setLocalVarData)
                    {
                        if (x->eventData.setLocalVarData != y->eventData.setLocalVarData)
                            Diff(handlerPath + ".setLocalVarData", "null");
                        break;
                    }
                    String(handlerPath + ".localVarName", x->eventData.setLocalVarData->localVarName, y->eventData.setLocalVarData->localVarName);
                    Statement(handlerPath + ".expression", x->eventData.setLocalVarData->expression, y->eventData.setLocalVarData->expression);
                    break;
                default:
                    break;
                }
            }
        }

        void KeyHandlers(const std::string& path, const ItemKeyHandler* a, const ItemKeyHandler* b)
        {
            for (auto i = 0u; a || b; ++i, a = a ? a->next : nullptr, b = b ? b->next : nullptr)
            {
                const auto handlerPath = std::format("{}[{}]", path, i);
                if (!a || !b)
                {
                    Diff(handlerPath, std::format("stock {} relinked {}", a ? "handler" : "end", b ? "handler" : "end"));
                    return;
                }
                Int(handlerPath + ".key", a->key, b->key);
                EventHandlerSet(handlerPath + ".action", a->action, b->action);
            }
        }

        void Window(const std::string& path, const windowDef_t& a, const windowDef_t& b)
        {
            String(path + ".name", a.name, b.name);
            Rect(path + ".rect", a.rect, b.rect);
            Rect(path + ".rectClient", a.rectClient, b.rectClient);
            String(path + ".group", a.group, b.group);
            Int(path + ".style", a.style, b.style);
            Int(path + ".border", a.border, b.border);
            Int(path + ".ownerDraw", a.ownerDraw, b.ownerDraw);
            Int(path + ".ownerDrawFlags", a.ownerDrawFlags, b.ownerDrawFlags);
            Float(path + ".borderSize", a.borderSize, b.borderSize);
            Int(path + ".staticFlags", a.staticFlags, b.staticFlags);
            Int(path + ".dynamicFlags", a.dynamicFlags[0], b.dynamicFlags[0]);
            Int(path + ".nextTime", a.nextTime, b.nextTime);
            Floats(path + ".foreColor", a.foreColor, b.foreColor, 4u);
            Floats(path + ".backColor", a.backColor, b.backColor, 4u);
            Floats(path + ".borderColor", a.borderColor, b.borderColor, 4u);
            Floats(path + ".outlineColor", a.outlineColor, b.outlineColor, 4u);
            Floats(path + ".disableColor", a.disableColor, b.disableColor, 4u);
            Pointer(path + ".background", a.background, b.background);
        }

        void Transition(const std::string& path, const menuTransition& a, const menuTransition& b)
        {
            Int(path + ".transitionType", a.transitionType, b.transitionType);
            Int(path + ".startTime", a.startTime, b.startTime);
            Float(path + ".startVal", a.startVal, b.startVal);
            Float(path + ".endVal", a.endVal, b.endVal);
            Float(path + ".time", a.time, b.time);
            Int(path + ".endTriggerType", a.endTriggerType, b.endTriggerType);
        }

        static bool IsEditFieldType(const int type)
        {
            return type == ITEM_TYPE_TEXT || type == ITEM_TYPE_EDITFIELD || type == ITEM_TYPE_NUMERICFIELD || type == ITEM_TYPE_SLIDER
                   || type == ITEM_TYPE_YESNO || type == ITEM_TYPE_BIND || type == ITEM_TYPE_VALIDFILEFIELD || type == ITEM_TYPE_DECIMALFIELD
                   || type == ITEM_TYPE_UPREDITFIELD || type == ITEM_TYPE_EMAILFIELD || type == ITEM_TYPE_PASSWORDFIELD;
        }

        void TypeData(const std::string& path, const itemDef_s& a, const itemDef_s& b)
        {
            const auto presence = [&](const void* x, const void* y)
            {
                if ((x == nullptr) != (y == nullptr))
                    Diff(path, std::format("stock {} relinked {}", x ? "set" : "null", y ? "set" : "null"));
                return x && y;
            };
            if (a.type == ITEM_TYPE_LISTBOX)
            {
                if (!presence(a.typeData.listBox, b.typeData.listBox))
                    return;
                const auto& x = *a.typeData.listBox;
                const auto& y = *b.typeData.listBox;
                Int(path + ".listBox.mousePos", x.mousePos, y.mousePos);
                Int(path + ".listBox.startPos", x.startPos[0], y.startPos[0]);
                Int(path + ".listBox.endPos", x.endPos[0], y.endPos[0]);
                Int(path + ".listBox.drawPadding", x.drawPadding, y.drawPadding);
                Float(path + ".listBox.elementWidth", x.elementWidth, y.elementWidth);
                Float(path + ".listBox.elementHeight", x.elementHeight, y.elementHeight);
                Int(path + ".listBox.elementStyle", x.elementStyle, y.elementStyle);
                Int(path + ".listBox.numColumns", x.numColumns, y.numColumns);
                for (auto c = 0; c < 16; ++c)
                {
                    const auto columnPath = std::format("{}.listBox.columnInfo[{}]", path, c);
                    Int(columnPath + ".xpos", x.columnInfo[c].xpos, y.columnInfo[c].xpos);
                    Int(columnPath + ".ypos", x.columnInfo[c].ypos, y.columnInfo[c].ypos);
                    Int(columnPath + ".width", x.columnInfo[c].width, y.columnInfo[c].width);
                    Int(columnPath + ".height", x.columnInfo[c].height, y.columnInfo[c].height);
                    Int(columnPath + ".maxChars", x.columnInfo[c].maxChars, y.columnInfo[c].maxChars);
                    Int(columnPath + ".alignment", x.columnInfo[c].alignment, y.columnInfo[c].alignment);
                }
                EventHandlerSet(path + ".listBox.onDoubleClick", x.onDoubleClick, y.onDoubleClick);
                Int(path + ".listBox.notselectable", x.notselectable, y.notselectable);
                Int(path + ".listBox.noScrollBars", x.noScrollBars, y.noScrollBars);
                Int(path + ".listBox.usePaging", x.usePaging, y.usePaging);
                Floats(path + ".listBox.selectBorder", x.selectBorder, y.selectBorder, 4u);
                Pointer(path + ".listBox.selectIcon", x.selectIcon, y.selectIcon);
                Statement(path + ".listBox.elementHeightExp", x.elementHeightExp, y.elementHeightExp);
            }
            else if (IsEditFieldType(a.type))
            {
                if (!presence(a.typeData.editField, b.typeData.editField))
                    return;
                const auto& x = *a.typeData.editField;
                const auto& y = *b.typeData.editField;
                Float(path + ".editField.minVal", x.minVal, y.minVal);
                Float(path + ".editField.maxVal", x.maxVal, y.maxVal);
                Float(path + ".editField.stepVal", x.stepVal, y.stepVal);
                Float(path + ".editField.range", x.range, y.range);
                Int(path + ".editField.maxChars", x.maxChars, y.maxChars);
                Int(path + ".editField.maxCharsGotoNext", x.maxCharsGotoNext, y.maxCharsGotoNext);
                Int(path + ".editField.maxPaintChars", x.maxPaintChars, y.maxPaintChars);
                Int(path + ".editField.paintOffset", x.paintOffset, y.paintOffset);
            }
            else if (a.type == ITEM_TYPE_MULTI)
            {
                if (!presence(a.typeData.multi, b.typeData.multi))
                    return;
                const auto& x = *a.typeData.multi;
                const auto& y = *b.typeData.multi;
                Int(path + ".multi.count", x.count, y.count);
                Int(path + ".multi.strDef", x.strDef, y.strDef);
                for (auto i = 0; i < 32; ++i)
                {
                    String(std::format("{}.multi.dvarList[{}]", path, i), x.dvarList[i], y.dvarList[i]);
                    String(std::format("{}.multi.dvarStr[{}]", path, i), x.dvarStr[i], y.dvarStr[i]);
                    Float(std::format("{}.multi.dvarValue[{}]", path, i), x.dvarValue[i], y.dvarValue[i]);
                }
            }
            else if (a.type == ITEM_TYPE_DVARENUM)
                String(path + ".enumDvarName", a.typeData.enumDvarName, b.typeData.enumDvarName);
            else if (a.type == ITEM_TYPE_NEWS_TICKER)
            {
                if (!presence(a.typeData.ticker, b.typeData.ticker))
                    return;
                Int(path + ".ticker.feedId", a.typeData.ticker->feedId, b.typeData.ticker->feedId);
                Int(path + ".ticker.speed", a.typeData.ticker->speed, b.typeData.ticker->speed);
                Int(path + ".ticker.spacing", a.typeData.ticker->spacing, b.typeData.ticker->spacing);
            }
            else if (a.type == ITEM_TYPE_TEXT_SCROLL)
            {
                if (presence(a.typeData.scroll, b.typeData.scroll))
                    Int(path + ".scroll.startTime", a.typeData.scroll->startTime, b.typeData.scroll->startTime);
            }
        }

        void Item(const std::string& path, const itemDef_s& a, const itemDef_s& b)
        {
            Window(path + ".window", a.window, b.window);
            Rect(path + ".textRect", a.textRect[0], b.textRect[0]);
            Int(path + ".type", a.type, b.type);
            Int(path + ".dataType", a.dataType, b.dataType);
            Int(path + ".alignment", a.alignment, b.alignment);
            Int(path + ".fontEnum", a.fontEnum, b.fontEnum);
            Int(path + ".textAlignMode", a.textAlignMode, b.textAlignMode);
            Float(path + ".textalignx", a.textalignx, b.textalignx);
            Float(path + ".textaligny", a.textaligny, b.textaligny);
            Float(path + ".textscale", a.textscale, b.textscale);
            Int(path + ".textStyle", a.textStyle, b.textStyle);
            Int(path + ".gameMsgWindowIndex", a.gameMsgWindowIndex, b.gameMsgWindowIndex);
            Int(path + ".gameMsgWindowMode", a.gameMsgWindowMode, b.gameMsgWindowMode);
            String(path + ".text", a.text, b.text);
            Int(path + ".itemFlags", a.itemFlags, b.itemFlags);
            EventHandlerSet(path + ".mouseEnterText", a.mouseEnterText, b.mouseEnterText);
            EventHandlerSet(path + ".mouseExitText", a.mouseExitText, b.mouseExitText);
            EventHandlerSet(path + ".mouseEnter", a.mouseEnter, b.mouseEnter);
            EventHandlerSet(path + ".mouseExit", a.mouseExit, b.mouseExit);
            EventHandlerSet(path + ".action", a.action, b.action);
            EventHandlerSet(path + ".onAccept", a.onAccept, b.onAccept);
            EventHandlerSet(path + ".onFocus", a.onFocus, b.onFocus);
            EventHandlerSet(path + ".hasFocus", a.hasFocus, b.hasFocus);
            EventHandlerSet(path + ".leaveFocus", a.leaveFocus, b.leaveFocus);
            String(path + ".dvar", a.dvar, b.dvar);
            String(path + ".dvarTest", a.dvarTest, b.dvarTest);
            KeyHandlers(path + ".onKey", a.onKey, b.onKey);
            String(path + ".enableDvar", a.enableDvar, b.enableDvar);
            String(path + ".localVar", a.localVar, b.localVar);
            Int(path + ".dvarFlags", a.dvarFlags, b.dvarFlags);
            Pointer(path + ".focusSound", a.focusSound, b.focusSound);
            Float(path + ".special", a.special, b.special);
            Int(path + ".cursorPos", a.cursorPos[0], b.cursorPos[0]);
            TypeData(path + ".typeData", a, b);
            if ((a.floatExpressions == nullptr) != (b.floatExpressions == nullptr))
                Diff(path + ".floatExpressions", std::format("stock {} relinked {}", a.floatExpressions ? "set" : "null", b.floatExpressions ? "set" : "null"));
            if (a.floatExpressionCount != b.floatExpressionCount)
                Diff(path + ".floatExpressionCount", std::format("stock {} relinked {}", a.floatExpressionCount, b.floatExpressionCount));
            else if (a.floatExpressions && b.floatExpressions)
                for (auto i = 0; i < a.floatExpressionCount; ++i)
                {
                    Int(std::format("{}.floatExpressions[{}].target", path, i), a.floatExpressions[i].target, b.floatExpressions[i].target);
                    Statement(std::format("{}.floatExpressions[{}].expression", path, i), a.floatExpressions[i].expression, b.floatExpressions[i].expression);
                }
            Statement(path + ".visibleExp", a.visibleExp, b.visibleExp);
            Statement(path + ".disabledExp", a.disabledExp, b.disabledExp);
            Statement(path + ".textExp", a.textExp, b.textExp);
            Statement(path + ".materialExp", a.materialExp, b.materialExp);
            Floats(path + ".glowColor", a.glowColor, b.glowColor, 4u);
            Int(path + ".decayActive", a.decayActive, b.decayActive);
            Int(path + ".fxBirthTime", a.fxBirthTime, b.fxBirthTime);
            Int(path + ".fxLetterTime", a.fxLetterTime, b.fxLetterTime);
            Int(path + ".fxDecayStartTime", a.fxDecayStartTime, b.fxDecayStartTime);
            Int(path + ".fxDecayDuration", a.fxDecayDuration, b.fxDecayDuration);
            Int(path + ".lastSoundPlayedTime", a.lastSoundPlayedTime, b.lastSoundPlayedTime);
            Statement(path + ".textAlignYExp", a.textAlignYExp, b.textAlignYExp);
        }

        void Menu(const std::string& path, const menuDef_t& a, const menuDef_t& b)
        {
            Window(path + ".window", a.window, b.window);
            if (!a.data || !b.data)
            {
                if (a.data != b.data)
                    Diff(path + ".data", "null");
            }
            else
            {
                const auto& x = *a.data;
                const auto& y = *b.data;
                Int(path + ".data.fullScreen", x.fullScreen, y.fullScreen);
                Int(path + ".data.fadeCycle", x.fadeCycle, y.fadeCycle);
                Float(path + ".data.fadeClamp", x.fadeClamp, y.fadeClamp);
                Float(path + ".data.fadeAmount", x.fadeAmount, y.fadeAmount);
                Float(path + ".data.fadeInAmount", x.fadeInAmount, y.fadeInAmount);
                Float(path + ".data.blurRadius", x.blurRadius, y.blurRadius);
                EventHandlerSet(path + ".data.onOpen", x.onOpen, y.onOpen);
                EventHandlerSet(path + ".data.onCloseRequest", x.onCloseRequest, y.onCloseRequest);
                EventHandlerSet(path + ".data.onClose", x.onClose, y.onClose);
                EventHandlerSet(path + ".data.onESC", x.onESC, y.onESC);
                EventHandlerSet(path + ".data.onFocusDueToClose", x.onFocusDueToClose, y.onFocusDueToClose);
                KeyHandlers(path + ".data.onKey", x.onKey, y.onKey);
                Statement(path + ".data.visibleExp", x.visibleExp, y.visibleExp);
                String(path + ".data.allowedBinding", x.allowedBinding, y.allowedBinding);
                String(path + ".data.soundName", x.soundName, y.soundName);
                Floats(path + ".data.focusColor", x.focusColor, y.focusColor, 4u);
                Statement(path + ".data.rectXExp", x.rectXExp, y.rectXExp);
                Statement(path + ".data.rectYExp", x.rectYExp, y.rectYExp);
                Statement(path + ".data.rectWExp", x.rectWExp, y.rectWExp);
                Statement(path + ".data.rectHExp", x.rectHExp, y.rectHExp);
                Statement(path + ".data.openSoundExp", x.openSoundExp, y.openSoundExp);
                Statement(path + ".data.closeSoundExp", x.closeSoundExp, y.closeSoundExp);
                Statement(path + ".data.soundLoopExp", x.soundLoopExp, y.soundLoopExp);
                Int(path + ".data.cursorItem", x.cursorItem[0], y.cursorItem[0]);
                Transition(path + ".data.scaleTransition", x.scaleTransition[0], y.scaleTransition[0]);
                Transition(path + ".data.alphaTransition", x.alphaTransition[0], y.alphaTransition[0]);
                Transition(path + ".data.xTransition", x.xTransition[0], y.xTransition[0]);
                Transition(path + ".data.yTransition", x.yTransition[0], y.yTransition[0]);
                if ((x.expressionData == nullptr) != (y.expressionData == nullptr))
                    Diff(path + ".data.expressionData", "presence");
                else if (x.expressionData && m_seen_supporting_data.emplace(x.expressionData, y.expressionData).second)
                    SupportingData(path + ".data.expressionData", *x.expressionData, *y.expressionData);
                Int(path + ".data.priority", x.priority, y.priority);
            }
            if (a.itemCount != b.itemCount)
            {
                Diff(path + ".itemCount", std::format("stock {} relinked {}", a.itemCount, b.itemCount));
                return;
            }
            for (auto i = 0; i < a.itemCount; ++i)
            {
                if (!a.items[i] || !b.items[i])
                {
                    if (a.items[i] != b.items[i])
                        Diff(std::format("{}.items[{}]", path, i), "null");
                    continue;
                }
                Item(std::format("{}.items[{}]", path, i), *a.items[i], *b.items[i]);
            }
        }

        // The expression supporting data of a menu list. Functions are compared by index (a stock list can end with empty
        // slots). The order of the static dvar and string lists is the compiler's order of first use; statements refer to
        // their dvars by index into their own list and to strings by pointer, so a different order is counted apart as a
        // layout difference (m_layout) and does not fail the comparison.
        void SupportingData(const std::string& path, const ExpressionSupportingData& a, const ExpressionSupportingData& b)
        {
            const auto functions = std::max(a.uifunctions.totalFunctions, b.uifunctions.totalFunctions);
            for (auto i = 0; i < functions; ++i)
            {
                const auto* x = i < a.uifunctions.totalFunctions ? a.uifunctions.functions[i] : nullptr;
                const auto* y = i < b.uifunctions.totalFunctions ? b.uifunctions.functions[i] : nullptr;
                Statement(std::format("{}.uifunctions[{}]", path, i), x, y);
            }
            if (a.uifunctions.totalFunctions != b.uifunctions.totalFunctions)
                m_layout++;

            std::set<std::string> x, y;
            for (auto i = 0; i < a.staticDvarList.numStaticDvars; ++i)
                if (a.staticDvarList.staticDvars[i] && a.staticDvarList.staticDvars[i]->dvarName)
                    x.emplace(a.staticDvarList.staticDvars[i]->dvarName);
            for (auto i = 0; i < b.staticDvarList.numStaticDvars; ++i)
                if (b.staticDvarList.staticDvars[i] && b.staticDvarList.staticDvars[i]->dvarName)
                    y.emplace(b.staticDvarList.staticDvars[i]->dvarName);
            for (const auto& name : x)
                if (!y.contains(name))
                    m_layout++;
            for (auto i = 0; i < a.staticDvarList.numStaticDvars && i < b.staticDvarList.numStaticDvars; ++i)
            {
                const auto* p = a.staticDvarList.staticDvars[i];
                const auto* q = b.staticDvarList.staticDvars[i];
                if (!p || !q || !p->dvarName || !q->dvarName || std::strcmp(p->dvarName, q->dvarName) != 0)
                    m_layout++;
            }
            for (auto i = 0; i < a.uiStrings.totalStrings && i < b.uiStrings.totalStrings; ++i)
                if (!a.uiStrings.strings[i] || !b.uiStrings.strings[i] || std::strcmp(a.uiStrings.strings[i], b.uiStrings.strings[i]) != 0)
                    m_layout++;
            if (a.uiStrings.totalStrings != b.uiStrings.totalStrings || a.staticDvarList.numStaticDvars != b.staticDvarList.numStaticDvars)
                m_layout++;
        }

        unsigned m_layout = 0u;

    private:
        std::set<std::pair<const Statement_s*, const Statement_s*>> m_seen_statements;
        std::set<std::pair<const ExpressionSupportingData*, const ExpressionSupportingData*>> m_seen_supporting_data;
    };

    template<typename Asset_t> void AddReferences(Zone& target, const Zone& source)
    {
        for (const auto* info : source.m_pools.PoolAssets<Asset_t>())
        {
            auto name = info->m_name;
            if (!name.empty() && name[0] == ',')
                name.erase(0, 1);
            if (target.m_pools.GetAssetOrAssetReference(Asset_t::EnumEntry, name))
                continue;
            target.m_pools.AddAsset<Asset_t>(
                std::make_unique<XAssetInfo<typename Asset_t::Type>>(Asset_t::EnumEntry, name, const_cast<typename Asset_t::Type*>(info->Asset())));
        }
    }

    void AddMenuAssets(Zone& zone)
    {
        auto* material = zone.Memory().Alloc<IW5Xenon::Material>();
        material->name = zone.Memory().Dup("white");
        zone.m_pools.AddAsset<IW5Xenon::AssetMaterial>(std::make_unique<XAssetInfo<IW5Xenon::Material>>(IW5Xenon::ASSET_TYPE_MATERIAL, "white", material));
        auto* sound = zone.Memory().Alloc<IW5Xenon::Sound>();
        sound->name = zone.Memory().Dup("mouse_over");
        zone.m_pools.AddAsset<IW5Xenon::AssetSound>(std::make_unique<XAssetInfo<IW5Xenon::Sound>>(IW5Xenon::ASSET_TYPE_SOUND, "mouse_over", sound));
    }

    // Links synthetic menu source into a zone: two menus of one menu list with items, statements, a function and
    // expressions, and a third menu that no list names and a menu list loads.
    std::unique_ptr<Zone> LinkSourceZone(const std::string& name)
    {
        auto zone = std::make_unique<Zone>(name, 0, GameId::IW5XENON, GamePlatform::XBOX);
        AddMenuAssets(*zone);

        MockSearchPath searchPath;
        searchPath.AddFileData("ui_mp/source.txt", R"MENU({
    loadMenu { "ui_mp/first.menu" }
    loadMenu { "ui_mp/second.menu" }
})MENU");
        searchPath.AddFileData("ui_mp/first.menu", R"MENU({
    functionDef { name "FUNC_0" value 1; }
    menuDef
    {
        name "first"
        rect 0 0 640 480
        background "white"
        onOpen { setLocalVarBool ui_first 1; }
        itemDef
        {
            name "label"
            rect 10 20 100 30
            text "first label"
            focusSound "mouse_over"
            visible when(dvarbool("wideScreen") && FUNC_0())
        }
        itemDef
        {
            name "second"
            rect 10 60 100 30
            text "other label"
            visible when(!dvarbool("wideScreen"))
        }
    }
})MENU");
        searchPath.AddFileData("ui_mp/second.menu", R"MENU({
    menuDef
    {
        name "second"
        rect 0 0 320 240
        itemDef
        {
            name "only"
            rect 0 0 10 10
            text "only label"
            visible 1
        }
    }
})MENU");

        const auto creator = menu::CreateMenuListLoaderIW5Xenon(zone->Memory(), searchPath);
        AssetCreatorCollection creators(*zone);
        IgnoredAssetLookup ignored;
        AssetCreationContext context(*zone, &creators, &ignored);
        REQUIRE(creator->CreateAsset("ui_mp/source.txt", context).HasBeenSuccessful());
        creator->FinalizeZone(context);
        return zone;
    }

    // The menus of a zone linked from synthetic menu source are dumped to menu text, linked back from that text and
    // compared with the linked menus field by field. Materials and sounds resolve to the source zone's own assets.
    TEST_CASE("IW5 Xenon menus dump and link back to the same menus", "[iw5][xbox][system][menu]")
    {
        const auto previousPermissive = ObjLoading::Configuration.MenuPermissiveParsing;
        const auto previousNoOptimization = ObjLoading::Configuration.MenuNoOptimization;
        ObjLoading::Configuration.MenuPermissiveParsing = true;
        ObjLoading::Configuration.MenuNoOptimization = true;

        std::vector<std::unique_ptr<Zone>> stockZones;
        unsigned menus = 0u, totalDiffs = 0u;
        for (const auto* zoneName : {"menu_source"})
        {
            auto loaded = LinkSourceZone(zoneName);
            auto& stock = *loaded;
            const auto dumpFolder = oat::paths::GetTempDirectory("MenuStockRoundTripIW5Xenon") / stock.m_name;
            std::filesystem::remove_all(dumpFolder);
            std::filesystem::create_directories(dumpFolder);
            {
                OutputPathFilesystem output(dumpFolder);
                SearchPathFilesystem objSearchPath(dumpFolder.string());
                AssetDumpingContext context(stock, dumpFolder.string(), output, objSearchPath, std::nullopt);
                menu::MenuListDumperIW5Xenon().Dump(context);
                menu::MenuDumperIW5Xenon().Dump(context);
            }

            Zone target(stock.m_name + "_relinked", 0, GameId::IW5XENON, GamePlatform::XBOX);
            AddReferences<IW5Xenon::AssetMaterial>(target, stock);
            AddReferences<IW5Xenon::AssetSound>(target, stock);
            for (const auto& other : stockZones)
            {
                AddReferences<IW5Xenon::AssetMaterial>(target, *other);
                AddReferences<IW5Xenon::AssetSound>(target, *other);
            }

            SearchPathFilesystem searchPath(dumpFolder.string());
            AssetCreatorCollection creators(target);
            IgnoredAssetLookup ignored;
            AssetCreationContext context(target, &creators, &ignored);
            const auto creator = menu::CreateMenuListLoaderIW5Xenon(target.Memory(), searchPath);
            std::set<const menuDef_t*> listed;
            std::set<const ExpressionSupportingData*> definedFunctions;
            for (const auto* list : stock.m_pools.PoolAssets<IW5Xenon::AssetMenuList>())
            {
                if (list->IsReference())
                    continue;
                for (auto i = 0; i < list->Asset()->menuCount; ++i)
                {
                    const auto* listedMenu = list->Asset()->menus[i];
                    listed.emplace(listedMenu);
                    if (listedMenu && listedMenu->data && listedMenu->data->expressionData)
                        definedFunctions.emplace(listedMenu->data->expressionData);
                }
                INFO("menu list " << list->m_name);
                CHECK(creator->CreateAsset(list->m_name, context).HasBeenSuccessful());
            }

            // Menus outside the zone's menu lists are linked from a menu list that loads them, with the functions of
            // their expression data unless a menu list of the zone already defines them.
            std::map<const ExpressionSupportingData*, std::vector<std::string>> unlisted;
            for (const auto* info : stock.m_pools.PoolAssets<IW5Xenon::AssetMenu>())
            {
                if (!info->IsReference() && !listed.contains(info->Asset()))
                    unlisted[info->Asset()->data ? info->Asset()->data->expressionData : nullptr].emplace_back(info->m_name);
            }
            auto unlistedIndex = 0u;
            for (const auto& [supportingData, names] : unlisted)
            {
                const auto listName = std::format("ui_mp/oat_unlisted_menus_{}.txt", unlistedIndex++);
                {
                    std::ofstream listFile(dumpFolder / listName);
                    const auto writer = menu::CreateMenuWriterIW5(listFile, true);
                    writer->Start();
                    if (supportingData && supportingData->uifunctions.functions && !definedFunctions.contains(supportingData))
                    {
                        for (auto i = 0; i < supportingData->uifunctions.totalFunctions; ++i)
                        {
                            if (supportingData->uifunctions.functions[i])
                                writer->WriteFunctionDef(std::format("FUNC_{}", i), supportingData->uifunctions.functions[i]);
                        }
                    }
                    for (const auto& name : names)
                        writer->IncludeMenu(std::format("ui_mp/{}.menu", name));
                    writer->End();
                }
                INFO("menu list " << listName);
                CHECK(creator->CreateAsset(listName, context).HasBeenSuccessful());
            }

            // The linker finishes the zone's expression supporting data (functions, static dvars, strings) at the end.
            creator->FinalizeZone(context);

            MenuComparer comparer;
            for (const auto* info : stock.m_pools.PoolAssets<IW5Xenon::AssetMenu>())
            {
                if (info->IsReference())
                    continue;
                ++menus;
                const auto* relinked = target.m_pools.GetAsset<IW5Xenon::AssetMenu>(info->m_name);
                if (!relinked)
                {
                    comparer.Diff(info->m_name, "not linked back");
                    continue;
                }
                comparer.m_menu = info->m_name;
                comparer.Menu("menu", *info->Asset(), *relinked->Asset());
            }

            std::cout << std::format(
                "{}: {} differences, {} supporting data layout differences (not compared)\n", stock.m_name, comparer.m_total, comparer.m_layout);
            for (const auto& [field, count] : comparer.m_by_field)
                std::cout << std::format("  {:6} {}\n", count, field);
            for (const auto& example : comparer.m_diffs)
                std::cout << "    " << example << "\n";
            totalDiffs += comparer.m_total;
            stockZones.emplace_back(std::move(loaded));
        }

        ObjLoading::Configuration.MenuPermissiveParsing = previousPermissive;
        ObjLoading::Configuration.MenuNoOptimization = previousNoOptimization;
        REQUIRE(menus > 0u);
        CHECK(totalDiffs == 0u);
    }
} // namespace
