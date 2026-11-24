#pragma once

#include "Parsing/Simple/Expression/ISimpleExpression.h"

#include <memory>

namespace menu
{
    class CommonExpressionCustomFunctionCall final : public ISimpleExpression
    {
    public:
        std::string m_function_name;
        // Stock IW5 menus store a parenthesized group right after some function calls, as in "f(x) ()" or "int() (x / 10)".
        // It is kept as stored: m_group_after is the group's content and is null for an empty group.
        bool m_has_group_after = false;
        std::unique_ptr<ISimpleExpression> m_group_after;

        explicit CommonExpressionCustomFunctionCall(std::string functionName);

        [[nodiscard]] bool Equals(const ISimpleExpression* other) const override;
        [[nodiscard]] bool IsStatic() const override;
        [[nodiscard]] SimpleExpressionValue EvaluateStatic() const override;
        [[nodiscard]] SimpleExpressionValue EvaluateNonStatic(const ISimpleExpressionScopeValues* scopeValues) const override;
    };
} // namespace menu
