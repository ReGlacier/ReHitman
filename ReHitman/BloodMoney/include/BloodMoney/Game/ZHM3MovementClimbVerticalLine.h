#pragma once

#include <BloodMoney/Game/ZHM3Movement.h>
#include <BloodMoney/Game/ZHM3HitmanMovementGuide.h>

namespace Hitman
{
    struct ZHM3MovementClimbVerticalLine : ZHM3MovementBaseMove, ZHM3MovementGuideTools
    {
        enum EStatus : int32_t
        {
            eInactive = 0,
            eMountBelow = 1,
            eMountAbove = 2,
            eDismountBelow = 3,
            eDismountAbove = 4,
            eAttached = 5,
            eClimbUp = 6,
            eClimbDown = 7,
            eLean = 8,
            eFall = 9,
        };

        ZHM3MovementClimbVerticalLine(ZHitman3* pHitman, uint32_t lType);
        ~ZHM3MovementClimbVerticalLine() override;
        void LoadObject(Glacier::IInputSerializerStream& stream) override;
        void SaveObject(Glacier::IOutputSerializerStream& stream) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        bool TerminateControl(bool bAbort) override;
        bool WantControl(const float* pMat, const float* pPos, const float* pSpeed) override;
        void GotControl() override;
        void RemoveControl() override;
        void Move(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed) override;
        float GetActiveAnim(Glacier::Animation::Header** ppHeader, const float* pMat, const float* pPos,
            const float* pSpeed, const float* pWantedSpeed, int& lMode) override;
        void CalcNewSpeed(const float* pMat, const float* pSpeed, float* pWantedSpeed, float* pTurnSpeed) override;
        void GetAnimGroundMovementAtPrc(Glacier::Animation::Header* pHeader, const float* pMat,
            const float* pPos, float* pNewMat, float* pNewPos, float* pMovement, bool bForward) override;

        // PC primary slots 41..57; do not reorder or add a secondary-base destructor.
        virtual void MoveLeanFall(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed);
        virtual void MoveMount(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed);
        virtual void MoveDismount(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed);
        virtual void OnMountAbove();
        virtual void OnMountBelow();
        virtual float GetTriggerDist();
        virtual float GetTriggerAngle();
        virtual float GetTopGuideHitmanHeightDelta();
        virtual float GetMountAddHeight();
        virtual bool CanMountFromTop(ZHM3HitmanMovementGuide* pGuide);
        virtual Glacier::Animation::Header* GetAnimDismount() = 0;
        virtual Glacier::Animation::Header* GetAnimMount() = 0;
        virtual Glacier::Animation::Header* GetAnimLean() = 0;
        virtual Glacier::Animation::Header* GetAnimFall() = 0;
        virtual void CalcDismountPosVect();
        virtual bool CanDismountDown();
        virtual bool CanDismountUp();

        void PullHitmanMatrixTowardGuideZAxis(float* pMat, const float* pSourceMat);

        STATIC_CLASS_VAR(ZHM3MovementClimbVerticalLine, Glacier::RTP::ZPropertyInfo, Info);

        ZHM3HitmanMovementGuide::EHM3GuideType m_eType; // 0x4E8, assigned by derived ClassInit2
        EStatus m_eStatus;                           // 0x4EC
        Glacier::ZVector3 m_vMountDismountPos;        // 0x4F0
        Glacier::ZVector3 m_vMountDismountVect;       // 0x4FC
        float m_fMountPrc;                          // 0x508
        float m_fClimbPrc;                          // 0x50C
        float m_fDismountNoReturn;                   // 0x510
        Glacier::Animation::Header* m_pAnim;        // 0x514: RTP Animation::Header*; PC ctor clears
    };
    RE_VERIFY_SIZE(ZHM3MovementClimbVerticalLine, 0x518);
    RE_VERIFY_OFFSET(ZHM3MovementClimbVerticalLine, m_eType, 0x4E8);
    RE_VERIFY_OFFSET(ZHM3MovementClimbVerticalLine, m_eStatus, 0x4EC);
    RE_VERIFY_OFFSET(ZHM3MovementClimbVerticalLine, m_vMountDismountPos, 0x4F0);
    RE_VERIFY_OFFSET(ZHM3MovementClimbVerticalLine, m_vMountDismountVect, 0x4FC);
    RE_VERIFY_OFFSET(ZHM3MovementClimbVerticalLine, m_fMountPrc, 0x508);
    RE_VERIFY_OFFSET(ZHM3MovementClimbVerticalLine, m_fClimbPrc, 0x50C);
    RE_VERIFY_OFFSET(ZHM3MovementClimbVerticalLine, m_fDismountNoReturn, 0x510);
    RE_VERIFY_OFFSET(ZHM3MovementClimbVerticalLine, m_pAnim, 0x514);
}
