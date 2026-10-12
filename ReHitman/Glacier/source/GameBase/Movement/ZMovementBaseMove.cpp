#include <Glacier/GameBase/Movement/ZMovementBaseMove.h>

#include <Glacier/GameBase/ZPlayer.h>

#include <cmath>
#include <cstring>

namespace Glacier
{
    RTP::ZPropertyInfo ZMovementBaseMove::Info{nullptr, &ZMovementBase::Info, "ZMovementBaseMove"};

    namespace
    {
        void ResolveMoveAnim(ZMovementBase& movement, ZAnimVariationDefs& anim, const char* pszName)
        {
            anim.m_hAnim = movement.FindAnimHandle(pszName);
            anim.m_pHeader = anim.m_hAnim.IsValid() ? movement.GetAnimHeaderFromVariation(anim.m_hAnim) : nullptr;
            anim.SetAnimProperties();
        }
    }

    ZMovementBaseMove::ZMovementBaseMove(ZPlayer* pPlayer, uint32_t lType)
        : ZMovementBase(pPlayer, lType)
        , m_pActiveAnim(nullptr)
        , m_lMoveFlags(0)
        , m_DirectionalData{}
        , m_Animations{}
    {
        for (auto& anim : m_Animations)
        {
            anim.m_hAnim.iIndex = -1;
            anim.m_pHeader = nullptr;
            anim.m_lFlags = 0;
            anim.SetAnimProperties();
        }
    }

    ZMovementBaseMove::~ZMovementBaseMove() = default;

    const RTP::ZPropertyInfo& ZMovementBaseMove::GetProperties() const { return Info; }

    void ZMovementBaseMove::WantControl(const float* pMat, const float* pPos, const float* pSpeed)
    {
        ZMovementBase::WantControl(pMat, pPos, pSpeed);
        m_pActiveAnim = nullptr;
        m_lMoveFlags = 0;
    }

    void ZMovementBaseMove::Move(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed)
    {
        ZMovementBase::Move(pMat, pPos, pNewMat, pNewPos, pNewSpeed);
        UpdateAnimPrc(pNewSpeed, pPos, pNewPos, pNewMat);
    }

    void ZMovementBaseMove::GetAnims()
    {
        ResolveMoveAnim(*this, m_Animations[0], "/Movement/Run/Forward");
        ResolveMoveAnim(*this, m_Animations[1], "/Movement/Run/Left");
        ResolveMoveAnim(*this, m_Animations[2], "/Movement/Run/Right");
        ResolveMoveAnim(*this, m_Animations[3], "/Movement/Run/Backwards");
        ResolveMoveAnim(*this, m_Animations[6], "/Movement/Run/Stop");
        ResolveMoveAnim(*this, m_Animations[7], "/Movement/Walk/Forward");
        ResolveMoveAnim(*this, m_Animations[8], "/Movement/Walk/Backwards");
        ResolveMoveAnim(*this, m_Animations[9], "/Movement/Walk/Left");
        ResolveMoveAnim(*this, m_Animations[10], "/Movement/Walk/Right");
        ResolveMoveAnim(*this, m_Animations[28], "/Drag/Forward");
        ResolveMoveAnim(*this, m_Animations[29], "/Drag/Backward");
        ResolveMoveAnim(*this, m_Animations[30], "/Drag/Left");
        ResolveMoveAnim(*this, m_Animations[31], "/Drag/Right");
    }

    float ZMovementBaseMove::GetActiveAnim(Animation::Header** ppHeader, const float*, const float*,
        const float*, const float*, int& lMode)
    {
        m_pActiveAnim = SelectDirectionalAnims();
        *ppHeader = m_pActiveAnim ? m_pActiveAnim->m_pHeader : nullptr;
        lMode = 0;
        return m_fAnimPrc;
    }

    void ZMovementBaseMove::CalcNewSpeed(const float*, const float* pSpeed, float* pWantedSpeed, float* pTurnSpeed)
    {
        std::memcpy(pWantedSpeed, pSpeed, sizeof(float) * 3);
        pTurnSpeed[0] = 0.0f;
        pTurnSpeed[1] = 0.0f;
        pTurnSpeed[2] = 0.0f;
    }

    float ZMovementBaseMove::UpdateAnimPrc(const float* pWantedSpeed, const float* pOldPos,
        const float* pNewPos, const float*)
    {
        const float dx = pNewPos[0] - pOldPos[0];
        const float dz = pNewPos[2] - pOldPos[2];
        const float speed = std::sqrt(pWantedSpeed[0] * pWantedSpeed[0] + pWantedSpeed[2] * pWantedSpeed[2]);
        if (speed > 0.0f)
            m_fAnimPrc += std::sqrt(dx * dx + dz * dz) / speed;
        m_fAnimPrc = std::fmod(m_fAnimPrc, 1.0f);
        if (m_fAnimPrc < 0.0f)
            m_fAnimPrc += 1.0f;
        return m_fAnimPrc;
    }

    ZAnimVariationDefs* ZMovementBaseMove::SelectDirectionalAnims()
    {
        if (!m_pPlayer)
            return &m_Animations[0];

        const uint32_t status = m_pPlayer->m_CurrentStatus;
        if ((status & 0x8u) != 0)
            return &m_Animations[1];
        if ((status & 0x10u) != 0)
            return &m_Animations[2];
        if ((status & 0x2u) != 0)
            return &m_Animations[3];
        return &m_Animations[0];
    }
}
