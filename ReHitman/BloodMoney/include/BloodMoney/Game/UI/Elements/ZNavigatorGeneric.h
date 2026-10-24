#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZNavigator.h>

namespace Hitman
{
    class ZNavigatorGeneric : public Glacier::ZNavigator
    {
    public:
        void readParams(const char** params, Glacier::ZMenuElements* elements) override;
        void Click(Glacier::eZWUserEvents event, int value, Glacier::ZXMLGUISystem* system) override;

        Glacier::zstring m_sID; // +0x98
    };
    RE_VERIFY_SIZE(ZNavigatorGeneric, 0xA4);
    RE_VERIFY_OFFSET(ZNavigatorGeneric, m_sID, 0x98);
}
