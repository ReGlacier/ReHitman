#include <BloodMoney/Debug/WorldCommands.h>
#include <Glacier/Com/CGlobalCom.h>
#include <Glacier/Render/Debug/Globals.h>

#include <gtest/gtest.h>

#include <cstring>
#include <string>

namespace
{
    static_assert(sizeof(Hitman::ZLoadCommand) == 0x24);
    static_assert(sizeof(Hitman::ZSaveCommand) == 0x24);
    static_assert(sizeof(Hitman::ZShowCommand) == 0x24);
    static_assert(sizeof(Hitman::CEngineDataCommand) == 0x24);

    class ScopedGlobalCom
    {
    public:
        explicit ScopedGlobalCom(Glacier::CGlobalCom* com)
            : m_Previous(Glacier::g_pGlobalCOM)
        {
            Glacier::g_pGlobalCOM = com;
        }
        ~ScopedGlobalCom()
        {
            Glacier::g_pGlobalCOM = m_Previous;
        }
    private:
        Glacier::CGlobalCom* m_Previous;
    };

    std::string RunGlobals(Glacier::CGlobalCom* com)
    {
        ScopedGlobalCom scopedCom(com);
        Hitman::CEngineDataCommand command("Globals", nullptr);
        const char* args[] = {"Globals"};
        testing::internal::CaptureStdout();
        command.Execute(1, args);
        return testing::internal::GetCapturedStdout();
    }

    int WriteComEntry(uint8_t* buffer, const char* name, const void* data, int dataSize)
    {
        Glacier::CGlobalCom::CGlobalComMemInfo entry{};
        Glacier::ComValueInfo info{};
        info.lNameLen = static_cast<int>(std::strlen(name)) + 1;
        info.lDataLen = dataSize;
        entry.size = sizeof(entry) + sizeof(info) + info.lNameLen + dataSize;
        entry.used = true;
        std::memcpy(buffer, &entry, sizeof(entry));
        std::memcpy(buffer + sizeof(entry), &info, sizeof(info));
        std::memcpy(buffer + sizeof(entry) + sizeof(info), name, info.lNameLen);
        if (dataSize)
            std::memcpy(buffer + sizeof(entry) + sizeof(info) + info.lNameLen, data, dataSize);
        return static_cast<int>(entry.size);
    }

    class WorldCommandsTest : public testing::Test
    {
    protected:
        void SetUp() override
        {
            m_TimerDisplay = Glacier::g_lTimerDisplayEnabled;
        }

        void TearDown() override
        {
            Glacier::g_lTimerDisplayEnabled = m_TimerDisplay;
        }

        uint32_t m_TimerDisplay = 0;
    };
}

TEST_F(WorldCommandsTest, ConstructorsExposeOriginalNamesAndDescriptions)
{
    Hitman::ZLoadCommand load;
    Hitman::ZSaveCommand save;
    Hitman::ZShowCommand show;
    Hitman::CEngineDataCommand engine("Cams", "Prints list of registered cameras. \"cams 2\" prints cameras by view");

    EXPECT_STREQ(load.Name(), "Load");
    EXPECT_STREQ(load.Description(), "Load saveged game");
    EXPECT_STREQ(save.Name(), "Save");
    EXPECT_STREQ(save.Description(), "Save game");
    EXPECT_STREQ(show.Name(), "show_timer");
    EXPECT_STREQ(show.Description(), "Shows a given timer screen");
    EXPECT_STREQ(engine.Name(), "Cams");
    EXPECT_EQ(load.Next(), &save);
    EXPECT_EQ(save.Next(), &show);
    EXPECT_EQ(show.Next(), &engine);
    EXPECT_EQ(engine.Next(), nullptr);
}

TEST_F(WorldCommandsTest, CommandsAcceptCallerSuppliedRegistrationStrings)
{
    Hitman::ZLoadCommand load("test_load", nullptr);
    Hitman::ZSaveCommand save("test_save", "save description");
    Hitman::ZShowCommand show("test_show", "show description");
    Hitman::CEngineDataCommand engine("test_engine", nullptr);
    EXPECT_STREQ(load.Name(), "test_load");
    EXPECT_EQ(load.Description(), nullptr);
    EXPECT_STREQ(save.Name(), "test_save");
    EXPECT_STREQ(save.Description(), "save description");
    EXPECT_STREQ(show.Name(), "test_show");
    EXPECT_STREQ(engine.Name(), "test_engine");
    EXPECT_EQ(engine.Description(), nullptr);
}

TEST_F(WorldCommandsTest, InheritedCompletionIsANoOp)
{
    Hitman::ZLoadCommand load;
    Hitman::ZSaveCommand save;
    Hitman::ZShowCommand show;
    Hitman::CEngineDataCommand engine("Dir", nullptr);
    Glacier::ZDebugCommand* commands[] = {&load, &save, &show, &engine};
    for (auto* command : commands)
    {
        EXPECT_EQ(command->GetType(), Glacier::ECLASS_UNKNOWN);
        EXPECT_STREQ(command->GetValue(), "");
        command->GetTabCompletionList(0, nullptr, nullptr);
    }
}

