#pragma once

#include <Glacier/ZMovementBase.h>

namespace Glacier
{
    struct ZMovementStand : public ZMovementBase
    {
        ZMovementStand(ZPlayer* pPlayer, uint32_t lType);
        ~ZMovementStand() override;

        const RTP::ZPropertyInfo& GetProperties() const override;
        void GetAnims() override;
        float GetActiveAnim(Animation::Header** ppHeader, const float* pMat, const float* pPos,
            const float* pSpeed, const float* pWantedSpeed, int& lMode) override;

        STATIC_CLASS_VAR(ZMovementStand, RTP::ZPropertyInfo, Info);

        ZAnimVariationDefs m_StandPose;
        ZAnimVariationDefs m_StandNormal;
        ZAnimVariationDefs m_DragAmbient;
        ZAnimVariationDefs m_SneakStand;
    };
    RE_VERIFY_SIZE(ZMovementStand, 0xD4);
}
