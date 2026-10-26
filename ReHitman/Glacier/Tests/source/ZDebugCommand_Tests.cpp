#include <Glacier/Debug/ZDebugCommand.h>
#include <Glacier/Debug/ZDebugIntRef.h>
#include <Glacier/Debug/ZDebugFloat.h>
#include <Glacier/Debug/ZDebugFloatRef.h>
#include <Glacier/Debug/ZDebugVarRef.h>
#include <Glacier/Debug/sCall_u.h>
#include <Glacier/ZUniAssert.h>

#include <gtest/gtest.h>

#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <string>

using namespace Glacier;

namespace
{
    static_assert(sizeof(ZDebugCommand) == 0x24);
    static_assert(sizeof(ZDebugIntRef) == 0x34);
    static_assert(sizeof(ZDebugFloatRef) == 0x34);
    static_assert(sizeof(ZDebugFloat) == 0x38);

    class ZTestCommand : public ZDebugCommand
    {
    public:
        ZTestCommand(const char* pszName, const char* pszDescription)
            : ZDebugCommand(pszName, pszDescription)
        {
        }

        void Execute(uint32_t iArgC, const char** ppszArgV) override
        {
            ++m_iExecuteCount;
        }

        int m_iExecuteCount = 0;
    };

    int CountRegisteredCommands()
    {
        int iCount = 0;
        for (ZDebugCommand* pCmd = ZDebugCommand::First(); pCmd; pCmd = pCmd->Next())
            ++iCount;
        return iCount;
    }

    ZDebugCommand* FindCommand(const char* pszName)
    {
        for (ZDebugCommand* pCmd = ZDebugCommand::First(); pCmd; pCmd = pCmd->Next())
        {
            if (std::strcmp(pCmd->Name(), pszName) == 0)
                return pCmd;
        }
        return nullptr;
    }
}

TEST(ZDebugCommand, ConstructionAppendsToGlobalRegistry)
{
    const int iBase = CountRegisteredCommands();

    {
        ZTestCommand cmd("rehitman_test_cmd_a", "test command A");

        EXPECT_EQ(CountRegisteredCommands(), iBase + 1);
        EXPECT_EQ(FindCommand("rehitman_test_cmd_a"), &cmd);
        EXPECT_STREQ(cmd.Name(), "rehitman_test_cmd_a");
        EXPECT_STREQ(cmd.Description(), "test command A");
        EXPECT_EQ(cmd.GetType(), ECLASS_UNKNOWN);
    }

    EXPECT_EQ(CountRegisteredCommands(), iBase);
    EXPECT_EQ(FindCommand("rehitman_test_cmd_a"), nullptr);
}

TEST(ZDebugCommand, RegistryKeepsConstructionOrder)
{
    ZTestCommand cmdA("rehitman_test_ord_a", "A");
    ZTestCommand cmdB("rehitman_test_ord_b", "B");
    ZTestCommand cmdC("rehitman_test_ord_c", "C");

    ASSERT_EQ(cmdA.Next(), &cmdB);
    ASSERT_EQ(cmdB.Next(), &cmdC);
    EXPECT_EQ(cmdC.Next(), nullptr);
}

TEST(ZDebugCommand, DestroyingElementRelinksList)
{
    ZTestCommand cmdA("rehitman_test_link_a", "A");
    ZTestCommand cmdC("rehitman_test_link_c", "C");

    {
        ZTestCommand cmdB("rehitman_test_link_b", "B");
        ASSERT_EQ(cmdA.Next(), &cmdC);
        ASSERT_EQ(cmdC.Next(), &cmdB);
        EXPECT_EQ(cmdB.Next(), nullptr);
    }

    ASSERT_EQ(cmdA.Next(), &cmdC);
    EXPECT_EQ(cmdC.Next(), nullptr);
}

TEST(ZDebugCommand, GetValuePointsAtInlineBuffer)
{
    ZTestCommand cmd("rehitman_test_value", "value");

    EXPECT_EQ(cmd.GetValue(), cmd.m_szValue);
}

TEST(ZDebugIntRef, RegistersItselfAndReportsIntType)
{
    int32_t iValue = 0;

    {
        ZDebugIntRef var(iValue, "rehitman_test_int", "test int", -1000000, 1000000, 1, nullptr);

        EXPECT_EQ(FindCommand("rehitman_test_int"), &var);
        EXPECT_EQ(var.GetType(), ECLASS_INT);
        EXPECT_EQ(static_cast<ZDebugCommand&>(var).GetPath(), nullptr);
    }

    EXPECT_EQ(FindCommand("rehitman_test_int"), nullptr);
}

