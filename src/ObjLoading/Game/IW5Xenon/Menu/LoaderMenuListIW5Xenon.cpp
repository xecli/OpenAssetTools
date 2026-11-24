#include "LoaderMenuListIW5Xenon.h"

#include "Game/IW5/Menu/MenuListLoaderIW5.h"
#include "Game/IW5Xenon/MenuItemParentIW5Xenon.h"
#include "Game/IW5Xenon/MenuSupportingDataIW5Xenon.h"
#include "Utils/Logging/Log.h"

#include <cstdint>
#include <exception>
#include <nlohmann/json.hpp>
#include <string>

namespace
{
    // The Xbox 360 build stores its own material and sound assets in the material and sound fields of the IW5 menu structures,
    // as its zone loader and writer do.
    class MenuDependencyLoaderIW5Xenon final : public IW5::IMenuDependencyLoader
    {
    public:
        [[nodiscard]] IW5::Material* LoadMaterial(const std::string& materialName, AssetCreationContext& context) const override
        {
            auto* materialDependency = context.LoadDependency<IW5Xenon::AssetMaterial>(materialName);
            return materialDependency ? reinterpret_cast<IW5::Material*>(materialDependency->Asset()) : nullptr;
        }

        [[nodiscard]] IW5::snd_alias_list_t* LoadSound(const std::string& soundName, AssetCreationContext& context) const override
        {
            auto* soundDependency = context.LoadDependency<IW5Xenon::AssetSound>(soundName);
            return soundDependency ? reinterpret_cast<IW5::snd_alias_list_t*>(soundDependency->Asset()) : nullptr;
        }

        // The stock Xbox 360 zones (ui_mp, for example) use one statement for equal expressions.
        [[nodiscard]] bool ShareEqualStatements() const override
        {
            return true;
        }

        // Stock Xbox 360 menus dump to text that links back to the same statements.
        [[nodiscard]] bool StoredStatementForm() const override
        {
            return true;
        }
    };

    // Compiles menu lists with the IW5 menu list loader, then gives the items of each menu the parent words its dump names
    // (see MenuItemParentIW5Xenon.h).
    class MenuListLoaderIW5Xenon final : public AssetCreator<IW5Xenon::AssetMenuList>
    {
    public:
        MenuListLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath, const IW5::IMenuDependencyLoader& dependencyLoader)
            : m_loader(memory, searchPath, dependencyLoader),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            if (!m_supporting_data_registered)
            {
                m_supporting_data_registered = true;
                if (!RegisterSupportingData(context))
                    return AssetCreationResult::Failure();
            }

            const auto result = m_loader.CreateAsset(assetName, context);
            if (!result.HasBeenSuccessful())
                return result;

            const auto* menuList = static_cast<const IW5::MenuList*>(result.GetAssetInfo()->m_ptr);
            for (auto i = 0; menuList->menus && i < menuList->menuCount; i++)
            {
                if (menuList->menus[i] && menuList->menus[i]->window.name && !ApplyItemParentWords(*menuList->menus[i]))
                    return AssetCreationResult::Failure();
            }
            return result;
        }

        void FinalizeZone(AssetCreationContext& context) override
        {
            m_loader.FinalizeZone(context);
        }

    private:
        // Registers the static dvars and strings the dump names in their order before any menu is compiled (see
        // MenuSupportingDataIW5Xenon.h).
        bool RegisterSupportingData(AssetCreationContext& context) const
        {
            const auto file = m_search_path.Open(IW5Xenon::menu_supporting_data::FILE_NAME);
            if (!file.IsOpen())
                return true;

            try
            {
                const auto j = nlohmann::json::parse(*file.m_stream);
                if (j.at("_type") != "menuSupportingData" || j.at("_game") != "iw5xenon" || j.at("_version") != 1)
                {
                    con::error("\"{}\" is not an IW5 Xbox 360 menu supporting data file (version 1)", IW5Xenon::menu_supporting_data::FILE_NAME);
                    return false;
                }

                auto& conversionState = context.GetZoneAssetCreationState<IW5::MenuConversionZoneState>();
                for (const auto& dvarName : j.at("staticDvars"))
                    conversionState.AddStaticDvar(dvarName.get<std::string>());
                for (const auto& value : j.at("strings"))
                    conversionState.AddString(value.get<std::string>());
                if (const auto functionCount = j.find("functionCount"); functionCount != j.end())
                    conversionState.ReserveFunctionSlots(functionCount->get<size_t>());
            }
            catch (const std::exception& e)
            {
                con::error("\"{}\": {}", IW5Xenon::menu_supporting_data::FILE_NAME, e.what());
                return false;
            }
            return true;
        }

        bool ApplyItemParentWords(IW5::menuDef_t& menu) const
        {
            const auto file = m_search_path.Open(IW5Xenon::menu_item_parent::GetFileNameForMenu(menu.window.name));
            if (!file.IsOpen())
                return true;

            try
            {
                const auto j = nlohmann::json::parse(*file.m_stream);
                if (j.at("_type") != "menuItemParents" || j.at("_game") != "iw5xenon" || j.at("_version") != 1)
                {
                    con::error("Menu \"{}\": not an IW5 Xbox 360 menu item parents file (version 1)", menu.window.name);
                    return false;
                }
                const auto& words = j.at("words");
                if (words.size() != static_cast<size_t>(menu.itemCount))
                {
                    con::error("Menu \"{}\": {} item parent words for {} items", menu.window.name, words.size(), menu.itemCount);
                    return false;
                }
                for (auto i = 0; i < menu.itemCount; i++)
                {
                    const auto word = static_cast<std::uint32_t>(std::stoul(words[static_cast<size_t>(i)].get<std::string>(), nullptr, 16));
                    if (word != 0u && menu.items[i])
                        IW5Xenon::menu_item_parent::SetStoredWord(*menu.items[i], word);
                }
            }
            catch (const std::exception& e)
            {
                con::error("Menu \"{}\": {}", menu.window.name, e.what());
                return false;
            }
            return true;
        }

        menu::MenuListLoaderIW5<IW5Xenon::AssetMenuList, IW5Xenon::AssetMenu> m_loader;
        ISearchPath& m_search_path;
        bool m_supporting_data_registered = false;
    };
} // namespace

namespace menu
{
    std::unique_ptr<AssetCreator<IW5Xenon::AssetMenuList>> CreateMenuListLoaderIW5Xenon(MemoryManager& memory, ISearchPath& searchPath)
    {
        static const MenuDependencyLoaderIW5Xenon dependencyLoader;
        return std::make_unique<MenuListLoaderIW5Xenon>(memory, searchPath, dependencyLoader);
    }
} // namespace menu
