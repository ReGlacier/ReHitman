#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZNavigator.h>

namespace Hitman
{
    class ZCreateProfile : public Glacier::ZNavigator
    {
    public:
        void readParams(const char** ppParams, Glacier::ZMenuElements* pElems) override;
        void Click(Glacier::eZWUserEvents eEvent, int iSubId, Glacier::ZXMLGUISystem* pGUI) override;

        Glacier::zstring m_sEmptyProfileNameMenu; // +0x98
        Glacier::zstring m_sWindow; // +0xA4
    };

    RE_VERIFY_SIZE(ZCreateProfile, 0xB0);
    RE_VERIFY_OFFSET(ZCreateProfile, m_sEmptyProfileNameMenu, 0x98);
    RE_VERIFY_OFFSET(ZCreateProfile, m_sWindow, 0xA4);
}
