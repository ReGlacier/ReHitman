#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZNavigator.h>
#include <Glacier/ZSTL/zstring.h>

namespace Hitman
{
    class ZSavedAccounts : public Glacier::ZNavigator
    {
    public:
        ZSavedAccounts();
        void Click(Glacier::eZWUserEvents eEvent, int iSubId, Glacier::ZXMLGUISystem* pGUI) override;
        Glacier::ZGUIElementLink Setup(float* pfPos, Glacier::ZResourceManager* pResourceManager, Glacier::ZWINGROUP* pGroup) override;
        void SetText() override;

        Glacier::zstring m_sAccountName; // +0x98
    };

    RE_VERIFY_SIZE(ZSavedAccounts, 0xA4);
    RE_VERIFY_OFFSET(ZSavedAccounts, m_sAccountName, 0x98);
}
