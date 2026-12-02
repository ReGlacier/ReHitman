#pragma once

#include <BloodMoney/Game/UI/Elements/ZSaveLoadDisable.h>
#include <Glacier/ZSTL/zstring.h>

namespace Hitman
{
    class ZLimitSaves : public ZSaveLoadDisable
    {
    public:
        ZLimitSaves();
        void readParams(const char** ppParams, Glacier::ZMenuElements* pElems) override;
        void Click(Glacier::eZWUserEvents eEvent, int iSubId, Glacier::ZXMLGUISystem* pGUI) override;

        Glacier::zstring m_sLimitSaveDialog; // +0xB8
        bool m_bLoadDisable; // +0xC4
        RE_ADD_PADDING(3);
    };

    RE_VERIFY_SIZE(ZLimitSaves, 0xC8);
    RE_VERIFY_OFFSET(ZLimitSaves, m_sLimitSaveDialog, 0xB8);
    RE_VERIFY_OFFSET(ZLimitSaves, m_bLoadDisable, 0xC4);
}
