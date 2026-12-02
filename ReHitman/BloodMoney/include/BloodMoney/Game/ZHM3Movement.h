#pragma once

#include <Glacier/GameBase/Movement/ZMovementBaseMove.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Glacier
{
    struct IInputSerializerStream;
    struct IOutputSerializerStream;
}

namespace Hitman
{
    class ZHitman3;
    class ZHM3Actor;
    class ZHM3HitmanMovementGuide;

    enum ELedgeStatus
    {
        eInactive = 0,
        eAttached = 1,
        eMounting = 2,
        eDismountForward = 3,
        eDismountForwardFall = 4,
        eDismountRight = 5,
        eDismountLeft = 6,
        eMountLedge90DegLeft = 7,
        eMountLedge90DegRight = 8,
        eDismountToDrainPipe = 9,
    };

    struct ZHM3MovementBaseMove : Glacier::ZMovementBaseMove
    {
        ZHM3MovementBaseMove(Glacier::ZPlayer* pPlayer, uint32_t lType);
        ~ZHM3MovementBaseMove() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        static const Glacier::RTP::ZPropertyInfo& Properties() { return Info; }

        // PC primary slot 40, after the two ZMovementBaseMove slots.
        virtual void GetAnimGroundMovementAtPrc(Glacier::Animation::Header* pHeader,
            const float* pMat, const float* pPos, float* pNewMat, float* pNewPos,
            float* pMovement, bool bForward);

        ZHitman3* Hitman() const;
        void AddCenterOffset(Glacier::ZVector3& vPos) const;
        void SubtractCenterOffset(Glacier::ZVector3& vPos) const;
        static float GetAnimMountFrameRange(const Glacier::Animation::Header* pHeader);
        float GetContactFrame(Glacier::Animation::Header* pHeader) const;
        float GetJumpContactFrame(Glacier::Animation::Header* pHeader) const;
        void GetNearestWorldPosToGeom(Glacier::ZGEOM* pGeom, Glacier::ZVector3& vPos) const;
        bool CheckColi(Glacier::ZVector3& vPosition, Glacier::ZVector3& vDirection) const;
        static void ClampPointToGuideBox(const ZHM3HitmanMovementGuide& guide, Glacier::ZVector3& vPos);

        STATIC_CLASS_VAR(ZHM3MovementBaseMove, Glacier::RTP::ZPropertyInfo, Info);
    };
    RE_VERIFY_SIZE(ZHM3MovementBaseMove, 0x4D4);

    struct ZHM3MovementGuideTools
    {
        ZHM3MovementGuideTools();

        virtual ZHM3HitmanMovementGuide* CheckMoveToNewGuide(Glacier::ZVector3& vDirection, float fDistance);
        virtual void AttachToGuidePlayAnim(ZHM3HitmanMovementGuide* pGuide, Glacier::Animation::Header* pHeader,
            float* pMat, float* pPos, const float* pSourceMat, const float* pSourcePos);
        virtual void AttachToGuidePlayAnimMatPos(ZHM3HitmanMovementGuide* pGuide, Glacier::Animation::Header* pHeader,
            float* pMat, float* pPos, const float* pSourceMat, const float* pSourcePos,
            float* pTargetMat, float* pTargetPos);
        virtual void LoadObject(Glacier::IInputSerializerStream& stream);
        virtual void SaveObject(Glacier::IOutputSerializerStream& stream);

