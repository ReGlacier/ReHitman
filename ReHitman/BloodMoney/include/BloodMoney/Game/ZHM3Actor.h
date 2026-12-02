#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/GlacierFWD.h>
#include <Glacier/ZSTL/REFTAB.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/IK/ZIKHAND.h>
#include <Glacier/GameBase/Boid/ZHumanBoid.h>
#include <Glacier/Animation/ZAnimVariationHandle.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <Glacier/GameBase/ZActor.h>

namespace Glacier
{
    struct SHitInfo;
}

namespace Hitman
{
    // fwds
    class ZHitman3;
    class ZHM3HmAs;
    class ZHM3ItemWeapon;
    class ZHM3ItemTemplateWeapon;
    struct ZHM3Damage;

    enum EActorMapRole : int
    {
        Civilian                 = 0,
        Enemy                    = 1,
        VIP                      = 2,
        Target                   = 3,
        UnknownRole_FilledYellow = 4,
        Police                   = 5,
        Optional                 = 6,
        Default                  = Civilian
    };

    enum eCharacterType {
        eCharacterType_Civilian = 0,
        eCharacterType_Enemy = 1,
        eCharacterType_VIP = 2,
        eCharacterType_Target = 3,
        eCharacterType_Animal = 4,
        eCharacterType_Policeman = 5,
        eCharacterType_OptionalTarget = 6,
    };

    enum eInterestLevel {
        IL_Neutral = 0,
        IL_Interesting = 1,
        IL_Strange = 2,
        IL_Suspicious = 3,
    };

    enum eActorElevatorState {
        AE_NONE = 0,
        AE_WAITING_FORELEVATOR = 1,
        AE_MOVE_INSIDEELEVATOR = 2,
        AE_INSIDE_ELEVATOR = 3,
        AE_MOVE_OUTSIDEELEVATOR = 4,
    };

    enum EBloodSpurtType
    {
        BloodSpurt = 0x0,
        KnifeSlash = 0x1,
        KnifeSlit = 0x2,
        KnifeImpact = 0x3,
        BluntImpact = 0x4,
    };

    enum EActorBodyPosition : int
    {
        eNormal = 0,
        eSittingDown = 1,
        eSittingDownBar = 2,
        eLyingDown = 3,
        eUnknown = 4,
        eSittingDownBed = 5,
    };

    enum class ESittingDetails : int
    {
        eNone = 0,
        eLeft = 1,
        eCenter = 2,
        eRight = 3,
    };

    enum EActorSpecies  : uint8_t
    {
        eHuman = 0,
        eDog = 1,
        eRat = 2,
        eCorpse = 3,
        eWheelChair = 4,
    };

    struct ZDecaying
    {
        float value;
        float m_fTim;
        float m_fMax;
        float m_fMin;
    };
    RE_VERIFY_SIZE(ZDecaying, 0x10);

    struct SBodyInfo
    {
        Glacier::ZGEOM* pBody;
        int16_t oldpos[3];
        bool bNude;
    };
    RE_VERIFY_SIZE(SBodyInfo, 0xC);

    struct sUseElevatorInfo
    {
        Glacier::ZREF rFrom;
        Glacier::ZREF rTo;
        Glacier::ZREF rElevator;
        eActorElevatorState eAEState;
        Glacier::ZVector3 vLinkEndPos;
        Glacier::TIMETYPE tEndPosReqTime;
        int nCellIdx;
        bool bMoving;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(sUseElevatorInfo, 0x28);

    class ZHM3Actor : public Glacier::ZActor
    {
    public:
        // RTTI
        DECLARE_GEOM_CLASS(ZHM3Actor, 0x2003E9u);

        ZHM3Actor(const char* psName, Glacier::ZBaseGeom* pBaseGeom);
        ~ZHM3Actor() override;

        // Changed inherited slots in PC vtable 0x796334.
        bool PostLoad(Glacier::ISerializerStream& stream) override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        bool WantViewPrimHide(uint8_t lLODControl, bool bFirstPersonCamera) const override;
        void ClassInit() override;
        void ClassInit2() override;
        void PostClassInit() override;
        void ClassFrameUpdate() override;
        int32_t ClassCommand(Glacier::ZMSGID msg, void* pData) override;
        void LocalStateIK() override;
        void AnimEnd(Glacier::Animation::ActiveAnimation* pAnim, int lControl) override;
        bool IsInElevator() const override;
        float GetElevatorDeltaY() const override;
        bool WantBloodOnHit() const override;
        bool ActivateRagdoll(bool bFirst, bool bSecond, bool bThird) override;
        void CalcAnimRemapNames() override;
        Glacier::ZLnkAction* CreateLnkAction(uint32_t lActionId) override;
        void GetVisionPos(Glacier::ZVector3& vPos) override;
        Glacier::Animation::Header* GetAimAnim(Glacier::Animation::Header** pRecoil, uint32_t& lExtraFlags) const override;
        void GetPoseEffects(float* poseWeights, int16_t* poseIdToIndex) override;
        float GetDrawWeaponSpeed() override;
        void PickupItem(Glacier::ZItem* pItem) override;
        int32_t GetAmmoFor(Glacier::ZItemWeapon* pWeapon) override;
        Glacier::SREF PlaySpeech(uint32_t lDefinitionIndex, int lSoundEvent, bool bUseFilter) override;
        Glacier::SREF PlayFootStep(Glacier::ZLNKWHANDS::EFootSide side) override;
        float GetCombatStrength() override;
        void SetActorState(Glacier::ZActor::ACTORSTATE state) override;
        void ShootIntoGround(float* pPosition, bool bOne, bool bTwo) override;
        void OnPathRequest(uint32_t pathId) override;
        void OnPathFinished(uint32_t pathId) override;
        void OnPathCanceled(Glacier::ZActor::PATH_CANCEL_REASONS reason) override;
        void OnPathCanceledLockedDoor(uint32_t doorRef) override;
        void OnPathNotify() override;
        void OnSound(Glacier::REFTAB* pRooms) override;
        void Die() override;
        void DieByForce(const float* pPos, const float* pDir, float force, uint32_t flags) override;
        void LookAt(uint32_t ref) override;
        bool WantToLookAt(Glacier::ZGEOM* pGeom, uint8_t priority) override;
        bool VerifyPlayerVisible() override;
        void DeterminePathLookAt(Glacier::LocomotionInfo* pInfo, float* pMat, float* pPos, float* pLookMat, float* pLookPos) override;
        bool CanLookAt(Glacier::ZGEOM* pGeom) const override;
        bool IsOnStairs() const override;
        void UpdatePosition() override;
        Glacier::Animation::Header* GetCurrentUBAnim(Glacier::ZItem* pRight, Glacier::ZItem* pLeft, bool& bMirror) override; // PC 0x632C80
        void ShootIntoGroundCallback(Glacier::SExtendedImpactInfo* pImpact) override;

