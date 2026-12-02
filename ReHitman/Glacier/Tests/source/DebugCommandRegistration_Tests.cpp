
#include <Glacier/Debug/Console.h>
#include <Glacier/Render/Debug/Globals.h>
#include <gtest/gtest.h>

#include <cstring>

namespace
{
    Glacier::ZDebugCommand* Find(const char* name)
    {
        for (auto* command = Glacier::ZDebugCommand::First(); command; command = command->Next())
            if (std::strcmp(command->Name(), name) == 0)
                return command;
        return nullptr;
    }

    int Count(const char* name)
    {
        int count = 0;
        for (auto* command = Glacier::ZDebugCommand::First(); command; command = command->Next())
            if (std::strcmp(command->Name(), name) == 0)
                ++count;
        return count;
    }
}

TEST(DebugCommandRegistration, OriginalCommandsAreRegisteredBeforeConsoleConstructionExactlyOnce)
{
    const char* names[] = {
        "Give", "GiveAll", "Load", "Save", "show_timer", "Cheats", "Goto",
        "weaponprop", "custominfo", "customclr", "customapply", "AddMoney", "notoriety",
        "Cams", "KillScript", "ReloadScripts", "Reload", "ScriptStatus", "Globals",
        "ZDefines", "Msg", "Hira", "Dir", "Dump", "InfAmmo", "disableCUI", "enableCUI",
        "dumptrees", "dumpgeommem", "dumpeventmem", "dumpframeupdate", "dumpusedresources",
        "dumpmemory", "resetmemorydump", "checkmemory", "ip_debug", "ip_timemultiplier",
        "ActorFilter", "ScriptFlightRecorderFile", "timers_filter_name", "timers_filter_group"
    };
    for (const char* name : names)
    {
        SCOPED_TRACE(name);
        EXPECT_EQ(Count(name), 1);
    }
    Glacier::CConsole firstConsole;
    Glacier::CConsole secondConsole;
    for (const char* name : names)
    {
        SCOPED_TRACE(name);
        EXPECT_EQ(Count(name), 1);
    }
    ASSERT_NE(Find("ScriptStatus"), nullptr);
    EXPECT_EQ(Find("ScriptStatus")->Description(), nullptr);
}

TEST(DebugCommandRegistration, TimerCommandIsReachableThroughConsoleDispatch)
{
    Glacier::CConsole console;
    const auto previous = Glacier::g_lTimerDisplayEnabled;
    console.ExecuteCommand("show_timer 2");
    EXPECT_EQ(Glacier::g_lTimerDisplayEnabled, 2u);
    Glacier::g_lTimerDisplayEnabled = previous;
}

TEST(DebugCommandRegistration, HelpCompletionIncludesPortedGameCommands)
{

    Glacier::ZCompletionList completions(8192);
    const char* arguments[] = {"help"};
    Glacier::g_CmdHelp.GetTabCompletionList(1, arguments, &completions);
    for (const char* expected : {"GiveAll", "customapply", "Cams"})
    {
        SCOPED_TRACE(expected);
        bool found = false;
        for (int i = 0; i < completions.Count(); ++i)
            found |= std::strcmp(completions.Get(i), expected) == 0;
        EXPECT_TRUE(found);
    }
}
