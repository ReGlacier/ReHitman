
#include <BloodMoney/Debug/GameplayCommands.h>
#include <BloodMoney/Debug/InventoryCommands.h>
#include <BloodMoney/Debug/WorldCommands.h>
#include <Glacier/Debug/AdditionalCommands.h>

namespace Hitman
{
    // CRT startup registers these commands without a live engine, scene or profile.
    static CGiveCommand give;
    static CGiveAllCommand giveAll;
    static ZLoadCommand load;
    static ZSaveCommand save;
    static ZShowCommand show;
    static CConsoleCommandSetCheatsEnabled cheats;
    static CConsoleCommandGoto go;
    static CConsoleCommandWeaponProperties weaponProperties;
    static CConsoleCommandCustomDisplayInfo customInfo;
    static CConsoleCommandCustomClearUpgrades customClear;
    static CConsoleCommandCustomAddUpgrade customApply;
    static CConsoleCommandAddMoney addMoney;
    static CConsoleCommandSetNotoriety notoriety;
    static CEngineDataCommand engineCommands[] = {
        {"Cams", "Prints list of registered cameras. \"cams 2\" prints cameras by view"},
        {"KillScript", "Stops a script"},
        {"ReloadScripts", "Reloads and recompiles all scripts"},
        {"Reload", "Reloads current scene"},
        {"ScriptStatus", nullptr},
        {"Globals", "Prints list of all entries in global COM"},
        {"ZDefines", "Prints a list of all entries in scene COM"},
        {"Msg", "?"},
        {"Hira", "?"},
        {"Dir", "Prints the entire scene graph"},
        {"Dump", "?"},
        {"InfAmmo", "Gives Hero infinite ammo"},
        {"disableCUI", "Hides CUI"},
        {"enableCUI", "Unhides CUI"},
        {"dumptrees", "Dumps information about all the octrees and quadtrees"},
        {"dumpgeommem", "Dumps memory usage for each type of geom used in the scene"},
        {"dumpeventmem", "Dumps memory usage for each type of event used in the scene"},
        {"dumpframeupdate", "Dumps frame update list"},
        {"dumpusedresources", "Dumps used resources list"},
        {"dumpmemory", "Dumps allocated memory"},
        {"resetmemorydump", "Resets the debug allocators"},
        {"checkmemory", "Checks allocations for overflow"}
    };
    static Glacier::ZDebugCommandSI debug("ip_debug", "When set, debug keys and on screen text are available");
    static Glacier::ZDebugCommandSI timeMultiplier("ip_timemultiplier", "Controls speed of the game. 1.0 is normal time");
    static Glacier::ZDebugString actorFilter("ActorFilter",
        "Limits script output to scripts on characters whose name matches the filter (uses striwmcp)", "");
    static Glacier::ZDebugString flightRecorder("ScriptFlightRecorderFile",
        "Sets the script flight recorder path and filename. Default is scriptflightrecorder.csv in current working dir.",
        "scriptflightrecorder.csv");
    static Glacier::ZDebugString timerName("timers_filter_name",
        "Only those profilers whose Name matches the filter will be displayed, ie. \"*event*\".", "");
    static Glacier::ZDebugString timerGroup("timers_filter_group",
        "Only those profilers whose Group matches the filter will be displayed, ie. \"*rend*\".", "");
}
