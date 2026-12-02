#include <Glacier/Vehicle/PathMover.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>

namespace Glacier
{
    // PC 0x598860.
    void PathMover::TempStop(float distance)
    {
        double acceleration = 1.0e38f;
        if (distance > 0.0001220703125f)
        {
            const float speed = -m_fSpd;
            acceleration = static_cast<double>(speed) * speed / distance * 0.5;
        }

        if (!m_bTempStop || acceleration >= std::fabs(m_fAcc))
        {
            m_fTargetSpd = 0.0f;
            m_fAcc = static_cast<float>(std::fabs(acceleration));
            if (m_fSpd > 0.0f)
                m_fAcc = -m_fAcc;
            if (!m_bTempStop)
                m_fTempStopStartTim = static_cast<float>(g_pSysInterface->FrameTime);
            m_bTempStop = true;
            m_Audio.PlaySound_Stop();
        }
    }

    // PC 0x598920 (shared tail of CheckForStop; SI tail-jumps here).
    void PathMover::Continue_()
    {
        m_fTargetSpd = m_fDefaultSpd;
        m_fAcc = std::fabs(m_fDefaultAcc);
        if (m_fTargetSpd < m_fSpd)
            m_fAcc = -m_fAcc;
        m_eMoveState = eMovingToDest;
        m_bTempStop = false;
        m_Audio.PlaySound_Running();
    }
}