        // ZHM3Actor-owned slots 407..448.
        virtual Glacier::Animation::ActiveAnimation* ActivateAnimSegmentWithCameraBone(Glacier::Animation::Header*, int, float, float, float);
        virtual Glacier::SREF PlaySpeechResource(uint32_t, int);
        virtual Glacier::SREF PlaySpeechResourceWithFilter(uint32_t, int, float, float, float);
        virtual void SetWeapon(Glacier::ZREF);
        virtual Glacier::ZREF GetWeapon() const;
        virtual void SetWeaponTemplate(Glacier::ZREF);
        virtual Glacier::ZREF GetWeaponTemplate() const;
        virtual void FireWeapon(Glacier::ZREF weapon, bool useAimTarget, float accuracy, bool wantSoundEvent);
        virtual void Bite(int, float*, float*, float, float);
        virtual void Punch(bool);
        virtual void StunGunAttack();
        virtual void ThrowKnifeAtRef(Glacier::ZREF, Glacier::ZREF);
        virtual void ActivateRagdollOrAnim();
        virtual void ActivateRagdollNextFrame();
        virtual void InitializeHitpoints(float);
        virtual void SetHitpoints(float);
        virtual float GetHitpoints() const;
        virtual float TakeDamage(float);
        virtual float GetHealth() const;
        virtual float GetWeaponStrength();
        virtual bool IsDragEnabled() const;
        virtual Glacier::ZItemTemplate* GetItemTemplate(Glacier::ZREF);
        virtual Glacier::ZItem* CreateItemFromItemTemplate(Glacier::ZREF);
        virtual bool ActivateItem(Glacier::ZREF, int);
        virtual bool ConcealItem(Glacier::ZREF, bool);
        virtual void EnablePickupClothes();
        virtual void DisablePickupClothes();
        virtual bool IsWearingClothes() const;
        virtual void OnHitmanChangedClothes();
        virtual Glacier::ZREF GetHitmanAs() const;
        virtual Glacier::ZREF GetActorProperties() const;
        virtual void SetScriptUBAnim(Glacier::Animation::Header*, bool);
        virtual uint32_t GetDeadBodyFlags(ZHM3Actor*);
        virtual void StartDrag(Glacier::ZREF);
        virtual void EndDrag();
        virtual bool GetAutoAimTarget() const;
        virtual void SetAutoAimTarget(bool);
        virtual void StoreUBHoldAnims();
        virtual void MapUBHoldAnimsToIdx();
        virtual Glacier::Animation::Header* GetItemAssignedUBAnim(Glacier::ZItem*);
        virtual void LoadSaveActor(Glacier::ZPackedInput*);
        virtual void ActivateRigidBody(Glacier::SRigidBodyVelocity const*);

        // Identified non-virtual hm3actor cluster methods.
        STATIC_CLASS_VAR(ZHM3Actor, float, m_TimeOfLastAnyActorSpeech);
        STATIC_CLASS_VAR(ZHM3Actor, bool, bInitializedStaticAnimsZHM3Actor);
        STATIC_CLASS_VAR_ARRAY(ZHM3Actor, int32_t, m_MoodPoseIds, 23);
        STATIC_CLASS_VAR(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pFirstPersonHoldTaurus);
        STATIC_CLASS_VAR(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pFirstPersonRecoilTaurus);
        STATIC_CLASS_VAR(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pPunchTwoHanded);
        STATIC_CLASS_VAR(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pPunchOneHanded);
        STATIC_CLASS_VAR(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pPunchUnarmed);
        STATIC_CLASS_VAR(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pStunGunAttack);
        STATIC_CLASS_VAR(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pDieOnSpot);
        STATIC_CLASS_VAR(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pSyringeStandingFallback);
        STATIC_CLASS_VAR(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pSyringeSitting);
        STATIC_CLASS_VAR(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pSyringeLying);
        STATIC_CLASS_VAR(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pBodyPlacement);
        STATIC_CLASS_VAR(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pBodyPlacementAlt);
        STATIC_CLASS_VAR(ZHM3Actor, Glacier::ZAnimVariationHandle, m_pSleepSitDown);
        STATIC_CLASS_VAR(ZHM3Actor, bool, m_bAnyActorSawHitman);

