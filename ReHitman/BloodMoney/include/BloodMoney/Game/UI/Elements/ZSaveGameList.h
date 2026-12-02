#pragma once

#include <BloodMoney/Game/UI/Elements/ZGameList.h>

namespace Hitman
{
    class ZSaveGameList : public ZGameList
    {
    public:
        ZSaveGameList();
        ~ZSaveGameList() override;
        void Activate(int iIndex) override;
        void SetWindow(Glacier::zstring sWindow) override;
        int GetMaxNumOfButtons() override;

        Glacier::zstring m_sOccupiedWindow; // +0x08
        Glacier::zstring m_sEmptyWindow; // +0x14
    };

    RE_VERIFY_SIZE(ZSaveGameList, 0x20);
    RE_VERIFY_OFFSET(ZSaveGameList, m_sOccupiedWindow, 0x08);
    RE_VERIFY_OFFSET(ZSaveGameList, m_sEmptyWindow, 0x14);
}
