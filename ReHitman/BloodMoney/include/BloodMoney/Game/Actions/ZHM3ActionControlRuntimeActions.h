#pragma once

#include <BloodMoney/Game/Actions/ZHitmanAction.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZSTL/TIMETYPE.h>

namespace Glacier { class ZMatPosAnim; }

namespace Hitman
{
    class ZHM3Actor;

    class ZHitmanActionPushActor : public ZHitmanAction
    {
    public:
        explicit ZHitmanActionPushActor(ZHitman3* hitman);
        bool Execute() override;
        bool CallBack() override;
        const char* Name() const override;
        ZHM3Actor* m_pActor;
        Glacier::Animation::Header* m_pAnimation;
        bool m_bFlag;
        float m_fBlend;
    };
    RE_VERIFY_SIZE(ZHitmanActionPushActor, 0x20);
    RE_VERIFY_OFFSET(ZHitmanActionPushActor, m_pActor, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionPushActor, m_pAnimation, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionPushActor, m_bFlag, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionPushActor, m_fBlend, 0x1C);

    class ZHitmanActionUseSwitch : public ZHitmanAction
    {
    public:
        ZHitmanActionUseSwitch(uint32_t id, ZHitman3* hitman);
        bool Execute() override;
        bool CallBack() override;
        const char* Name() const override;
        bool CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position);
        Glacier::ZGEOM* m_pTarget;
        float m_fDistance;
        float m_fSideOffset;
        bool m_bMirror;
        bool m_bSendCommand;
        ZHitman3* m_pActionHitman;
        Glacier::Animation::Header* m_pAnimation;
        uint32_t m_State28; // PC ctor clears this word; no semantic meaning inferred.
    };
    RE_VERIFY_SIZE(ZHitmanActionUseSwitch, 0x2C);
    RE_VERIFY_OFFSET(ZHitmanActionUseSwitch, m_pTarget, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionUseSwitch, m_fDistance, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionUseSwitch, m_fSideOffset, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionUseSwitch, m_bMirror, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanActionUseSwitch, m_bSendCommand, 0x1D);
    RE_VERIFY_OFFSET(ZHitmanActionUseSwitch, m_pActionHitman, 0x20);
    RE_VERIFY_OFFSET(ZHitmanActionUseSwitch, m_pAnimation, 0x24);
    RE_VERIFY_OFFSET(ZHitmanActionUseSwitch, m_State28, 0x28);

    class ZHitmanBreakUtilBox : public ZHitmanAction
    {
    public:
        explicit ZHitmanBreakUtilBox(uint32_t id);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        const char* Name() const override;
        void CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position);
        Glacier::Animation::Header* m_pAnimation;
        Glacier::ZGROUP* m_pTarget;
        int32_t m_nCallback;
        Glacier::ZMatPosAnim* m_pMatPosAnim;
        Glacier::ZGROUP* m_pAnimatedGroup;
        bool m_bAntenna;
    };
    RE_VERIFY_SIZE(ZHitmanBreakUtilBox, 0x28);
    RE_VERIFY_OFFSET(ZHitmanBreakUtilBox, m_pAnimation, 0x10);
    RE_VERIFY_OFFSET(ZHitmanBreakUtilBox, m_pTarget, 0x14);
    RE_VERIFY_OFFSET(ZHitmanBreakUtilBox, m_nCallback, 0x18);
    RE_VERIFY_OFFSET(ZHitmanBreakUtilBox, m_pMatPosAnim, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanBreakUtilBox, m_pAnimatedGroup, 0x20);
    RE_VERIFY_OFFSET(ZHitmanBreakUtilBox, m_bAntenna, 0x24);

    class ZHitmanActionHumanShield : public Glacier::ZLnkAction
    {
    public:
        explicit ZHitmanActionHumanShield(ZHitman3* hitman);
        bool Execute() override;
        bool CallBack() override;
        bool Update() override;
        void Terminate() override;
        const char* Name() const override;
        void AlignTarget();
        ZHM3Actor* m_pActor;
        Glacier::Animation::Header* m_pAnimation;
        ZHitman3* m_pHitman;
    };
    RE_VERIFY_SIZE(ZHitmanActionHumanShield, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionHumanShield, m_pActor, 0x8);
    RE_VERIFY_OFFSET(ZHitmanActionHumanShield, m_pAnimation, 0xC);
    RE_VERIFY_OFFSET(ZHitmanActionHumanShield, m_pHitman, 0x10);

    class ZHitmanActionHumanShieldRelease : public Glacier::ZLnkAction
    {
    public:
        explicit ZHitmanActionHumanShieldRelease(ZHitman3* hitman);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        const char* Name() const override;
        Glacier::Animation::Header* m_pAnimation;
        ZHitman3* m_pHitman;
        ZHM3Actor* m_pActor;
        bool m_bReleased;
    };
    RE_VERIFY_SIZE(ZHitmanActionHumanShieldRelease, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionHumanShieldRelease, m_pAnimation, 0x8);
    RE_VERIFY_OFFSET(ZHitmanActionHumanShieldRelease, m_pHitman, 0xC);
    RE_VERIFY_OFFSET(ZHitmanActionHumanShieldRelease, m_pActor, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionHumanShieldRelease, m_bReleased, 0x14);

    class ZHitmanActionCloseCombatStunTarget : public ZHitmanAction
    {
    public:
        explicit ZHitmanActionCloseCombatStunTarget(ZHitman3* hitman);
        bool Execute() override;
        bool Update() override;
        void Terminate() override;
        const char* Name() const override;
        ZHM3Actor* m_pActor;
        Glacier::Animation::Header* m_pAnimation;
        Glacier::Animation::Header* m_pActorAnimation;
        ZHitman3* m_pActionHitman;
        uint32_t m_State20;
        const char* m_psSound;
        bool m_bFirstUpdate;
    };
    RE_VERIFY_SIZE(ZHitmanActionCloseCombatStunTarget, 0x2C);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatStunTarget, m_pActor, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatStunTarget, m_pAnimation, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatStunTarget, m_pActorAnimation, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatStunTarget, m_pActionHitman, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatStunTarget, m_State20, 0x20);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatStunTarget, m_psSound, 0x24);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatStunTarget, m_bFirstUpdate, 0x28);

    class ZHitmanActionCloseCombatDisarmTarget : public ZHitmanAction
    {
    public:
        explicit ZHitmanActionCloseCombatDisarmTarget(ZHitman3* hitman);
        bool Execute() override;
        bool Update() override;
        void Terminate() override;
        const char* Name() const override;
        bool TakeWeapon(); // PC 0x613760
        ZHM3Actor* m_pActor;
        Glacier::Animation::Header* m_pAnimation;
        Glacier::Animation::Header* m_pActorAnimation;
        Glacier::Animation::Header* m_pFastAnimation;
        ZHitman3* m_pActionHitman;
        const char* m_psSound;
        bool m_bFirstUpdate;
        bool m_bTaken;
        float m_fTakePhase;
        bool m_bFast;
        float m_fPhase;
        bool m_bRestoreUBHold;
    };
    RE_VERIFY_SIZE(ZHitmanActionCloseCombatDisarmTarget, 0x3C);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatDisarmTarget, m_pActor, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatDisarmTarget, m_pAnimation, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatDisarmTarget, m_pActorAnimation, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatDisarmTarget, m_pFastAnimation, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatDisarmTarget, m_pActionHitman, 0x20);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatDisarmTarget, m_psSound, 0x24);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatDisarmTarget, m_bFirstUpdate, 0x28);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatDisarmTarget, m_bTaken, 0x29);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatDisarmTarget, m_fTakePhase, 0x2C);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatDisarmTarget, m_bFast, 0x30);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatDisarmTarget, m_fPhase, 0x34);
    RE_VERIFY_OFFSET(ZHitmanActionCloseCombatDisarmTarget, m_bRestoreUBHold, 0x38);

    class ZHitmanPutDownSuitcase : public ZHitmanAction
    {
    public:
        explicit ZHitmanPutDownSuitcase(uint32_t id);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;
        const char* Name() const override;
        Glacier::Animation::Header* m_pAnimation;
        Glacier::ZItem* m_pItem;
        int32_t m_nCallback;
    };
    RE_VERIFY_SIZE(ZHitmanPutDownSuitcase, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanPutDownSuitcase, m_pAnimation, 0x10);
    RE_VERIFY_OFFSET(ZHitmanPutDownSuitcase, m_pItem, 0x14);
    RE_VERIFY_OFFSET(ZHitmanPutDownSuitcase, m_nCallback, 0x18);

    class ZHitmanActionPlaceItemToPos : public ZHitmanAction
    {
    public:
        explicit ZHitmanActionPlaceItemToPos(uint32_t id);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        const char* Name() const override;
        void CalculateDestination(Glacier::ZVector3& target);
        Glacier::ZItem* m_pItem;
        Glacier::ZGEOM* m_pTarget;
        float m_fCallbackFrame;
        Glacier::ZMat3x3 m_mDestination;
        Glacier::ZVector3 m_vDestination;
        bool m_bUseDestination;
        Glacier::Animation::Header* m_pAnimation;
        bool m_bEnablePickup;
        int32_t m_nCommand;
        Glacier::ZGEOM* m_pReceiver;
    };
    RE_VERIFY_SIZE(ZHitmanActionPlaceItemToPos, 0x60);
    RE_VERIFY_OFFSET(ZHitmanActionPlaceItemToPos, m_pItem, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionPlaceItemToPos, m_pTarget, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionPlaceItemToPos, m_fCallbackFrame, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionPlaceItemToPos, m_mDestination, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanActionPlaceItemToPos, m_vDestination, 0x40);
    RE_VERIFY_OFFSET(ZHitmanActionPlaceItemToPos, m_bUseDestination, 0x4C);
    RE_VERIFY_OFFSET(ZHitmanActionPlaceItemToPos, m_pAnimation, 0x50);
    RE_VERIFY_OFFSET(ZHitmanActionPlaceItemToPos, m_bEnablePickup, 0x54);
    RE_VERIFY_OFFSET(ZHitmanActionPlaceItemToPos, m_nCommand, 0x58);
    RE_VERIFY_OFFSET(ZHitmanActionPlaceItemToPos, m_pReceiver, 0x5C);

    class ZHitmanStartStrangleInElev : public ZHitmanAction
    {
    public:
        explicit ZHitmanStartStrangleInElev(uint32_t id);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        const char* Name() const override;
        void CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position);
        Glacier::Animation::Header* m_pAnimation;
        ZHM3Actor* m_pActor;
        Glacier::ZGEOM* m_pElevator;
        Glacier::ZItem* m_pRestoreItem;
    };
    RE_VERIFY_SIZE(ZHitmanStartStrangleInElev, 0x20);
    RE_VERIFY_OFFSET(ZHitmanStartStrangleInElev, m_pAnimation, 0x10);
    RE_VERIFY_OFFSET(ZHitmanStartStrangleInElev, m_pActor, 0x14);
    RE_VERIFY_OFFSET(ZHitmanStartStrangleInElev, m_pElevator, 0x18);
    RE_VERIFY_OFFSET(ZHitmanStartStrangleInElev, m_pRestoreItem, 0x1C);

    class ZHitmanActionPickLock : public ZHitmanAction
    {
    public:
        explicit ZHitmanActionPickLock(ZHitman3* hitman);
        bool Execute() override;
        bool Update() override;
        void Terminate() override;
        const char* Name() const override;
        bool AdvanceLock();
        void CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position);
        ZHitman3* m_pActionHitman;
        Glacier::Animation::Header* m_pCurrent;
        Glacier::Animation::Header* m_pLoop;
        Glacier::Animation::Header* m_pEnd;
        Glacier::Animation::Header* m_pStart;
        Glacier::ZGEOM* m_pDoor;
        Glacier::ZItem* m_pRestoreItem;
        int32_t m_nState;
        uint16_t m_msgPickRequest;
        uint16_t m_msgDoorInfo;
        bool m_bPositionReached;
        Glacier::TIMETYPE m_StartTime;
    };
    RE_VERIFY_SIZE(ZHitmanActionPickLock, 0x3C);
    RE_VERIFY_OFFSET(ZHitmanActionPickLock, m_pActionHitman, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionPickLock, m_pCurrent, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionPickLock, m_pLoop, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionPickLock, m_pEnd, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanActionPickLock, m_pStart, 0x20);
    RE_VERIFY_OFFSET(ZHitmanActionPickLock, m_pDoor, 0x24);
    RE_VERIFY_OFFSET(ZHitmanActionPickLock, m_pRestoreItem, 0x28);
    RE_VERIFY_OFFSET(ZHitmanActionPickLock, m_nState, 0x2C);
    RE_VERIFY_OFFSET(ZHitmanActionPickLock, m_msgPickRequest, 0x30);
    RE_VERIFY_OFFSET(ZHitmanActionPickLock, m_msgDoorInfo, 0x32);
    RE_VERIFY_OFFSET(ZHitmanActionPickLock, m_bPositionReached, 0x34);
    RE_VERIFY_OFFSET(ZHitmanActionPickLock, m_StartTime, 0x38);

    class ZHitmanActionDropDeadBody : public ZHitmanAction
    {
    public:
        explicit ZHitmanActionDropDeadBody(ZHitman3* hitman);
        bool Execute() override;
        bool CallBack() override;
        bool Update() override;
        void Terminate() override;
        const char* Name() const override;
        virtual void PlayBodyPlacement(); // PC own slot 18, 0x610620.
        bool CalcHMPos(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position);
        void CalculateCameraPosition(Glacier::ZVector3& position);
        void TryActivateEventCamera();
        ZHM3Actor* m_pActor;
        Glacier::ZGROUP* m_pGroup;
        Glacier::Animation::Header* m_pAnimation;
        int32_t m_nMode;
        ZHitman3* m_pActionHitman;
        int32_t m_nState;
        Glacier::ZMat3x3 m_mDestination;
        Glacier::ZVector3 m_vDestination;
    };
    RE_VERIFY_SIZE(ZHitmanActionDropDeadBody, 0x58);
    RE_VERIFY_OFFSET(ZHitmanActionDropDeadBody, m_pActor, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionDropDeadBody, m_pGroup, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionDropDeadBody, m_pAnimation, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionDropDeadBody, m_nMode, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanActionDropDeadBody, m_pActionHitman, 0x20);
    RE_VERIFY_OFFSET(ZHitmanActionDropDeadBody, m_nState, 0x24);
    RE_VERIFY_OFFSET(ZHitmanActionDropDeadBody, m_mDestination, 0x28);
    RE_VERIFY_OFFSET(ZHitmanActionDropDeadBody, m_vDestination, 0x4C);
}
