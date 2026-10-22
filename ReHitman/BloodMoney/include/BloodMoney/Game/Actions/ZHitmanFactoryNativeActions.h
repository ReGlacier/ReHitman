#pragma once
#include <BloodMoney/Game/Actions/ZHitmanAction.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
    class ZHM3Actor;
    Glacier::ZLnkAction* CreateHitmanDeathAction(ZHitman3* hitman);

    class ZHitmanActionPlaceBomb : public ZHitmanAction
    {
    public:
        explicit ZHitmanActionPlaceBomb(uint32_t id);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        Glacier::ZItem* m_pItem;
        Glacier::Animation::Header* m_pAnimation;
        ZHitman3* m_pActionHitman;
        Glacier::ZGEOM* m_pHitmanPosition;
        Glacier::ZGEOM* m_pItemPosition;
        int32_t m_iCallbackFrame;
        bool m_bEnablePickup;
        bool m_bMirror;
        RE_ADD_PADDING(2);
    };
    RE_VERIFY_SIZE(ZHitmanActionPlaceBomb, 0x2C);
    RE_VERIFY_OFFSET(ZHitmanActionPlaceBomb, m_pItem, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionPlaceBomb, m_pActionHitman, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionPlaceBomb, m_iCallbackFrame, 0x24);
    RE_VERIFY_OFFSET(ZHitmanActionPlaceBomb, m_bMirror, 0x29);

    class ZHitmanSedateCIAAgent : public ZHitmanAction
    {
    public:
        explicit ZHitmanSedateCIAAgent(uint32_t id);
        bool Execute() override;
        bool CallBack() override; // native constant false
        void Terminate() override;
        const char* Name() const override;
        void FindSyringe();
        void CalculateDestination(Glacier::ZMat3x3&, Glacier::ZVector3&);
        Glacier::Animation::Header* m_pAnimation;
        ZHM3Actor* m_pActor;
        Glacier::ZItem* m_pSyringe;
    };
    RE_VERIFY_SIZE(ZHitmanSedateCIAAgent, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanSedateCIAAgent, m_pActor, 0x14);
    RE_VERIFY_OFFSET(ZHitmanSedateCIAAgent, m_pSyringe, 0x18);

    class ZHitmanReviveCIAAgent : public ZHitmanAction
    {
    public:
        explicit ZHitmanReviveCIAAgent(uint32_t id);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        const char* Name() const override;
        void FindSyringe();
        void CalculateDestination(Glacier::ZMat3x3&, Glacier::ZVector3&);
        Glacier::Animation::Header* m_pAnimation;
        ZHM3Actor* m_pActor;
        Glacier::ZItem* m_pSyringe;
    };
    RE_VERIFY_SIZE(ZHitmanReviveCIAAgent, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanReviveCIAAgent, m_pActor, 0x14);
    RE_VERIFY_OFFSET(ZHitmanReviveCIAAgent, m_pSyringe, 0x18);

    class ZHitmanDropWeight : public ZHitmanAction
    {
    public:
        explicit ZHitmanDropWeight(uint32_t id);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        const char* Name() const override;
        void CalculateDestination(Glacier::ZMat3x3&, Glacier::ZVector3&);
        Glacier::Animation::Header* m_pAnimation;
        Glacier::ZGEOM* m_pTarget;
        Glacier::ZItem* m_pItem;
        int32_t m_iStep;
    };
    RE_VERIFY_SIZE(ZHitmanDropWeight, 0x20);
    RE_VERIFY_OFFSET(ZHitmanDropWeight, m_pItem, 0x18);
    RE_VERIFY_OFFSET(ZHitmanDropWeight, m_iStep, 0x1C);

    class ZHitmanActionPourFluidOverDevice : public ZHitmanAction
    {
    public:
        explicit ZHitmanActionPourFluidOverDevice(uint32_t id);
        bool Execute() override;
        void Terminate() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation*) override;
        void CalculateDestination(Glacier::ZMat3x3&, Glacier::ZVector3&);
        Glacier::Animation::Header* m_pAnimation;
        Glacier::ZGEOM* m_pTarget;
        Glacier::ZGEOM* m_pDevice;
    };
    RE_VERIFY_SIZE(ZHitmanActionPourFluidOverDevice, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanActionPourFluidOverDevice, m_pDevice, 0x18);

    class ZHitmanActionKnockOnDoor : public ZHitmanAction
    {
    public:
        explicit ZHitmanActionKnockOnDoor(uint32_t id);
        bool Execute() override;
        void Terminate() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation*) override;
        const char* Name() const override;
        void CalculateDestination(Glacier::ZMat3x3&, Glacier::ZVector3&);
        Glacier::Animation::Header* m_pAnimation;
        Glacier::ZGEOM* m_pTarget;
    };
    RE_VERIFY_SIZE(ZHitmanActionKnockOnDoor, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionKnockOnDoor, m_pTarget, 0x14);

    class ZHitmanUsePhone : public ZHitmanAction
    {
    public:
        explicit ZHitmanUsePhone(ZHitman3* hitman);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation*) override;
        Glacier::ZItem* m_pItem;
        Glacier::Animation::Header* m_pAnimation;
        Glacier::ZGEOM* m_pReceiver;
        uint32_t m_lState;
        ZHitman3* m_pActionHitman;
    };
    RE_VERIFY_SIZE(ZHitmanUsePhone, 0x24);
    RE_VERIFY_OFFSET(ZHitmanUsePhone, m_pActionHitman, 0x20);

    class ZHitmanOpenGas : public ZHitmanAction
    {
    public:
        explicit ZHitmanOpenGas(uint32_t id);
        bool Execute() override;
        void Terminate() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation*) override;
        const char* Name() const override;
        void CalculateDestination(Glacier::ZMat3x3&, Glacier::ZVector3&);
        Glacier::Animation::Header* m_pAnimation;
        Glacier::ZGEOM* m_pTarget;
        Glacier::ZGEOM* m_pReceiver;
        Glacier::ZMSGID m_Message;
        RE_ADD_PADDING(2);
        Glacier::ZREF m_rSound;
        bool m_bActivateSound;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZHitmanOpenGas, 0x28);
    RE_VERIFY_OFFSET(ZHitmanOpenGas, m_Message, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanOpenGas, m_rSound, 0x20);
    RE_VERIFY_OFFSET(ZHitmanOpenGas, m_bActivateSound, 0x24);

    class ZHitmanPhoning : public ZHitmanAction
    {
    public:
        explicit ZHitmanPhoning(uint32_t id);
        bool Execute() override;
        bool Update() override;
        void Terminate() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation*) override;
        const char* Name() const override;
        bool StartDialog(int32_t index);
        Glacier::Animation::Header* m_pAnimation;
        Glacier::ZItem* m_pPhone;
        Glacier::ZItem* m_pRestoreLeft;
        Glacier::ZItem* m_pRestoreRight;
        const char* m_Dialog[5];
        uint8_t m_iDialog;
        RE_ADD_PADDING(3);
        float m_fEndTime;
    };
    RE_VERIFY_SIZE(ZHitmanPhoning, 0x3C);
    RE_VERIFY_OFFSET(ZHitmanPhoning, m_Dialog, 0x20);
    RE_VERIFY_OFFSET(ZHitmanPhoning, m_iDialog, 0x34);
    RE_VERIFY_OFFSET(ZHitmanPhoning, m_fEndTime, 0x38);

    class ZHitmanPutDownBurgers : public ZHitmanAction
    {
    public:
        explicit ZHitmanPutDownBurgers(uint32_t id);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation*) override;
        void CalculateDestination(Glacier::ZMat3x3&, Glacier::ZVector3&);
        Glacier::Animation::Header* m_pAnimation;
        Glacier::ZItem* m_pItem;
        Glacier::ZGEOM* m_pTarget;
        float m_fOldMoveWeight;
    };
    RE_VERIFY_SIZE(ZHitmanPutDownBurgers, 0x20);
    RE_VERIFY_OFFSET(ZHitmanPutDownBurgers, m_pTarget, 0x18);
    RE_VERIFY_OFFSET(ZHitmanPutDownBurgers, m_fOldMoveWeight, 0x1C);

    class ZHitmanActionPoisonBottle : public ZHitmanAction
    {
    public:
        explicit ZHitmanActionPoisonBottle(uint32_t id);
        bool Execute() override;
        void Terminate() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation*) override;
        void CalculateDestination(Glacier::ZMat3x3&, Glacier::ZVector3&);
        Glacier::Animation::Header* m_pAnimation;
        Glacier::ZGEOM* m_pTarget;
    };
    RE_VERIFY_SIZE(ZHitmanActionPoisonBottle, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionPoisonBottle, m_pTarget, 0x14);
}
