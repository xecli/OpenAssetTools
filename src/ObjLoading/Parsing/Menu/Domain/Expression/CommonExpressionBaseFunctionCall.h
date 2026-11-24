#pragma once

#include "Parsing/Simple/Expression/ISimpleExpression.h"

#include <vector>

namespace menu
{
    class CommonExpressionBaseFunctionCall final : public ISimpleExpression
    {
    public:
        std::string m_function_name;
        size_t m_function_index;
        std::vector<std::unique_ptr<ISimpleExpression>> m_args;
        // Stock IW5 menus store a parenthesized group right after some function calls, as in "f(x) ()" or "int() (x / 10)":
        // the call's closing parenthesis comes first and the group follows it. This is not a redundant group inside the
        // argument list, which the menu writer removes, so the dumper still writes it this way and stock ui_mp does not
        // parse without it. It is kept as stored: m_group_after is the group's content and is null for an empty group.
        bool m_has_group_after = false;
        std::unique_ptr<ISimpleExpression> m_group_after;

        CommonExpressionBaseFunctionCall(std::string functionName, size_t functionIndex);

        [[nodiscard]] bool Equals(const ISimpleExpression* other) const override;
        [[nodiscard]] bool IsStatic() const override;
        [[nodiscard]] SimpleExpressionValue EvaluateStatic() const override;
        [[nodiscard]] SimpleExpressionValue EvaluateNonStatic(const ISimpleExpressionScopeValues* scopeValues) const override;
    };
} // namespace menu
