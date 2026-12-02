#pragma once
#include <BloodMoney/Game/Actions/ZHitmanAction.h>

namespace Hitman
{
    class ZHM3Actor;
    class ZHM3HmAs;

    class ZHitmanActionChangeClothesFromBody : public ZHitmanAction
    {
    public:
        static constexpr uint32_t ActionId = 0x10000002u;
        explicit ZHitmanActionChangeClothesFromBody(ZHitman3* hitman);
        bool Execute() override;
        bool CallBack() override;
        bool Update() override;
        void Terminate() override;
        const char* Name() const override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;

        ZHitman3* m_pActionHitman;
        ZHM3Actor* m_pActor;
        Glacier::Animation::Header* m_pAnimation;
        ZHM3HmAs* m_pSuit;
        int32_t m_iCallbackStage;
        Glacier::Animation::ActiveAnimation* m_pChangeAnimation;
    };
    RE_VERIFY_SIZE(ZHitmanActionChangeClothesFromBody, 0x28);
    RE_VERIFY_OFFSET(ZHitmanActionChangeClothesFromBody, m_pActionHitman, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionChangeClothesFromBody, m_pActor, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionChangeClothesFromBody, m_pAnimation, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionChangeClothesFromBody, m_pSuit, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanActionChangeClothesFromBody, m_iCallbackStage, 0x20);
    RE_VERIFY_OFFSET(ZHitmanActionChangeClothesFromBody, m_pChangeAnimation, 0x24);
}