        static void StaticReset();
        void Initialize(const char* psName, Glacier::ZBaseGeom* pBaseGeom);
        void GetOverrideHitpoints(uint32_t& hitpoints);
        void SetOverrideHitpoints(const uint32_t& hitpoints);
        void UpdateNeeds();
        void SetVisionRangeAndFOV(float range, float fov);
        void EnableDrag(bool bForce);
        void DisableDrag(bool bForce);
        bool IsBeingPushed() const;
        void AttachToElevator(Glacier::ZREF rElevator);
        void DetachFromElevator();
        uint32_t GetNormalIcon();
        uint32_t GetDeadIcon();
        void InitMapIcon(bool bForceShow);
        bool ShouldActorBleed() const;
        void SetBodyBag();
        void SetOverrideVision(float relaxedRange, float relaxedFov, float alertRange, float alertFov);
        bool IsInOrUsingElevator() const;
        void AddMouthEmitter(Glacier::ZREF rEmitter);
        void RemoveMouthEmitter(Glacier::ZREF rEmitter);
        void RemoveAllMouthEmitters();
        void UpdateMouthEmitters();
        void PreparePath(); // PC 0x636290: unregister/reset door use, not ZActor::PreparePath
        void SetUseElevatorInfo(const sUseElevatorInfo& info); // PC 0x645FF0
        void UnreserveElevatorCell(Glacier::ZREF elevator); // PC 0x6476C0
        void UpdateEnteringElevator(float deltaTime); // PC 0x648430
        void UpdateWaitingForElevator(float deltaTime); // PC 0x6485D0
        void UpdateExitingElevator(float deltaTime); // PC 0x648650
        void CalculateDoorDirection(); // PC 0x647410
        bool IsOpeningDoorBackwards() const; // PC 0x647510
        bool IsCurrentDoorOpen(); // PC 0x6475F0
        void UpdateCurrentDoorInfo(); // PC 0x647DB0
        bool ShouldWaitForDoorUser(); // PC 0x647E50
        bool FindPathDoor(Glacier::ZGEOM*& door); // PC 0x647FE0
        bool HasDoorBlockingAnimation(); // PC 0x5168C0, inherited animation-model query
        int StartDoorUpperBodyAnimation(Glacier::Animation::Header* animation, bool mirrored); // PC 0x504C40
        void SetActorSpecies(int actorSpecies); // PC 0x6A4760 (inlined setter)

        bool GetFlankingPos(Glacier::ZREF target, int direction, Glacier::ZVector3& position); // PC 0x639600
        void GetPosOnPath(Glacier::ZREF actor, float distance, Glacier::ZVector3& position); // PC 0x6372A0
        void ActivateBloodSpurt(const Glacier::Vector3& invDir, const Glacier::Vector3& collisionPos, EBloodSpurtType type);