TEST(ZDebugIntRef, IncDecClampToMinMax)
{
    int32_t iValue = 0;
    ZDebugIntRef var(iValue, "rehitman_test_clamp", "clamp", -2, 2, 1, nullptr);

    var.Inc();
    var.Inc();
    var.Inc();
    EXPECT_EQ(iValue, 2); // clamped at max

    var.Dec();
    var.Dec();
    var.Dec();
    var.Dec();
    var.Dec();
    EXPECT_EQ(iValue, -2); // clamped at min
}

TEST(ZDebugIntRef, ExecuteWithArgumentAssignsValue)
{
    int32_t iValue = 5;
    ZDebugIntRef var(iValue, "rehitman_test_exec", "exec", -1000000, 1000000, 1, nullptr);

    const char* apszArgs[] = { "rehitman_test_exec", "42" };
    var.Execute(2, apszArgs);

    EXPECT_EQ(iValue, 42);
}

TEST(ZDebugIntRef, ExecuteWithoutArgumentOnlyPrints)
{
    int32_t iValue = 7;
    ZDebugIntRef var(iValue, "rehitman_test_print", "print", -1000000, 1000000, 1, nullptr);

    const char* apszArgs[] = { "rehitman_test_print" };
    var.Execute(1, apszArgs);

    EXPECT_EQ(iValue, 7);
}

TEST(ZDebugIntRef, CalcValueFormatsIntoInlineBuffer)
{
    int32_t iValue = -123;
    ZDebugIntRef var(iValue, "rehitman_test_calc", "calc", -1000000, 1000000, 1, nullptr);

    var.CalcValue();

    EXPECT_STREQ(var.GetValue(), "-123");
}

TEST(ZDebugVarRef, AssignmentOperatorWritesThroughReference)
{
    int32_t iValue = 1;
    ZDebugIntRef var(iValue, "rehitman_test_assign", "assign", -100, 100, 1, nullptr);

    ZDebugVarRef<int32_t>& ref = var;
    ref = 55;

    EXPECT_EQ(iValue, 55);
    EXPECT_EQ(static_cast<int32_t>(var), 55);
}

TEST(ZDebugFloatRef, RegistersItselfAndReportsFloatType)
{
    float fValue = 0.0f;

    {
        ZDebugFloatRef var(fValue, "rehitman_test_float", "test float", -1000.0f, 1000.0f, 0.5f, nullptr);

        EXPECT_EQ(FindCommand("rehitman_test_float"), &var);
        EXPECT_EQ(var.GetType(), ECLASS_FLOAT);
    }

    EXPECT_EQ(FindCommand("rehitman_test_float"), nullptr);
}

TEST(ZDebugFloatRef, IncDecClampToMinMax)
{
    float fValue = 0.0f;
    ZDebugFloatRef var(fValue, "rehitman_test_fclamp", "clamp", -2.0f, 2.0f, 1.0f, nullptr);

    var.Inc();
    var.Inc();
    var.Inc();
    EXPECT_FLOAT_EQ(fValue, 2.0f); // clamped at max

    var.Dec();
    var.Dec();
    var.Dec();
    var.Dec();
    var.Dec();
    EXPECT_FLOAT_EQ(fValue, -2.0f); // clamped at min
}

TEST(ZDebugFloatRef, ExecuteWithArgumentAssignsValue)
{
    float fValue = 5.0f;
    ZDebugFloatRef var(fValue, "rehitman_test_fexec", "exec", -1000.0f, 1000.0f, 1.0f, nullptr);

    const char* apszArgs[] = { "rehitman_test_fexec", "42.5" };
    var.Execute(2, apszArgs);

    EXPECT_FLOAT_EQ(fValue, 42.5f);
}

TEST(ZDebugFloatRef, ExecuteWithoutArgumentOnlyPrints)
{
    float fValue = 7.0f;
    ZDebugFloatRef var(fValue, "rehitman_test_fprint", "print", -1000.0f, 1000.0f, 1.0f, nullptr);

    const char* apszArgs[] = { "rehitman_test_fprint" };
    var.Execute(1, apszArgs);

    EXPECT_FLOAT_EQ(fValue, 7.0f);
}

