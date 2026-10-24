#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Network/LeaderBoardView_t.h>
#include <Glacier/ZSTL/zstring.h>

namespace Hitman
{
    // PC ZHM3MenuElements::Ctor (0x6902E0) allocates 0x1BC; the controller owns the reader.
    class HM3LeaderBoardView_t
    {
    public:
        struct SSubmission
        {
            uint32_t m_nField00;
            uint8_t m_iDifficulty;
            float m_afCategoryScores[6];
            uint32_t m_anStatistics[18];
        };

        uint32_t m_nField00;
        void* m_pNetworkCallback;               // +0x004
        Glacier::LeaderBoardView_t* m_pReader;   // +0x008
        void* m_pStatMonitor;                   // +0x00C
        uint8_t m_iDifficulty;                  // +0x010
        uint8_t m_iLevel;                       // +0x011, 0xFF = career
        Glacier::zstring m_sStatsError;          // +0x014
        int32_t m_iSignInDestination;           // +0x020
        int32_t m_iAgeCheckResult;              // +0x024
        int32_t m_iAdapterCheckResult;          // +0x028
        int32_t m_iField02C;
        int32_t m_iCreateAccountResult;         // +0x030
        int32_t m_iPatchResult;                 // +0x034
        int32_t m_iRequestState;                // +0x038
        int32_t m_iSignInResult;                // +0x03C
        int32_t m_iConnectionResult;            // +0x040
        int32_t m_iField044;
        int32_t m_iField048;
        int32_t m_iOperation;                   // +0x04C
        int32_t m_iField050;
        float m_fAgeCheckTimer;                 // +0x054
        float m_fAdapterCheckTimer;             // +0x058
        float m_fField05C;
        float m_fCreateAccountTimer;            // +0x060
        float m_fPatchTimer;                    // +0x064
        float m_fRequestTimer;                  // +0x068
        float m_afConnectionTimers[3];          // +0x06C
        uint8_t m_bField078;
        int32_t m_iField07C;
        int32_t m_iSelectedProfile;             // +0x080
        int32_t m_iSignedInProfile;             // +0x084
        uint32_t m_nField088;
        int32_t m_iField08C;
        uint8_t m_bField090;
        uint8_t m_bField091;
        int32_t m_iField094;
        int32_t m_iBirthYear;                   // +0x098
        int32_t m_iBirthMonth;                  // +0x09C
        int32_t m_iBirthDay;                    // +0x0A0
        Glacier::zstring m_sField0A4;
        int32_t m_iField0B0;
        int32_t m_iCategory;                    // +0x0B4
        int32_t m_iLeaderboardFilter;           // +0x0B8
        SSubmission m_Submission;               // +0x0BC
        int32_t m_aiPersonalBestRequest[2];     // +0x124
        float m_afPersonalBestScores[9];        // +0x12C
        uint32_t m_aiPersonalBestRanks[9];       // +0x150
        Glacier::zstring m_sAccountName;         // +0x174
        Glacier::zstring m_sPassword;            // +0x180
        Glacier::zstring m_sPasswordConfirm;     // +0x18C
        Glacier::zstring m_sEmail;               // +0x198
        Glacier::zstring m_sZip;                 // +0x1A4
        Glacier::zstring m_sFriendName;          // +0x1B0
    };
    RE_VERIFY_SIZE(HM3LeaderBoardView_t::SSubmission, 0x68);
    RE_VERIFY_OFFSET(HM3LeaderBoardView_t::SSubmission, m_afCategoryScores, 0x08);
    RE_VERIFY_SIZE(HM3LeaderBoardView_t, 0x1BC);
    RE_VERIFY_OFFSET(HM3LeaderBoardView_t, m_pReader, 0x008);
    RE_VERIFY_OFFSET(HM3LeaderBoardView_t, m_iLevel, 0x011);
    RE_VERIFY_OFFSET(HM3LeaderBoardView_t, m_sStatsError, 0x014);
    RE_VERIFY_OFFSET(HM3LeaderBoardView_t, m_iSignInDestination, 0x020);
    RE_VERIFY_OFFSET(HM3LeaderBoardView_t, m_iSelectedProfile, 0x080);
    RE_VERIFY_OFFSET(HM3LeaderBoardView_t, m_iSignedInProfile, 0x084);
    RE_VERIFY_OFFSET(HM3LeaderBoardView_t, m_iCategory, 0x0B4);
    RE_VERIFY_OFFSET(HM3LeaderBoardView_t, m_iLeaderboardFilter, 0x0B8);
    RE_VERIFY_OFFSET(HM3LeaderBoardView_t, m_Submission, 0x0BC);
    RE_VERIFY_OFFSET(HM3LeaderBoardView_t, m_afPersonalBestScores, 0x12C);
    RE_VERIFY_OFFSET(HM3LeaderBoardView_t, m_aiPersonalBestRanks, 0x150);
    RE_VERIFY_OFFSET(HM3LeaderBoardView_t, m_sAccountName, 0x174);
    RE_VERIFY_OFFSET(HM3LeaderBoardView_t, m_sPassword, 0x180);
    RE_VERIFY_OFFSET(HM3LeaderBoardView_t, m_sFriendName, 0x1B0);
}
