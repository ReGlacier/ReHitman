#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZNavigator.h>

namespace Hitman
{
    class ZLoadScene : public Glacier::ZNavigator
    {
    public:
        ZLoadScene();

        void readParams(const char** ppParams, Glacier::ZMenuElements* pElems) override;
        void Click(Glacier::eZWUserEvents eEvent, int iSubId, Glacier::ZXMLGUISystem* pGUI) override;
        bool Use() override;

        Glacier::zstring m_sScene; // +0x98
    };

    RE_VERIFY_SIZE(ZLoadScene, 0xA4);
    RE_VERIFY_OFFSET(ZLoadScene, m_sScene, 0x98);
}