TEST(ZDebugFloatRef, CalcValueFormatsIntoInlineBuffer)
{
    float fValue = -1.5f;
    ZDebugFloatRef var(fValue, "rehitman_test_fcalc", "calc", -1000.0f, 1000.0f, 1.0f, nullptr);

    var.CalcValue();

    EXPECT_STREQ(var.GetValue(), "-1.500000");
}

TEST(ZDebugFloat, OwnsInternalValue)
{
    ZDebugFloat var("rehitman_test_fown", "own", -1000.0f, 1000.0f, 1.0f, nullptr, 3.25f);

    EXPECT_FLOAT_EQ(var.m_fValue, 3.25f);
    EXPECT_FLOAT_EQ(static_cast<float>(var), 3.25f);

    var.Inc();
    EXPECT_FLOAT_EQ(var.m_fValue, 4.25f);
}

namespace
{
    static_assert(sizeof(sCall_u) == 0x10);
    static_assert(offsetof(sCall_u, m_bIsConsoleLine) == 0x00);
    static_assert(offsetof(sCall_u, m_bDisplayOnce) == 0x01);
    static_assert(offsetof(sCall_u, m_szFile) == 0x04);
    static_assert(offsetof(sCall_u, m_iLine) == 0x08);
    static_assert(offsetof(sCall_u, m_eSeverity) == 0x0C);

    class DebugOutputTest : public testing::Test
    {
    protected:
        void SetUp() override
        {
            std::memcpy(m_aSavedSeverity, ZDebug::g_eChannelSeverity, sizeof(m_aSavedSeverity));
            for (auto& severity : ZDebug::g_eChannelSeverity)
                severity = ZDebug::eSEV_MSG;
        }

        void TearDown() override
        {
            std::memcpy(ZDebug::g_eChannelSeverity, m_aSavedSeverity, sizeof(m_aSavedSeverity));
        }

        static unsigned NextOnceId()
        {
            // The native once set persists across shuffled/repeated test runs.
            static unsigned id = 0;
            return ++id;
        }

        ZDebug::uSeverityEnums m_aSavedSeverity[19];
    };
}

TEST_F(DebugOutputTest, ArrowReturnsCallSiteWithoutEmittingMetadata)
{
    sCall_u call(__LINE__, __FILE__, ZDebug::eSEV_ERROR, false, false);
    testing::internal::CaptureStdout();
    EXPECT_EQ(call.operator->(), &call);
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "");
}

TEST_F(DebugOutputTest, PrintFormatsArgumentsAndTreatsResultAsText)
{
    sCall_u call(__LINE__, __FILE__, ZDebug::eSEV_PRINT, false, false);
    testing::internal::CaptureStdout();
    call->_uPrint("name=%s id=%d hex=%04X value=%.2f %%", "test%name", -7, 0x2Au, 1.25);
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "name=test%name id=-7 hex=002A value=1.25 %\n");
}

TEST_F(DebugOutputTest, PrintBypassesChannelThresholdAndStoredSeverity)
{
    ZDebug::g_eChannelSeverity[_chReserved] = ZDebug::eSEV_PRINT;
    sCall_u call(__LINE__, __FILE__, ZDebug::eSEV_ERROR, false, false);
    testing::internal::CaptureStdout();
    EXPECT_NO_THROW(call->_uPrint("raw print"));
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "raw print\n");
}

TEST_F(DebugOutputTest, ConsoleLineFlagDoesNotChangePlainMessageOrNewlines)
{
    testing::internal::CaptureStdout();
    for (const bool consoleLine : {false, true})
    {
        sCall_u call(__LINE__, __FILE__, ZDebug::eSEV_WARN1, false, consoleLine);
        call->_uMsg(chScript, "already terminated\n");
    }
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "already terminated\n\nalready terminated\n\n");
}

TEST_F(DebugOutputTest, EmptyMessagesProduceNoOutputOrErrorHalt)
{
    sCall_u call(__LINE__, __FILE__, ZDebug::eSEV_ERROR, true, false);
    testing::internal::CaptureStdout();
    EXPECT_NO_THROW(call->_uPrint("%s", ""));
    EXPECT_NO_THROW(call->_uMsg(chScript, "%s", ""));
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "");
}

