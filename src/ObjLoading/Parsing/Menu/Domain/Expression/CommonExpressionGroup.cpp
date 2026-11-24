#include "CommonExpressionGroup.h"

using namespace menu;

CommonExpressionGroup::CommonExpressionGroup(std::unique_ptr<ISimpleExpression> expression)
    : m_expression(std::move(expression))
{
}

bool CommonExpressionGroup::Equals(const ISimpleExpression* other) const
{
    const auto* otherGroup = dynamic_cast<const CommonExpressionGroup*>(other);
    if (!otherGroup || !m_expression->Equals(otherGroup->m_expression.get()) || m_has_group_after != otherGroup->m_has_group_after)
        return false;
    if (!m_group_after || !otherGroup->m_group_after)
        return m_group_after == otherGroup->m_group_after;
    return m_group_after->Equals(otherGroup->m_group_after.get());
}

bool CommonExpressionGroup::IsStatic() const
{
    return !m_has_group_after && m_expression->IsStatic();
}

SimpleExpressionValue CommonExpressionGroup::EvaluateStatic() const
{
    return m_expression->EvaluateStatic();
}

SimpleExpressionValue CommonExpressionGroup::EvaluateNonStatic(const ISimpleExpressionScopeValues* scopeValues) const
{
    return m_expression->EvaluateNonStatic(scopeValues);
}

bool CommonExpressionUnclosed::Equals(const ISimpleExpression* other) const
{
    const auto* otherUnclosed = dynamic_cast<const CommonExpressionUnclosed*>(other);
    return otherUnclosed && m_left_out == otherUnclosed->m_left_out && m_expression->Equals(otherUnclosed->m_expression.get());
}

bool CommonExpressionUnclosed::IsStatic() const
{
    return false;
}

SimpleExpressionValue CommonExpressionUnclosed::EvaluateStatic() const
{
    return SimpleExpressionValue(0);
}

SimpleExpressionValue CommonExpressionUnclosed::EvaluateNonStatic(const ISimpleExpressionScopeValues* scopeValues) const
{
    return SimpleExpressionValue(0);
}

bool CommonExpressionArgumentGroup::Equals(const ISimpleExpression* other) const
{
    const auto* otherGroup = dynamic_cast<const CommonExpressionArgumentGroup*>(other);
    if (!otherGroup || otherGroup->m_args.size() != m_args.size())
        return false;

    for (auto i = 0uz; i < m_args.size(); i++)
    {
        if (!m_args[i]->Equals(otherGroup->m_args[i].get()))
            return false;
    }

    return true;
}

bool CommonExpressionArgumentGroup::IsStatic() const
{
    return false;
}

SimpleExpressionValue CommonExpressionArgumentGroup::EvaluateStatic() const
{
    return SimpleExpressionValue(0);
}

SimpleExpressionValue CommonExpressionArgumentGroup::EvaluateNonStatic(const ISimpleExpressionScopeValues* scopeValues) const
{
    return SimpleExpressionValue(0);
}
