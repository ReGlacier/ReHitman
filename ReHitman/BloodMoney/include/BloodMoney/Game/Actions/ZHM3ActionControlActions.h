#pragma once

#include <BloodMoney/Game/Actions/ZHitmanAction.h>
#include <BloodMoney/Game/Actions/ZHM3ActionControlRuntimeActions.h>
#include <Glacier/Items/ZItemContainer.h>

namespace Hitman
{
    class ZHM3Actor;

    // PC 0x609E40, vtable 0x792494, direct allocation 0x18. This derives from ZLnkAction, not ZHitmanAction.
    class ZHitmanActionSuitcase : public Glacier::ZLnkAction
    {
    public:
        ZHitmanActionSuitcase(ZHitman3* hitman, Glacier::ZItem* item, Glacier::Animation::Header* animation, bool inserting);
        bool Execute() override;
        bool CallBack() override;
        const char* Name() const override;
        ZHitman3* m_pHitman;
        Glacier::ZItem* m_pItem;
        Glacier::Animation::Header* m_pAnimation;
        bool m_bInserting;
    };
    RE_VERIFY_SIZE(ZHitmanActionSuitcase, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionSuitcase, m_pHitman, 0x8);
    RE_VERIFY_OFFSET(ZHitmanActionSuitcase, m_pItem, 0xC);
    RE_VERIFY_OFFSET(ZHitmanActionSuitcase, m_pAnimation, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionSuitcase, m_bInserting, 0x14);

    // PC 0x60A660, vtable 0x792604, direct allocation 0x2C.
    class ZHitmanActionClimbHatch : public ZHitmanAction
    {
    public:
        ZHitmanActionClimbHatch(uint32_t id, ZHitman3* hitman, Glacier::ZGEOM* hatch);
        bool Execute() override;
        bool CallBack() override;
        bool Update() override;
        void Terminate() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;
        const char* Name() const override;
        void CalculatePosition(Glacier::ZMat3x3& matrix); // PC 0x60A8A0
        Glacier::ZGEOM* m_pHatch;
        Glacier::Animation::Header* m_pAnimation;
        float m_vCameraOffset[3];
        Glacier::ZGEOM* m_pCameraGeom;
        int8_t m_iUpdateCount;
        bool m_bInitiallyStopped;
    };
    RE_VERIFY_SIZE(ZHitmanActionClimbHatch, 0x2C);
    RE_VERIFY_OFFSET(ZHitmanActionClimbHatch, m_pHatch, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionClimbHatch, m_pAnimation, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionClimbHatch, m_vCameraOffset, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionClimbHatch, m_pCameraGeom, 0x24);
    RE_VERIFY_OFFSET(ZHitmanActionClimbHatch, m_iUpdateCount, 0x28);
    RE_VERIFY_OFFSET(ZHitmanActionClimbHatch, m_bInitiallyStopped, 0x29);

    // PC constructors 0x60B520 / 0x60B640; allocations 0x24 each.
    class ZHM3PlaceAction : public ZHitmanAction
    {
    public:
        explicit ZHM3PlaceAction(uint32_t id);
        bool Execute() override;
        bool CallBack() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;
        const char* Name() const override;
        void Place(); // PC 0x60B570
        Glacier::ZItem* m_pItem;
        Glacier::ZItemContainer* m_pContainer;
        Glacier::Animation::Header* m_pAnimation;
        Glacier::Animation::Header* m_pAlreadyHeldAnimation;
        bool m_bAlreadyHeld;
    };
    RE_VERIFY_SIZE(ZHM3PlaceAction, 0x24);
    RE_VERIFY_OFFSET(ZHM3PlaceAction, m_pItem, 0x10);
    RE_VERIFY_OFFSET(ZHM3PlaceAction, m_pContainer, 0x14);
    RE_VERIFY_OFFSET(ZHM3PlaceAction, m_pAnimation, 0x18);
    RE_VERIFY_OFFSET(ZHM3PlaceAction, m_pAlreadyHeldAnimation, 0x1C);
    RE_VERIFY_OFFSET(ZHM3PlaceAction, m_bAlreadyHeld, 0x20);

