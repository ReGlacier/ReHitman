#pragma once

#include <BloodMoney/Game/ZHM3Movement.h>

namespace Hitman
{
    struct ZHM3MovementClimbThroughWindow : ZHM3MovementBaseMove, ZHM3MovementGuideTools
    {
        enum EStatus : int32_t
        {
            eInactive = 0,
            eAlign = 1,
            eTurn = 2,
            eClimb = 3,
        };

        ZHM3MovementClimbThroughWindow(ZHitman3* pHitman, uint32_t lType);
        ~ZHM3MovementClimbThroughWindow() override;
        void LoadSave(Glacier::ISerializerStream& stream, bool bSaving) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        bool TerminateControl(bool bAbort) override;
        bool WantControl(const float* pMat, const float* pPos, const float* pSpeed) override;
        void GotControl() override;
        void RemoveControl() override;
        void Move(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed) override;
        void AnimEnd(Glacier::Animation::ActiveAnimation* pAnimation) override;
        void GetAnims() override;
        float GetActiveAnim(Glacier::Animation::Header** ppHeader, const float* pMat, const float* pPos,
            const float* pSpeed, const float* pWantedSpeed, int& lMode) override;

        void CalcWindowMatPos();
        void CalcLargeWindowProperties();
        bool CheckForWindowFrame(float* pGuidePos);

        STATIC_CLASS_VAR(ZHM3MovementClimbThroughWindow, Glacier::RTP::ZPropertyInfo, Info);

        float m_fAlignPrc;                          // 0x4E8
        EStatus m_eStatus;                          // 0x4EC
        Glacier::ZMat3x3 m_mStart;                  // 0x4F0
        Glacier::ZVector3 m_vStart;                 // 0x514
        Glacier::ZMat3x3 m_mDestination;            // 0x520
        Glacier::ZVector3 m_vDestination;           // 0x544
        Glacier::ZVector3 m_vCameraPosition;        // 0x550
        Glacier::ZVector3 m_vCameraPos2;            // 0x55C, PC RTP float[3], name confirmed by PS2 types
        bool m_bReverse;                           // 0x568
        RE_ADD_PADDING(3);
        Glacier::Animation::Header* m_pAnim;        // 0x56C
        Glacier::ZMat3x3 m_mOriginalFacing;         // 0x570
        Glacier::Animation::Header* m_pPassObstacle;// 0x594
        Glacier::Animation::Header* m_pWindowLow;   // 0x598
        Glacier::Animation::Header* m_pWindowIn;    // 0x59C
        Glacier::Animation::Header* m_pWindowIn180; // 0x5A0
        float m_fTurnPrc;                          // 0x5A4
    };
    RE_VERIFY_SIZE(ZHM3MovementClimbThroughWindow, 0x5A8);
    RE_VERIFY_OFFSET(ZHM3MovementClimbThroughWindow, m_fAlignPrc, 0x4E8);
    RE_VERIFY_OFFSET(ZHM3MovementClimbThroughWindow, m_eStatus, 0x4EC);
    RE_VERIFY_OFFSET(ZHM3MovementClimbThroughWindow, m_mStart, 0x4F0);
    RE_VERIFY_OFFSET(ZHM3MovementClimbThroughWindow, m_vStart, 0x514);
    RE_VERIFY_OFFSET(ZHM3MovementClimbThroughWindow, m_mDestination, 0x520);
    RE_VERIFY_OFFSET(ZHM3MovementClimbThroughWindow, m_vDestination, 0x544);
    RE_VERIFY_OFFSET(ZHM3MovementClimbThroughWindow, m_vCameraPosition, 0x550);
    RE_VERIFY_OFFSET(ZHM3MovementClimbThroughWindow, m_vCameraPos2, 0x55C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbThroughWindow, m_bReverse, 0x568);
    RE_VERIFY_OFFSET(ZHM3MovementClimbThroughWindow, m_pAnim, 0x56C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbThroughWindow, m_mOriginalFacing, 0x570);
    RE_VERIFY_OFFSET(ZHM3MovementClimbThroughWindow, m_pPassObstacle, 0x594);
    RE_VERIFY_OFFSET(ZHM3MovementClimbThroughWindow, m_pWindowLow, 0x598);
    RE_VERIFY_OFFSET(ZHM3MovementClimbThroughWindow, m_pWindowIn, 0x59C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbThroughWindow, m_pWindowIn180, 0x5A0);
    RE_VERIFY_OFFSET(ZHM3MovementClimbThroughWindow, m_fTurnPrc, 0x5A4);
}
