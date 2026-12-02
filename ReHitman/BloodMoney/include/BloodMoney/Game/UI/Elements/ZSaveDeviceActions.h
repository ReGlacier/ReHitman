#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZOpenWindow.h>

namespace Hitman
{
    class ZResetMCChange : public Glacier::ZOpenWindow
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
    };
    RE_VERIFY_SIZE(ZResetMCChange, 0xB8);

    class ZForceDeviceCheck : public Glacier::ZOpenWindow
    {
    public:
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;
    };
    RE_VERIFY_SIZE(ZForceDeviceCheck, 0xB8);
}