TEST_F(DebugOutputTest, ChannelNamesMatchNativeChannelIndices)
{
    const char* expected[] = {
        "_chReserved", "chAnimation", "chAudio", "chCutscene", "chGame",
        "chGUI", "chIPC", "chNet", "chPathFinder", "chRender", "chRobot",
        "chScene", "chScript", "chSystem", "chStatistics", "chTool",
        "chPhysics", "chCollision", "chDeprecated", "_chLast"
    };
    for (unsigned i = 0; i < 20; ++i)
        EXPECT_STREQ(ZDebug::pszChannelStrings[i], expected[i]) << i;
}

TEST_F(DebugOutputTest, ConfiguredScriptThresholdAffectsScriptRatherThanScene)
{
    ZDebug::SetDebugChannels("chScript:1");
    EXPECT_EQ(ZDebug::g_eChannelSeverity[chScript], ZDebug::eSEV_WARN1);
    EXPECT_EQ(ZDebug::g_eChannelSeverity[chScene], ZDebug::eSEV_MSG);
    sCall_u call(__LINE__, __FILE__, ZDebug::eSEV_WARN2, false, false);
    testing::internal::CaptureStdout();
    call->_uMsg(chScript, "filtered script");
    call->_uMsg(chScene, "visible scene");
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "visible scene\n");
}

TEST_F(DebugOutputTest, MessageThresholdIsInclusiveForEachNonErrorSeverity)
{
    for (int threshold = ZDebug::eSEV_PRINT; threshold <= ZDebug::eSEV_MSG; ++threshold)
    {
        ZDebug::g_eChannelSeverity[chScript] = static_cast<ZDebug::uSeverityEnums>(threshold);
        for (int severity = ZDebug::eSEV_WARN1; severity <= ZDebug::eSEV_MSG; ++severity)
        {
            sCall_u call(__LINE__, __FILE__, static_cast<ZDebug::uSeverityEnums>(severity), false, false);
            testing::internal::CaptureStdout();
            call->_uMsg(chScript, "threshold=%d severity=%d", threshold, severity);
            const std::string output = testing::internal::GetCapturedStdout();
            const std::string expected = threshold >= severity
                ? "threshold=" + std::to_string(threshold) + " severity=" + std::to_string(severity) + "\n"
                : "";
            EXPECT_EQ(output, expected);
        }
    }
}

TEST_F(DebugOutputTest, OnceUsesFormattedTextAcrossCallSitesChannelsAndSeverities)
{
    const unsigned id = NextOnceId();
    sCall_u first(__LINE__, __FILE__, ZDebug::eSEV_WARN1, true, false);
    sCall_u second(__LINE__, __FILE__, ZDebug::eSEV_MSG, true, true);
    sCall_u repeated(__LINE__, __FILE__, ZDebug::eSEV_WARN2, false, false);
    testing::internal::CaptureStdout();
    first->_uMsg(chScript, "once shared=%u", id);
    second->_uMsg(chSystem, "%s=%u", "once shared", id);
    repeated->_uMsg(chScript, "once shared=%u", id);
    first->_uPrint("once shared=%u", id);
    const std::string line = "once shared=" + std::to_string(id) + "\n";
    EXPECT_EQ(testing::internal::GetCapturedStdout(), line + line);
}

TEST_F(DebugOutputTest, FilteredOnceMessageDoesNotConsumeOnceEntry)
{
    const unsigned id = NextOnceId();
    sCall_u call(__LINE__, __FILE__, ZDebug::eSEV_WARN2, true, false);
    testing::internal::CaptureStdout();
    ZDebug::g_eChannelSeverity[chScript] = ZDebug::eSEV_WARN1;
    call->_uMsg(chScript, "once filtered=%u", id);
    ZDebug::g_eChannelSeverity[chScript] = ZDebug::eSEV_WARN2;
    call->_uMsg(chScript, "once filtered=%u", id);
    call->_uMsg(chScript, "once filtered=%u", id);
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "once filtered=" + std::to_string(id) + "\n");
}

TEST_F(DebugOutputTest, OnceKeepsDistinctFormattedArguments)
{
    const unsigned id = NextOnceId();
    sCall_u call(__LINE__, __FILE__, ZDebug::eSEV_PRINT, true, false);
    testing::internal::CaptureStdout();
    call->_uPrint("once args=%u item=%d", id, 1);
    call->_uPrint("once args=%u item=%d", id, 2);
    call->_uPrint("once args=%u item=%d", id, 1);
    const std::string prefix = "once args=" + std::to_string(id);
    EXPECT_EQ(testing::internal::GetCapturedStdout(), prefix + " item=1\n" + prefix + " item=2\n");
}

