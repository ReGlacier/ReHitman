#pragma once

#include <Glacier/Debug/ZDebugCommand.h>

namespace Glacier
{
    class ZGROUP;
    class ZItemTemplate;
}

namespace Hitman
{
    class CGiveCommand : public Glacier::ZDebugCommand
    {
    public:
        CGiveCommand(const char* name = "Give", const char* description = "Gives an item to Hero");
        void Execute(uint32_t argc, const char** argv) override;

        void GiveItem(Glacier::ZItemTemplate* itemTemplate) const;
        uint32_t GiveItemsInGroup(Glacier::ZGROUP* group, const char* substring) const;
    };

    class CGiveAllCommand : public Glacier::ZDebugCommand
    {
    public:
        CGiveAllCommand(const char* name = "GiveAll", const char* description = "Gives all available items to Hero");
        void Execute(uint32_t argc, const char** argv) override;
    };

    RE_VERIFY_SIZE(CGiveCommand, 0x24);
    RE_VERIFY_SIZE(CGiveAllCommand, 0x24);
}
