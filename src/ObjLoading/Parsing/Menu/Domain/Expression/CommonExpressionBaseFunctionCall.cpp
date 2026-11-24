#include "CommonExpressionBaseFunctionCall.h"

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

CommonExpressionBaseFunctionCall::CommonExpressionBaseFunctionCall(std::string functionName, size_t functionIndex)
    : m_function_name(std::move(functionName)),
      m_function_index(functionIndex)
{
}

bool CommonExpressionBaseFunctionCall::Equals(const ISimpleExpression* other) const
{
    const auto otherFunctionCall = dynamic_cast<const CommonExpressionBaseFunctionCall*>(other);

    if (!otherFunctionCall || m_function_name != otherFunctionCall->m_function_name || m_function_index != otherFunctionCall->m_function_index
        || m_args.size() != otherFunctionCall->m_args.size()
        || !GroupAfterEquals(m_has_group_after, m_group_after.get(), otherFunctionCall->m_has_group_after, otherFunctionCall->m_group_after.get()))
    {
        return false;
    }

    for (auto i = 0u; i < m_args.size(); i++)
    {
        const auto* arg = m_args[i].get();
        const auto* otherArg = otherFunctionCall->m_args[i].get();

        if (!arg->Equals(otherArg))
            return false;
    }

    return true;
}

bool CommonExpressionBaseFunctionCall::IsStatic() const
{
    return false;
}

SimpleExpressionValue CommonExpressionBaseFunctionCall::EvaluateStatic() const
{
    return SimpleExpressionValue(0);
}

SimpleExpressionValue CommonExpressionBaseFunctionCall::EvaluateNonStatic(const ISimpleExpressionScopeValues* scopeValues) const
{
    return SimpleExpressionValue(0);
}
