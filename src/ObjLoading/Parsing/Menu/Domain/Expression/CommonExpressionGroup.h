#pragma once

#include "Parsing/Simple/Expression/ISimpleExpression.h"

#include <memory>
#include <vector>

namespace menu
{
    // An expression written in parentheses, kept when statements are linked in their stored form (IW5 Xbox 360):
    // the game stores the parentheses of a statement as entries, so they are written back where the text has them.
    class CommonExpressionGroup final : public ISimpleExpression
    {
    public:
        std::unique_ptr<ISimpleExpression> m_expression;
        // A group stored right after this one, "(x) ()" or "(x) (y)"; m_group_after is null for an empty group
        bool m_has_group_after = false;
        std::unique_ptr<ISimpleExpression> m_group_after;

        explicit CommonExpressionGroup(std::unique_ptr<ISimpleExpression> expression);

        [[nodiscard]] bool Equals(const ISimpleExpression* other) const override;
        [[nodiscard]] bool IsStatic() const override;
        [[nodiscard]] SimpleExpressionValue EvaluateStatic() const override;
        [[nodiscard]] SimpleExpressionValue EvaluateNonStatic(const ISimpleExpressionScopeValues* scopeValues) const override;
    };

    // "unclosed(n, x)" (stored statement form): the statement x as stored with its last n closing parentheses left out. The
    // game's menu compiler leaves out one, the last token of a statement when it is a closing parenthesis; statements
    // whose text missed further closing parentheses (or had one more) are written with this.
    class CommonExpressionUnclosed final : public ISimpleExpression
    {
    public:
        int m_left_out = 0;
        std::unique_ptr<ISimpleExpression> m_expression;

        [[nodiscard]] bool Equals(const ISimpleExpression* other) const override;
        [[nodiscard]] bool IsStatic() const override;
        [[nodiscard]] SimpleExpressionValue EvaluateStatic() const override;
        [[nodiscard]] SimpleExpressionValue EvaluateNonStatic(const ISimpleExpressionScopeValues* scopeValues) const override;
    };

    // A function argument written as a parenthesized list, "f((a, b), c)": stored statements contain such groups
    // (a parenthesis opened at the start of an argument and closed after the following ones). The game's evaluator
    // reads the arguments of the list as arguments of the function.
    class CommonExpressionArgumentGroup final : public ISimpleExpression
    {
    public:
        std::vector<std::unique_ptr<ISimpleExpression>> m_args;

        [[nodiscard]] bool Equals(const ISimpleExpression* other) const override;
        [[nodiscard]] bool IsStatic() const override;
        [[nodiscard]] SimpleExpressionValue EvaluateStatic() const override;
        [[nodiscard]] SimpleExpressionValue EvaluateNonStatic(const ISimpleExpressionScopeValues* scopeValues) const override;
    };
} // namespace menu
