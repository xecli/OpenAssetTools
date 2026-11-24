#pragma once

#include "Game/IW5/IW5.h"
#include "Game/IW5Xenon/AssetLoaderIW5Xenon.h"
#include "Loading/AssetLoader.h"

namespace IW5Xenon
{
    class Loader_menuDef_t final : public AssetLoaderIW5Xenon
    {
    public:
        Loader_menuDef_t(Zone& zone, ZoneInputStream& stream, LoadContext& context);
        XAssetInfo<IW5::menuDef_t>* Load(IW5::menuDef_t** pAsset);

    private:
        void LoadPointer(IW5::menuDef_t** pAsset);
        void LoadInline(IW5::menuDef_t** pAsset);
        void LoadBody(IW5::menuDef_t& asset);

        void LoadMenuData(IW5::menuData_t& data);
        void LoadWindow(IW5::windowDef_t& window);
        void LoadItemDef(IW5::itemDef_s& item);
        void LoadItemDefData(IW5::itemDefData_t& typeData, int itemType);
        void LoadListBox(IW5::listBoxDef_s& listBox);
        void LoadMultiDef(IW5::multiDef_s& multi);

        void LoadStatement(IW5::Statement_s& stmt);
        void LoadStatementPtr(IW5::Statement_s*& stmt);
        void LoadExpressionEntries(IW5::expressionEntry* entries, int count);
        void LoadExpressionSupportingData(IW5::ExpressionSupportingData& data);
        void LoadUIFunctionList(IW5::UIFunctionList& list);
        void LoadStaticDvarList(IW5::StaticDvarList& list);
        void LoadStringList(IW5::StringList& list);

        void LoadEventHandlerSet(IW5::MenuEventHandlerSet& set);
        void LoadEventHandlerSetPtr(IW5::MenuEventHandlerSet*& set);
        void LoadEventHandler(IW5::MenuEventHandler& handler);
        void LoadConditionalScript(IW5::ConditionalScript& cond);
        void LoadSetLocalVarData(IW5::SetLocalVarData& data);
        void LoadItemKeyHandler(IW5::ItemKeyHandler& handler);
        void LoadItemFloatExpressions(IW5::ItemFloatExpression* exprs, int count);

        XAssetInfo<IW5::menuDef_t>* m_asset_info;
    };
} // namespace IW5Xenon
