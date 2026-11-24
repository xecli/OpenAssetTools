#include "CommonExpressionCustomFunctionCall.h"

using namespace menu;

namespace
{
    bool GroupAfterEquals(const bool hasGroup, const ISimpleExpression* group, const bool otherHasGroup, const ISimpleExpression* otherGroup)
    {
        if (hasGroup != otherHasGroup)
            return false;
        if (!group || !otherGroup)
            return group == otherGroup;
        return group->Equals(otherGroup);
    }
} // namespace

CommonExpressionCustomFunctionCall::CommonExpressionCustomFunctionCall(std::string functionName)
    : m_function_name(std::move(functionName))
{
}

bool CommonExpressionCustomFunctionCall::Equals(const ISimpleExpression* other) const
{
    const auto otherFunctionCall = dynamic_cast<const CommonExpressionCustomFunctionCall*>(other);
    return otherFunctionCall && m_function_name == otherFunctionCall->m_function_name
           && GroupAfterEquals(m_has_group_after, m_group_after.get(), otherFunctionCall->m_has_group_after, otherFunctionCall->m_group_after.get());
}

bool CommonExpressionCustomFunctionCall::IsStatic() const
{
    return false;
}

SimpleExpressionValue CommonExpressionCustomFunctionCall::EvaluateStatic() const
{
    return SimpleExpressionValue(0);
}

SimpleExpressionValue CommonExpressionCustomFunctionCall::EvaluateNonStatic(const ISimpleExpressionScopeValues* scopeValues) const
{
    return SimpleExpressionValue(0);
}
