#pragma once

#include <Glacier/Debug/ZDebugCommand.h>

namespace Hitman
{
    class CConsoleCommandSetCheatsEnabled : public Glacier::ZDebugCommand
    {
    public:
        CConsoleCommandSetCheatsEnabled(const char* name = "Cheats", const char* description = "1 Enables, 0 disables cheats");
        void Execute(uint32_t argc, const char** argv) override;
    };

    class CConsoleCommandGoto : public Glacier::ZDebugCommand
    {
    public:
        CConsoleCommandGoto(const char* name = "Goto", const char* description = "Moves player to position given <x,y,z>");
        void Execute(uint32_t argc, const char** argv) override;
    };

    class CConsoleCommandWeaponProperties : public Glacier::ZDebugCommand
    {
    public:
        CConsoleCommandWeaponProperties(const char* name = "weaponprop", const char* description = "Displays the properties of a weapon");
        void Execute(uint32_t argc, const char** argv) override;
    };

    class CConsoleCommandCustomDisplayInfo : public Glacier::ZDebugCommand
    {
    public:
        CConsoleCommandCustomDisplayInfo(const char* name = "custominfo", const char* description = "Displays the properties of a weapon");
        void Execute(uint32_t argc, const char** argv) override;
    };

    class CConsoleCommandCustomClearUpgrades : public Glacier::ZDebugCommand
    {
    public:
        CConsoleCommandCustomClearUpgrades(const char* name = "customclr", const char* description = "Clears all upgrades for the weapon");
        void Execute(uint32_t argc, const char** argv) override;
    };

    class CConsoleCommandCustomAddUpgrade : public Glacier::ZDebugCommand
    {
    public:
        CConsoleCommandCustomAddUpgrade(const char* name = "customapply", const char* description = "Applies one or more upgrades to a weapon");
        void Execute(uint32_t argc, const char** argv) override;
    };

    class CConsoleCommandAddMoney : public Glacier::ZDebugCommand
    {
    public:
        CConsoleCommandAddMoney(const char* name = "AddMoney", const char* description = "Add money to hitmans account (0-1000000)");
        void Execute(uint32_t argc, const char** argv) override;
    };

    class CConsoleCommandSetNotoriety : public Glacier::ZDebugCommand
    {
    public:
        CConsoleCommandSetNotoriety(const char* name = "notoriety", const char* description = "Sets the notoriety (0-100)");
        void Execute(uint32_t argc, const char** argv) override;
    };

    RE_VERIFY_SIZE(CConsoleCommandSetCheatsEnabled, 0x24);
    RE_VERIFY_SIZE(CConsoleCommandGoto, 0x24);
    RE_VERIFY_SIZE(CConsoleCommandWeaponProperties, 0x24);
    RE_VERIFY_SIZE(CConsoleCommandCustomDisplayInfo, 0x24);
    RE_VERIFY_SIZE(CConsoleCommandCustomClearUpgrades, 0x24);
    RE_VERIFY_SIZE(CConsoleCommandCustomAddUpgrade, 0x24);
    RE_VERIFY_SIZE(CConsoleCommandAddMoney, 0x24);
    RE_VERIFY_SIZE(CConsoleCommandSetNotoriety, 0x24);
}
