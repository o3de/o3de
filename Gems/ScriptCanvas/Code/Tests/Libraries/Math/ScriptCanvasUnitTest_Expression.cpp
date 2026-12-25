/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 */

#include <AzCore/Component/Entity.h>
#include <AzCore/Console/Console.h>
#include <AzCore/Console/LoggerSystemComponent.h>
#include <AzCore/Script/lua/lua.h>
#include <AzCore/Serialization/SerializeContext.h>
#include <ScriptCanvas/Core/Graph.h>
#include <ScriptCanvas/Core/ModifiableDatumView.h>
#include <ScriptCanvas/Debugger/StatusBus.h>
#include <ScriptCanvas/Execution/Interpreted/ExecutionInterpretedAPI.h>
#include <ScriptCanvas/Libraries/Math/MathExpression.h>
#include <ScriptCanvas/Translation/GraphToLuaUtility.h>
#include <ScriptCanvas/Utils/Expression.h>
#include <Tests/Framework/ScriptCanvasUnitTestFixture.h>

#include <cmath>

namespace ScriptCanvasUnitTest
{
    AZ_CVAR(double, sc_eval_test_value, 9, nullptr, AZ::ConsoleFunctorFlags::DontReplicate, "Expression console test value");
    AZ_CVAR(int, sc_eval_test_int, -3, nullptr, AZ::ConsoleFunctorFlags::DontReplicate, "Signed number");
    AZ_CVAR(AZ::u64, sc_eval_test_uint, 17, nullptr, AZ::ConsoleFunctorFlags::DontReplicate, "Unsigned number");
    AZ_CVAR(AZ::CVarFixedString, sc_eval_test_text, "123abc", nullptr, AZ::ConsoleFunctorFlags::DontReplicate, "Text with numeric prefix");
    AZ_CVAR(bool, sc_eval_test_bool, true, nullptr, AZ::ConsoleFunctorFlags::DontReplicate, "Boolean");
    AZ_CVAR(char, sc_eval_test_char, '7', nullptr, AZ::ConsoleFunctorFlags::DontReplicate, "Digit as text");

    class ScriptCanvasMathExpressionTests : public ScriptCanvasUnitTestFixture
    {
    protected:
        static ScriptCanvas::Expression::Result<ScriptCanvas::Expression::Program> Parse(const AZStd::string& source)
        {
            const auto tokens = ScriptCanvas::Expression::Tokenize(source, true);
            if (!tokens)
            {
                return { {}, tokens.m_error };
            }
            return ScriptCanvas::Expression::ShuntingYard(tokens.m_value);
        }

        void CheckLua(const AZStd::string& source, const ScriptCanvas::Expression::Bindings& bindings = {})
        {
            SCOPED_TRACE(source.c_str());
            const auto parsed = Parse(source);
            ASSERT_TRUE(parsed) << parsed.m_error.c_str();
            const auto values = ScriptCanvas::Expression::Bind(parsed.m_value, bindings);
            ASSERT_TRUE(values) << values.m_error.c_str();
            const auto expected = ScriptCanvas::Expression::Evaluate(parsed.m_value, values.m_value);
            lua_State* state = luaL_newstate();
            ASSERT_NE(state, nullptr);
            lua_register(state, "SC_MathExpression", &ScriptCanvas::Execution::EvaluateMathExpression);
            const auto script = "local graph = {}; return function(...) return SC_MathExpression(graph, " +
                ScriptCanvas::Translation::MakeRuntimeSafeStringLiteral(source) + ", ...) end";
            const int loaded = luaL_loadbuffer(state, script.data(), script.size(), "MathExpressionTest");
            EXPECT_EQ(loaded, LUA_OK) << (loaded == LUA_OK ? "" : lua_tostring(state, -1));
            if (loaded == LUA_OK && lua_pcall(state, 0, 1, 0) == LUA_OK)
            {
                // A second call exercises the cached native program with the same bound inputs.
                for (int pass = 0; pass < 2; ++pass)
                {
                    lua_pushvalue(state, -1);
                    for (double value : values.m_value)
                    {
                        lua_pushnumber(state, value);
                    }
                    const int status = lua_pcall(state, static_cast<int>(values.m_value.size()), 1, 0);
                    if (expected)
                    {
                        EXPECT_EQ(status, LUA_OK) << (status == LUA_OK ? "" : lua_tostring(state, -1));
                        EXPECT_EQ(lua_type(state, -1), LUA_TNUMBER);
                        EXPECT_NEAR(lua_tonumber(state, -1), expected.m_value, 1e-12 * std::fmax(1, std::abs(expected.m_value)));
                    }
                    else
                    {
                        EXPECT_NE(status, LUA_OK);
                    }
                    lua_pop(state, 1);
                }
            }
            else if (loaded == LUA_OK)
            {
                ADD_FAILURE() << lua_tostring(state, -1);
            }
            lua_close(state);
        }
    };

