#include <Glacier/ZMovementBase.h>

#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/System/ZSysInterface.h>
#include <cstring>

namespace Glacier
{
    RTP::ZPropertyInfo ZMovementBase::Info{nullptr, &RTP::cBase::Info, "ZMovementBase"};

    namespace
    {
        void ResetMatrix(float* pMatrix)
        {
            std::memset(pMatrix, 0, sizeof(float) * 9);
            pMatrix[0] = 1.0f;
            pMatrix[4] = 1.0f;
            pMatrix[8] = 1.0f;
        }
    }

    void ZAnimVariationDefs::SetAnimProperties()
    {
        if (!m_pHeader)
        {
            m_fSpeed = 0.0f;
            m_lFrames = 0;
            m_vMovement.Reset();
            return;
        }

        m_lFrames = m_pHeader->m_Frames - 1;
        m_vMovement = m_pHeader->m_CycleDist;
        const float distance = m_vMovement.Length();
        m_fSpeed = m_lFrames > 0 ? distance / (static_cast<float>(m_lFrames) * 2.4000001f) : 0.0f;
    }

    ZMovementBase::ZMovementBase(ZPlayer* pPlayer, uint32_t lType)
        : m_fGroundMovementLastFrame(0.0f)
        , m_pPlayer(pPlayer)
        , m_pCollisionData(nullptr)
        , m_fAnimPrc(0.0f)
        , m_lType(lType)
        , m_fFrameTime(0.0f)
        , m_fDeltaFrameTime(0.0f)
        , m_bPushOut(true)
    {
        ResetMatrix(m_mGroundMovement.data);
        m_vGroundMovement.Reset();
    }

    ZMovementBase::~ZMovementBase() = default;

    const RTP::ZPropertyInfo& ZMovementBase::GetProperties() const { return Info; }
    void ZMovementBase::ClassInit2() {}
    void ZMovementBase::TerminateControl(bool) {}

    void ZMovementBase::WantControl(const float*, const float*, const float*)
    {
        m_fFrameTime = 0.0f;
        m_fDeltaFrameTime = 0.0f;
    }

    void ZMovementBase::GotControl() {}
    void ZMovementBase::RemoveControl() {}

    void ZMovementBase::Move(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed)
    {
        CalcNewPosAndSpeed(pMat, pPos, pNewMat, pNewPos, pNewSpeed);
        CheckCollision(pMat, pPos, pNewMat, pNewPos, pNewSpeed);
    }

    void ZMovementBase::FrameUpdate() {}
    void ZMovementBase::AnimEnd(Animation::ActiveAnimation*) {}
    void ZMovementBase::GetAnims() {}

    float ZMovementBase::GetActiveAnim(Animation::Header** ppHeader, const float*, const float*,
        const float*, const float*, int& lMode)
    {
        *ppHeader = nullptr;
        lMode = 0;
        return m_fAnimPrc;
    }

    void ZMovementBase::DisableUpperBody() {}
    void ZMovementBase::DisableHeadDirection() {}

    float ZMovementBase::BlendInSpeed(const Animation::Header* pHeader)
    {
        return pHeader ? pHeader->m_BlendFrames * Animation::Header::TIME_SCALE : 0.0f;
    }

    Animation::Header* ZMovementBase::GetCurrentUBAnim(uint32_t* pMode)
    {
        if (pMode)
            *pMode = 0;
        return nullptr;
    }

    void ZMovementBase::CalcNewSpeed(const float*, const float*, float* pWantedSpeed, float* pTurnSpeed)
    {
        std::memset(pWantedSpeed, 0, sizeof(float) * 3);
        std::memset(pTurnSpeed, 0, sizeof(float) * 3);
    }

