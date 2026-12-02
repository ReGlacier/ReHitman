#pragma once

#include <BloodMoney/Game/ZHM3MovementClimbVerticalLine.h>

namespace Hitman
{
    struct ZHM3MovementClimbLadder : ZHM3MovementClimbVerticalLine
    {
        ZHM3MovementClimbLadder(ZHitman3* pHitman, uint32_t lType);
        ~ZHM3MovementClimbLadder() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void ClassInit2() override;
        bool TerminateControl(bool bAbort) override;
        bool WantControl(const float* pMat, const float* pPos, const float* pSpeed) override;
        void GotControl() override;
        void Move(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed) override;
        void GetAnims() override;
        float GetActiveAnim(Glacier::Animation::Header** ppHeader, const float* pMat, const float* pPos,
            const float* pSpeed, const float* pWantedSpeed, int& lMode) override;
        void MoveMount(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed) override;
        void MoveDismount(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed) override;
        void OnMountBelow() override;
        float GetTriggerDist() override;
        float GetMountAddHeight() override;
        Glacier::Animation::Header* GetAnimDismount() override;
        Glacier::Animation::Header* GetAnimMount() override;
        Glacier::Animation::Header* GetAnimLean() override;
        Glacier::Animation::Header* GetAnimFall() override;

        STATIC_CLASS_VAR(ZHM3MovementClimbLadder, Glacier::RTP::ZPropertyInfo, Info);

        Glacier::ZAnimVariationDefs m_LadderClimb;
        Glacier::Animation::Header* m_pLadderLeave;
        Glacier::Animation::Header* m_pLadderMount;
        Glacier::Animation::Header* m_pLookLeftRight;
        Glacier::Animation::Header* m_pLadderLean;
        Glacier::Animation::Header* m_pLadderToFall;
        float m_fAmbientPrc;
        int32_t m_lClimbHalfCycle;
        bool m_bProbeGround;
        bool m_bTogglePressed;
        RE_ADD_PADDING(2);
    };
    RE_VERIFY_SIZE(ZHM3MovementClimbLadder, 0x558);
    RE_VERIFY_OFFSET(ZHM3MovementClimbLadder, m_LadderClimb, 0x518);
    RE_VERIFY_OFFSET(ZHM3MovementClimbLadder, m_pLadderLeave, 0x538);
    RE_VERIFY_OFFSET(ZHM3MovementClimbLadder, m_pLadderMount, 0x53C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbLadder, m_pLookLeftRight, 0x540);
    RE_VERIFY_OFFSET(ZHM3MovementClimbLadder, m_pLadderLean, 0x544);
    RE_VERIFY_OFFSET(ZHM3MovementClimbLadder, m_pLadderToFall, 0x548);
    RE_VERIFY_OFFSET(ZHM3MovementClimbLadder, m_fAmbientPrc, 0x54C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbLadder, m_lClimbHalfCycle, 0x550);
    RE_VERIFY_OFFSET(ZHM3MovementClimbLadder, m_bProbeGround, 0x554);
    RE_VERIFY_OFFSET(ZHM3MovementClimbLadder, m_bTogglePressed, 0x555);
}
