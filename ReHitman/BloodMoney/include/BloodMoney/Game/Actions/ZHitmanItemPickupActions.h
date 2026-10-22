#pragma once

#include <BloodMoney/Game/Actions/ZHitmanAction.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
    class ZHitmanPickupSuitcase : public ZHitmanAction
    {
    public:
        static constexpr uint32_t ActionId = 0x10000038u;
        explicit ZHitmanPickupSuitcase(uint32_t id = ActionId);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;
        const char* Name() const override;

        Glacier::Animation::Header* m_pLeftAnimation;
        Glacier::Animation::Header* m_pRightAnimation;
        Glacier::ZItem* m_pItem;
        int32_t m_iStep;
    };
    RE_VERIFY_SIZE(ZHitmanPickupSuitcase, 0x20);
    RE_VERIFY_OFFSET(ZHitmanPickupSuitcase, m_pLeftAnimation, 0x10);
    RE_VERIFY_OFFSET(ZHitmanPickupSuitcase, m_pRightAnimation, 0x14);
    RE_VERIFY_OFFSET(ZHitmanPickupSuitcase, m_pItem, 0x18);
    RE_VERIFY_OFFSET(ZHitmanPickupSuitcase, m_iStep, 0x1C);

    class ZHitmanPickupBox : public ZHitmanAction
    {
    public:
        static constexpr uint32_t ActionId = 0x1000003Au;
        explicit ZHitmanPickupBox(uint32_t id = ActionId);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;
        const char* Name() const override;
        void CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position);

        Glacier::Animation::Header* m_pAnimation;
        Glacier::ZItem* m_pItem;
    };
    RE_VERIFY_SIZE(ZHitmanPickupBox, 0x18);
    RE_VERIFY_OFFSET(ZHitmanPickupBox, m_pAnimation, 0x10);
    RE_VERIFY_OFFSET(ZHitmanPickupBox, m_pItem, 0x14);

    class ZHitmanPutDownBox : public ZHitmanAction
    {
    public:
        static constexpr uint32_t ActionId = 0x1000003Bu;
        explicit ZHitmanPutDownBox(uint32_t id = ActionId);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;
        const char* Name() const override;

        Glacier::Animation::Header* m_pAnimation;
        Glacier::ZItem* m_pItem;
    };
    RE_VERIFY_SIZE(ZHitmanPutDownBox, 0x18);
    RE_VERIFY_OFFSET(ZHitmanPutDownBox, m_pAnimation, 0x10);
    RE_VERIFY_OFFSET(ZHitmanPutDownBox, m_pItem, 0x14);

    class ZHitmanBoxFromElevator : public ZHitmanAction
    {
    public:
        static constexpr uint32_t ActionId = 0x1000003Cu;
        explicit ZHitmanBoxFromElevator(uint32_t id = ActionId);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;
        const char* Name() const override;
        void CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position);

        Glacier::Animation::Header* m_pAnimation;
        Glacier::ZItem* m_pItem;
        Glacier::ZGEOM* m_pElevator;
    };
    RE_VERIFY_SIZE(ZHitmanBoxFromElevator, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanBoxFromElevator, m_pAnimation, 0x10);
    RE_VERIFY_OFFSET(ZHitmanBoxFromElevator, m_pItem, 0x14);
    RE_VERIFY_OFFSET(ZHitmanBoxFromElevator, m_pElevator, 0x18);

    class ZHitmanPickupBurgers : public ZHitmanAction
    {
    public:
        static constexpr uint32_t ActionId = 0x10000041u;
        explicit ZHitmanPickupBurgers(uint32_t id = ActionId);
        bool Execute() override;
        bool CallBack() override;
        void Terminate() override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;
        // PC deliberately inherits UNKNOWN(ZHitmanAction) for slot 8.
        void CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position);

        Glacier::Animation::Header* m_pAnimation;
        Glacier::ZItem* m_pItem;
    };
    RE_VERIFY_SIZE(ZHitmanPickupBurgers, 0x18);
    RE_VERIFY_OFFSET(ZHitmanPickupBurgers, m_pAnimation, 0x10);
    RE_VERIFY_OFFSET(ZHitmanPickupBurgers, m_pItem, 0x14);
}
