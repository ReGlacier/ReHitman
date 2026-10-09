#include <BloodMoney/Game/Doors/CSwingDoorAnim.h>

#include <Glacier/Geom/ZBaseGeom.h>

#include <cmath>

namespace Hitman
{
    namespace
    {
        constexpr float Pi = 3.1415927f;
        constexpr float HalfPi = 1.5707964f;
        constexpr float QuarterPi = 0.78539819f;
    }

    CSwingDoorAnim::CSwingDoorAnim(
        Glacier::ZBaseGeom* collision,
        Glacier::ZBaseGeom* base,
        const Glacier::ZVector3& direction)
        : CDoorAnim(collision, base)
        , m_mStart()
        , m_bReverse(false)
    {
        m_pBase->GetLocalMat(m_mStart);

        Glacier::ZVector3 side;
        Glacier::vcross(side, m_pBase->m_vPos, direction);
        m_pBase->GetRootVect(side);
        m_bReverse = side.y < 0.0f;
    }

    float CSwingDoorAnim::GetAnimationTime() const
    {
        return 0.60000002f;
    }

    float CSwingDoorAnim::CheckAnimate(float oldTime, float newTime)
    {
        Glacier::ZMat3x3 oldMat;
        Glacier::ZMat3x3 newMat;
        GetMatForTime(oldMat, oldTime);
        GetMatForTime(newMat, newTime);

        const float movement = CheckMovement(oldMat, m_pBase->m_vPos, newMat, m_pBase->m_vPos);
        return movement >= 1.0f ? newTime : oldTime + movement * (newTime - oldTime);
    }

    void CSwingDoorAnim::Animate(float time)
    {
        Glacier::ZMat3x3 mat;
        GetMatForTime(mat, time);
        m_pBase->SetMat(mat);
        m_pBase->SetControl(0x01000000, 0);
    }

    void CSwingDoorAnim::GetMatForTime(Glacier::ZMat3x3& mat, float time) const
    {
        if (m_bReverse)
            time = -time;

        float angle = (std::sin(time * Pi - HalfPi) + 1.0f) * QuarterPi;
        if (time < 0.0f)
            angle = -angle;

        mat = m_mStart;
        const Glacier::ZVector3 rotation(0.0f, angle, 0.0f);
        Glacier::vrot(&mat.data[6], rotation);
        Glacier::vrot(&mat.data[3], rotation);
        Glacier::vrot(&mat.data[0], rotation);
    }
}
