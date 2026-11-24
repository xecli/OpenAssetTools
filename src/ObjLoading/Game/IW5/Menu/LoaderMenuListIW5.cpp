#include "LoaderMenuListIW5.h"

#include "Game/IW5/Menu/MenuListLoaderIW5.h"

using namespace IW5;

namespace menu
{
    std::unique_ptr<AssetCreator<AssetMenuList>> CreateMenuListLoaderIW5(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<MenuListLoaderIW5<AssetMenuList, AssetMenu>>(memory, searchPath, IMenuDependencyLoader::Default());
    }
} // namespace menu