    void ZMovementBase::CalcNewPosAndSpeed(const float* pMat, const float* pPos, float* pNewMat,
        float* pNewPos, float* pNewSpeed)
    {
        ZVector3 wantedSpeed;
        ZVector3 turnSpeed;
        CalcNewSpeed(pMat, pNewSpeed, wantedSpeed, turnSpeed);

        const float scale = FrameScale();
        std::memcpy(pNewMat, pMat, sizeof(float) * 9);
        for (int i = 0; i < 3; ++i)
        {
            pNewSpeed[i] += wantedSpeed.Get()[i] * scale;
            pNewPos[i] = pPos[i] + pNewSpeed[i] * scale;
        }
    }

    void ZMovementBase::AddGravityToSpeed(float* pSpeed, float fScale)
    {
        if (!m_pPlayer)
            return;
        pSpeed[0] += m_pPlayer->m_vGravity.x * fScale;
        pSpeed[1] += m_pPlayer->m_vGravity.y * fScale;
        pSpeed[2] += m_pPlayer->m_vGravity.z * fScale;
    }

    void ZMovementBase::CheckGroundContact(float fOldAnimPrc, float fNewAnimPrc)
    {
        m_fGroundMovementLastFrame = fOldAnimPrc;
        m_fAnimPrc = fNewAnimPrc;
    }

    bool ZMovementBase::CheckCollision(const float*, const float*, float*, float*, float*) const
    {
        return false;
    }

    bool ZMovementBase::CheckMovingSphereCollision(ZSphereImpact*, const float*, const float*, float*, float*, float*) const
    {
        return false;
    }

    bool ZMovementBase::GetActiveAnimMovement(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos) const
    {
        if (m_pPlayer && m_pPlayer->GetActiveAnimMovement(pNewMat, pNewPos))
            return true;
        std::memcpy(pNewMat, pMat, sizeof(float) * 9);
        std::memcpy(pNewPos, pPos, sizeof(float) * 3);
        return false;
    }

    Animation::Header* ZMovementBase::GetAnimHeaderFromVariation(ZAnimVariationHandle handle)
    {
        return m_pPlayer ? m_pPlayer->GetAnimHeaderFromVariation(handle, 0, 0.0f) : nullptr;
    }

    void ZMovementBase::InitAnimGroundMovement(Animation::Header* pHeader, float fFrame)
    {
        ResetMatrix(m_mGroundMovement.data);
        m_vGroundMovement.Reset();
        m_fGroundMovementLastFrame = fFrame;
        if (pHeader)
            m_vGroundMovement = pHeader->m_CycleDist;
    }

    void ZMovementBase::GetAnimGroundMovement(Animation::Header* pHeader, float fFrame, const float* pMat,
        const float* pPos, float* pNewMat, float* pNewPos, float* pMovement, bool)
    {
        std::memcpy(pNewMat, pMat, sizeof(float) * 9);
        std::memcpy(pNewPos, pPos, sizeof(float) * 3);
        ZVector3 movement;
        if (pHeader && pHeader->m_Frames > 1)
            movement = ZVector3(pHeader->m_CycleDist) * ((fFrame - m_fGroundMovementLastFrame) / (pHeader->m_Frames - 1));
        std::memcpy(pMovement, movement.Get(), sizeof(float) * 3);
        for (int i = 0; i < 3; ++i)
            pNewPos[i] += pMovement[i];
        m_fGroundMovementLastFrame = fFrame;
    }

    bool ZMovementBase::ChangeDimensions(float*, float*, const float*, const float*) const { return false; }

    ZAnimVariationHandle ZMovementBase::FindAnimHandle(const char* pszName) const
    {
        ZAnimVariationHandle handle;
        if (m_pPlayer)
            m_pPlayer->m_TemplateNames.FindAnimVariationHandle(handle, pszName);
        return handle;
    }

    float ZMovementBase::FrameScale() const
    {
        const float delta = m_fDeltaFrameTime != 0.0f ? m_fDeltaFrameTime : g_pSysInterface->DeltaFrameTime;
        return delta * 60.0f;
    }
}