        // PC non-virtual hm3actor cluster.
        void SetNeedValue(int need, float value);                         // 0x632470
        float GetNeedValue(int need) const;                              // 0x6324D0
        int GetHighestNeed(float minimum) const;                         // 0x632520
        void SetNeedDuration(int need, float duration);                  // 0x632590
        void ForceObjectVisibleUpdate(Glacier::ZREF ref, uint32_t flags, uint32_t extra); // 0x6326B0
        void UpdateHitmanDistanceState(float distance);                  // 0x6326F0
        void CheckHitmanVicinity(float distance);                        // 0x632760
        void CheckRunningHitman(float distance);                         // 0x6327D0
        bool CheckArmedHitman(float distance);                           // 0x632830
        void CheckLockpickingHitman(float distance);                     // 0x632AB0
        void ResetHitmanVisibilityState();                               // 0x632C20
        void ClearCreatedWeapon();                                       // 0x632D80
        bool CanPlayAnimSegmentPF(Glacier::Animation::Header* anim, float startFrame, float endFrame, bool mirrored); // 0x632E80
        void StoreWeaponAnimHandle(ZHM3ItemTemplateWeapon* weaponTemplate); // 0x633070
        bool IsRHandWeaponOneHanded() const;                             // 0x633350
        bool WantBloodStain(bool enabled);                               // 0x6336A0
        void OnChangeNormalCloth();                                      // 0x633830
        static void ResolveStaticResourceRefs();                         // 0x633880
        int GetUBHoldAnimIndex(const char* name);                         // 0x6341F0
        bool CCWeaponTriggersBloodSpray(Glacier::ZItem* item) const;      // 0x634290
        void ProcessProjectileAgainstHeldItems(Glacier::ZVector3& position, Glacier::ZVector3& direction, int arg3, int arg4); // 0x6343A0
        float CalcDamage(Glacier::ZIKLNKOBJ::SIKBoneCollision* collision, int damageType, float defaultDamage); // 0x6346F0
        static int CalcBoneNumber(uint8_t bodyPart);                     // 0x634760
        const char* GetHM3AnimNameFromCollision(Glacier::ZIKLNKOBJ::SIKBoneCollision* collision, bool bigForce, int& flags); // 0x6347E0
        void OnPushed(float* direction, bool forceRigidBody, bool special); // 0x634C40
        bool HasSittingSyringeAnim() const;                              // 0x634DA0
        Glacier::Animation::Header* GetSyringeAnim();                    // 0x634DC0
        bool UpdateWeaponMaintenance(bool force);                        // 0x634E10
        bool FindFurnitureUse(Glacier::ZVector3& position, Glacier::ZVector3& direction, bool& barSeat, int useType, Glacier::ZREF furniture); // 0x634EC0
        int StartFurnitureAnim(Glacier::Animation::Header* anim, bool mirrored); // 0x635370
        void FinishFurnitureAnim(Glacier::Animation::Header* anim, bool mirrored); // 0x635470
        bool FindBedUse(Glacier::ZVector3& position, Glacier::ZVector3& direction, bool mirrored); // 0x6354F0
        int StartSleepAnim(bool mirrored);                               // 0x635B50
        Glacier::ZREF FindNearestLightSwitch() const;                    // 0x635D70
        bool IsActorInShotPath(Glacier::ZVector3& direction, float range) const; // 0x635EA0
        void StartElevatorAction(uint32_t targetRef);                    // 0x6364F0
        void OnRoomChange(Glacier::ZROOM* room);                         // 0x6365C0
        void SetMood(uint8_t mood, float scale);                         // 0x636870
        int PlayCameraBoneAnim(Glacier::Animation::Header* anim, int control, float startFrame, float endFrame, float speed); // 0x637080
        void SetTensionLevel(int level);                                 // 0x6371B0
        void StartRemoveCIAAction(Glacier::ZLNKOBJ* target, int arg2, int arg3, int arg4, int arg5, int arg6, int arg7); // 0x6374B0
        void StartRepairUtilityBoxAction(Glacier::ZREF target);          // 0x637590
        void StartActionMoveChair(Glacier::Animation::Header* anim, bool pulledOut); // 0x637600
        void MoveHipOutOfGeometry();                                     // 0x6378B0
        void DragBody(ZHM3Actor* actor);                                 // 0x637E70
        void RandomizedLookAt(Glacier::ZREF target);                     // 0x637F40
        void HandleClothDragActions();                                   // 0x638340
        void UpdateDragCarry();                                          // 0x638B60
        void OnObjectVisible(Glacier::ZMSGID msg, void* data);           // 0x638E50
        void OnObjectInvisible(Glacier::ZMSGID msg, void* data);         // 0x639160
        Glacier::ZREF CreateWeapon();                                    // 0x639260
        void OnChangeNude();                                             // 0x639B90
        void CreateAndHideWeapon();                                      // 0x639D00
        static bool CreateBloodSplatter(Glacier::ZGEOM* splatters, const Glacier::ZVector3& position, const Glacier::ZVector3& direction, int bone, Glacier::ZIKLNKOBJ* hitObject, uint32_t prim, bool alternate); // 0x639D50
        static Glacier::ZGEOM* GetBloodSpurtAllocator(EBloodSpurtType type); // 0x639EA0
        bool HandleSpecialPush(Glacier::ZItem* item);
        bool TriggerWeaponPush(ZHM3ItemTemplateWeapon* weaponTemplate); // PC 0x639FE0
        void BeginBodyPlacement(const Glacier::ZMat3x3& matrix, const Glacier::ZVector3& position, bool removeSeeable); // 0x63A120
        void PlayBodyPlacementAnim(ZHitman3* hitman, int placementType, const Glacier::ZMat3x3& matrix, const Glacier::ZVector3& position); // 0x63A1F0
        bool IsStoredBody(Glacier::ZREF actorRef) const;                 // 0x63A330
        void StoreBody(Glacier::ZREF actorRef);                          // 0x63A3F0
        bool ConcealWeaponInHand();                                      // 0x63A640
        bool CheckFireLine(Glacier::ZREF target, float range, Glacier::ZREF& hitRef, Glacier::ZVector3& hitPos); // 0x63A730
        bool GetDoorAvoidancePosition(float distance, Glacier::ZVector3& position); // 0x63AC50
        bool IsHitmanHidingBehindNextDoor(Glacier::ZREF& door, Glacier::ZVector3& position);
        void UpdateDoorUse();                                            // 0x63AE00
        static bool MoveActorAroundWall(const Glacier::ZVector3& target, Glacier::ZGEOM* actor); // 0x63AFA0
        void UpdateElevatorState(bool force);                            // 0x63B120
        bool GetBodyCheckPosDir(Glacier::ZVector3& position, Glacier::ZVector3& direction); // PC 0x63B830
        float CalculateStopDistanceToAvoidObstacle(); // PC 0x638010
        bool CanMoveChair(Glacier::Animation::Header* anim, bool pulledOut); // 0x63BC00
        bool CreateBloodPoolAndCheckRetry();                             // 0x63C3A0
        void UpdateCollisionSoundAndEffects();                           // 0x63C4B0
        void DropItemsInHand();                                          // 0x63C8B0
        void ActivateBloodSplatter(const Glacier::ZVector3& position, const Glacier::ZVector3& direction, int bone); // 0x63CE20
        void ActivateBloodSpurt(uint32_t bone, const Glacier::Vector3& direction, EBloodSpurtType type); // 0x63D070
        void ManageDamage(ZHM3Damage* damage);                           // 0x63D3A0
        void OnProjectileDamage(Glacier::SHitInfo* hitInfo);             // 0x63D5B0
        void AllocBreathEmitter();                                       // 0x63DA50
        void FreeBreathEmitter();                                        // 0x63DAB0
        void HandleDamageMessage(ZHM3Damage* damage);                    // 0x63ED80

        // types
        struct UseDoorInfo
        {
            Glacier::ZGEOM* m_CurrentDoorGeom;
            int m_LastDoorPing;
            int m_LastDirectPathQuery;
            float m_HasPausedSecs;
            Glacier::ZVector3 m_DoorNormal;

            union
            {
                uint8_t m_LoadSaveMask;
                struct
                {
                    uint8_t m_bOpenDoorAnimStarted : 1;
                    uint8_t m_bDoorIsDouble : 1;
                    uint8_t : 6;
                };
            };
        };
        RE_VERIFY_SIZE(UseDoorInfo, 0x20);

