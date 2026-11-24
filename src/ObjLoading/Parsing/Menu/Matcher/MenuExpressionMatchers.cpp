#include "MenuExpressionMatchers.h"

#include "Game/IW3/IW3.h"
#include "Game/IW3/MenuConstantsIW3.h"
#include "Game/IW4/IW4.h"
#include "Game/IW4/MenuConstantsIW4.h"
#include "Game/IW5/IW5.h"
#include "Game/IW5/MenuConstantsIW5.h"
#include "Game/T4/MenuConstantsT4.h"
#include "Game/T4/T4.h"
#include "MenuMatcherFactory.h"
#include "Parsing/Menu/Domain/Expression/CommonExpressionBaseFunctionCall.h"
#include "Parsing/Menu/Domain/Expression/CommonExpressionCustomFunctionCall.h"
#include "Parsing/Menu/Domain/Expression/CommonExpressionGroup.h"

using namespace menu;

static constexpr int TAG_EXPRESSION_FUNCTION_CALL = SimpleExpressionMatchers::TAG_OFFSET_EXPRESSION_EXT + 1;
static constexpr int TAG_EXPRESSION_FUNCTION_CALL_END = SimpleExpressionMatchers::TAG_OFFSET_EXPRESSION_EXT + 2;
static constexpr int TAG_EXPRESSION_FUNCTION_CALL_GROUP_AFTER = SimpleExpressionMatchers::TAG_OFFSET_EXPRESSION_EXT + 3;
static constexpr int TAG_EXPRESSION_FUNCTION_CALL_GROUP_AFTER_END = SimpleExpressionMatchers::TAG_OFFSET_EXPRESSION_EXT + 4;
static constexpr int TAG_EXPRESSION_FUNCTION_ARGUMENT_GROUP = SimpleExpressionMatchers::TAG_OFFSET_EXPRESSION_EXT + 5;
static constexpr int TAG_EXPRESSION_FUNCTION_ARGUMENT_GROUP_END = SimpleExpressionMatchers::TAG_OFFSET_EXPRESSION_EXT + 6;
static constexpr int TAG_EXPRESSION_GROUP_AFTER_GROUP = SimpleExpressionMatchers::TAG_OFFSET_EXPRESSION_EXT + 7;
static constexpr int TAG_EXPRESSION_GROUP_AFTER_GROUP_END = SimpleExpressionMatchers::TAG_OFFSET_EXPRESSION_EXT + 8;

static constexpr int CAPTURE_FUNCTION_NAME = SimpleExpressionMatchers::CAPTURE_OFFSET_EXPRESSION_EXT + 1;

MenuExpressionMatchers::MenuExpressionMatchers(const MenuFileParserState* state)
    : SimpleExpressionMatchers(true, true, true, true, true),
      m_state(state)
{
}

MenuExpressionMatchers::MenuExpressionMatchers()
    : MenuExpressionMatchers(nullptr)
{
}

std::unique_ptr<SimpleExpressionMatchers::matcher_t> MenuExpressionMatchers::ParseOperandExtension(const supplier_t* labelSupplier) const
{
    const MenuMatcherFactory create(labelSupplier);

    return create.Or({
        create
            .And({
                create.Identifier().Capture(CAPTURE_FUNCTION_NAME),
                create.Char('('),
                create.Optional(create.And({
                    create.Label(LABEL_EXPRESSION),
                    create.OptionalLoop(create.And({
                        create.Char(','),
                        create.Label(LABEL_EXPRESSION),
                    })),
                })),
                create.Char(')').Tag(TAG_EXPRESSION_FUNCTION_CALL_END),
                // IW5 stores a parenthesized group after some function calls; see CommonExpressionBaseFunctionCall
                create.Optional(create
                                    .And({
                                        create.Char('('),
                                        create.Optional(create.Label(LABEL_EXPRESSION)),
                                        create.Char(')').Tag(TAG_EXPRESSION_FUNCTION_CALL_GROUP_AFTER_END),
                                    })
                                    .Tag(TAG_EXPRESSION_FUNCTION_CALL_GROUP_AFTER)),
            })
            .Tag(TAG_EXPRESSION_FUNCTION_CALL),
        // Stored statements contain parenthesized lists of function arguments, "f((a, b), c)" or "f(((a, b)))"; they are
        // only kept in the stored statement form, see CommonExpressionArgumentGroup
        create
            .And({
                create.Char('('),
                create.Label(LABEL_EXPRESSION),
                create.Loop(create.And({
                    create.Char(','),
                    create.Label(LABEL_EXPRESSION),
                })),
                create.Char(')').Tag(TAG_EXPRESSION_FUNCTION_ARGUMENT_GROUP_END),
            })
            .Tag(TAG_EXPRESSION_FUNCTION_ARGUMENT_GROUP),
    });
}

