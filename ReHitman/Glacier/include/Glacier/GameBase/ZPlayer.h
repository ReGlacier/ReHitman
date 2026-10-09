#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/STempStripsUniqueId.h>
#include <Glacier/Geom/ZBaseGeom.h> // ZBaseGeom
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/Glacier.h>
#include <Glacier/ZSphereImpact.h>
#include <Glacier/ZMovementBase.h>
#include <Glacier/PF4/ZMetaNode.h>


namespace Glacier
{
    struct ZMoveNotify
    {
        ZMoveNotify()
            : m_bDeny(false)
            , m_t(1.0f)
        {
        }

        bool m_bDeny;
        RE_ADD_PADDING(3);
        ZBaseGeom* m_pBaseGeom;
        float m_fWeight;
        ZVector3 m_vSize;
        ZMat3x3 m_m0;
        ZVector3 m_p0;
        ZMat3x3 m_m1;
        ZVector3 m_p1;
        float m_t;
    };
    RE_VERIFY_SIZE(ZMoveNotify, 0x7C);

    enum ZHM3MOVEMENTS {
        HM3MC_PREV = 6,
        HM3MC_FALL = 7,
        HM3MC_GUIDEMATPOS = 8,
        HM3MC_HUMANSHIELD = 9,
        HM3MC_CLIMBWALL = 10,
        HM3MC_WALLHUG = 11,
        HM3MC_CLIMBONTO = 12,
        HM3MC_PASSOBSTACLE = 13,
        HM3MC_CLIMBWINDOW = 14,
        HM3MC_PULLUPONTOWALL = 15,
        HM3MC_CARRYBODY = 16,
        HM3MC_CLIMBLADDER = 17,
        HM3MC_CLIMBDRAINPIPE = 18,
        HM3MC_DEAD = 19,
        HM3MC_KILLTARGETLINEUP = 20,
        HM3MC_CUTSEQUENCE = 21,
        HM3MC_DIALOG = 22,
        HM3MC_JUMPBALCONY = 23,
        HM3MC_M13TABLE = 24,
    };

	struct ZPlayer : public ZLNKWHANDS
	{
		// RTTI
		DECLARE_GEOM_CLASS(ZPlayer, 0x80200014u);

		// Data starts from 0x3D0, total size is 0x768
        bool m_bReady;
        RE_ADD_PADDING(3);
        uint32_t m_rDragTarget;

        // Bit # 1 - is walking
        // Bit #3 - meaning smth, used in ZPlayer::SetActiveUpperBody
        // Bit #18 - is dead
        uint32_t m_CurrentStatus;
        PF4::ZMetaNode m_Entity;
        void* m_pkBoid; // wtf?
        int32_t m_iPlayerNum;
        RE_ADD_PADDING(4);
        ZSphereImpact m_SphereImpact;
        Animation::Header* m_pRemLastAnim;
        float m_fRemLastAnimStartTime;
        bool m_bGroundContact;
        RE_ADD_PADDING(3);
        ZVector3 m_vGravity;
        ZVector3 m_vCenterSize;
        ZVector3 m_vCenterSpeed;
        float m_fSpeed;
        float m_fCenterHeight;
        int32_t m_lControlsLockCount;
        bool m_bBreathe_Inhale;
        RE_ADD_PADDING(3);
        float m_fBreathe_Interval;
        float m_fBreathe_Intensity;
        float m_fBreathe_WantedIntensity;
        float m_fPelvisBobPhase;
        float m_fPelvisBobAmplitude;
        float m_fStrideLength;
        float m_fPelvisBob;
        bool m_UseCamFacing;
        RE_ADD_PADDING(3);
        float m_fCamHorizontalDelta;
        float m_fCamVerticalDelta;
        ZMovementBase* m_Movements[32];
        ZMovementBase* (*m_pMovements)[32];
        ZMovementBase* m_pActiveMovement;
        uint32_t m_lHighestMovementType;
        ZMat3x3 m_mPrevContact;
        ZVector3 m_vPrevContact;
        ZMat3x3 m_mPushBoxMatrixFrom;
        ZVector3 m_vPushBoxPositionFrom;
        ZMat3x3 m_mPushBoxMatrixTo;
        ZVector3 m_vPushBoxPositionTo;
        ZVector3 m_vPushBoxSize;
        bool m_bPushBox;
        RE_ADD_PADDING(3);
        float m_fLastUpdateTime;
        ZVector3 m_mRealPos;
        bool m_bRealPosSet;
        RE_ADD_PADDING(3);
        uint32_t m_rRemContactGeom; // ZREF
        ZMat3x3 m_mRemPush;
        ZVector3 m_vRemPush;
        bool m_bT1Disabled;
        bool m_bCollisionEnabled;
        bool m_bControlsEnabled;
        bool m_bDisplayCollisionsBounds;
        int32_t m_lCollisionLockCount;
        int32_t m_lPushPopStateLockCount;
        float m_fLastAnimPrc;
        uint16_t m_msgDragDeadBody;
        uint16_t m_msgDestroyDrag;
        uint16_t m_msgEnableControls;
        uint16_t m_msgDisableControls;
        uint16_t m_msgMoveModify;
        RE_ADD_PADDING(2);
        int32_t m_iDisplayParentBox;
        bool m_bControlGotDisabled;
        RE_ADD_PADDING(3);

