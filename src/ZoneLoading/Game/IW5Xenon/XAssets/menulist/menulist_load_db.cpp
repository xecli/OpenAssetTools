#include "menulist_load_db.h"

#include "Game/IW5Xenon/AssetEndianSwapIW5Xenon.h"
#include "Game/IW5Xenon/AssetInfoLookupIW5Xenon.h"
#include "Game/IW5Xenon/XAssets/menudef/menudef_load_db.h"

#include <cassert>
#include <cstring>

using namespace IW5Xenon;

namespace
{
    constexpr size_t MENULIST_WIRE_SIZE = 12u;
} // namespace

Loader_MenuList::Loader_MenuList(Zone& zone, ZoneInputStream& stream, LoadContext& context)
    : AssetLoaderIW5Xenon(ASSET_TYPE_MENULIST, zone, stream, context),
      m_asset_info(nullptr)
{
}

XAssetInfo<IW5::MenuList>* Loader_MenuList::Load(IW5::MenuList** pAsset)
{
    assert(pAsset);
    m_asset_info = nullptr;

    m_stream.PushBlock(XFILE_BLOCK_TEMP);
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

    if (!m_asset_info && *pAsset)
        m_asset_info = FindAssetInfoByPointer(m_zone, ASSET_TYPE_MENULIST, *pAsset);
    return m_asset_info;
}

void Loader_MenuList::LoadInline(IW5::MenuList** pAsset)
{
    auto* loaded = m_stream.AllocOutOfBlock<IW5::MenuList>(4u);
    const auto fill = m_stream.LoadWithFill(MENULIST_WIRE_SIZE);

    fill.FillPtr(loaded->name, 0u);
    fill.Fill(loaded->menuCount, 4u);
    fill.FillPtr(loaded->menus, 8u);

    EndianSwap(loaded->name);
    EndianSwap(loaded->menuCount);
    EndianSwap(loaded->menus);

    m_stream.PushBlock(XFILE_BLOCK_VIRTUAL);

    varXString = &loaded->name;
    LoadXString(false);

    if (loaded->menus)
    {
        if (GetZonePointerType(loaded->menus) != ZonePointerType::FOLLOWING)
        {
            loaded->menus = static_cast<IW5::menuDef_t**>(m_stream.ConvertOffsetToPointerLookup(loaded->menus).Expect());
        }
        else
        {
            const auto count = static_cast<size_t>(loaded->menuCount);
            loaded->menus = m_stream.AllocOutOfBlock<IW5::menuDef_t*>(4u, count);
            const auto ptrFill = m_stream.LoadWithFill(4u * count);
            for (size_t i = 0; i < count; ++i)
            {
                ptrFill.FillPtr(loaded->menus[i], 4u * i);
                EndianSwap(loaded->menus[i]);
                // A later menu list can alias this slot (retail common_mp does).
                m_stream.AddPointerLookup(&loaded->menus[i], ptrFill.BlockBuffer(4u * i));
            }

            Loader_menuDef_t menuLoader(m_zone, m_stream, m_context);
            for (size_t i = 0; i < count; ++i)
                menuLoader.Load(&loaded->menus[i]);
        }
    }

    m_stream.PopBlock();

    auto* copy = m_memory.Alloc<IW5::MenuList>();
    std::memcpy(copy, loaded, sizeof(*copy));
    m_asset_info = static_cast<XAssetInfo<IW5::MenuList>*>(LinkAsset(copy->name ? copy->name : "", copy, {}, {}, {}));
    *pAsset = m_asset_info->Asset();
}