        union HitmanInfo
        {
            uint16_t m_LoadSaveMask;
            struct {
                uint16_t m_bCheckIfHitmanIsArmed : 1;
                uint16_t m_bHitManVisiblyArmed : 1;
                uint16_t m_bPreFrameUpdateDie : 1;
                uint16_t m_bHitmanRunningTooLong : 1;
                uint16_t m_bHitmanStealthyTooLong : 1;
                uint16_t m_bHitmanIsNear : 1;
                uint16_t m_bHitmanIntrudedFriskBox : 1;
                uint16_t m_bDressPropertyBloodyDress : 1;
                uint16_t m_bCheckLockpickingHitman : 1;
                uint16_t m_bHitmanVisiblyLockpicking : 1;
                uint16_t m_IsHumanShield : 1;
                uint16_t m_bBulletWentThroughMe : 1;
            };
        };
        RE_VERIFY_SIZE(HitmanInfo, sizeof(uint16_t));

        struct ExtraFlags
        {
            union
            {
                uint32_t loadSaveMask2;
                struct
                {
                    uint32_t m_iTimeToNextElevatorUpdate : 8;
                    uint32_t m_bDieWithoutRagdollOrAnim : 1;
                    uint32_t m_bDieWithoutRagdollOneshot : 1;
                    uint32_t m_bForceDisableDragAction : 1;
                    uint32_t m_bUpdateElevatorState : 1;
                    uint32_t m_bDoNotAddActorToVisionSystem : 1;
                    uint32_t m_bDoNotMoveHipOutOfGeometry : 1;
                    uint32_t m_bDisableRagdollForShots : 1;
                    uint32_t m_bDragActionShown : 1;
                    uint32_t m_bClothActionShown : 1;
                    uint32_t m_bInContainer : 1;
                    uint32_t m_bRigidBodyInUse : 1;
                    uint32_t m_iLookAtTime : 3;
                    uint32_t m_bIsHoldingShootableItemL : 1;
                    uint32_t m_bIsHoldingShootableItemR : 1;
                    uint32_t m_bWantBloodOnHit : 1;
                };
            };
        };
        RE_VERIFY_SIZE(ExtraFlags, sizeof(uint32_t));

        struct Flags
        {
            union {
                unsigned int m_LoadSaveMask;
                struct {
                    unsigned int m_bScriptUbAnimActive : 1;
                    unsigned int m_bBloodStainDropped : 1;
                    unsigned int m_bWearingClothes : 1;
                    unsigned int m_bTakeClothesActionActive : 1;
                    unsigned int m_bDrageActionActive : 1;
                    unsigned int m_bIsAutoaimTarget : 1;
                    unsigned int m_bLockUbAnim : 1;
                    unsigned int m_bMayDisable : 1;
                    unsigned int m_bBodyReported : 1;
                    unsigned int m_bUnconscious : 1;
                    unsigned int m_bWeaponCreated : 1;
                    unsigned int m_iRagdollAtNextFrame : 2;
                    unsigned int m_bUseUBRagdoll : 1;
                    unsigned int m_bRelayShootIntoGroundCB : 1;
                    unsigned int m_bUseRigidBodyOnPush : 1;
                    unsigned int m_bNearDeath : 1;
                    unsigned int m_bMayBeBodyBagged : 1;
                    unsigned int m_bIsBodyBag : 1;
                    unsigned int m_bIgnoreHelpRequest : 1;
                    unsigned int m_bHitmanVisible : 1;
                    unsigned int m_bIgnoreDisguise : 1;
                    unsigned int m_bIsInInterruptableState : 1;
                    unsigned int m_bLeaveBloodTrail : 1;
                    unsigned int m_bIsBeingKilled : 1;
                    unsigned int m_bAttachToElevator : 1;
                    unsigned int m_bDetachFromElevator : 1;
                    unsigned int m_bAccidentKilled : 1;
                    unsigned int m_bIsSearching : 1;
                    unsigned int m_bMovingRagdoll : 1;
                    unsigned int m_bCanOpenDoors : 1;
                    unsigned int m_bLastDamageWeaponOwnerIsHitman: 1;
                };
            };
        };
        RE_VERIFY_SIZE(Flags, sizeof(uint32_t));

        // data (total size is 0xB60, base size is 0x900)
        eCharacterType m_eCharacterType; //+0x900
        Glacier::ZREF m_rHitmanAs; //+0x904
        Glacier::ZREF m_rWeapon; //+0x908
        Glacier::ZREF m_rWeaponTemplate; //+0x90C
        bool m_bIsInOutsideLocation; //+0x910
        bool m_bIsInWater;
        RE_ADD_PADDING(2);
        ZHM3ItemWeapon* m_pLastDamageFromWeapon; //+0x914
        Glacier::ZREF m_rDragTarget; //+0x918
        Glacier::ZIKLNKOBJ* m_pDragPerson; //+0x91C
        int8_t m_iDragBone; //+0x920
        int8_t m_iDragParticle;
        RE_ADD_PADDING(2);
        float m_fStartingHitpoints; //+0x924
        float m_fHitpoints; //+0x928
        float m_fTension; //+0x92C
        bool m_bDecayTension; //+0x930
        RE_ADD_PADDING(3);
        float m_fRelaxedVisionRange; //+0x934
        float m_fRelaxedFOV; //+0x938
        float m_fAlertVisionRange; //+0x93C
        float m_fAlertFOV; //+0x940
        ZHM3HmAs* m_pSuspectedSuit; //+0x944
        uint32_t m_lOriginalVariantId; //+0x948
        uint32_t m_lOriginalPrim; //+0x94C
        float m_fHunger; //+0x950
        float m_fHungerTime; //+0x954
        float m_fThirst; //+0x958
        float m_fThirstTime; //+0x95C
        float m_fToilet; //+0x960
        float m_fToiletTime; //+0x964
        float m_fInterest; //+0x968
        float m_fInterestTime; //+0x96C
        ZDecaying m_PushAnnoyance; //+0x970 < APPROVED
        Glacier::ZVector3 m_vLastHitPos; //+0x980 [APPROVED]
        Glacier::ZVector3 m_vLastHitDir; //+0x98C [APPROVED]
        float m_fLastHitForce; //+0x998 [APPROVED]
        Glacier::TIMETYPE m_tBeganSeeingHitman; //+0x99C
        Glacier::TIMETYPE m_tBeganSeeingHitmanRunning; //+0x9A0
        Glacier::TIMETYPE m_tFriskBoxIntrusionStartTime; //+0x9A4
        Glacier::TIMETYPE m_tBeganSeeingHitmanStealthy; //+0x9A8
        UseDoorInfo m_UseDoorInfo; //+0x9AC + internal padding up 4 bytes (+3 actually)
        uint32_t m_DoorDirectionFlags; // +0x9CC, bit 0: door side
        uint32_t m_DoorMovementFlags; // +0x9D0, bit 0: moving through door
        uint32_t m_DoorOpenStateFlags; // +0x9D4, bits 0..1: cached open state