const std::unordered_map<std::string, size_t>& MenuExpressionMatchers::GetBaseFunctionMapForFeatureLevel(const FeatureLevel featureLevel)
{
    if (featureLevel == FeatureLevel::IW3)
    {
        static std::unordered_map<std::string, size_t> iw3FunctionMap;
        static bool iw3FunctionMapInitialized = false;

        if (!iw3FunctionMapInitialized)
        {
            for (size_t i = IW3::OP_FIRSTFUNCTIONCALL; i < std::extent_v<decltype(IW3::g_expFunctionNames)>; i++)
            {
                std::string functionName(IW3::g_expFunctionNames[i]);
                utils::MakeStringLowerCase(functionName);
                iw3FunctionMap.emplace(std::make_pair(std::move(functionName), i));
            }
        }

        return iw3FunctionMap;
    }

    if (featureLevel == FeatureLevel::T4)
    {
        static std::unordered_map<std::string, size_t> t4FunctionMap;
        static bool t4FunctionMapInitialized = false;

        if (!t4FunctionMapInitialized)
        {
            for (size_t i = T4::OP_FIRSTFUNCTIONCALL; i < std::extent_v<decltype(T4::g_expFunctionNames)>; i++)
            {
                std::string functionName(T4::g_expFunctionNames[i]);
                utils::MakeStringLowerCase(functionName);
                t4FunctionMap.emplace(std::make_pair(std::move(functionName), i));
            }
        }

        return t4FunctionMap;
    }

    if (featureLevel == FeatureLevel::IW4)
    {
        static std::unordered_map<std::string, size_t> iw4FunctionMap;
        static bool iw4FunctionMapInitialized = false;

        if (!iw4FunctionMapInitialized)
        {
            for (size_t i = IW4::expressionFunction_e::EXP_FUNC_DYN_START; i < std::extent_v<decltype(IW4::g_expFunctionNames)>; i++)
            {
                std::string functionName(IW4::g_expFunctionNames[i]);
                utils::MakeStringLowerCase(functionName);
                iw4FunctionMap.emplace(std::make_pair(functionName, i));
            }
        }

        return iw4FunctionMap;
    }
    if (featureLevel == FeatureLevel::IW5)
    {
        static std::unordered_map<std::string, size_t> iw5FunctionMap;
        static bool iw5FunctionMapInitialized = false;

        if (!iw5FunctionMapInitialized)
        {
            for (size_t i = IW5::expressionFunction_e::EXP_FUNC_DYN_START; i < std::extent_v<decltype(IW5::g_expFunctionNames)>; i++)
            {
                std::string functionName(IW5::g_expFunctionNames[i]);
                utils::MakeStringLowerCase(functionName);
                iw5FunctionMap.emplace(std::make_pair(std::move(functionName), i));
            }
        }

        return iw5FunctionMap;
    }

    assert(false);
    throw ParsingException(TokenPos(), "Feature level has no functions registered!!");
}

template<typename FunctionCall_t>
void MenuExpressionMatchers::ProcessGroupAfterCall(SequenceResult<SimpleParserValue>& result, const TokenPos& pos, FunctionCall_t& functionCall) const
{
    if (result.PeekAndRemoveIfTag(TAG_EXPRESSION_FUNCTION_CALL_GROUP_AFTER) != TAG_EXPRESSION_FUNCTION_CALL_GROUP_AFTER)
        return;

    // Only the IW5 menu converter stores it
    if (m_state->m_feature_level != FeatureLevel::IW5)
        throw ParsingException(pos, "A parenthesized group after a function call is not supported for this game");

    functionCall.m_has_group_after = true;
    if (result.PeekAndRemoveIfTag(TAG_EXPRESSION_FUNCTION_CALL_GROUP_AFTER_END) != TAG_EXPRESSION_FUNCTION_CALL_GROUP_AFTER_END)
    {
        functionCall.m_group_after = ProcessExpression(result);
        if (result.PeekAndRemoveIfTag(TAG_EXPRESSION_FUNCTION_CALL_GROUP_AFTER_END) != TAG_EXPRESSION_FUNCTION_CALL_GROUP_AFTER_END)
            throw ParsingException(pos, "Unterminated parenthesized group after function call");
    }
}

std::unique_ptr<SimpleExpressionMatchers::matcher_t> MenuExpressionMatchers::ParseParenthesisSuffix(const supplier_t* labelSupplier) const
{
    const MenuMatcherFactory create(labelSupplier);

    // Stored statements contain a parenthesized group right after another one, "(x) ()"; see CommonExpressionGroup
    return create.Optional(create
                               .And({
                                   create.Char('('),
                                   create.Optional(create.Label(LABEL_EXPRESSION)),
                                   create.Char(')').Tag(TAG_EXPRESSION_GROUP_AFTER_GROUP_END),
                               })
                               .Tag(TAG_EXPRESSION_GROUP_AFTER_GROUP));
}

