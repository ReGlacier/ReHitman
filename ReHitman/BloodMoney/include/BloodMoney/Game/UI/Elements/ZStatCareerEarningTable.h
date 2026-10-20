#pragma once

#include <BloodMoney/Game/UI/ZOnlineTableInterface.h>

namespace Hitman
{
    class ZStatCareerEarningTable : public ZOnlineTableInterface
    {
    public:
        ZStatCareerEarningTable();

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

    RE_VERIFY_SIZE(ZStatCareerEarningTable, 0x2C);
    RE_VERIFY_OFFSET(ZStatCareerEarningTable, m_Player, 0x04);
    RE_VERIFY_OFFSET(ZStatCareerEarningTable, m_Entries, 0x1C);
    RE_VERIFY_OFFSET(ZStatCareerEarningTable, m_iSortColumn, 0x28);
}