        bool StoreHitmanLastSpeed(ZHitman3* pHitman, const float* pSpeed);
        bool IsPlayerMoving(ZHitman3* pHitman, const float* pSpeed);
        bool IsPlayerMovingStoodStill(ZHitman3* pHitman, const float* pSpeed);
        void SetActiveGuide(ZHM3HitmanMovementGuide* pGuide);
        void SetActiveGuideFromTo(ZHM3HitmanMovementGuide* pGuide, float* pMat, float* pPos,
            const float* pSourceMat, const float* pSourcePos);
        bool CheckDirection(const Glacier::ZVector3& vDirection, float fMinimumDot) const;
        bool CheckMountDirection(const Glacier::ZVector3& vPosition, float fMinimumDot, bool bDismount) const;
        bool IsPlayerMovingInDirection(Glacier::ZVector3& direction, float minimumDot) const
        { return CheckDirection(direction, minimumDot); }
        bool IsPlayerMovingTowardsGuide(Glacier::ZVector3& position, float minimumDot, bool dismount) const
        { return CheckMountDirection(position, minimumDot, dismount); }

        static ZHM3HitmanMovementGuide* m_pActiveGuide;
        static ZHM3HitmanMovementGuide* m_pPreviousGuide;

        ZHitman3* m_pHitman;
        Glacier::ZVector3 m_vHitmanLastSpeed;
    };
    RE_VERIFY_SIZE(ZHM3MovementGuideTools, 0x14);
    RE_VERIFY_OFFSET(ZHM3MovementGuideTools, m_pHitman, 0x04);
    RE_VERIFY_OFFSET(ZHM3MovementGuideTools, m_vHitmanLastSpeed, 0x08);

    struct ZHM3MovementHumanShield : ZHM3MovementBaseMove
    {
        enum EStatus
        {
            eNormal = 0,
            eEnterAim = 1,
            eExitAim = 2,
            eStandAim = 3,
            eTurnLeftAim = 4,
            eTurnRightAim = 5,
            eKnockout = 6,
            eReloadDown = 7,
            eReload = 8,
            eReloadUp = 9,
        };

        ZHM3MovementHumanShield(ZHitman3* hitman, uint32_t type);
                const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
                void LoadSave(Glacier::ISerializerStream& stream, bool saving) override;
                void GetAnims() override;
                bool WantControl(const float* mat, const float* pos, const float* speed) override;
                void GotControl() override;
                void RemoveControl() override;
                bool TerminateControl(bool) override;
                void CalcNewSpeed(const float* mat, const float* speed, float* wanted, float* turn) override;
                float GetActiveAnim(Glacier::Animation::Header** header, const float* mat, const float* pos,
                    const float* newMat, const float* newPos, int& mode) override;
                float GetActiveAnimAimMode(Glacier::Animation::Header** header);
                float GetActiveAnimReload(Glacier::Animation::Header** header);
                void Move(const float* mat, const float* pos, float* newMat, float* newPos, float* speed) override;
                void MoveHumanShieldAim(const float* mat, const float* pos, float* newMat, float* newPos, float* speed);
                void UpdateCrossHairStatus();
                void ActivateReload();
                bool IsReloading() const { return m_eStatus >= eReloadDown && m_eStatus <= eReloadUp; }
                void SetTerminateResumeFromZombieState(bool value) { m_bTerminateResumeFromZombieState = value; }
                STATIC_CLASS_VAR(ZHM3MovementHumanShield, Glacier::RTP::ZPropertyInfo, Info);

                Glacier::ZAnimVariationDefs m_StandAmbient;
        Glacier::ZAnimVariationDefs m_AnimAimTurnRight;
        Glacier::ZAnimVariationDefs m_AnimAimTurnLeft;
        Glacier::ZAnimVariationDefs m_AnimAimWalkForward;
        Glacier::ZAnimVariationDefs m_AnimKnockoutTarget;
        Glacier::Animation::Header* m_pAnimEnterAimMode;
        Glacier::Animation::Header* m_pAnimExitAimMode;
        Glacier::Animation::Header* m_pAnimReloadDown;
        Glacier::Animation::Header* m_pAnimReloadUp;
        Glacier::Animation::Header* m_pAnimReloadAmbient;
        ZHM3Actor* m_pTarget;
        float m_fAmbientAnimPrc;
        float m_fTargetAnimPrc;
        bool m_bCenterHitmanToCamera;
        bool m_bTerminateResumeFromZombieState;
        RE_ADD_PADDING(2);
        EStatus m_eStatus;
        bool m_bReloadFocalStackPushed; // PC +0x59C, additional reload focal-stack entry
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZHM3MovementHumanShield, 0x5A0);
    RE_VERIFY_OFFSET(ZHM3MovementHumanShield, m_pTarget, 0x588);
    RE_VERIFY_OFFSET(ZHM3MovementHumanShield, m_eStatus, 0x598);

