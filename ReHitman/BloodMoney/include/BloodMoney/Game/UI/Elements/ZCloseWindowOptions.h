#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZCloseWindow.h>

namespace Hitman
{
    class ZCloseWindowOptions : public Glacier::ZCloseWindow
    {
    public:
        ZCloseWindowOptions();

        void readParams(const char** ppParams, Glacier::ZMenuElements* pElems) override;
        void Click(Glacier::eZWUserEvents eEvent, int iSubId, Glacier::ZXMLGUISystem* pGUI) override;

        bool m_bSaveOptions; // +0x9C
        bool m_bSaveToMainIni; // +0x9D
    };

    RE_VERIFY_SIZE(ZCloseWindowOptions, 0xA0);
    RE_VERIFY_OFFSET(ZCloseWindowOptions, m_bSaveOptions, 0x9C);
    RE_VERIFY_OFFSET(ZCloseWindowOptions, m_bSaveToMainIni, 0x9D);
}
