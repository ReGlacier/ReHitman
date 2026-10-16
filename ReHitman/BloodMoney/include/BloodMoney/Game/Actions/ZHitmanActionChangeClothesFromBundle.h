#pragma once
#include <BloodMoney/Game/Actions/ZHitmanAction.h>

namespace Hitman
{
    class ZHM3ClothBundle;
    class ZHM3HmAs;

    class ZHitmanActionChangeClothesFromBundle : public ZHitmanAction
    {
    public:
        static constexpr uint32_t ActionId = 0x10000001u;
        explicit ZHitmanActionChangeClothesFromBundle(ZHitman3* hitman);
        bool Execute() override;
        bool CallBack() override;
        bool Update() override;
        void Terminate() override;
        const char* Name() const override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;

        ZHitman3* m_pActionHitman;
        Glacier::Animation::Header* m_pAnimation;
        ZHM3ClothBundle* m_pBundle;
        ZHM3HmAs* m_pSuit;
        int32_t m_iCallbackStage;
        Glacier::Animation::ActiveAnimation* m_pChangeAnimation;
    };
    RE_VERIFY_SIZE(ZHitmanActionChangeClothesFromBundle, 0x28);
    RE_VERIFY_OFFSET(ZHitmanActionChangeClothesFromBundle, m_pActionHitman, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionChangeClothesFromBundle, m_pAnimation, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionChangeClothesFromBundle, m_pBundle, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionChangeClothesFromBundle, m_pSuit, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanActionChangeClothesFromBundle, m_iCallbackStage, 0x20);
    RE_VERIFY_OFFSET(ZHitmanActionChangeClothesFromBundle, m_pChangeAnimation, 0x24);
}
