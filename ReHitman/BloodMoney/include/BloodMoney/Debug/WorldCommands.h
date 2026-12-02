#pragma once

#include <Glacier/Debug/ZDebugCommand.h>

namespace Hitman
{
    class ZLoadCommand : public Glacier::ZDebugCommand
    {
    public:
        ZLoadCommand(const char* name = "Load", const char* description = "Load saveged game");
        void Execute(uint32_t argc, const char** argv) override;
    };

    class ZSaveCommand : public Glacier::ZDebugCommand
    {
    public:
        ZSaveCommand(const char* name = "Save", const char* description = "Save game");
        void Execute(uint32_t argc, const char** argv) override;
    };

    class ZShowCommand : public Glacier::ZDebugCommand
    {
    public:
        ZShowCommand(const char* name = "show_timer", const char* description = "Shows a given timer screen");
        void Execute(uint32_t argc, const char** argv) override;
    };

    class CEngineDataCommand : public Glacier::ZDebugCommand
    {
    public:
        CEngineDataCommand(const char* name, const char* description);
        void Execute(uint32_t argc, const char** argv) override;
        virtual void Display(const char* text, int value);
    };

    RE_VERIFY_SIZE(ZLoadCommand, 0x24);
    RE_VERIFY_SIZE(ZSaveCommand, 0x24);
    RE_VERIFY_SIZE(ZShowCommand, 0x24);
    RE_VERIFY_SIZE(CEngineDataCommand, 0x24);
}
