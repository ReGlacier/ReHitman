#pragma once

#include <BloodMoney/Game/Actions/ZHitmanAction.h>
#include <Glacier/ZSTL/ZMath.h>

namespace Hitman
{
    // PC constructor 0x609FC0, vtable 0x79259C, factory allocation 0x28.
    class ZHitmanActionUseKeyCard : public ZHitmanAction
    {
    public:
        ZHitmanActionUseKeyCard(uint32_t id, ZHitman3* hitman);
        ~ZHitmanActionUseKeyCard() override = default;
        bool Execute() override;
        bool CallBack() override;
        bool Update() override;
        void Terminate() override;
        const char* Name() const override;
        bool AnimEnd(Glacier::Animation::ActiveAnimation* animation) override;
        bool CalculateDestination(Glacier::ZMat3x3& matrix, Glacier::ZVector3& position);

        Glacier::ZGEOM* m_pReader;
        Glacier::ZItem* m_pItem;
        Glacier::Animation::Header* m_pAnimation;
        int32_t m_nCallback;
        bool m_bValid;
        RE_ADD_PADDING(3);
        float m_fUpperBodyFrame;
    };
    RE_VERIFY_SIZE(ZHitmanActionUseKeyCard, 0x28);
    RE_VERIFY_OFFSET(ZHitmanActionUseKeyCard, m_pReader, 0x10);
    RE_VERIFY_OFFSET(ZHitmanActionUseKeyCard, m_pItem, 0x14);
    RE_VERIFY_OFFSET(ZHitmanActionUseKeyCard, m_pAnimation, 0x18);
    RE_VERIFY_OFFSET(ZHitmanActionUseKeyCard, m_nCallback, 0x1C);
    RE_VERIFY_OFFSET(ZHitmanActionUseKeyCard, m_bValid, 0x20);
    RE_VERIFY_OFFSET(ZHitmanActionUseKeyCard, m_fUpperBodyFrame, 0x24);
}
