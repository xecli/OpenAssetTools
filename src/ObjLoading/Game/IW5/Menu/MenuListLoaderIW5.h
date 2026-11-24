#pragma once

#include "Asset/IAssetCreator.h"
#include "Game/IW5/IW5.h"
#include "Game/IW5/Menu/MenuConversionZoneStateIW5.h"
#include "Game/IW5/Menu/MenuConverterIW5.h"
#include "ObjLoading.h"
#include "Parsing/Menu/MenuFileReader.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/Logging/Log.h"
#include "Utils/MemoryManager.h"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace menu
{
    // Creates menu lists and their menus from menu source files.
    // Shared by all games that use the IW5 menu structures (IW5::MenuList, IW5::menuDef_t); the game supplies its asset definitions
    // and the resolver for the materials and sounds a menu references.
    template<typename AssetMenuList_t, typename AssetMenu_t> class MenuListLoaderIW5 final : public AssetCreator<AssetMenuList_t>
    {
        static_assert(std::is_same_v<typename AssetMenuList_t::Type, IW5::MenuList>);
        static_assert(std::is_same_v<typename AssetMenu_t::Type, IW5::menuDef_t>);

    public:
        MenuListLoaderIW5(MemoryManager& memory, ISearchPath& searchPath, const IW5::IMenuDependencyLoader& dependencyLoader)
            : m_memory(memory),
              m_search_path(searchPath),
              m_dependency_loader(dependencyLoader)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            // The menus defined in the menu list's own file, the menus it loads and where they come between those.
            std::vector<IW5::menuDef_t*> fileMenus;
            AssetRegistration<AssetMenuList_t> registration(assetName);

            auto& zoneState = context.GetZoneAssetCreationState<MenuAssetZoneState>();
            auto& conversionState = context.GetZoneAssetCreationState<IW5::MenuConversionZoneState>();

            std::vector<std::string> menuLoadQueue;
            std::vector<size_t> menuLoadPositions;
            const auto alreadyLoadedMenuListFileMenus = conversionState.m_menus_by_filename.find(assetName);

            if (alreadyLoadedMenuListFileMenus == conversionState.m_menus_by_filename.end())
            {
                const auto file = m_search_path.Open(assetName);
                if (!file.IsOpen())
                    return AssetCreationResult::NoAction();

                const auto menuListResult = ParseMenuFile(*file.m_stream, assetName, zoneState);
                if (!menuListResult)
                    return AssetCreationResult::Failure();

                menuLoadQueue = menuListResult->m_menus_to_load;
                menuLoadPositions = menuListResult->m_menus_to_load_positions;

                // Stock Xbox 360 menu lists are compiled in the order of their file: a menu to load is compiled where the file
                // loads it, before the menus the file defines after it (the order of the statements' dvar names follows).
                if (m_dependency_loader.StoredStatementForm() && !menuLoadQueue.empty() && !menuListResult->m_menus.empty())
                    return CreateInFileOrder(assetName, context, *menuListResult, zoneState, conversionState, menuLoadQueue, menuLoadPositions, registration);

                if (!ProcessParsedResults(assetName, context, *menuListResult, zoneState, conversionState, fileMenus, registration))
                    return AssetCreationResult::Failure();

                zoneState.AddMenusToLoad(assetName, std::move(menuListResult->m_menus_to_load));
            }
            else
            {
                for (auto* menu : alreadyLoadedMenuListFileMenus->second)
                {
                    fileMenus.emplace_back(menu->Asset());
                    registration.AddDependency(menu);
                }

                if (const auto menusToLoad = conversionState.m_menus_to_load_by_filename.find(assetName);
                    menusToLoad != conversionState.m_menus_to_load_by_filename.end())
                {
                    menuLoadQueue = menusToLoad->second;
                    menuLoadPositions = conversionState.m_menus_to_load_positions_by_filename[assetName];
                    conversionState.m_menus_to_load_used.emplace(assetName);
                }
            }

            // A menu list holds its menus in the order of its file, where menus to load can come between the menus it
            // defines.
            std::vector<IW5::menuDef_t*> menus;
            size_t nextFileMenu = 0u;
            for (size_t i = 0u; i < menuLoadQueue.size(); i++)
            {
                const auto position = i < menuLoadPositions.size() ? menuLoadPositions[i] : fileMenus.size();
                for (; nextFileMenu < position && nextFileMenu < fileMenus.size(); nextFileMenu++)
                    menus.emplace_back(fileMenus[nextFileMenu]);

                if (!LoadMenuFileFromQueue(menuLoadQueue[i], context, zoneState, conversionState, menus, registration))
                    return AssetCreationResult::Failure();
            }
            for (; nextFileMenu < fileMenus.size(); nextFileMenu++)
                menus.emplace_back(fileMenus[nextFileMenu]);

            auto* menuListAsset = m_memory.Alloc<IW5::MenuList>();
            menuListAsset->name = m_memory.Dup(assetName.c_str());
            registration.SetAsset(menuListAsset);

            CreateMenuListAsset(*menuListAsset, menus);

            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        }

        void FinalizeZone(AssetCreationContext& context) override
        {
            auto& conversionState = context.GetZoneAssetCreationState<IW5::MenuConversionZoneState>();

            // A menu file that another menu list loads keeps its menus to load for the menu list of its own name. They are
            // only ignored when the zone has no such menu list.
            for (const auto& [menuFilePath, menusToLoad] : conversionState.m_menus_to_load_by_filename)
            {
                if (!conversionState.m_menus_to_load_used.contains(menuFilePath))
                    con::warn("Menu file has menus to load even though it is not a menu list, ignoring: \"{}\"", menuFilePath);
            }

            conversionState.FinalizeSupportingData();
        }

    private:
        AssetCreationResult CreateInFileOrder(const std::string& assetName,
                                              AssetCreationContext& context,
                                              ParsingResult& parsingResult,
                                              MenuAssetZoneState& zoneState,
                                              IW5::MenuConversionZoneState& conversionState,
                                              const std::vector<std::string>& menuLoadQueue,
                                              const std::vector<size_t>& menuLoadPositions,
                                              AssetRegistration<AssetMenuList_t>& registration)
        {
            LogParsedResults(assetName, parsingResult);
            if (!ConvertFunctions(context, parsingResult, zoneState))
                return AssetCreationResult::Failure();

            std::vector<IW5::menuDef_t*> menus;
            std::vector<XAssetInfo<IW5::menuDef_t>*> allMenusOfFile;
            const auto fileMenuCount = parsingResult.m_menus.size();
            size_t nextFileMenu = 0u;
            for (size_t i = 0u; i < menuLoadQueue.size(); i++)
            {
                const auto position = std::min(i < menuLoadPositions.size() ? menuLoadPositions[i] : fileMenuCount, fileMenuCount);
                if (position > nextFileMenu && !ConvertMenus(context, parsingResult, nextFileMenu, position, zoneState, menus, allMenusOfFile, registration))
                    return AssetCreationResult::Failure();
                nextFileMenu = std::max(nextFileMenu, position);

                if (!LoadMenuFileFromQueue(menuLoadQueue[i], context, zoneState, conversionState, menus, registration))
                    return AssetCreationResult::Failure();
            }
            if (!ConvertMenus(context, parsingResult, nextFileMenu, fileMenuCount, zoneState, menus, allMenusOfFile, registration))
                return AssetCreationResult::Failure();

            conversionState.AddLoadedFile(assetName, std::move(allMenusOfFile));
            zoneState.AddMenusToLoad(assetName, std::move(parsingResult.m_menus_to_load));

            auto* menuListAsset = m_memory.Alloc<IW5::MenuList>();
            menuListAsset->name = m_memory.Dup(assetName.c_str());
            registration.SetAsset(menuListAsset);

            CreateMenuListAsset(*menuListAsset, menus);

            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        }

        bool LoadMenuFileFromQueue(const std::string& menuFilePath,
                                   AssetCreationContext& context,
                                   MenuAssetZoneState& zoneState,
                                   IW5::MenuConversionZoneState& conversionState,
                                   std::vector<IW5::menuDef_t*>& menus,
                                   AssetRegistration<AssetMenuList_t>& registration) const
        {
            const auto alreadyLoadedMenuFile = conversionState.m_menus_by_filename.find(menuFilePath);
            if (alreadyLoadedMenuFile != conversionState.m_menus_by_filename.end())
            {
                // A menu list named after a menu of another zone includes that menu by the list's own file name, which
                // holds no menu: the menu of that name the zone has (a reference) stands for it.
                if (alreadyLoadedMenuFile->second.empty())
                {
                    const auto menuName = std::filesystem::path(menuFilePath).stem().string();
                    if (auto* existingMenu = context.LoadDependencyGeneric(AssetMenu_t::EnumEntry, menuName, false))
                    {
                        menus.emplace_back(static_cast<IW5::menuDef_t*>(existingMenu->m_ptr));
                        registration.AddDependency(existingMenu);
                        return true;
                    }
                }

                con::debug("Already loaded \"{}\", skipping", menuFilePath);
                for (auto* menu : alreadyLoadedMenuFile->second)
                {
                    menus.emplace_back(menu->Asset());
                    registration.AddDependency(menu);
                }
                return true;
            }

            const auto file = m_search_path.Open(menuFilePath);
            if (!file.IsOpen())
            {
                // A menu list can hold a menu of another zone, which is dumped as a menu file name only. The menu of that
                // name the zone already has (for example a reference listed before the menu list) stands in for the file.
                const auto menuName = std::filesystem::path(menuFilePath).stem().string();
                if (auto* existingMenu = context.LoadDependencyGeneric(AssetMenu_t::EnumEntry, menuName, false))
                {
                    menus.emplace_back(static_cast<IW5::menuDef_t*>(existingMenu->m_ptr));
                    registration.AddDependency(existingMenu);
                    return true;
                }

                con::error("Could not open menu file \"{}\"", menuFilePath);
                return false;
            }

            const auto menuFileResult = ParseMenuFile(*file.m_stream, menuFilePath, zoneState);
            if (menuFileResult)
            {
                if (!ProcessParsedResults(menuFilePath, context, *menuFileResult, zoneState, conversionState, menus, registration))
                    return false;
                // The menus to load are kept for a menu list of the file's name (FinalizeZone warns when there is none).
                if (!menuFileResult->m_menus_to_load.empty())
                {
                    conversionState.m_menus_to_load_by_filename.emplace(menuFilePath, std::move(menuFileResult->m_menus_to_load));
                    conversionState.m_menus_to_load_positions_by_filename.emplace(menuFilePath, std::move(menuFileResult->m_menus_to_load_positions));
                }

                return true;
            }
            else
                con::error("Could not read menu file \"{}\"", menuFilePath);

            return false;
        }

        bool ProcessParsedResults(const std::string& fileName,
                                  AssetCreationContext& context,
                                  ParsingResult& parsingResult,
                                  MenuAssetZoneState& zoneState,
                                  IW5::MenuConversionZoneState& conversionState,
                                  std::vector<IW5::menuDef_t*>& menus,
                                  AssetRegistration<AssetMenuList_t>& registration) const
        {
            LogParsedResults(fileName, parsingResult);
            if (!ConvertFunctions(context, parsingResult, zoneState))
                return false;

            // Prepare a list of all menus of this file
            std::vector<XAssetInfo<IW5::menuDef_t>*> allMenusOfFile;
            allMenusOfFile.reserve(parsingResult.m_menus.size());

            if (!ConvertMenus(context, parsingResult, 0u, parsingResult.m_menus.size(), zoneState, menus, allMenusOfFile, registration))
                return false;

            // Register this file with all loaded menus
            conversionState.AddLoadedFile(fileName, std::move(allMenusOfFile));

            return true;
        }

        static void LogParsedResults(const std::string& fileName, const ParsingResult& parsingResult)
        {
            const auto menuCount = parsingResult.m_menus.size();
            const auto functionCount = parsingResult.m_functions.size();
            const auto menuLoadCount = parsingResult.m_menus_to_load.size();
            auto totalItemCount = 0u;
            for (const auto& menu : parsingResult.m_menus)
                totalItemCount += static_cast<unsigned>(menu->m_items.size());

            con::info("Successfully read menu file \"{}\" ({} loads, {} menus, {} functions, {} items)",
                      fileName,
                      menuLoadCount,
                      menuCount,
                      functionCount,
                      totalItemCount);
        }

        bool ConvertFunctions(AssetCreationContext& context, ParsingResult& parsingResult, MenuAssetZoneState& zoneState) const
        {
            // Add all functions to the zone state to make them available for all menus to be converted
            std::vector<std::string> functionNames;
            for (auto& function : parsingResult.m_functions)
            {
                functionNames.emplace_back(function->m_name);
                zoneState.AddFunction(std::move(function));
            }

            // Stock menu lists hold every function they define, in the order of their definitions.
            if (m_dependency_loader.StoredStatementForm() && !functionNames.empty())
            {
                const auto converter =
                    IW5::IMenuConverter::Create(ObjLoading::Configuration.MenuNoOptimization, m_search_path, m_memory, context, m_dependency_loader);
                for (const auto& functionName : functionNames)
                {
                    if (!converter->ConvertFunction(functionName))
                        return false;
                }
            }

            return true;
        }

        // Converts the menus [first, last) of a parsed file and adds them as assets.
        bool ConvertMenus(AssetCreationContext& context,
                          ParsingResult& parsingResult,
                          const size_t first,
                          const size_t last,
                          MenuAssetZoneState& zoneState,
                          std::vector<IW5::menuDef_t*>& menus,
                          std::vector<XAssetInfo<IW5::menuDef_t>*>& allMenusOfFile,
                          AssetRegistration<AssetMenuList_t>& registration) const
        {
            for (auto menuIndex = first; menuIndex < last; menuIndex++)
            {
                auto& commonMenu = parsingResult.m_menus[menuIndex];
                const auto converter =
                    IW5::IMenuConverter::Create(ObjLoading::Configuration.MenuNoOptimization, m_search_path, m_memory, context, m_dependency_loader);

                auto* menuAsset = m_memory.Alloc<IW5::menuDef_t>();
                AssetRegistration<AssetMenu_t> menuRegistration(commonMenu->m_name, menuAsset);

                if (!converter->ConvertMenu(*commonMenu, *menuAsset, menuRegistration))
                {
                    con::error("Failed to convert menu file \"{}\"", commonMenu->m_name);
                    return false;
                }

                menus.emplace_back(menuAsset);
                auto* menuAssetInfo = context.AddAsset(std::move(menuRegistration));

                if (menuAssetInfo)
                {
                    allMenusOfFile.emplace_back(menuAssetInfo);
                    registration.AddDependency(menuAssetInfo);
                }

                zoneState.AddMenu(std::move(commonMenu));
            }

            return true;
        }

        void CreateMenuListAsset(IW5::MenuList& menuList, const std::vector<IW5::menuDef_t*>& menus) const
        {
            menuList.menuCount = static_cast<int>(menus.size());

            if (menuList.menuCount > 0)
            {
                menuList.menus = m_memory.Alloc<IW5::menuDef_t*>(menuList.menuCount);
                for (auto i = 0; i < menuList.menuCount; i++)
                    menuList.menus[i] = menus[i];
            }
            else
                menuList.menus = nullptr;
        }

        std::unique_ptr<ParsingResult> ParseMenuFile(std::istream& stream, const std::string& menuFileName, const MenuAssetZoneState& zoneState) const
        {
            MenuFileReader reader(stream, menuFileName, FeatureLevel::IW5, m_search_path);

            reader.IncludeZoneState(zoneState);
            reader.SetPermissiveMode(ObjLoading::Configuration.MenuPermissiveParsing);
            reader.SetStoredStatementForm(m_dependency_loader.StoredStatementForm());

            return reader.ReadMenuFile();
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
        const IW5::IMenuDependencyLoader& m_dependency_loader;
    };
} // namespace menu
