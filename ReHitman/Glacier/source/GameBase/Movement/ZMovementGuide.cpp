#include <Glacier/GameBase/Movement/ZMovementGuide.h>

#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/System/ZSysInterface.h>

namespace Glacier
{
    RTP::ZPropertyInfo ZMovementGuide::Info{nullptr, &ZMovementBaseMove::Info, "ZMovementGuide"};

    ZMovementGuide::ZMovementGuide(ZPlayer* pPlayer, uint32_t lType)
        : ZMovementBaseMove(pPlayer, lType)
        , m_fGuideParameter(0.0f)
        , m_pGuideGeom(nullptr)
        , m_pGuideList(nullptr)
        , m_GuideData{}
        , m_ClimbLadder{}
        , m_fGuideSide(-1.0f)
        , m_bGuiding(false)
        , m_bGuideLeft(false)
        , m_bGuideRight(false)
        , m_bGuideReserved(false)
        , m_vGuideOffset{}
        , m_bWallLeft(false)
        , m_bWallRight(false)
        , m_bGuideReverse(false)
        , m_bGuideAligned(false)
    {
        m_ClimbLadder.m_hAnim.iIndex = -1;
    }

    ZMovementGuide::~ZMovementGuide() = default;

    const RTP::ZPropertyInfo& ZMovementGuide::GetProperties() const { return Info; }

    void ZMovementGuide::ClassInit2()
    {
        m_pGuideList = ZROOT ? ZROOT->FindGeom("T1GuideList", nullptr) : nullptr;
    }

    void ZMovementGuide::TerminateControl(bool)
    {
        m_bGuiding = false;
        m_pGuideGeom = nullptr;
        if (m_pPlayer)
            m_pPlayer->m_CurrentStatus &= ~0x00400000u;
    }

    void ZMovementGuide::WantControl(const float* pMat, const float* pPos, const float* pSpeed)
    {
        ZMovementBaseMove::WantControl(pMat, pPos, pSpeed);
        m_bGuiding = true;
        m_vGuideOffset.Reset();
    }

    void ZMovementGuide::GotControl()
    {
        if (m_pPlayer)
            m_pPlayer->m_CurrentStatus |= 0x00400000u;
    }

    void ZMovementGuide::Move(const float* pMat, const float* pPos, float* pNewMat, float* pNewPos, float* pNewSpeed)
    {
        ZMovementBaseMove::Move(pMat, pPos, pNewMat, pNewPos, pNewSpeed);
        if (!m_bGuiding)
            return;
        pNewPos[0] += m_vGuideOffset.x;
        pNewPos[1] += m_vGuideOffset.y;
        pNewPos[2] += m_vGuideOffset.z;
    }

    void ZMovementGuide::GetAnims()
    {
        ZMovementBaseMove::GetAnims();
        m_ClimbLadder.m_hAnim = FindAnimHandle("Climb_Ladder");
        m_ClimbLadder.m_pHeader = m_ClimbLadder.m_hAnim.IsValid()
            ? GetAnimHeaderFromVariation(m_ClimbLadder.m_hAnim) : nullptr;
        m_ClimbLadder.SetAnimProperties();
    }

    float ZMovementGuide::GetActiveAnim(Animation::Header** ppHeader, const float* pMat, const float* pPos,
        const float* pSpeed, const float* pWantedSpeed, int& lMode)
    {
        if (m_bGuiding && m_ClimbLadder.m_pHeader)
        {
            *ppHeader = m_ClimbLadder.m_pHeader;
            lMode = 0;
            return m_fAnimPrc;
        }
        return ZMovementBaseMove::GetActiveAnim(ppHeader, pMat, pPos, pSpeed, pWantedSpeed, lMode);
    }

    void ZMovementGuide::DisableUpperBody() {}
    void ZMovementGuide::DisableHeadDirection() {}

    void ZMovementGuide::CalcNewSpeed(const float* pMat, const float* pSpeed, float* pWantedSpeed, float* pTurnSpeed)
    {
        ZMovementBaseMove::CalcNewSpeed(pMat, pSpeed, pWantedSpeed, pTurnSpeed);
        if (!m_bGuiding)
            return;
        const float side = m_fGuideSide < 0.0f ? -1.0f : 1.0f;
        pTurnSpeed[1] = side * 0.087266468f;
    }
}
