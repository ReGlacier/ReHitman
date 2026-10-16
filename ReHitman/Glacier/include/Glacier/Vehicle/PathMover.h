#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <Glacier/Vehicle/BaseMover.h>


namespace Glacier
{
    enum EMoveState
    {
        eNoDestRequested = 0,
        eMovingToDest = 1,
        eStoppingAtDest = 2,
        eFreeMove = 3,
    };

    enum ETurnState 
    {
        eStrait = 0,
        eTurnDetected = 1,
        eMovingToTurn = 2,
        eTurning = 3,
        eTurnDone = 4,
    };


    class PathMover : public BaseMover
    {
    public:
        void TempStop(float distance);
        void Continue_();

        // vtbl (no new entries)
        // data
        PathFinderIF* m_pPathFinder;
        float m_fSpd;
        float m_fAcc;
        float m_fTargetSpd;
        float m_fDistToDest;
        bool m_bReachedDest;
        EMoveState m_eMoveState;
        ETurnState m_eTurnState;
        bool m_bStopAtDest;
        bool m_bTempStop;
        float m_fTempStopStartTim;
        float m_fDefaultSpd;
        float m_fDefaultTurnSpd;
        float m_fDefaultAcc;
        float m_fDefaultDecc;
        ZMSGID m_msgPathFinished;
    };
    RE_VERIFY_SIZE(PathMover, 0x360);
    RE_VERIFY_OFFSET(PathMover, m_fSpd, 0x328);
    RE_VERIFY_OFFSET(PathMover, m_fAcc, 0x32C);
    RE_VERIFY_OFFSET(PathMover, m_fTargetSpd, 0x330);
    RE_VERIFY_OFFSET(PathMover, m_eMoveState, 0x33C);
    RE_VERIFY_OFFSET(PathMover, m_bTempStop, 0x345);
    RE_VERIFY_OFFSET(PathMover, m_fTempStopStartTim, 0x348);
    RE_VERIFY_OFFSET(PathMover, m_fDefaultSpd, 0x34C);
    RE_VERIFY_OFFSET(PathMover, m_fDefaultAcc, 0x354);
}