        // ZCTRLIKLNKOBJ
        bool IsDead() const override;

        // vtbl
        virtual void DisplayCollisionsBounds(bool);
        virtual void DisableCollision();
        virtual void EnableCollision();
        virtual void DisableT1();
        virtual void EnableT1();
        virtual void DragBody(ZGEOM*);
        virtual void GetCenterMatPos(float*, float*);
        virtual void GetCenterSphere(float*, float*, float*);
        virtual bool GetGroundContact(void);
        virtual void SetGroundContact(bool);
        virtual ZGEOM* GetSuit();
        virtual void MoveCenterToMatPos(float const*, float const*);
        virtual float GetCenterHeight();
        virtual float* CenterSpeed(); // float[3] in ret
        virtual bool GodMode();
        virtual void SetGodMode(bool);
        virtual void Die(const ZVector3&, const ZVector3&, float);
        virtual void SetMoveSpeeds(const float*);
        virtual void GetMoveSpeeds(float*);
        virtual float GetActualSpeed();
        virtual bool ControlsEnabled();
        virtual int GetStatus();
        virtual bool IsWalking();
        virtual int GetActiveMovementType();
        virtual ZMovementBase* GetActiveMovement();
        virtual void SetMovementStatePointer(ZMovementBase**);
        virtual void SetActiveMovement(uint32_t);
        virtual const char* GetAnimNameFromCollision(ZIKLNKOBJ::SIKBoneCollision*, bool, int);
        virtual void ReloadRHandItem(ZItem*);
        virtual void ReloadLHandItem(ZItem*);
        virtual float GetLastAnimPrc();
        virtual bool GetActiveAnimMovement(float*, float*);
        virtual void SetLastAnimPrc(float);
        virtual void CallBackAimInPosition();
        virtual void HumanShieldLockSpineToHero();
        virtual void UpdateBreathing();
        virtual void SetGroupPos(const float*, const float*);
        virtual void UpdateAllDisplay();
        virtual void SetActiveUpperBody(float);
        virtual void GetCurrentUBAnim(Animation::Header**, uint32_t*, float*);
        virtual Animation::Header* GetCurrentUBAnim(uint32_t*);
        virtual void CalcBonesFromMotion(float const*, float const*, float const*, float const*);
        virtual void ControlBody(); /// <<< PURE VIRTUAL
        virtual void GetSpeedModifier(float*);
        virtual void OnCollision(const float*, const float*, ZMoveNotify*);
        virtual bool IsCollisionEnabled();
        virtual void OnMoveNotifyLargeObj(ZMoveNotify*);
        virtual void MovementControl(float*, float*, float*, float*);
        virtual uint32_t GetNearestEnemy(float const*, float const*);
        virtual bool IsValidEnemy(ZGEOM*);
        virtual void RegisterMovement(ZMovementBase*);
        virtual void CreateMovements();
        virtual ZMovementBase* CreateMovementBaseMove();
        virtual ZMovementBase* CreateMovementStand();
        virtual ZMovementBase* CreateMovementGuide();
        virtual ZMovementBase* CreateMovementAnimation();
        virtual ZMovementBase* GetMovement(ZHM3MOVEMENTS);
        virtual void GetCameraOrientation(float*, float*);
        virtual ZCAMERA* GetCamera();
	};
	RE_VERIFY_SIZE(ZPlayer, 0x768); // Approved by Glacier RTTI on PC
}