    TEST_F(ScriptCanvasMathExpressionTests, NativeLuaBridgeMatchesEvaluatorAndLazyTernaries)
    {
        for (const char* expression : { "2 + 3 * 4 - 5 / 2",
                                        "-5 % 2",
                                        "5.5 % 2",
                                        "2^3^2",
                                        "2**3**2",
                                        "-2^2",
                                        "2^-2",
                                        "1<2",
                                        "2<=2",
                                        "3>2",
                                        "3>=3",
                                        "1==2",
                                        "2!=3",
                                        "!0",
                                        "!!5",
                                        "0&&2",
                                        "1||0",
                                        "(1<2) + (2>3)",
                                        "false || true && false",
                                        "tRuE && !FaLsE",
                                        "TRUE ? 7 : 1/0",
                                        "((   ((   )  )(       2.0) + 2.0)*(4.0 - 3.0)) / (((2.0              )))",
                                        "sin(pi/2)+cos(0)+tan(0)",
                                        "asin(1)+acos(0)-atan(1)*4",
                                        "atan2(1,0)",
                                        "sinh(0)+cosh(0)+tanh(0)",
                                        "asinh(0)+acosh(1)+atanh(0)",
                                        "exp(0)+exp2(3)+sqrt(9)+cbrt(-8)",
                                        "log(e)+ln(e)+log2(8)+log10(100)",
                                        "abs(-2)+floor(1.9)+ceil(1.1)+round(-1.5)+trunc(-1.9)",
                                        "max(1,min(3,pow(2,3)))+hypot(3,4)",
                                        "1?7:1/0",
                                        "0?sqrt(-1):8",
                                        "0?2:0?4:5",
                                        "1?0?1/0:6:sqrt(-1)",
                                        "(1?0:1)?2:3",
                                        "max(1?2:3,0?4:5)",
                                        "1?0:9",
                                        "0||1?2:3",
                                        "0&&1/0",
                                        "1||sqrt(-1)",
                                        "1/0",
                                        "exp(1000)" })
        {
            CheckLua(expression);
        }

        CheckLua("{x}>0 ? sqrt({x}) : {fallback}", { { "x", -4 }, { "fallback", 7 } });
        CheckLua("{x}>0 ? sqrt({x}) : {fallback}", { { "x", 9 }, { "fallback", 7 } });
        CheckLua("{pi}+{input with spaces}*{pi}", { { "pi", 2 }, { "input with spaces", 3 } });
        CheckLua("{a@]]\"}+1", { { "a@]]\"", 2 } });
    }

    TEST_F(ScriptCanvasMathExpressionTests, NativeLuaBridgeRebindsAndRejectsInvalidArguments)
    {
        lua_State* state = luaL_newstate();
        ASSERT_NE(state, nullptr);
        lua_register(state, "SC_MathExpression", &ScriptCanvas::Execution::EvaluateMathExpression);
        lua_newtable(state);
        const auto call = [&](const char* source, AZStd::initializer_list<double> values)
        {
            lua_getglobal(state, "SC_MathExpression");
            lua_pushvalue(state, 1);
            lua_pushstring(state, source);
            for (double value : values)
            {
                lua_pushnumber(state, value);
            }
            return lua_pcall(state, static_cast<int>(values.size()) + 2, 1, 0);
        };
        const char* source = "{x}>0 ? sqrt({x}) : {fallback}";
        EXPECT_EQ(call(source, { 9, 7 }), LUA_OK);
        EXPECT_DOUBLE_EQ(lua_tonumber(state, -1), 3);
        lua_pop(state, 1);
        EXPECT_EQ(call(source, { -4, 7 }), LUA_OK);
        EXPECT_DOUBLE_EQ(lua_tonumber(state, -1), 7);
        lua_pop(state, 1);
        EXPECT_NE(call(source, { 9 }), LUA_OK);
        lua_pop(state, 1);
        EXPECT_NE(call("1 +", {}), LUA_OK);
        lua_pop(state, 1);
        EXPECT_NE(call("1 / 0", {}), LUA_OK);
        lua_pop(state, 1);
        lua_getglobal(state, "SC_MathExpression");
        lua_pushvalue(state, 1);
        lua_pushstring(state, "{x}");
        lua_pushboolean(state, true);
        EXPECT_NE(lua_pcall(state, 3, 1, 0), LUA_OK);
        lua_pop(state, 1);
        lua_getglobal(state, "SC_MathExpression");
        lua_pushvalue(state, 1);
        lua_pushstring(state, source);
        lua_pushnumber(state, 25);
        lua_pushboolean(state, false);
        EXPECT_NE(lua_pcall(state, 4, 1, 0), LUA_OK);
        lua_pop(state, 1);
        EXPECT_EQ(call(source, { -1, 42 }), LUA_OK);
        EXPECT_DOUBLE_EQ(lua_tonumber(state, -1), 42);
        lua_pop(state, 1);
        const char* division = "{x} + 4 / {y}";
        EXPECT_NE(call(division, { 10, 0 }), LUA_OK);
        lua_pop(state, 1);
        EXPECT_EQ(call(division, { 3, 2 }), LUA_OK);
        EXPECT_DOUBLE_EQ(lua_tonumber(state, -1), 5);
        lua_pop(state, 1);
        // Closing the state must release all cached native programs, including error paths.
        lua_close(state);
    }

