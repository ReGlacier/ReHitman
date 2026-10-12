#pragma once

#include <Glacier/GUI/XMLInterface/System/ZGUIDataInterfaces.h>

namespace Hitman
{
    class ZLevelList : public Glacier::ZListDataInterface
    {
    public:
        ZLevelList();
        ~ZLevelList() override;

        void GetCellText(int iIndex, int iColumn, Glacier::zstring& rText) override;
        void Activate(int iIndex) override;
        void Begin() override;
        int GetNumOfItems() override;

    public:
        int m_iNumOfItems; // +0x04
    };

    RE_VERIFY_SIZE(ZLevelList, 0x08);
    RE_VERIFY_OFFSET(ZLevelList, m_iNumOfItems, 0x04);
}