TEST_F(WorldCommandsTest, ShowTimerDoesNotReadPastArgumentCount)
{
    Hitman::ZShowCommand show;
    Glacier::g_lTimerDisplayEnabled = 3;
    const char* commandOnly[] = {"show_timer"};
    show.Execute(1, commandOnly);
    EXPECT_EQ(Glacier::g_lTimerDisplayEnabled, 3u);
    show.Execute(0, nullptr);
    show.Execute(2, nullptr);
    const char* nullValue[] = {"show_timer", nullptr};
    show.Execute(2, nullValue);
    EXPECT_EQ(Glacier::g_lTimerDisplayEnabled, 3u);
}

TEST_F(WorldCommandsTest, ShowTimerPreservesOriginalAtolSemantics)
{
    Hitman::ZShowCommand show;
    const char* value[] = {"show_timer", "2"};
    show.Execute(2, value);
    EXPECT_EQ(Glacier::g_lTimerDisplayEnabled, 2u);
    value[1] = "7";
    show.Execute(2, value);
    EXPECT_EQ(Glacier::g_lTimerDisplayEnabled, 7u);
    value[1] = "not-a-number";
    show.Execute(2, value);
    EXPECT_EQ(Glacier::g_lTimerDisplayEnabled, 0u);
    value[1] = "-1";
    show.Execute(2, value);
    EXPECT_EQ(Glacier::g_lTimerDisplayEnabled, static_cast<uint32_t>(-1));
}

TEST_F(WorldCommandsTest, DispatcherDiagnosesMissingCommandNames)
{
    Hitman::CEngineDataCommand command("test_engine", nullptr);
    const char* missingName[] = {nullptr};
    testing::internal::CaptureStdout();
    command.Execute(0, nullptr);
    command.Execute(1, nullptr);
    command.Execute(1, missingName);
    const char* message = "EngineData: missing command name; pass the command as argv[0]\n";
    const auto output = testing::internal::GetCapturedStdout();
    EXPECT_EQ(output, std::string(message) + message + message);
}

TEST_F(WorldCommandsTest, OriginalEmptyBranchesReportUnsupported)
{
    Hitman::CEngineDataCommand command("test_engine", nullptr);
    const char* names[] = {"dUmPgEoMmEm", "DumpEventMem", "dumpmemory", "resetmemorydump", "checkmemory"};
    for (const char* name : names)
    {
        const char* args[] = {name};
        testing::internal::CaptureStdout();
        command.Execute(1, args);
        EXPECT_EQ(testing::internal::GetCapturedStdout(),
            std::string(name) + ": unsupported; command is empty in the PS2 debug build\n");
    }
    testing::internal::CaptureStdout();
    command.Display(nullptr, 0);
    EXPECT_EQ(testing::internal::GetCapturedStdout(), "");
}

TEST_F(WorldCommandsTest, RegisteredButUnhandledCommandsReportUnsupported)
{
    Hitman::CEngineDataCommand command("test_engine", nullptr);
    const char* names[] = {"ReloadScripts", "ScriptStatus", "dumpframeupdate"};
    for (const char* name : names)
    {
        const char* args[] = {name};
        testing::internal::CaptureStdout();
        command.Execute(1, args);
        EXPECT_EQ(testing::internal::GetCapturedStdout(),
            std::string(name) + ": unsupported; registered but unhandled in the PS2 debug build\n");
    }
}

TEST_F(WorldCommandsTest, KillScriptReportsItsOriginalUnimplementedStatus)
{
    Hitman::CEngineDataCommand command("test_engine", nullptr);
    const char* args[] = {"kIlLsCrIpT", "1"};
    testing::internal::CaptureStdout();
    command.Execute(1, args);
    command.Execute(2, args);
    EXPECT_EQ(testing::internal::GetCapturedStdout(),
        "Usage: KillScript int\nKillScript cmd not implemented yet -- smack Obi\n");
}

TEST_F(WorldCommandsTest, SaveReportsOriginalNumberedStubWithoutUsingAProfile)
{
    Hitman::ZSaveCommand save;
    testing::internal::CaptureStdout();
    save.Execute(0, nullptr);
    EXPECT_EQ(testing::internal::GetCapturedStdout(),
        "Save: unsupported; PS2 numbered SaveGame(0) is a no-op; PC profile saves are not used\n");
}

TEST_F(WorldCommandsTest, DumpReportsUnavailableAndUnknownCommandsRemainUnknown)
{
    Hitman::CEngineDataCommand command("test_engine", nullptr);
    const char* args[] = {"Dump", "unused.dump"};
    testing::internal::CaptureStdout();
    command.Execute(2, args);
    EXPECT_EQ(testing::internal::GetCapturedStdout(),
        "Dump: unavailable; PC ZRender::Dump is a null stub\n");
    args[0] = "not-a-world-command";
    testing::internal::CaptureStdout();
    command.Execute(1, args);
    EXPECT_EQ(testing::internal::GetCapturedStdout(),
        "Unknown pFunction :not-a-world-command, pData:(none)\n");
}