    class ZHM3RetrieveAction : public ZHitmanAction
    {
    public:
        explicit ZHM3RetrieveAction(uint32_t id);
        bool Execute() override;
        bool CallBack() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;
        const char* Name() const override;
        void Retrieve(); // PC 0x612610
        Glacier::ZItem* m_pItem;
        Glacier::ZItemContainer* m_pContainer;
        Glacier::Animation::Header* m_pAnimation;
        Glacier::Animation::Header* m_pAlreadyHeldAnimation;
        bool m_bAlreadyHeld;
    };
    RE_VERIFY_SIZE(ZHM3RetrieveAction, 0x24);
    RE_VERIFY_OFFSET(ZHM3RetrieveAction, m_pItem, 0x10);
    RE_VERIFY_OFFSET(ZHM3RetrieveAction, m_pContainer, 0x14);
    RE_VERIFY_OFFSET(ZHM3RetrieveAction, m_pAnimation, 0x18);
    RE_VERIFY_OFFSET(ZHM3RetrieveAction, m_pAlreadyHeldAnimation, 0x1C);
    RE_VERIFY_OFFSET(ZHM3RetrieveAction, m_bAlreadyHeld, 0x20);
}

namespace Hitman
{
    // PC 0x609F00, vtable 0x7924E8, allocation 0x18. Not a ZHitmanAction.
    class ZHitmanActionHideWeapon : public Glacier::ZLnkAction
    {
    public:
        explicit ZHitmanActionHideWeapon(ZHitman3* hitman);
        bool Execute() override;
        bool CallBack() override;
        const char* Name() const override;

        ZHitman3* m_pHitman;
        Glacier::ZItemContainer* m_pContainer;
        Glacier::ZItem* m_pItem;
        Glacier::Animation::Header* m_pAnimation;
    };
    RE_VERIFY_SIZE(ZHitmanActionHideWeapon, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionHideWeapon, m_pHitman, 0x8);
    RE_VERIFY_OFFSET(ZHitmanActionHideWeapon, m_pContainer, 0xC);
    RE_VERIFY_OFFSET(ZHitmanActionHideWeapon, m_pItem, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionHideWeapon, m_pAnimation, 0x14);

    // PC 0x60C530, vtable 0x792E34, allocation 0x1C.
    class ZHitmanActionStartDragBody : public ZHitmanAction
    {
    public:
        explicit ZHitmanActionStartDragBody(ZHitman3* hitman);
        bool Execute() override;
        bool CallBack() override;
        const char* Name() const override;

        Glacier::ZGEOM* m_pTarget;
        Glacier::Animation::Header* m_pAnimation;
        ZHitman3* m_pActionHitman;
    };
    RE_VERIFY_SIZE(ZHitmanActionStartDragBody, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanActionStartDragBody, m_pTarget, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionStartDragBody, m_pAnimation, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionStartDragBody, m_pActionHitman, 0x18);

    // PC 0x60BE60, vtable 0x792C0C, allocation 0x1C.
    class ZHitmanUnlockDoor : public ZHitmanAction
    {
    public:
        explicit ZHitmanUnlockDoor(uint32_t id);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        const char* Name() const override;
        void CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position); // 0x60BF20

        Glacier::Animation::Header* m_pAnimation;
        Glacier::ZGEOM* m_pDoor;
        uint8_t m_Flags;
    };
    RE_VERIFY_SIZE(ZHitmanUnlockDoor, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanUnlockDoor, m_pAnimation, 0x10);
    RE_VERIFY_OFFSET(ZHitmanUnlockDoor, m_pDoor, 0x14);
    RE_VERIFY_OFFSET(ZHitmanUnlockDoor, m_Flags, 0x18);

    // PC 0x60D1F0, vtable 0x793264, allocation 0x1C.
    class ZHitmanBoxToElevator : public ZHitmanAction
    {
    public:
        explicit ZHitmanBoxToElevator(uint32_t id);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;
        const char* Name() const override;
        void CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position); // 0x60D310

        Glacier::Animation::Header* m_pAnimation;
        Glacier::ZItem* m_pItem;
        Glacier::ZGROUP* m_pElevator;
    };
    RE_VERIFY_SIZE(ZHitmanBoxToElevator, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanBoxToElevator, m_pAnimation, 0x10);
    RE_VERIFY_OFFSET(ZHitmanBoxToElevator, m_pItem, 0x14);
    RE_VERIFY_OFFSET(ZHitmanBoxToElevator, m_pElevator, 0x18);
}


