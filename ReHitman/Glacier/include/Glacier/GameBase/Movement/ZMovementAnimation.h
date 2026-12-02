#pragma once

#include <Glacier/ZMovementBase.h>

namespace Glacier
{
    struct ZMovementAnimation : public ZMovementBase
    {
        ZMovementAnimation(ZPlayer* pPlayer, uint32_t lType);
        ~ZMovementAnimation() override;

        const RTP::ZPropertyInfo& GetProperties() const override;
        bool WantControl(const float* pMat, const float* pPos, const float* pSpeed) override;
        void Move(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed) override;
        float GetActiveAnim(Animation::Header** ppHeader, const float* pMat, const float* pPos,
            const float* pSpeed, const float* pWantedSpeed, int& lMode) override;
        bool DisableHeadDirection() override;

        virtual bool IsFinished() const;

        STATIC_CLASS_VAR(ZMovementAnimation, RTP::ZPropertyInfo, Info);

        bool m_bFinished;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(ZMovementAnimation, 0x58);
}