TEST_F(DebugOutputTest, BoundedFormattingTerminatesLongMessages)
{
    const std::string message(3000, 'x');
    sCall_u call(__LINE__, __FILE__, ZDebug::eSEV_WARN1, false, false);
    testing::internal::CaptureStdout();
    call->_uPrint("%s", message.c_str());
    call->_uMsg(chScript, "%s", message.c_str());
    const std::string line = std::string(2047, 'x') + "\n";
    EXPECT_EQ(testing::internal::GetCapturedStdout(), line + line);
}

TEST_F(DebugOutputTest, RealMacroHelpersAcceptEmptyAndMixedVariadicArguments)
{
    testing::internal::CaptureStdout();
    ZLOG_GENERIC_IMPL(__LINE__, ZDebug::eSEV_WARN1, "warning without args");
    ZLOG_GENERIC_IMPL(__LINE__, ZDebug::eSEV_WARN2, "warning %s %d %.1f %%", "args", 42, 2.5);
    ZLOG_GENERIC_IMPL(__LINE__, ZDebug::eSEV_WARN3, "warning three");
    ZLOG_GENERIC_IMPL(__LINE__, ZDebug::eSEV_MSG, "info");
    ZLOG_CHANNEL_IMPL(__LINE__, ZDebug::eSEV_MSG, chScript, "script %s", "message");
    EXPECT_EQ(testing::internal::GetCapturedStdout(),
        "warning without args\nwarning args 42 2.5 %\nwarning three\ninfo\nscript message\n");
}

TEST_F(DebugOutputTest, Warn1ReportsOriginalPayloadOnEveryCallWithoutMetadata)
{
    const char* message = "ERROR: couldn't convert ref to pointer, in ZGeom.si, You probably called an interface function with a Null ref";
    testing::internal::CaptureStdout();
    for (unsigned i = 0; i < 2; ++i)
        ZLOG_GENERIC_IMPL(__LINE__, ZDebug::eSEV_WARN1, "%s", message);
    const std::string line = std::string(message) + "\n";
    EXPECT_EQ(testing::internal::GetCapturedStdout(), line + line);
}

TEST_F(DebugOutputTest, RealMacroHelpersPreserveSeverityChannelAndSingleEvaluation)
{
    ZDebug::g_eChannelSeverity[_chReserved] = ZDebug::eSEV_WARN1;
    ZDebug::g_eChannelSeverity[chScript] = ZDebug::eSEV_WARN2;
    unsigned channelEvaluations = 0;
    unsigned argumentEvaluations = 0;
    testing::internal::CaptureStdout();
    ZLOG_GENERIC_IMPL(__LINE__, ZDebug::eSEV_WARN2, "filtered generic");
    ZLOG_GENERIC_IMPL(__LINE__, ZDebug::eSEV_WARN1, "visible generic");
    ZLOG_CHANNEL_IMPL(__LINE__, ZDebug::eSEV_MSG, chScript, "filtered channel");
    ZLOG_CHANNEL_IMPL(__LINE__, ZDebug::eSEV_WARN2,
        (++channelEvaluations, chScript), "evaluated=%u", ++argumentEvaluations);
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "visible generic\nevaluated=1\n");
    EXPECT_EQ(channelEvaluations, 1u);
    EXPECT_EQ(argumentEvaluations, 1u);
}

TEST_F(DebugOutputTest, ErrorMessageIsPrintedBeforeTestHaltWithoutRecursiveLogging)
{
    testing::internal::CaptureStdout();
    EXPECT_THROW(
        ZLOG_GENERIC_IMPL(__LINE__, ZDebug::eSEV_ERROR, "error %s %d", "message", 7),
        std::runtime_error);
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "error message 7\n");
}

TEST_F(DebugOutputTest, ErrorCanBeFilteredBeforePrintingOrHalting)
{
    ZDebug::g_eChannelSeverity[_chReserved] = ZDebug::eSEV_PRINT;
    testing::internal::CaptureStdout();
    EXPECT_NO_THROW(ZLOG_GENERIC_IMPL(__LINE__, ZDebug::eSEV_ERROR, "filtered error"));
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "");
}
