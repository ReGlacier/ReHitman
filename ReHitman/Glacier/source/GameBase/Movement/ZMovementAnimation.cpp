#include <Glacier/GameBase/Movement/ZMovementAnimation.h>

#include <Glacier/Animation/Header.h>

namespace Glacier
{
    RTP::ZPropertyInfo ZMovementAnimation::Info{nullptr, &ZMovementBase::Info, "ZMovementAnimation"};

    ZMovementAnimation::ZMovementAnimation(ZPlayer* pPlayer, uint32_t lType)
        : ZMovementBase(pPlayer, lType)
        , m_bFinished(false)
    {
        m_bPushOut = false;
    }

    ZMovementAnimation::~ZMovementAnimation() = default;

    const RTP::ZPropertyInfo& ZMovementAnimation::GetProperties() const { return Info; }

    void ZMovementAnimation::WantControl(const float* pMat, const float* pPos, const float* pSpeed)
    {
        ZMovementBase::WantControl(pMat, pPos, pSpeed);
        m_bFinished = false;
    }

    void ZMovementAnimation::Move(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed)
    {
        CalcNewPosAndSpeed(pMat, pPos, pNewMat, pNewPos, pNewSpeed);
        m_bPushOut = CheckCollision(pMat, pPos, pNewMat, pNewPos, pNewSpeed);
    }

    float ZMovementAnimation::GetActiveAnim(Animation::Header** ppHeader, const float*, const float*,
        const float*, const float*, int& lMode)
    {
        *ppHeader = nullptr;
        lMode = 0;
        return 0.0f;
    }

    void ZMovementAnimation::DisableHeadDirection() {}
    bool ZMovementAnimation::IsFinished() const { return m_bFinished; }
}
