#pragma once

#include <Glacier/GUI/XMLInterface/Elements/ZGUIEdit.h>

namespace Hitman
{
    class ZEnterProfileName : public Glacier::ZGUIEdit
    {
    public:
        ZEnterProfileName();

        void readParams(const char** ppParams, Glacier::ZMenuElements* pElems) override;
        void Click(Glacier::eZWUserEvents eEvent, int iSubId, Glacier::ZXMLGUISystem* pGUI) override;
        void Update(bool bUpdate) override;
        void Done() override;

        void Submit();

    private:
        void Finish();

    public:
        Glacier::zstring m_sCreateProfileMenu; // +0x240
        Glacier::zstring m_sEmptyProfileNameMenu; // +0x24C
        bool m_bTabPressed; // +0x258
        RE_ADD_PADDING(3);
    };

    RE_VERIFY_SIZE(ZEnterProfileName, 0x25C);
    RE_VERIFY_OFFSET(ZEnterProfileName, m_sCreateProfileMenu, 0x240);
    RE_VERIFY_OFFSET(ZEnterProfileName, m_sEmptyProfileNameMenu, 0x24C);
    RE_VERIFY_OFFSET(ZEnterProfileName, m_bTabPressed, 0x258);
}