    TEST_F(ScriptCanvasMathExpressionTests, ConsoleFunctorBindsCvarsAndReportsErrors)
    {
        AZ::Console console;
        console.LinkDeferredFunctors(AZ::ConsoleFunctorBase::GetDeferredHead());
        AZ::Interface<AZ::IConsole>::Register(&console);
        AZ::LoggerSystemComponent logger;
        AZStd::string output;
        AZ::LogLevel lastLevel = AZ::LogLevel::Trace;
        AZ::ILogger::LogEvent::Handler logHandler(
            [&](AZ::LogLevel level, const char* message, const char*, const char*, int32_t)
            {
                const AZStd::string_view text(message);
                if (text.starts_with("sc_eval:") || text.starts_with("Usage: sc_eval"))
                {
                    output += message;
                    lastLevel = level;
                }
            });
        logger.BindLogHandler(logHandler);
        EXPECT_NE(console.FindCommand("sc_eval"), nullptr);
        auto expectResult = [&](const char* command, const char* expected)
        {
            SCOPED_TRACE(command);
            output.clear();
            EXPECT_TRUE(console.PerformCommand(command));
            EXPECT_EQ(lastLevel, AZ::LogLevel::Info);
            EXPECT_STREQ(output.c_str(), expected);
        };

        EXPECT_TRUE(console.PerformCommand("sc_eval_test_value 9"));
        expectResult("sc_eval {sc_eval_test_value} > 0 ? sqrt(sc_eval_test_value) : 1/0", "sc_eval: 3");
        EXPECT_TRUE(console.PerformCommand("sc_eval_test_value -4"));
        expectResult("sc_eval sc_eval_test_value > 0 ? sqrt(sc_eval_test_value) : 7", "sc_eval: 7");
        expectResult("sc_eval \"sin(pi / 2)\"", "sc_eval: 1");
        expectResult("sc_eval {sc_eval_test_int} + sc_eval_test_uint", "sc_eval: 14");

        output.clear();
        EXPECT_TRUE(console.PerformCommand("sc_eval missing_expression_test_cvar + 1"));
        EXPECT_NE(output.find("Unknown or non-numeric console variable"), AZStd::string::npos);
        EXPECT_EQ(lastLevel, AZ::LogLevel::Warn);
        output.clear();
        EXPECT_TRUE(console.PerformCommand("sc_eval 1 / 0"));
        EXPECT_NE(output.find("Division by zero"), AZStd::string::npos);
        EXPECT_EQ(lastLevel, AZ::LogLevel::Warn);
        output.clear();
        EXPECT_TRUE(console.PerformCommand("sc_eval 1 +"));
        EXPECT_NE(output.find("incomplete expression"), AZStd::string::npos);
        EXPECT_EQ(lastLevel, AZ::LogLevel::Warn);
        output.clear();
        EXPECT_TRUE(console.PerformCommand("sc_eval"));
        EXPECT_NE(output.find("Usage: sc_eval"), AZStd::string::npos);
        EXPECT_EQ(lastLevel, AZ::LogLevel::Info);
        for (const char* command : { "sc_eval sc_eval_test_text + 1", "sc_eval sc_eval_test_bool", "sc_eval sc_eval_test_char", "sc_eval sc_eval" })
        {
            output.clear();
            EXPECT_TRUE(console.PerformCommand(command));
            EXPECT_EQ(lastLevel, AZ::LogLevel::Warn) << command << " " << output.c_str();
            EXPECT_NE(output.find("Unknown or non-numeric console variable"), AZStd::string::npos) << output.c_str();
        }
        output.clear();
        EXPECT_TRUE(console.PerformCommand("sc_eval_test_text 123"));
        EXPECT_TRUE(console.PerformCommand("sc_eval sc_eval_test_text"));
        EXPECT_EQ(lastLevel, AZ::LogLevel::Warn) << output.c_str();
        EXPECT_NE(output.find("Unknown or non-numeric console variable"), AZStd::string::npos) << output.c_str();
        EXPECT_TRUE(console.PerformCommand("sc_eval_test_text 123abc"));
        AZ::Interface<AZ::IConsole>::Unregister(&console);
    }

