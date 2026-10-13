#pragma once

#include <BloodMoney/PC/IHM3SaveInterface.h>
#include <Glacier/GUI/XMLInterface/System/ZGUIDataInterfaces.h>

namespace Hitman
{
    class ZGameList : public Glacier::ZListDataInterface
    {
    public:
        ZGameList();
        ~ZGameList() override;
        void GetCellText(int iIndex, int iColumn, Glacier::zstring& rText) override;
        void Begin() override;
        int GetNumOfItems() override;

    public:
        IHM3SaveInterface* m_pSaveInterface; // +0x04; acquired by Begin(), not initialized by the PC constructors
    };

    RE_VERIFY_SIZE(ZGameList, 0x08);
    RE_VERIFY_OFFSET(ZGameList, m_pSaveInterface, 0x04);
}
