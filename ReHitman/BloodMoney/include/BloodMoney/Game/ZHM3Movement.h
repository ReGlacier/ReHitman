#pragma once

#include <Glacier/GameBase/Movement/ZMovementBaseMove.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Glacier
{
    class IInputSerializerStream;
    class IOutputSerializerStream;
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
    };
    RE_VERIFY_SIZE(ZHM3MovementBaseMove, 0x4D4);

    struct ZHM3MovementGuideTools
    {
        virtual ZHM3HitmanMovementGuide* CheckMoveToNewGuide(Glacier::ZVector3& vDirection, float fDistance);
        virtual void AttachToGuidePlayAnim(ZHM3HitmanMovementGuide* pGuide, Glacier::Animation::Header* pHeader,
            float* pMat, float* pPos, const float* pSourceMat, const float* pSourcePos);
        virtual void AttachToGuidePlayAnimMatPos(ZHM3HitmanMovementGuide* pGuide, Glacier::Animation::Header* pHeader,
            float* pMat, float* pPos, const float* pSourceMat, const float* pSourcePos,
            float* pTargetMat, float* pTargetPos);
        virtual void LoadObject(Glacier::IInputSerializerStream& stream);
        virtual void SaveObject(Glacier::IOutputSerializerStream& stream);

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
        RE_ADD_PADDING(4);
    };
    RE_VERIFY_SIZE(ZHM3MovementHumanShield, 0x5A0);
    RE_VERIFY_OFFSET(ZHM3MovementHumanShield, m_pTarget, 0x588);
    RE_VERIFY_OFFSET(ZHM3MovementHumanShield, m_eStatus, 0x598);

    struct ZHM3MovementHugWall : ZHM3MovementBaseMove, ZHM3MovementGuideTools
    {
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
