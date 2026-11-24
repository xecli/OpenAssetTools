#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/IW5Xenon/IW5Xenon.h"
#include "Menu/MenuDumpingZoneState.h"

#include <vector>

namespace menu
{
    // The zone's menu lists in the order in which they name the files of their menus.
    [[nodiscard]] std::vector<const IW5::MenuList*> MenuListsInNamingOrder(const Zone& zone);

    class MenuListDumperIW5Xenon final : public AbstractAssetDumper<IW5Xenon::AssetMenuList>
    {
    public:
        void Dump(AssetDumpingContext& context) override;

    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<IW5Xenon::AssetMenuList::Type>& asset) override;
    };
} // namespace menu
