#include <Glacier/Debug/AdditionalCommands.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>

#include <cstring>
#include <string>

namespace
{
    static_assert(sizeof(Glacier::ZDebugCommandSI) == 0x24);
    static_assert(sizeof(Glacier::ZDebugString) == 0xA4);

    class AdditionalCommandsTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            EngineFixture::SetUp();
            Glacier::g_pSysInterface = &SysInterface();
        }
    };
}

TEST(AdditionalCommands, ConstructorsPreserveRegistrationStringsAndUnlink)
{
    auto* first = Glacier::ZDebugCommand::First();
    auto* tail = first;
    while (tail && tail->Next())
        tail = tail->Next();

    {
        Glacier::ZDebugCommandSI command("ip_debug", "When set, debug keys and on screen text are available");
        Glacier::ZDebugString value("ActorFilter", "filter description", "actor*");
        EXPECT_STREQ(command.Name(), "ip_debug");
        EXPECT_STREQ(command.Description(), "When set, debug keys and on screen text are available");
        EXPECT_STREQ(value.Name(), "ActorFilter");
        EXPECT_STREQ(value.Description(), "filter description");
        EXPECT_EQ(command.Next(), &value);
        EXPECT_EQ(value.Next(), nullptr);
        if (tail)
            EXPECT_EQ(tail->Next(), &command);
        else
            EXPECT_EQ(Glacier::ZDebugCommand::First(), &command);
    }

    EXPECT_EQ(Glacier::ZDebugCommand::First(), first);
    if (tail)
        EXPECT_EQ(tail->Next(), nullptr);
}

TEST(AdditionalCommands, StringCopiesAndConvertsItsOwnBuffer)
{
    char original[] = "initial";
    Glacier::ZDebugString value("test_string", nullptr, original);
    original[0] = 'X';
    EXPECT_STREQ(static_cast<const char*>(value), "initial");
    EXPECT_EQ(static_cast<const char*>(value), value.m_szString);
    value.CopyString("replacement");
    EXPECT_STREQ(static_cast<const char*>(value), "replacement");
    value.CopyString("");
    EXPECT_STREQ(static_cast<const char*>(value), "");
}

TEST(AdditionalCommands, StringTruncatesAndTerminatesAt127Bytes)
{
    const std::string longValue(200, 'x');
    Glacier::ZDebugString value("test_string", nullptr, longValue.c_str());
    EXPECT_EQ(std::strlen(static_cast<const char*>(value)), 127u);
    EXPECT_EQ(value.m_szString[127], '\0');
    EXPECT_EQ(std::string(static_cast<const char*>(value)), longValue.substr(0, 127));

    const std::string boundary(127, 'y');
    value.CopyString(boundary.c_str());
    EXPECT_EQ(std::string(static_cast<const char*>(value)), boundary);
    value.CopyString("short");
    EXPECT_STREQ(static_cast<const char*>(value), "short");
}

TEST(AdditionalCommands, StringPrintsOnQueryAndAssignsOnlyFirstArgument)
{
    Glacier::ZDebugString value("test_string", nullptr, "initial");
    const char* query[] = {"test_string"};
    testing::internal::CaptureStdout();
    value.Execute(1, query);
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "test_string=initial\n");

    const char* assign[] = {"test_string", "new value", "ignored"};
    testing::internal::CaptureStdout();
    value.Execute(3, assign);
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "");
    EXPECT_STREQ(static_cast<const char*>(value), "new value");
}

TEST(AdditionalCommands, StringRetainsInheritedDebugMenuBehavior)
{
    Glacier::ZDebugString value("test_string", nullptr, "not the menu value");
    Glacier::ZDebugCommand& command = value;
    EXPECT_EQ(command.GetType(), Glacier::ECLASS_UNKNOWN);
    command.CalcValue();
    command.Inc();
    command.Dec();
    command.GetTabCompletionList(0, nullptr, nullptr);
    EXPECT_STREQ(command.GetValue(), "");
    EXPECT_STREQ(static_cast<const char*>(value), "not the menu value");
}

TEST(AdditionalCommands, StringIgnoresMalformedAssignments)
{
    Glacier::ZDebugString value("test_string", nullptr, "unchanged");
    const char* missing[] = {"test_string", nullptr};
    value.Execute(0, nullptr);
    value.Execute(2, nullptr);
    value.Execute(2, missing);
    value.CopyString(nullptr);
    EXPECT_STREQ(static_cast<const char*>(value), "unchanged");
}

TEST_F(AdditionalCommandsTest, TimeMultiplierUsesRegisteredNameAndAtOfSemantics)
{
    Glacier::ZDebugCommandSI command("ip_timemultiplier", "Controls speed of the game. 1.0 is normal time");
    const char* args[] = {"not_the_dispatch_name", "2.5"};
    command.Execute(2, args);
    EXPECT_FLOAT_EQ(SysInterface().Get_TimeMultiplier(), 2.5f);
    args[1] = "-0.75 trailing";
    command.Execute(2, args);
    EXPECT_FLOAT_EQ(SysInterface().Get_TimeMultiplier(), -0.75f);
    args[1] = "not-a-number";
    command.Execute(2, args);
    EXPECT_FLOAT_EQ(SysInterface().Get_TimeMultiplier(), 0.0f);
}

TEST_F(AdditionalCommandsTest, TimeMultiplierHonorsSystemLock)
{
    Glacier::ZDebugCommandSI command("ip_timemultiplier", nullptr);
    SysInterface().Set_TimeMultiplier(1.0f);
    SysInterface().Lock_TimeMultiplier();
    const char* args[] = {"ip_timemultiplier", "4"};
    command.Execute(2, args);
    EXPECT_FLOAT_EQ(SysInterface().Get_TimeMultiplier(), 1.0f);
    SysInterface().Unlock_TimeMultiplier();
    command.Execute(2, args);
    EXPECT_FLOAT_EQ(SysInterface().Get_TimeMultiplier(), 4.0f);
}

TEST_F(AdditionalCommandsTest, DebugUnknownAndDifferentCaseAreNoOps)
{
    SysInterface().Set_TimeMultiplier(1.0f);
    const char* args[] = {"ip_timemultiplier", "4"};
    Glacier::ZDebugCommandSI debug("ip_debug", nullptr);
    Glacier::ZDebugCommandSI unknown("unknown", nullptr);
    Glacier::ZDebugCommandSI differentCase("IP_TIMEMULTIPLIER", nullptr);
    debug.Execute(2, args);
    unknown.Execute(2, args);
    differentCase.Execute(2, args);
    EXPECT_FLOAT_EQ(SysInterface().Get_TimeMultiplier(), 1.0f);
}

TEST_F(AdditionalCommandsTest, TimeMultiplierIgnoresMissingArgumentsAndSystem)
{
    Glacier::ZDebugCommandSI command("ip_timemultiplier", nullptr);
    SysInterface().Set_TimeMultiplier(1.0f);
    const char* query[] = {"ip_timemultiplier"};
    const char* missing[] = {"ip_timemultiplier", nullptr};
    command.Execute(0, nullptr);
    command.Execute(1, query);
    command.Execute(2, nullptr);
    command.Execute(2, missing);
    EXPECT_FLOAT_EQ(SysInterface().Get_TimeMultiplier(), 1.0f);

    Glacier::g_pSysInterface = nullptr;
    const char* args[] = {"ip_timemultiplier", "4"};
    command.Execute(2, args);
    Glacier::g_pSysInterface = &SysInterface();
    EXPECT_FLOAT_EQ(SysInterface().Get_TimeMultiplier(), 1.0f);
}