TEST_F(WorldCommandsTest, GlobalsRejectsMissingStorageAndInvalidBufferBounds)
{
    EXPECT_NE(RunGlobals(nullptr).find("global COM is unavailable"), std::string::npos);
    Glacier::CGlobalCom com(nullptr, 16);
    com.memoryWritePtr = 1;
    EXPECT_NE(RunGlobals(&com).find("invalid COM buffer bounds"), std::string::npos);
    uint8_t buffer[32]{};
    com.memory = buffer;
    com.memoryWritePtr = -1;
    EXPECT_NE(RunGlobals(&com).find("invalid COM buffer bounds"), std::string::npos);
    com.memoryWritePtr = 17;
    EXPECT_NE(RunGlobals(&com).find("invalid COM buffer bounds"), std::string::npos);
}

TEST_F(WorldCommandsTest, GlobalsRejectsTruncatedAndUndersizedHeaders)
{
    uint8_t buffer[32]{};
    Glacier::CGlobalCom com(buffer, sizeof(buffer));
    com.memoryWritePtr = sizeof(Glacier::CGlobalCom::CGlobalComMemInfo) - 1;
    EXPECT_NE(RunGlobals(&com).find("truncated or invalid COM header"), std::string::npos);
    com.memoryWritePtr = sizeof(buffer);
    EXPECT_NE(RunGlobals(&com).find("invalid COM entry"), std::string::npos);
    Glacier::CGlobalCom::CGlobalComMemInfo entry{};
    entry.size = sizeof(entry);
    entry.used = true;
    std::memcpy(buffer, &entry, sizeof(entry));
    EXPECT_NE(RunGlobals(&com).find("invalid COM entry"), std::string::npos);
    entry.size = sizeof(buffer) + 1;
    std::memcpy(buffer, &entry, sizeof(entry));
    EXPECT_NE(RunGlobals(&com).find("invalid COM entry"), std::string::npos);
}

TEST_F(WorldCommandsTest, GlobalsRejectsInvalidNameAndDataExtents)
{
    uint8_t buffer[128]{};
    Glacier::CGlobalCom com(buffer, sizeof(buffer));
    const int value = 42;
    com.memoryWritePtr = WriteComEntry(buffer, "iValue", &value, sizeof(value));
    Glacier::ComValueInfo info{};
    const size_t infoOffset = sizeof(Glacier::CGlobalCom::CGlobalComMemInfo);
    std::memcpy(&info, buffer + infoOffset, sizeof(info));
    info.lNameLen = 0;
    std::memcpy(buffer + infoOffset, &info, sizeof(info));
    EXPECT_NE(RunGlobals(&com).find("invalid COM name/data bounds"), std::string::npos);
    info.lNameLen = sizeof(buffer);
    std::memcpy(buffer + infoOffset, &info, sizeof(info));
    EXPECT_NE(RunGlobals(&com).find("invalid COM name/data bounds"), std::string::npos);
    info.lNameLen = 7;
    info.lDataLen = sizeof(buffer);
    std::memcpy(buffer + infoOffset, &info, sizeof(info));
    EXPECT_NE(RunGlobals(&com).find("invalid COM name/data bounds"), std::string::npos);
    info.lDataLen = sizeof(value);
    std::memcpy(buffer + infoOffset, &info, sizeof(info));
    buffer[infoOffset + sizeof(info) + info.lNameLen - 1] = 'X';
    EXPECT_NE(RunGlobals(&com).find("unterminated COM name"), std::string::npos);
}

TEST_F(WorldCommandsTest, GlobalsBoundsStringAndScalarReadsWithoutTypePointerDereferences)
{
    uint8_t buffer[128]{};
    Glacier::CGlobalCom com(buffer, sizeof(buffer));
    const char unterminated[] = {'X', 'Y'};
    com.memoryWritePtr = WriteComEntry(buffer, "sValue", unterminated, sizeof(unterminated));
    EXPECT_NE(RunGlobals(&com).find("unterminated COM string"), std::string::npos);
    const uint64_t oversizedScalar = 42;
    com.memoryWritePtr = WriteComEntry(buffer, "iValue", &oversizedScalar, sizeof(oversizedScalar));
    EXPECT_NE(RunGlobals(&com).find("[RAW]"), std::string::npos);
    const int value = 42;
    com.memoryWritePtr = WriteComEntry(buffer, "iOne", &value, sizeof(value));
    const char text[] = "hello";
    com.memoryWritePtr += WriteComEntry(buffer + com.memoryWritePtr, "sText", text, sizeof(text));
    const auto output = RunGlobals(&com);
    EXPECT_NE(output.find("[INT]"), std::string::npos);
    EXPECT_NE(output.find("= 42"), std::string::npos);
    EXPECT_NE(output.find("\"hello\""), std::string::npos);
}
