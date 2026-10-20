#pragma once

#include <BloodMoney/Game/UI/ZOnlineTableInterface.h>

namespace Hitman
{
    class ZStatBloodMoneyTable : public ZOnlineTableInterface
    {
    public:
        ZStatBloodMoneyTable();

        void GetColumnTitle(int iColumn, Glacier::zstring& rText) override;
        void Begin() override;
        void End() override;
        void GetCellText(int iRow, int iColumn, Glacier::zstring& rText) override;
        void SelectRow(int iColumn) override;
        void Setup() override;
        void GetSize(int& iNumOfRows, int& iNumOfColumns) override;

        SEarningEntry m_Player;
        stlp::vector<SEarningEntry> m_Entries;
        int32_t m_iSortColumn;
    };

    RE_VERIFY_SIZE(ZStatBloodMoneyTable, 0x2C);
    RE_VERIFY_OFFSET(ZStatBloodMoneyTable, m_Player, 0x04);
    RE_VERIFY_OFFSET(ZStatBloodMoneyTable, m_Entries, 0x1C);
    RE_VERIFY_OFFSET(ZStatBloodMoneyTable, m_iSortColumn, 0x28);
}
