#pragma once

#include <Glacier/ReGlacier.h>
#include <cstdint>

namespace Glacier
{
    class LeaderBoardView_t
    {
    public:
        struct SColumn
        {
            uint32_t m_iType;                   // +0x00
            uint32_t m_Reserved04;
            union
            {
                uint32_t m_nValue;              // +0x08
                int32_t m_iValue;
            };
            uint32_t m_nValueHigh;              // +0x0C
            uint16_t m_iID;                     // +0x10
            uint8_t m_Reserved12[6];
        };

        struct SColumns
        {
            SColumn m_aColumns[62];             // +0x000
            uint32_t m_nField5D0;               // +0x5D0
            uint32_t m_nField5D4;               // +0x5D4
            uint32_t m_iCount;                  // +0x5D8
            uint32_t m_Reserved5DC;
        };

        struct SRow
        {
            char m_szName[16];                  // +0x00
            int32_t m_iRank;                    // +0x10
            float m_fScore;                     // +0x14
            uint8_t m_bFriend;                  // +0x18
            uint8_t m_Reserved19[7];
            SColumns m_Stats;                   // +0x20
        };

        // PC 0x7525B0 / HM3 callback override 0x7B0FE0. No virtual destructor.
        virtual bool OnReadComplete() = 0;
        virtual void OnReadFailed() = 0;
        virtual void OnReadFinished() = 0;

        uint32_t m_nField04;
        int32_t m_iPlayerRow;                   // +0x08
        uint8_t m_bIgnoreMiddleRow;             // +0x0C
        uint8_t m_Reserved0D[3];
        uint8_t m_bField10;
        uint32_t m_iCapacity;                   // +0x14
        uint32_t m_iCount;                      // +0x18
        SRow* m_pRows;                          // +0x1C
    };
    RE_VERIFY_SIZE(LeaderBoardView_t::SColumn, 0x18);
    RE_VERIFY_OFFSET(LeaderBoardView_t::SColumn, m_nValue, 0x08);
    RE_VERIFY_OFFSET(LeaderBoardView_t::SColumn, m_iID, 0x10);
    RE_VERIFY_SIZE(LeaderBoardView_t::SColumns, 0x5E0);
    RE_VERIFY_OFFSET(LeaderBoardView_t::SColumns, m_iCount, 0x5D8);
    RE_VERIFY_SIZE(LeaderBoardView_t::SRow, 0x600);
    RE_VERIFY_OFFSET(LeaderBoardView_t::SRow, m_iRank, 0x10);
    RE_VERIFY_OFFSET(LeaderBoardView_t::SRow, m_fScore, 0x14);
    RE_VERIFY_OFFSET(LeaderBoardView_t::SRow, m_bFriend, 0x18);
    RE_VERIFY_OFFSET(LeaderBoardView_t::SRow, m_Stats, 0x20);
    RE_VERIFY_SIZE(LeaderBoardView_t, 0x20);
    RE_VERIFY_OFFSET(LeaderBoardView_t, m_iPlayerRow, 0x08);
    RE_VERIFY_OFFSET(LeaderBoardView_t, m_bIgnoreMiddleRow, 0x0C);
    RE_VERIFY_OFFSET(LeaderBoardView_t, m_iCapacity, 0x14);
    RE_VERIFY_OFFSET(LeaderBoardView_t, m_iCount, 0x18);
    RE_VERIFY_OFFSET(LeaderBoardView_t, m_pRows, 0x1C);
}
