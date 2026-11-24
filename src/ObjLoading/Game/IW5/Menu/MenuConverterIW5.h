#pragma once

#include "Asset/AssetCreationContext.h"
#include "Game/IW5/IW5.h"
#include "Parsing/Menu/Domain/CommonMenuDef.h"
#include "SearchPath/ISearchPath.h"
#include "Utils/MemoryManager.h"

#include <memory>
#include <string>

namespace IW5
{
    // Resolves the material and sound references of a menu.
    // Games that share the IW5 menu structures but use their own material and sound assets provide their own resolver.
    class IMenuDependencyLoader
    {
    public:
        IMenuDependencyLoader() = default;
        virtual ~IMenuDependencyLoader() = default;
        IMenuDependencyLoader(const IMenuDependencyLoader& other) = default;
        IMenuDependencyLoader(IMenuDependencyLoader&& other) noexcept = default;
        IMenuDependencyLoader& operator=(const IMenuDependencyLoader& other) = default;
        IMenuDependencyLoader& operator=(IMenuDependencyLoader&& other) noexcept = default;

        // Both return nullptr when the asset cannot be loaded.
        [[nodiscard]] virtual Material* LoadMaterial(const std::string& materialName, AssetCreationContext& context) const = 0;
        [[nodiscard]] virtual snd_alias_list_t* LoadSound(const std::string& soundName, AssetCreationContext& context) const = 0;

        // Whether equal expressions share one statement, as the stock zones of the game do. Sharing is only enabled
        // where it is checked against stock zones; shared statements also share their run-time state.
        [[nodiscard]] virtual bool ShareEqualStatements() const
        {
            return false;
        }

        // Whether statements are linked in their stored form: every parenthesis of the text is a stored entry and none
        // is added, expressions are not folded, and each statement carries the persistent state flags the game's
        // evaluator reads (see MenuConverterIW5.cpp). Enabled where it is checked against stock zones.
        [[nodiscard]] virtual bool StoredStatementForm() const
        {
            return false;
        }

        // Loads IW5 materials and sounds.
        static const IMenuDependencyLoader& Default();
    };

    class IMenuConverter
    {
    public:
        IMenuConverter() = default;
        virtual ~IMenuConverter() = default;

        virtual bool ConvertMenu(const ::menu::CommonMenuDef& commonMenu, menuDef_t& menu, GenericAssetRegistration& registration) = 0;
        // Converts a function of a menu list unless it is converted already, adding it to the zone's functions.
        virtual bool ConvertFunction(const std::string& functionName) = 0;

        static std::unique_ptr<IMenuConverter> Create(bool disableOptimizations, ISearchPath& searchPath, MemoryManager& memory, AssetCreationContext& context);
        static std::unique_ptr<IMenuConverter> Create(bool disableOptimizations,
                                                      ISearchPath& searchPath,
                                                      MemoryManager& memory,
                                                      AssetCreationContext& context,
                                                      const IMenuDependencyLoader& dependencyLoader);
    };
} // namespace IW5