    class EditableMathExpression : public ScriptCanvas::Nodes::Math::MathExpression
    {
    public:
        void SetExpression(const AZStd::string& source)
        {
            m_format = source;
            ParseFormat(false);
        }
        void Restore()
        {
            OnInit();
        }
        ScriptCanvas::SlotId AddInput()
        {
            return HandleExtension(GetExtensionId());
        }
        void FinishInput()
        {
            FinalizeExtension(GetExtensionId());
        }
        void Attach(ScriptCanvas::Graph& graph)
        {
            SetOwningScriptCanvasId(graph.GetScriptCanvasId());
        }
        void CancelInput(const ScriptCanvas::SlotId& id)
        {
            DeleteSlot(id);
            ExtensionCancelled(GetExtensionId());
        }
        bool IsValid()
        {
            ScriptCanvas::ValidationResults results;
            return OnValidateNode(results);
        }
    };

    TEST_F(ScriptCanvasMathExpressionTests, ExpressionEditsPreservePinIdsDefaultsAndRepeatedVariables)
    {
        AZ::Entity entity("Math Expression");
        auto* node = aznew EditableMathExpression;
        entity.AddComponent(node);
        node->ConfigureSlots();
        node->SetExpression("{x}+{y}+{x}");
        const auto x = node->GetSlotId("x");
        const auto y = node->GetSlotId("y");
        ASSERT_TRUE(x.IsValid());
        ASSERT_TRUE(y.IsValid());
        EXPECT_EQ(node->GetSlotsByName().size(), 2);
        EXPECT_EQ(node->FindDatum(x)->GetType(), ScriptCanvas::Data::Type::Number());
        {
            ScriptCanvas::ModifiableDatumView datum;
            ASSERT_TRUE(node->FindModifiableDatumView(x, datum));
            datum.SetAs(17.0);
        }
        node->SetExpression("{y}>0 ? {x}^2 : {new pin}");
        EXPECT_EQ(node->GetSlotId("x"), x);
        EXPECT_EQ(node->GetSlotId("y"), y);
        ASSERT_NE(node->FindDatum(x), nullptr);
        EXPECT_DOUBLE_EQ(*node->FindDatum(x)->GetAs<double>(), 17);
        EXPECT_EQ(node->GetSlotsByName().size(), 3);
        node->Restore();
        EXPECT_EQ(node->GetSlotId("x"), x);
        EXPECT_EQ(node->GetSlotsByName().at("x"), x);
        node->SetExpression("{x} ?");
        EXPECT_FALSE(node->IsValid());
        EXPECT_EQ(node->GetSlotId("x"), x);
        EXPECT_EQ(node->GetSlotId("y"), y);
        node->SetExpression("{x}");
        EXPECT_TRUE(node->IsValid());
        EXPECT_EQ(node->GetSlotId("x"), x);
        EXPECT_FALSE(node->GetSlotId("y").IsValid());
        EXPECT_EQ(node->GetSlotsByName().size(), 1);
        node->SetExpression("{Result}+1");
        EXPECT_FALSE(node->IsValid());
        EXPECT_EQ(node->GetSlotId("x"), x);
    }

    TEST_F(ScriptCanvasMathExpressionTests, EmptyNodeCanAddItsFirstVariablePin)
    {
        AZ::Entity entity("Math Expression");
        auto* node = aznew EditableMathExpression;
        entity.AddComponent(node);
        node->ConfigureSlots();
        node->Restore();
        const auto input = node->AddInput();
        EXPECT_TRUE(input.IsValid());
        EXPECT_EQ(node->GetSlotId("Value"), input);
        EXPECT_EQ(node->GetRawFormat(), "{Value}");
        EXPECT_TRUE(node->IsValid());
        node->FinishInput();
    }

