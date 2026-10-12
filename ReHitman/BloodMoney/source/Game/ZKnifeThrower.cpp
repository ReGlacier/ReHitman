#include <BloodMoney/Game/ZKnifeThrower.h>

#include <Glacier/ZUniAssert.h>

#include <cmath>

namespace Hitman
{
    // PC 0x5BEC60
    void ZKnifeThrower::InitializeThrow(const Glacier::ZVector3& vTarget)
    {
        ZASSERT(m_pBaseGeom != nullptr);
        if (!m_pBaseGeom)
            return;

        Glacier::ZGEOM* pKnife = GetGeom();

        Glacier::ZVector3 vStart;
        pKnife->GetRootPoint(vStart);

        m_vTarget = vTarget;
        m_vStartPos = vStart;
        m_vDirection = vTarget - vStart;
        Glacier::vnorm(m_vDirection.Get());

        const Glacier::ZVector3 vWorldUp(0.0f, 1.0f, 0.0f);
        Glacier::ZVector3 vSide;
        Glacier::vcross(vSide.Get(), vWorldUp.Get(), m_vDirection.Get());

        Glacier::ZVector3 vUp;
        Glacier::vcross(vUp.Get(), m_vDirection.Get(), vSide.Get());

        Glacier::ZMat3x3 mRoot;
        Glacier::vcpy(&mRoot.data[0], m_vDirection.Get());
        Glacier::vcpy(&mRoot.data[3], vUp.Get());
        Glacier::vcpy(&mRoot.data[6], vSide.Get());
        pKnife->SetRootTM(mRoot, vStart);

        float fTrajectory = Glacier::vdist(vStart.Get(), vTarget.Get()) * 9.8100004f * 0.000004f;
        if (fTrajectory > 1.0f)
            fTrajectory = 1.0f;
        m_fMoveStep = 0.0f;
        m_fMoveAngle = std::asin(fTrajectory) * 0.5f;
    }
}