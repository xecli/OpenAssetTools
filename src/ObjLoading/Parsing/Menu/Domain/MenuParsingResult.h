#pragma once

#include "CommonFunctionDef.h"
#include "CommonMenuDef.h"

#include <memory>
#include <vector>

namespace menu
{
    class ParsingResult
    {
    public:
        std::vector<std::unique_ptr<CommonMenuDef>> m_menus;
        std::vector<std::unique_ptr<CommonFunctionDef>> m_functions;
        std::vector<std::string> m_menus_to_load;
        // For each menu to load, the number of menus of the file before it: a menu list holds its menus in file order.
        std::vector<size_t> m_menus_to_load_positions;
    };
} // namespace menu