    TEST_F(ScriptCanvasMathExpressionTests, EditingReferencesKeepsTheirBindingModeAndLocalDefault)
    {
        struct TestGraph : ScriptCanvas::Graph
        {
            ScriptCanvas::GraphVariable m_variable{ ScriptCanvas::Datum(9.0) };

            ScriptCanvas::GraphVariable* FindVariableById(const ScriptCanvas::VariableId& id) override
            {
                if (id == m_variable.GetVariableId())
                {
                    return &m_variable;
                }
                return nullptr;
            }
        } graph;
        graph.Init();
        AZ::Entity entity("Math Expression");
        auto* node = aznew EditableMathExpression;
        entity.AddComponent(node);
        node->Attach(graph);
        node->ConfigureSlots();
        node->SetExpression("{x} + {y}");
        const auto x = node->GetSlotId("x");
        const auto y = node->GetSlotId("y");
        ASSERT_NE(node->GetSlot(x), nullptr);
        ASSERT_NE(node->GetSlot(y), nullptr);
        auto expectXValue = [node, x](double expected)
        {
            const auto* datum = node->FindDatum(x);
            ASSERT_NE(datum, nullptr);
            const auto* value = datum->GetAs<double>();
            ASSERT_NE(value, nullptr);
            EXPECT_DOUBLE_EQ(*value, expected);
        };

        {
            ScriptCanvas::ModifiableDatumView datum;
            ASSERT_TRUE(node->FindModifiableDatumView(x, datum));
            datum.SetAs(17.0);
        }
        node->GetSlot(x)->SetVariableReference(graph.m_variable.GetVariableId());
        expectXValue(9.0);
        ASSERT_TRUE(node->GetSlot(y)->ConvertToReference());
        ASSERT_FALSE(node->GetSlot(y)->GetVariableReference().IsValid());

        node->SetExpression("{y} * {x} + {x}");
        ASSERT_EQ(node->GetSlotId("x"), x);
        ASSERT_EQ(node->GetSlotId("y"), y);
        ASSERT_NE(node->GetSlot(x), nullptr);
        ASSERT_NE(node->GetSlot(y), nullptr);
        EXPECT_TRUE(node->GetSlot(y)->IsVariableReference());
        EXPECT_FALSE(node->GetSlot(y)->GetVariableReference().IsValid());
        EXPECT_EQ(node->GetSlot(x)->GetVariableReference(), graph.m_variable.GetVariableId());
        expectXValue(9.0);
        ASSERT_TRUE(node->GetSlot(x)->ConvertToValue());
        expectXValue(17.0);
    }

    TEST_F(ScriptCanvasMathExpressionTests, CancellingFirstInputRestoresEmptyExpression)
    {
        AZ::Entity entity("Math Expression");
        auto* node = aznew EditableMathExpression;
        entity.AddComponent(node);
        node->ConfigureSlots();
        node->Restore();
        const auto pin = node->AddInput();
        ASSERT_TRUE(pin.IsValid());
        node->CancelInput(pin);
        EXPECT_TRUE(node->GetRawFormat().empty());
        EXPECT_TRUE(node->GetSlotsByName().empty());
        EXPECT_FALSE(node->IsValid());
        EXPECT_TRUE(node->AddInput().IsValid());
        node->FinishInput();
        EXPECT_TRUE(node->IsValid());
    }

    TEST_F(ScriptCanvasMathExpressionTests, VersionConversionDiscardsOnlyTheOldParserCache)
    {
        AZ::SerializeContext context;
        AZ::SerializeContext::DataElementNode element;
        ASSERT_GE(element.AddElementWithData(context, "m_format", AZStd::string("{x}+1")), 0);
        ASSERT_GE(element.AddElementWithData(context, "m_expressionTree", 42), 0);
        EXPECT_TRUE(ScriptCanvas::Nodes::Internal::ExpressionNodeBase::VersionConverter(context, element));
        EXPECT_EQ(element.FindElement(AZ_CRC_CE("m_expressionTree")), -1);
        const int format = element.FindElement(AZ_CRC_CE("m_format"));
        ASSERT_GE(format, 0);
        AZStd::string text;
        ASSERT_TRUE(element.GetSubElement(format).GetData(text));
        EXPECT_EQ(text, "{x}+1");
    }
} // namespace ScriptCanvasUnitTest