    struct ZHM3MovementHugWall : ZHM3MovementBaseMove, ZHM3MovementGuideTools
    {
        ZHM3MovementHugWall(Glacier::ZPlayer* player, uint32_t type);
        ~ZHM3MovementHugWall() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        void LoadSave(Glacier::ISerializerStream& stream, bool saving) override;
        bool TerminateControl(bool abort) override;
        bool WantControl(const float* mat, const float* pos, const float* speed) override;
        void GotControl() override;
        void RemoveControl() override;
        void Move(const float* mat, const float* pos, float* newMat, float* newPos, float* newSpeed) override;
        void GetAnims() override;
        float GetActiveAnim(Glacier::Animation::Header** header, const float* mat, const float* pos,
            const float* newMat, const float* newPos, int& mode) override;
        void CalcNewSpeed(const float* mat, const float* speed, float* wantedSpeed, float* turnSpeed) override;
        void GetAnimGroundMovementAtPrc(Glacier::Animation::Header* header, const float* mat,
            const float* pos, float* newMat, float* newPos, float* movement, bool forward) override;
        void AttachFromWallBelow(ZHM3HitmanMovementGuide* guide);
        void MoveSideDismount(const float* mat, const float* pos, float* newMat, float* newPos, float* newSpeed);
        void MoveCorner(const float* mat, const float* pos, float* newMat, float* newPos, float* newSpeed);
        void MoveLeanFall(const float* mat, const float* pos, float* newMat, float* newPos, float* newSpeed);
        void CorrectGroundPosition(float* position);
        STATIC_CLASS_VAR(ZHM3MovementHugWall, Glacier::RTP::ZPropertyInfo, Info);

        ELedgeStatus m_eStatus;
        float m_fAnimPrcAmbient;
        float m_fDismountNoReturn;
        bool m_bDismountHalfway;
        bool m_bIsMoving;
        RE_ADD_PADDING(2);
        Glacier::ZAnimVariationDefs m_pMoveLeft;
        Glacier::ZAnimVariationDefs m_pMoveRight;
        Glacier::ZAnimVariationDefs m_pMoveAmbient;
        Glacier::ZAnimVariationDefs m_pMoveDismount;
        Glacier::ZAnimVariationDefs m_pAnimDismountLedgeLeft;
        Glacier::ZAnimVariationDefs m_pAnimDismountLedgeRight;
        Glacier::ZAnimVariationDefs m_pAnimDismountForwardLean;
        Glacier::ZAnimVariationDefs m_pAnimDismountForwardLeanFall;
        Glacier::ZAnimVariationDefs m_pAnimMountLedge90DegLeft;
        Glacier::ZAnimVariationDefs m_pAnimMountLedge90DegRight;
        Glacier::Animation::Header* m_pAnimLedgeToPipeLeft;
        Glacier::Animation::Header* m_pAnimLedgeToPipeRight;
        Glacier::Animation::Header* m_pMountFromWallBelow;
    };
    RE_VERIFY_SIZE(ZHM3MovementHugWall, 0x644);
    RE_VERIFY_OFFSET(ZHM3MovementHugWall, m_eStatus, 0x4E8);
    RE_VERIFY_OFFSET(ZHM3MovementHugWall, m_pMoveLeft, 0x4F8);
    RE_VERIFY_OFFSET(ZHM3MovementHugWall, m_pMountFromWallBelow, 0x640);
}
