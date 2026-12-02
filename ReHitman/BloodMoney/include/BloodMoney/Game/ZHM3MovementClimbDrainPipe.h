#pragma once

#include <BloodMoney/Game/ZHM3MovementClimbVerticalLine.h>

namespace Hitman
{
    struct ZHM3MovementClimbDrainPipe : ZHM3MovementClimbVerticalLine
    {
        ZHM3MovementClimbDrainPipe(ZHitman3* pHitman, uint32_t lType);
        ~ZHM3MovementClimbDrainPipe() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void ClassInit2() override;
        bool WantControl(const float* pMat, const float* pPos, const float* pSpeed) override;
        void GotControl() override;
        void RemoveControl() override;
        void Move(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed) override;
        void GetAnims() override;
        float GetActiveAnim(Glacier::Animation::Header** ppHeader, const float* pMat, const float* pPos,
            const float* pSpeed, const float* pWantedSpeed, int& lMode) override;
        void MoveMount(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed) override;
        void MoveDismount(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed) override;
        void OnMountAbove() override;
        float GetTriggerDist() override;
        float GetTopGuideHitmanHeightDelta() override;
        bool CanMountFromTop(ZHM3HitmanMovementGuide* pGuide) override;
        Glacier::Animation::Header* GetAnimDismount() override;
        Glacier::Animation::Header* GetAnimMount() override;
        Glacier::Animation::Header* GetAnimLean() override;
        Glacier::Animation::Header* GetAnimFall() override;
        bool CanDismountDown() override;
        bool CanDismountUp() override;

        STATIC_CLASS_VAR(ZHM3MovementClimbDrainPipe, Glacier::RTP::ZPropertyInfo, Info);

        bool m_bDismountToLedge;
        RE_ADD_PADDING(3);
        int32_t m_lGotControlReset;
        Glacier::ZAnimVariationDefs m_PipeUp;
        Glacier::Animation::Header* m_pPipeToLedgeRight;
        Glacier::Animation::Header* m_pPipeToLedgeLeft;
        Glacier::Animation::Header* m_pPipeToRoof;
        Glacier::Animation::Header* m_pPipeToLedge;
        Glacier::Animation::Header* m_pPipeLean;
        Glacier::Animation::Header* m_pPipeToFall;
        Glacier::Animation::Header* m_pPipeMount;
        Glacier::Animation::Header* m_pRoofToPipe;
    };
    RE_VERIFY_SIZE(ZHM3MovementClimbDrainPipe, 0x560);
    RE_VERIFY_OFFSET(ZHM3MovementClimbDrainPipe, m_bDismountToLedge, 0x518);
    RE_VERIFY_OFFSET(ZHM3MovementClimbDrainPipe, m_lGotControlReset, 0x51C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbDrainPipe, m_PipeUp, 0x520);
    RE_VERIFY_OFFSET(ZHM3MovementClimbDrainPipe, m_pPipeToLedgeRight, 0x540);
    RE_VERIFY_OFFSET(ZHM3MovementClimbDrainPipe, m_pPipeToLedgeLeft, 0x544);
    RE_VERIFY_OFFSET(ZHM3MovementClimbDrainPipe, m_pPipeToRoof, 0x548);
    RE_VERIFY_OFFSET(ZHM3MovementClimbDrainPipe, m_pPipeToLedge, 0x54C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbDrainPipe, m_pPipeLean, 0x550);
    RE_VERIFY_OFFSET(ZHM3MovementClimbDrainPipe, m_pPipeToFall, 0x554);
    RE_VERIFY_OFFSET(ZHM3MovementClimbDrainPipe, m_pPipeMount, 0x558);
    RE_VERIFY_OFFSET(ZHM3MovementClimbDrainPipe, m_pRoofToPipe, 0x55C);
}
