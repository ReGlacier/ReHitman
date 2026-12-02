#include <Glacier/GameBase/Movement/ZMovementAnimation.h>

#include <Glacier/Animation/Header.h>

namespace Glacier
{
    STATIC_CLASS_VAR_IMPL_EZ(ZMovementAnimation, RTP::ZPropertyInfo, Info,
            (RTP::ZPropertyInfo{nullptr, &ZMovementBase::Info, "ZMovementAnimation"}));

    ZMovementAnimation::ZMovementAnimation(ZPlayer* pPlayer, uint32_t lType)
        : ZMovementBase(pPlayer, lType)
        , m_bFinished(false)
    {
        m_bPushOut = false;
    }

    ZMovementAnimation::~ZMovementAnimation() = default;

    const RTP::ZPropertyInfo& ZMovementAnimation::GetProperties() const { return Info; }

    bool ZMovementAnimation::WantControl(const float*, const float*, const float*)
    {
        // PC 0x6F7FB0.
        return false;
    }

    void ZMovementAnimation::Move(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed)
    {
        // PC 0x524FA0.
        GetActiveAnimMovement(pMat, pPos, pNewMat, pNewPos);
        vsub(pNewSpeed, pNewPos, pPos);
        const float scale = FrameScale();
        if (scale != 0.0f)
            vscalar(pNewSpeed, 1.0f / scale);
        m_bFinished = CheckCollision(pMat, pPos, pNewMat, pNewPos, pNewSpeed);
        vnorm(pNewMat);
        vcross(pNewMat + 6, pNewMat + 3, pNewMat);
        vnorm(pNewMat + 6);
        vcross(pNewMat + 3, pNewMat, pNewMat + 6);
        vnorm(pNewMat + 3);
    }

    float ZMovementAnimation::GetActiveAnim(Animation::Header** ppHeader, const float*, const float*,
        const float*, const float*, int& lMode)
    {
        // PC 0x525060 does not write output arguments.
        return 0.0f;
    }

    bool ZMovementAnimation::DisableHeadDirection() { return true; }
    bool ZMovementAnimation::IsFinished() const { return m_bFinished; }
}
