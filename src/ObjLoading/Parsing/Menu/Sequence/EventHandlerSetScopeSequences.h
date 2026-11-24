#pragma once

#include "Parsing/Menu/MenuFileParser.h"
#include "Parsing/Sequence/AbstractScopeSequenceHolder.h"

namespace menu
{
    class EventHandlerSetScopeSequences final : AbstractScopeSequenceHolder<MenuFileParser>
    {
    public:
        EventHandlerSetScopeSequences(std::vector<std::unique_ptr<MenuFileParser::sequence_t>>& allSequences,
                                      std::vector<MenuFileParser::sequence_t*>& scopeSequences);

        // storedForm keeps scripts token by token, as stored menus contain them (see MenuFileParserState)
        void AddSequences(FeatureLevel featureLevel, bool permissive, bool storedForm = false) const;
    };
} // namespace menu
