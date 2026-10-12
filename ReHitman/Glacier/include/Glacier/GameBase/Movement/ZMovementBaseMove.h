#pragma once

#include <Glacier/ZMovementBase.h>

namespace Glacier
{
    struct ZMovementBaseMove : public ZMovementBase
    {
        ZMovementBaseMove(ZPlayer* pPlayer, uint32_t lType);
        ~ZMovementBaseMove() override;

        const RTP::ZPropertyInfo& GetProperties() const override;
        void WantControl(const float* pMat, const float* pPos, const float* pSpeed) override;
        void Move(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed) override;
        void GetAnims() override;
        float GetActiveAnim(Animation::Header** ppHeader, const float* pMat, const float* pPos,
            const float* pSpeed, const float* pWantedSpeed, int& lMode) override;
        void CalcNewSpeed(const float* pMat, const float* pSpeed, float* pWantedSpeed, float* pTurnSpeed) override;

        virtual float UpdateAnimPrc(const float* pWantedSpeed, const float* pOldPos,
            const float* pNewPos, const float* pNewMat);
        virtual ZAnimVariationDefs* SelectDirectionalAnims();

        static RTP::ZPropertyInfo Info;

        ZAnimVariationDefs* m_pActiveAnim;
        uint32_t m_lMoveFlags;
        uint8_t m_DirectionalData[0x78];
        ZAnimVariationDefs m_Animations[32];
    };
    RE_VERIFY_SIZE(ZMovementBaseMove, 0x4D4);
}
