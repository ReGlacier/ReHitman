#pragma once

#include <BloodMoney/PC/IHM3SaveInterface.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIDataInterfaces.h>

namespace Hitman
{
    class ZProfileList : public Glacier::ZListDataInterface
    {
    public:
        ZProfileList();
        bool HasCorruptProfiles() const; // PC 0x689C60

        void GetCellText(int iIndex, int iColumn, Glacier::zstring& rText) override;
        void Activate(int iIndex) override;
        void Begin() override;
        int GetNumOfItems() override;
        void SetWindow(Glacier::zstring sWindow) override;
        int GetMaxNumOfButtons() override;

        Glacier::zstring m_sWindow; // +0x04
        const ENUMERATED_PROFILES* m_pEnumeratedProfiles; // +0x10
    };

    RE_VERIFY_SIZE(ZProfileList, 0x14);
    RE_VERIFY_OFFSET(ZProfileList, m_sWindow, 0x04);
    RE_VERIFY_OFFSET(ZProfileList, m_pEnumeratedProfiles, 0x10);
}