        // PC script death (0x6A5010) and frame update (0x63E1C0) share this word.
        union
        {
            uint16_t m_LoadSaveMask; // +0x9D8
            HitmanInfo m_HitmanInfo;
        };
        RE_ADD_PADDING(2);
        Glacier::ZREF m_rActorProperties; // +0x9DC
        float m_HumanShieldWeight; // +0x9E0 Approved by in-game code
        Glacier::Animation::Header* m_pScriptUbAnim; // +0x9E4 [APPROVED]
        Glacier::Animation::Header* m_pSpecialPushAnim; // +0x9E8 [APPROVED]
        Glacier::ZAnimVariationHandle m_pPutBodyOnTable;
        RE_ADD_PADDING(2);
        Glacier::Animation::Header* m_pUB_Hold_Toolbox;    // +0x9F0
        Glacier::Animation::Header* m_pUB_Hold_Suitcase;   // +0x9F4
        Glacier::Animation::Header* m_pUB_CarryBox;        // +0x9F8
        Glacier::Animation::Header* m_pUB_HoldCoffeeCup;   // +0x9FC
        Glacier::Animation::Header* m_pUB_Hold_Tray;       // +0xA00
        Glacier::Animation::Header* m_pUB_Hold_Camera;     // +0xA04
        Glacier::Animation::Header* m_pUB_Hold_Glass;      // +0xA08
        Glacier::Animation::Header* m_pUB_Hold_Bottle;     // +0xA0C
        Glacier::Animation::Header* m_pUB_Hold_Crate;      // +0xA10
        Glacier::Animation::Header* m_pUB_Carry_Bucket;    // +0xA14
        Glacier::Animation::Header* m_pUB_Carry_Bible;     // +0xA18
        Glacier::Animation::Header* m_pUB_Hold_Camera_Spec;// +0xA1C
        Glacier::Animation::Header* m_pUB_Hold_Cane;       // +0xA20
        Glacier::Animation::Header* m_pUB_Hold_Mobile;     // +0xA24
        Glacier::Animation::Header* m_pUB_Hold_Miv;        // +0xA28
        Glacier::Animation::Header* m_pUB_Hold_Champagne;  // +0xA2C
        Glacier::Animation::Header* m_unknownAnimA30; // 0xA30
        EActorBodyPosition m_eBodyPosition; //+0xA34
        ESittingDetails m_eSittingDetails; //+0xA38
        Flags m_Flags; // +0xA3C
        float m_fBaseForce;
        Glacier::Animation::ActiveAnimation* m_pDeathAnim;
        union
        {
            EActorSpecies m_eActorSpecies; //+0xA48
            uint32_t m_ActorSpeciesValue; // PC writes the full DWORD, including the former padding.
        };
        SBodyInfo m_BodyArray[10];
        int8_t m_iMaxBody;
        int8_t m_iStoreBody;
        RE_ADD_PADDING(2);
        Glacier::ZROOM* m_pCurrentRoom; // +0xAC8
        float m_BlinkCycle; //+0xACC
        int8_t m_Mood; //+0xAD0
        RE_ADD_PADDING(3);
        float m_MoodScale; //+0xAD4
        int8_t m_iScriptPriorityUpdate; //+0xAD8
        RE_ADD_PADDING(3);
        Glacier::ZGEOM* m_pChair; //+0xADC
        Glacier::ZQuat m_qUseFurniture;
        Glacier::ZVector3 m_vUseFurniture;
        bool m_bOnScreenLastFrame; //+0xAFC
        RE_ADD_PADDING(3);
        float m_fLeaveScreenTime; //+0xB00
        Glacier::ZParticleEmitter* m_pBreathEmitter; //+0xB04
        Glacier::REFTAB* m_pMouthEmitters; //+0xB08
        float m_fTimeSinceLastOneliner; //+0xB0C
        bool m_bBlinkingDisabled;
        bool m_bUBHoldAnimsEnabled;
        RE_ADD_PADDING(2);
        eInterestLevel m_eLastPushedLevel; //+0xB14
        sUseElevatorInfo m_sActorElevatorInfo; //+0xB18
        Glacier::ZREF m_rContainingElevator; //+0xB40
        Glacier::ZREF m_rOldParent; //+0xB44
        ExtraFlags m_ExtraFlags; // +0xB48
        int m_iNumVariants; // +0xB4C
        bool m_bHidePrimFromCamera; // +0xB50
        RE_ADD_PADDING(3);
        float m_fLastClothActionStatusChange; //+0xB54
        float m_fLastDragActionStatusChange; //+0xB58
        int m_fieldB5C; //+0xB5C
    };
    RE_VERIFY_SIZE(ZHM3Actor, 0xB60);  // Verified
    RE_VERIFY_OFFSET(ZHM3Actor, m_UseDoorInfo, 0x9AC);
    RE_VERIFY_OFFSET(ZHM3Actor, m_DoorDirectionFlags, 0x9CC);
    RE_VERIFY_OFFSET(ZHM3Actor, m_DoorMovementFlags, 0x9D0);
    RE_VERIFY_OFFSET(ZHM3Actor, m_DoorOpenStateFlags, 0x9D4);
    RE_VERIFY_OFFSET(ZHM3Actor, m_sActorElevatorInfo, 0xB18);
    RE_VERIFY_OFFSET(ZHM3Actor, m_rHitmanAs, 0x904); // Approved by ZHM3Actor__getAvailableSuitObjectID
    RE_VERIFY_OFFSET(ZHM3Actor, m_rDragTarget, 0x918); // PC 0x632C83
    RE_VERIFY_OFFSET(ZHM3Actor, m_bUBHoldAnimsEnabled, 0xB11); // PC 0x632C93
    RE_VERIFY_OFFSET(ZHM3Actor, m_rWeapon, 0x908); // Approved by ZHM3Actor::DieByForce
    RE_VERIFY_OFFSET(ZHM3Actor, m_rWeaponTemplate, 0x90C); // Approved by ZHM3Actor::CreateAndHideWeapon
    RE_VERIFY_OFFSET(ZHM3Actor, m_bIsInOutsideLocation, 0x910); // Approved by code
    RE_VERIFY_OFFSET(ZHM3Actor, m_pLastDamageFromWeapon, 0x914); // Approved by ZHM3Actor::ShouldActorBleed
    RE_VERIFY_OFFSET(ZHM3Actor, m_pDragPerson, 0x91C); // Approved by Zhm3Actor__Ishitmandraggingactor
    RE_VERIFY_OFFSET(ZHM3Actor, m_fStartingHitpoints, 0x924); // Used by ZHM3Actor
    RE_VERIFY_OFFSET(ZHM3Actor, m_fHitpoints, 0x928); // Approved by ZHM3Actor::OverrideHitpoints
    RE_VERIFY_OFFSET(ZHM3Actor, m_lOriginalVariantId, 0x948); // Approved by  ZHM3Actor::OnChangeNude (store org prim variation)
    RE_VERIFY_OFFSET(ZHM3Actor, m_fHunger, 0x950); // Verified by ZHM3Actor::UpdateNeeds
    RE_VERIFY_OFFSET(ZHM3Actor, m_fHungerTime, 0x954); // Verified by ZHM3Actor::UpdateNeeds
    RE_VERIFY_OFFSET(ZHM3Actor, m_fThirst, 0x958); // Verified by ZHM3Actor::UpdateNeeds
    RE_VERIFY_OFFSET(ZHM3Actor, m_fThirstTime, 0x95C); // Verified by ZHM3Actor::UpdateNeeds
    RE_VERIFY_OFFSET(ZHM3Actor, m_fToilet, 0x960); // Verified by ZHM3Actor::UpdateNeeds
    RE_VERIFY_OFFSET(ZHM3Actor, m_fToiletTime, 0x964); // Verified by ZHM3Actor::UpdateNeeds
    RE_VERIFY_OFFSET(ZHM3Actor, m_fInterest, 0x968); // Verified by ZHM3Actor::UpdateNeeds
    RE_VERIFY_OFFSET(ZHM3Actor, m_fInterestTime, 0x96C); // Verified by ZHM3Actor::UpdateNeeds
    RE_VERIFY_OFFSET(ZHM3Actor, m_PushAnnoyance, 0x970); // Verified by ZHM3Actor::LoadSave
    RE_VERIFY_OFFSET(ZHM3Actor, m_vLastHitPos, 0x980); // Verified by ZHM3Actor::OnProjectileDamage
    RE_VERIFY_OFFSET(ZHM3Actor, m_vLastHitDir, 0x98C); // Verified by ZHM3Actor::OnProjectileDamage
    RE_VERIFY_OFFSET(ZHM3Actor, m_fLastHitForce, 0x998); // Verified by ZHM3Actor::Initialize
    RE_VERIFY_OFFSET(ZHM3Actor, m_UseDoorInfo, 0x9AC); // Verified by ZHM3Actor::LoadSave
    RE_VERIFY_OFFSET(ZHM3Actor, m_DoorDirectionFlags, 0x9CC); // PC door helpers
    RE_VERIFY_OFFSET(ZHM3Actor, m_HitmanInfo, 0x9D8); // PC script death / frame update
    RE_VERIFY_OFFSET(ZHM3Actor, m_rActorProperties, 0x9DC); // Verified by ZHM3Actor::ClassFrameUpdate
    RE_VERIFY_OFFSET(ZHM3Actor, m_HumanShieldWeight, 0x9E0); // Verified by ZHM3Actor::sub_63BCC0 code logic
    RE_VERIFY_OFFSET(ZHM3Actor, m_pScriptUbAnim, 0x9E4); // Verified by ZHM3Actor::SetScriptUBAnim
    RE_VERIFY_OFFSET(ZHM3Actor, m_pSpecialPushAnim, 0x9E8); // Verified by ZHM3Actor::OnPushed
    RE_VERIFY_OFFSET(ZHM3Actor, m_pUB_Hold_Toolbox, 0x9F0); // Verified by ZHM3Actor::StoreUBHoldAnims
    RE_VERIFY_OFFSET(ZHM3Actor, m_pUB_Hold_Suitcase, 0x9F4); // Verified by ZHM3Actor::StoreUBHoldAnims
    RE_VERIFY_OFFSET(ZHM3Actor, m_pUB_CarryBox, 0x9F8); // Verified by ZHM3Actor::StoreUBHoldAnims
    RE_VERIFY_OFFSET(ZHM3Actor, m_pUB_HoldCoffeeCup, 0x9FC); // Verified by ZHM3Actor::StoreUBHoldAnims
    RE_VERIFY_OFFSET(ZHM3Actor, m_pUB_Hold_Tray, 0xA00); // Verified by ZHM3Actor::StoreUBHoldAnims
    RE_VERIFY_OFFSET(ZHM3Actor, m_pUB_Hold_Camera, 0xA04); // Verified by ZHM3Actor::StoreUBHoldAnims
    RE_VERIFY_OFFSET(ZHM3Actor, m_pUB_Hold_Glass, 0xA08); // Verified by ZHM3Actor::StoreUBHoldAnims
    RE_VERIFY_OFFSET(ZHM3Actor, m_pUB_Hold_Bottle, 0xA0C); // Verified by ZHM3Actor::StoreUBHoldAnims
    RE_VERIFY_OFFSET(ZHM3Actor, m_pUB_Hold_Crate, 0xA10); // Verified by ZHM3Actor::StoreUBHoldAnims
    RE_VERIFY_OFFSET(ZHM3Actor, m_pUB_Carry_Bucket, 0xA14); // Verified by ZHM3Actor::StoreUBHoldAnims
    RE_VERIFY_OFFSET(ZHM3Actor, m_pUB_Carry_Bible, 0xA18); // Verified by ZHM3Actor::StoreUBHoldAnims
    RE_VERIFY_OFFSET(ZHM3Actor, m_pUB_Hold_Camera_Spec, 0xA1C); // Verified by ZHM3Actor::StoreUBHoldAnims
    RE_VERIFY_OFFSET(ZHM3Actor, m_pUB_Hold_Cane, 0xA20); // Verified by ZHM3Actor::StoreUBHoldAnims
    RE_VERIFY_OFFSET(ZHM3Actor, m_pUB_Hold_Mobile, 0xA24); // Verified by ZHM3Actor::StoreUBHoldAnims
    RE_VERIFY_OFFSET(ZHM3Actor, m_pUB_Hold_Miv, 0xA28); // Verified by ZHM3Actor::StoreUBHoldAnims
    RE_VERIFY_OFFSET(ZHM3Actor, m_pUB_Hold_Champagne, 0xA2C); // Verified by ZHM3Actor::StoreUBHoldAnims
    RE_VERIFY_OFFSET(ZHM3Actor, m_eBodyPosition, 0xA34); // Verified by ZHM3Actor::LoadSave
    RE_VERIFY_OFFSET(ZHM3Actor, m_eSittingDetails, 0xA38); // Verified by ZHM3Actor::LoadSave
    RE_VERIFY_OFFSET(ZHM3Actor, m_Flags, 0xA3C); // Verified by ZHM3Actor::LoadSave
    RE_VERIFY_OFFSET(ZHM3Actor, m_eActorSpecies, 0xA48); // Verified by ZHM3Actor::LoadSave
    RE_VERIFY_OFFSET(ZHM3Actor, m_ActorSpeciesValue, 0xA48);
    RE_VERIFY_OFFSET(ZHM3Actor, m_BodyArray, 0xA4C);
    RE_VERIFY_OFFSET(ZHM3Actor, m_pCurrentRoom, 0xAC8); // Verified by previous R&D & ZHM3Actor::breakMovement
    RE_VERIFY_OFFSET(ZHM3Actor, m_eLastPushedLevel, 0xB14); // Verified by ZHM3Actor::LoadSave
    RE_VERIFY_OFFSET(ZHM3Actor, m_sActorElevatorInfo, 0xB18); // Verified by ZHM3Actor::LoadSave
    RE_VERIFY_OFFSET(ZHM3Actor, m_ExtraFlags, 0xB48); // Verified by ZHM3Actor::LoadSave, ZHM3Actor::EnableDrag, ZHM3Actor::ActivateRagdoll
    RE_VERIFY_OFFSET(ZHM3Actor, m_LoadSaveMask, 0x9D8); // Verified by ZHM3Actor::LoadSave
    RE_VERIFY_OFFSET(ZHM3Actor, m_pBreathEmitter, 0xB04); // Verified by ZHM3Actor::AllocBreathEmitter
    RE_VERIFY_OFFSET(ZHM3Actor, m_pMouthEmitters, 0xB08); // Verified by ZHM3Actor::AddMouthEmitter
    RE_VERIFY_OFFSET(ZHM3Actor, m_rContainingElevator, 0xB40); // Verified by ZHM3Actor::GetElevatorDeltaY & ZHM3Actor::IsInElevator
    RE_VERIFY_OFFSET(ZHM3Actor, m_iNumVariants, 0xB4C); // Verified by ZHM3Actor::OnChangeNormalCloth, ZHM3Actor::OnChangeNude
    RE_VERIFY_OFFSET(ZHM3Actor, m_bHidePrimFromCamera, 0xB50); // Verified by ZHM3Actor::Initialize (set to false)
    RE_VERIFY_OFFSET(ZHM3Actor, m_fLastClothActionStatusChange, 0xB54); // Verified by ZHM3Actor::HandleClothDragActions
    RE_VERIFY_OFFSET(ZHM3Actor, m_fLastDragActionStatusChange, 0xB58); // Verified by ZHM3Actor::HandleClothDragActions

    /*
    Unknown fields:

        m_fieldB58 - Not found at all

    from ZHM3Actor::Initialize
        v10 = pThis->field_9D0 & 0xFE;
        LOBYTE(pThis->field_9C8) &= 0xFCu;
        v11 = pThis->field_B49;
        LOBYTE(pThis->field_9D0) = v10;
        pThis->field_9D4 = pThis->field_9D4 & 0xFFFFFFFC | 2;
#endif
    */
}
