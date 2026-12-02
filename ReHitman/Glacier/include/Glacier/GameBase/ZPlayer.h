#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/STempStripsUniqueId.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/Glacier.h>
#include <Glacier/ZSphereImpact.h>
#include <Glacier/ZMovementBase.h>
#include <Glacier/PF4/ZMetaNode.h>

namespace Glacier
{
    class ZCollisionBox;
    class ZHumanBoid;

    extern int32_t g_iPlayerGodMode;

    struct ZMoveNotify
    {
        ZMoveNotify()
            : m_bDeny(false)
            , m_pBaseGeom(nullptr)
            , m_fWeight(0.0f)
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

    enum ZHM3MOVEMENTS
    {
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
        DECLARE_GEOM_CLASS(ZPlayer, 0x80200014u);

        ZPlayer(const char* psName, ZBaseGeom* pBaseGeom);
        ~ZPlayer() override;

        // PC vtable 0x7770E4, inherited slots 0..337 (31 overrides).
        void PreLoad(ISerializerStream& stream) override;
        bool PostLoad(ISerializerStream& stream) override;
        bool PostProcess(uint32_t filter, uint32_t pass) override;
        void LoadSave(ISerializerStream& stream, bool bSaving) override;
        void LoadObject(IInputSerializerStream& stream) override;
        void SaveObject(IOutputSerializerStream& stream) override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void ClassInit() override;
        void ClassInit2() override;
        void ClassFrameUpdate() override;
        int32_t ClassCommand(ZMSGID Msg, void* pData) override;
        void Invisible() override;
        void PushState() override;
        void CopyData(const ZGEOM* pSource) override;
        void MoveToMatPos(const float* pMat, const float* pPos) override;
        void AnimEnd(Animation::ActiveAnimation* pAnim, int lControl) override;
        void CalcAnimRemapNames() override;
        void DisableControls() override;
        void EnableControls() override;
        void GetRootCenter(ZMat3x3& mMat, ZVector3& vPos) const override;
        void SetContactGeom(ZREF ref) override;
        bool IsRunning() const override;
        bool IsSneaking() const override;
        bool IsDead() const override;
        void SetDialog(bool bEnable) override;
        void ForceLHandItem(ZItem* pItem, bool bBruteForce) override;
        void ForceRHandItem(ZItem* pItem, bool bBruteForce) override;

        // PC vtable own slots 338..396.
        virtual void DisplayCollisionsBounds(bool bDisplay);
        virtual void DisableCollision();
        virtual void EnableCollision();
        virtual void DisableT1();
        virtual void EnableT1();
        virtual void DragBody(ZGEOM* pBody);
        virtual void GetCenterMatPos(float* pMat, float* pPos);
        virtual void GetCenterSphere(float* pMat, float* pPos, float* pSize);
        virtual bool GetGroundContact();
        virtual void SetGroundContact(bool bGroundContact);
        virtual ZGEOM* GetSuit();
        virtual void MoveCenterToMatPos(const float* pMat, const float* pPos);
        virtual float GetCenterHeight();
        virtual float* CenterSpeed();
        virtual bool GodMode();
        virtual void SetGodMode(bool bGodMode);
        virtual void Die(const ZVector3& vDirection, const ZVector3& vPosition, float fForce);
        virtual void SetMoveSpeeds(const float* pSpeed);
        virtual void GetMoveSpeeds(float* pSpeed);
        virtual float GetActualSpeed();
        virtual bool ControlsEnabled();
        virtual int GetStatus();
        virtual bool IsWalking();
        virtual int GetActiveMovementType();
        virtual ZMovementBase* GetActiveMovement();
        virtual void SetMovementStatePointer(ZMovementBase** ppMovements);
        virtual void SetActiveMovement(uint32_t lType);
        virtual const char* GetAnimNameFromCollision(ZIKLNKOBJ::SIKBoneCollision* pCollision, bool bBigForce, int lWeaponType);
        virtual void ReloadRHandItem(ZItem* pItem);
        virtual void ReloadLHandItem(ZItem* pItem);
        virtual float GetLastAnimPrc();
        virtual bool GetActiveAnimMovement(float* pMat, float* pPos);
        virtual void SetLastAnimPrc(float fPrc);
        virtual void CallBackAimInPosition();
        virtual bool HumanShieldLockSpineToHero();
        virtual void UpdateBreathing();
        virtual void SetGroupPos(const float* pMat, const float* pPos);
        virtual void UpdateAllDisplay();
        virtual void SetActiveUpperBody(float fFrame);
        virtual Animation::Header* GetCurrentUBAnim(uint32_t* pMode);
        virtual void GetCurrentUBAnim(Animation::Header** ppHeaders, uint32_t* pMode, float* pBlend);
        virtual void CalcBonesFromMotion(const float* pMat, const float* pPos, const float* pNewMat, const float* pNewPos);
        virtual void ControlBody() = 0;
        virtual void GetSpeedModifier(float* pModifier);
        virtual void OnCollision(const float* pMat, const float* pPos, ZMoveNotify* pNotify);
        virtual bool IsCollisionEnabled();
        virtual void OnMoveNotifyLargeObj(ZMoveNotify* pNotify);
        virtual void MovementControl(float* pMat, float* pPos, float* pNewMat, float* pNewPos);
        virtual uint32_t GetNearestEnemy(const float* pCenter, const float* pSize);
        virtual bool IsValidEnemy(ZGEOM* pGeom);
        virtual void RegisterMovement(ZMovementBase* pMovement);
        virtual void CreateMovements();
        virtual ZMovementBase* CreateMovementBaseMove();
        virtual ZMovementBase* CreateMovementStand();
        virtual ZMovementBase* CreateMovementGuide();
        virtual ZMovementBase* CreateMovementAnimation();
        virtual ZMovementBase* GetMovement(ZHM3MOVEMENTS eType);
        virtual void GetCameraOrientation(float* pMat, float* pPos);
        virtual ZCAMERA* GetCamera();

        void Initialize(const char* psName, ZBaseGeom* pBaseGeom);
        void PositionCollisionBox(ZCollisionBox* pBox, ZBaseGeom* pBaseGeom,
            const ZVector3& vFrom, const ZVector3* pTo, const ZVector3* pOffset) const;
        float CheckMoveObjectTorso(ZVector3& vResultPos, ZMat3x3& mResult,
            ZGEOM* pGeom, const ZMat3x3& mFrom, const ZVector3& vFrom,
            const ZMat3x3& mTo, const ZVector3& vTo,
            const ZMat3x3& mGeom, const ZVector3& vGeomPos);
        void SetMovePoolWeight(float fWeight);
        float GetMovePoolWeight() const;

        // Data starts at 0x3D0; total x86 size is 0x768.
        bool m_bReady;
        RE_ADD_PADDING(3);
        uint32_t m_rDragTarget;
        uint32_t m_CurrentStatus;
        PF4::ZMetaNode m_Entity;
        ZHumanBoid* m_pkBoid;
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
        uint32_t m_rRemContactGeom;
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
    };
    RE_VERIFY_SIZE(ZPlayer, 0x768);
}
