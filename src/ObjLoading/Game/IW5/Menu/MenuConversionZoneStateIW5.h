#pragma once

#include "Asset/IZoneAssetCreationState.h"
#include "Game/IW5/IW5.h"

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace IW5
{
    class MenuConversionZoneState final : public IZoneAssetCreationState
    {
    public:
        MenuConversionZoneState();
        void Inject(ZoneAssetCreationInjection& inject) override;

        Statement_s* FindFunction(const std::string& functionName);

        Statement_s* AddFunction(const std::string& functionName, Statement_s* function);
        // Adds a function at a given index of the zone's functions; indices before it that hold no function stay empty
        // (as in stock menu lists). An index already taken adds the function at the end.
        Statement_s* AddFunctionAt(const std::string& functionName, Statement_s* function, size_t index);
        // Makes the zone's function array at least this long; slots no function takes stay empty.
        void ReserveFunctionSlots(size_t count);
        size_t AddStaticDvar(const std::string& dvarName);
        const char* AddString(const std::string& str);
        // Returns an earlier statement with the same entries and supporting data, or registers this one.
        Statement_s* FindOrAddStatement(Statement_s* statement);
        // Registers a statement that keeps its own record (a custom function) for later equal statements to share, unless an
        // equal statement came before it.
        void AddStatement(Statement_s* statement);
        // Returns an earlier custom function's statement with the same entries and supporting data, or registers this one.
        Statement_s* FindOrAddFunctionStatement(Statement_s* statement);

        void AddLoadedFile(std::string loadedFileName, std::vector<XAssetInfo<menuDef_t>*> menusOfFile);

        void FinalizeSupportingData() const;

        std::unordered_map<std::string, std::vector<XAssetInfo<menuDef_t>*>> m_menus_by_filename;
        std::unordered_map<std::string, std::vector<std::string>> m_menus_to_load_by_filename;
        // For each of m_menus_to_load_by_filename, the number of the file's menus before each menu to load.
        std::unordered_map<std::string, std::vector<size_t>> m_menus_to_load_positions_by_filename;
        // The menu files of m_menus_to_load_by_filename that a menu list of the same name took its menus to load from.
        std::unordered_set<std::string> m_menus_to_load_used;
        ExpressionSupportingData* m_supporting_data;

    private:
        Zone* m_zone;
        std::vector<Statement_s*> m_functions;
        std::unordered_map<std::string, Statement_s*> m_function_by_name;

        std::vector<StaticDvar*> m_static_dvars;
        std::unordered_map<std::string, size_t> m_dvars_by_name;

        std::vector<const char*> m_strings;
        std::unordered_map<std::string, Statement_s*> m_statements_by_content;
        std::unordered_map<std::string, Statement_s*> m_function_statements_by_content;
        std::unordered_map<std::string, const char*> m_strings_by_value;
    };
} // namespace IW5
