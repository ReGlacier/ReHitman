#include <Glacier/GameBase/Movement/ZMovementGuide.h>

#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/Geom/ZSHAPE.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <cmath>
#include <cstring>

namespace Glacier
{
    STATIC_CLASS_VAR_IMPL_EZ(ZMovementGuide, RTP::ZPropertyInfo, Info,
            (RTP::ZPropertyInfo{nullptr, &ZMovementBaseMove::Info, "ZMovementGuide"}));

    ZMovementGuide::ZMovementGuide(ZPlayer* pPlayer, uint32_t lType)
        : ZMovementBaseMove(pPlayer, lType)
        , m_fGuideParameter(0.0f)
        , m_pGuideGeom(nullptr)
        , m_pGuideList(nullptr)
        , m_vGuideTransition{}
        , m_ClimbLadder{}
        , m_fGuideSide(-1.0f)
        , m_bGuiding(false)
        , m_bGuideLeft(false)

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
        m_pGuideList = static_cast<ZLIST*>(ZROOT->FindGeom("T1GuideList", nullptr));
    }

    bool ZMovementGuide::TerminateControl(bool)
    {
        // PC 0x524F70.
        m_pGuideGeom = nullptr;
        m_pPlayer->m_CurrentStatus &= ~0x00400000u;
        return true;
    }

    bool ZMovementGuide::WantControl(const float* mat, const float* pos, const float* speed)
    {
        // PC 0x525940. This override must not invoke the base-move grace-period test.
        if (m_pGuideGeom)
            return true;
        if (speed[0] * speed[0] + speed[2] * speed[2] < 0.00012207031f || !m_pGuideList)
            return false;
        ZVector3 center{pos};
        center.y -= m_pPlayer->m_vCenterSize.y;
        m_bGuideAligned = false;
        if (!m_pGuideList->m_pZList)
            return false;
        RefRun run;
        m_pGuideList->m_pZList->RunInitNxtRef(&run);
        for (uint32_t ref = m_pGuideList->m_pZList->RunNxtRef(&run); run;
            ref = m_pGuideList->m_pZList->RunNxtRef(&run))
        {
            auto* guide = static_cast<ZSHAPE*>(ZGEOM::RefToPtr(ref));
            ZVector3 point = center;
            point.y += 105.0f;
            guide->GetLocalPoint(point);
            ZVector3 offset = point - guide->BaseGeom()->m_vCen;
            const auto size = guide->BaseGeom()->m_vSize;
            float boundDistance = std::fabs(offset.x) - size.x;
            if (std::fabs(offset.y) - size.y > boundDistance) boundDistance = std::fabs(offset.y) - size.y;
            if (std::fabs(offset.z) - size.z > boundDistance) boundDistance = std::fabs(offset.z) - size.z;
            if (boundDistance > 50.0f)
                continue;
            auto* prims = g_pRenderDll->m_pPrimControl;
            const uint32_t count = *prims->GetPrimSplineIndices(guide->BaseGeom()->m_lPrim);
            const float* vertices = prims->GetPrimSplineVertices(guide->BaseGeom()->m_lPrim);
            ZVector3 nearest[2], world[2];
            uint32_t segments[2]{0, count - 2};
            uint32_t eligible = 0;
            for (int end = 0; end != 2; ++end)
            {
                // PC 0x4F9250 / 0x4F8C90 / 0x4E1980: endpoint segment, ten midpoint refinements.
                float control[4][3];
                std::memcpy(control, vertices + segments[end] * 9, sizeof(control));
                ParametricCurve curve;
                curve.DefineBezier(&control[0], &control[1], &control[2], &control[3], 0.1f);
                float lower = 0.0f, upper = 1.0f;
                for (int iteration = 0; iteration != 10; ++iteration)
                {
                    float a[3], b[3];
                    curve.GetSplinePos(&a, lower);
                    curve.GetSplinePos(&b, upper);
                    const ZVector3 da = ZVector3(a) - point;
                    const ZVector3 db = ZVector3(b) - point;
                    const float alen = da.x * da.x + da.y * da.y + da.z * da.z;
                    const float blen = db.x * db.x + db.y * db.y + db.z * db.z;
                    if (blen <= alen) lower = (lower + upper) * 0.5f;
                    else upper = (lower + upper) * 0.5f;
                }
                float sampled[3];
                curve.GetSplinePos(&sampled, (lower + upper) * 0.5f);
                nearest[end] = sampled;
                world[end] = nearest[end];
                guide->GetRootPoint(world[end]);
                if ((nearest[end] - point).Length() < 50.0f)
                    eligible |= 1u << end;
            }
            const int upperEnd = world[1].y > world[0].y ? 1 : 0;
            for (int end = 0; end != 2; ++end)
            {
                if (!(eligible & (1u << end)))
                    continue;
                ZVector3 distance = world[end] - center;
                distance.y = 0.0f;
                if (distance.x * speed[0] + distance.z * speed[2] < 0.0f)
                    continue;
                float tangent[3];
                guide->m_S.GetSplineVelocity(&tangent, static_cast<float>(end));
                ZVector3 forward{tangent};
                guide->GetRootVect(forward);
                if (end == 0) vneg(forward);
                vnorm(forward);
                float facing = forward.x * mat[0] + forward.y * mat[1] + forward.z * mat[2];
                if (upperEnd != end && facing <= 0.0f)
                    continue;
                const uint32_t status = m_pPlayer->m_CurrentStatus;
                if (!(status & 3u))
                {
                    if (upperEnd != end)
                        continue;
                    facing = -1.0f;
                }
                m_bGuideAligned = false;
                m_bWallLeft = false;
                m_bWallRight = false;
                m_vGuideOffset = forward;
                if (upperEnd == end)
                {
                    if (facing <= 0.0f) vneg(m_vGuideOffset);
                    else m_bGuideAligned = true;
                }
                if (!(status & 3u))
                {
                    if (status & 8u) m_bWallLeft = true;
                    else if (status & 0x10u) m_bWallRight = true;
                }
                m_pGuideGeom = guide;
                // PC 0x4F93C0 passes null for local-time output to 0x4E1980.
                // Disassembly confirms the returned local component is the literal zero.
                m_fGuideParameter = static_cast<float>(segments[end]) / static_cast<float>(count - 1);
                float sampled[3];
                guide->m_S.GetSplinePos(&sampled, m_fGuideParameter);
                ZVector3 attachment{sampled};
                guide->GetRootPoint(attachment);
                attachment.y -= 105.0f;
                m_vGuideTransition = center - attachment;
                m_bGuideLeft = false;
                return true;
            }
        }
        return false;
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

    bool ZMovementGuide::DisableUpperBody() { return true; }
    bool ZMovementGuide::DisableHeadDirection() { return true; }

    void ZMovementGuide::CalcNewSpeed(const float* pMat, const float* pSpeed, float* pWantedSpeed, float* pTurnSpeed)
    {
        ZMovementBaseMove::CalcNewSpeed(pMat, pSpeed, pWantedSpeed, pTurnSpeed);
        if (!m_bGuiding)
            return;
        const float side = m_fGuideSide < 0.0f ? -1.0f : 1.0f;
        pTurnSpeed[1] = side * 0.087266468f;
    }
}