std::unique_ptr<ISimpleExpression> MenuExpressionMatchers::ProcessParenthesizedExpression(std::unique_ptr<ISimpleExpression> expression,
                                                                                          SequenceResult<SimpleParserValue>& result) const
{
    const auto hasGroupAfter = result.PeekAndRemoveIfTag(TAG_EXPRESSION_GROUP_AFTER_GROUP) == TAG_EXPRESSION_GROUP_AFTER_GROUP;
    if (!m_state || !m_state->m_stored_statement_form)
    {
        if (hasGroupAfter)
            throw ParsingException(TokenPos(), "A parenthesized group after another one is only kept in the stored statement form");
        return expression;
    }

    auto group = std::make_unique<CommonExpressionGroup>(std::move(expression));
    if (hasGroupAfter)
    {
        group->m_has_group_after = true;
        if (result.PeekAndRemoveIfTag(TAG_EXPRESSION_GROUP_AFTER_GROUP_END) != TAG_EXPRESSION_GROUP_AFTER_GROUP_END)
        {
            group->m_group_after = ProcessExpression(result);
            if (result.PeekAndRemoveIfTag(TAG_EXPRESSION_GROUP_AFTER_GROUP_END) != TAG_EXPRESSION_GROUP_AFTER_GROUP_END)
                throw ParsingException(TokenPos(), "Unterminated parenthesized group after a group");
        }
    }

    return std::move(group);
}

std::unique_ptr<ISimpleExpression> MenuExpressionMatchers::ProcessOperandExtension(SequenceResult<SimpleParserValue>& result) const
{
    assert(m_state);
    if (m_state == nullptr)
        throw ParsingException(TokenPos(), "No state when processing menu operand extension!!");

    if (result.PeekAndRemoveIfTag(TAG_EXPRESSION_FUNCTION_ARGUMENT_GROUP) == TAG_EXPRESSION_FUNCTION_ARGUMENT_GROUP)
    {
        if (!m_state->m_stored_statement_form)
            throw ParsingException(TokenPos(), "A parenthesized list of arguments is only kept in the stored statement form");

        auto group = std::make_unique<CommonExpressionArgumentGroup>();
        while (result.PeekAndRemoveIfTag(TAG_EXPRESSION_FUNCTION_ARGUMENT_GROUP_END) != TAG_EXPRESSION_FUNCTION_ARGUMENT_GROUP_END)
            group->m_args.emplace_back(ProcessExpression(result));
        return std::move(group);
    }

    if (result.PeekAndRemoveIfTag(TAG_EXPRESSION_FUNCTION_CALL) != TAG_EXPRESSION_FUNCTION_CALL)
        throw ParsingException(TokenPos(), "Menu Operand Extension must be function call");

    const auto& functionCallToken = result.NextCapture(CAPTURE_FUNCTION_NAME);
    auto functionCallName = functionCallToken.IdentifierValue();
    utils::MakeStringLowerCase(functionCallName);

    if (m_state->m_stored_statement_form && functionCallName == "unclosed")
    {
        std::vector<std::unique_ptr<ISimpleExpression>> args;
        while (result.PeekAndRemoveIfTag(TAG_EXPRESSION_FUNCTION_CALL_END) != TAG_EXPRESSION_FUNCTION_CALL_END)
            args.emplace_back(ProcessExpression(result));
        if (args.size() != 2 || !args[0]->IsStatic() || args[0]->EvaluateStatic().m_type != SimpleExpressionValue::Type::INT)
            throw ParsingException(functionCallToken.GetPos(), "unclosed takes the count of left out parentheses and the statement");
        auto unclosed = std::make_unique<CommonExpressionUnclosed>();
        unclosed->m_left_out = args[0]->EvaluateStatic().m_int_value;
        unclosed->m_expression = std::move(args[1]);
        return std::move(unclosed);
    }

    const auto& baseFunctionMap = GetBaseFunctionMapForFeatureLevel(m_state->m_feature_level);
    const auto foundBaseFunction = baseFunctionMap.find(functionCallName);
    if (foundBaseFunction != baseFunctionMap.end())
    {
        auto functionCall = std::make_unique<CommonExpressionBaseFunctionCall>(std::move(functionCallName), foundBaseFunction->second);
        while (result.PeekAndRemoveIfTag(TAG_EXPRESSION_FUNCTION_CALL_END) != TAG_EXPRESSION_FUNCTION_CALL_END)
        {
            functionCall->m_args.emplace_back(ProcessExpression(result));
        }
        ProcessGroupAfterCall(result, functionCallToken.GetPos(), *functionCall);
        return std::move(functionCall);
    }

    const auto foundCustomFunction = m_state->m_functions_by_name.find(functionCallName);
    if (foundCustomFunction != m_state->m_functions_by_name.end())
    {
        auto functionCall = std::make_unique<CommonExpressionCustomFunctionCall>(std::move(functionCallName));

        if (result.PeekAndRemoveIfTag(TAG_EXPRESSION_FUNCTION_CALL_END) != TAG_EXPRESSION_FUNCTION_CALL_END)
            throw ParsingException(functionCallToken.GetPos(), "Custom functions cannot be called with arguments");

        ProcessGroupAfterCall(result, functionCallToken.GetPos(), *functionCall);
        return std::move(functionCall);
    }

    throw ParsingException(functionCallToken.GetPos(), "Unknown function");
}
