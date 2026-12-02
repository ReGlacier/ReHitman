#pragma once

#include <Glacier/ZMovementBase.h>

namespace Glacier
{
    struct ZMovementBaseMove : public ZMovementBase
    {
        ZMovementBaseMove(ZPlayer* pPlayer, uint32_t lType);
        ~ZMovementBaseMove() override;

        const RTP::ZPropertyInfo& GetProperties() const override;
        static const RTP::ZPropertyInfo& Properties() { return Info; }
        bool WantControl(const float* pMat, const float* pPos, const float* pSpeed) override;
        void Move(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed) override;
        void GetAnims() override;
        float GetActiveAnim(Animation::Header** ppHeader, const float* pMat, const float* pPos,
            const float* pNewMat, const float* pNewPos, int& lMode) override;
        void CalcNewSpeed(const float* pMat, const float* pSpeed, float* pWantedSpeed, float* pTurnSpeed) override;

        struct SDirectionalAnims
        {
            ZAnimVariationDefs* m_aAnims[10];
        };

        virtual float UpdateAnimPrc(Animation::Header* pHeader, const float* pAnimMovement,
            const float* pMat, const float* pPos, const float* pNewMat, const float* pNewPos);
        virtual SDirectionalAnims* SelectDirectionalAnims();

        STATIC_CLASS_VAR(ZMovementBaseMove, RTP::ZPropertyInfo, Info);

        TIMETYPE m_ttMovementEnd;
        ZAnimVariationDefs* m_pActiveAnim;
        SDirectionalAnims m_DirectionalAnims[3];
        ZAnimVariationDefs m_Animations[32];
    };
    RE_VERIFY_SIZE(ZMovementBaseMove::SDirectionalAnims, 0x28);
    RE_VERIFY_SIZE(ZMovementBaseMove, 0x4D4);
    RE_VERIFY_OFFSET(ZMovementBaseMove, m_ttMovementEnd, 0x54);
    RE_VERIFY_OFFSET(ZMovementBaseMove, m_pActiveAnim, 0x58);
    RE_VERIFY_OFFSET(ZMovementBaseMove, m_DirectionalAnims, 0x5C);
    RE_VERIFY_OFFSET(ZMovementBaseMove, m_Animations, 0xD4);
}
