#pragma once

#include <BloodMoney/Game/UI/Elements/ZGameList.h>

namespace Hitman
{
    class ZLoadGameList : public ZGameList
    {
    public:
        ZLoadGameList();
        ~ZLoadGameList() override;
        void Activate(int iIndex) override;
        void SetWindow(Glacier::zstring sWindow) override;
        int GetMaxNumOfButtons() override;

        Glacier::zstring m_sWindow; // +0x08
    };

    RE_VERIFY_SIZE(ZLoadGameList, 0x14);
    RE_VERIFY_OFFSET(ZLoadGameList, m_sWindow, 0x08);
}
