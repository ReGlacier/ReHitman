#include <BloodMoney/Game/Doors/CDoorAnim.h>

#include <Glacier/Data/ZGameData.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZGROUP.h>

namespace
{
    constexpr float kInterpolationEpsilon = 0.00012207031f;

    void InterpolateVector(float* result, const float* from, const float* to, float t)
    {
        result[0] = from[0] + (to[0] - from[0]) * t;
        result[1] = from[1] + (to[1] - from[1]) * t;
        result[2] = from[2] + (to[2] - from[2]) * t;
    }

    void InterpolateMatrix(
        Glacier::ZMat3x3& result,
        const Glacier::ZMat3x3& from,
        const Glacier::ZMat3x3& to,
        float t)
    {
        if (t < kInterpolationEpsilon)
        {
            result = from.data;
            return;
        }

        if (t > 1.0f - kInterpolationEpsilon)
        {
            result = to.data;
            return;
        }

        if (Glacier::vdot(from.data, to.data) > 0.0f
            && Glacier::vdot(from.data + 3, to.data + 3) > 0.0f)
        {
            InterpolateVector(result.data, from.data, to.data, t);
            InterpolateVector(result.data + 3, from.data + 3, to.data + 3, t);
            Glacier::vcross(result.data + 6, result.data + 3, result.data);
            Glacier::vnorm(result.data + 6);
            Glacier::vnorm(result.data + 3);
            Glacier::vcross(result.data, result.data + 6, result.data + 3);
            return;
        }

        const float fromLength = Glacier::vlen(from.data);
        const float toLength = Glacier::vlen(to.data);
        float dot = 1.0f;
        if (fromLength >= kInterpolationEpsilon && toLength >= kInterpolationEpsilon)
            dot = Glacier::vdot(from.data, to.data) / (fromLength * toLength);
        dot = (std::max)(-1.0f, (std::min)(1.0f, dot));
        Glacier::vangpul(result.data, from.data, to.data, std::acos(dot) * t);

        InterpolateVector(result.data + 3, from.data + 3, to.data + 3, t);
        if (Glacier::vnorm(result.data) < kInterpolationEpsilon
            || Glacier::vnorm(result.data + 3) < kInterpolationEpsilon)
        {
            result = from.data;
            return;
        }

        Glacier::vcross(result.data + 6, result.data + 3, result.data);
        if (Glacier::vnorm(result.data + 6) < kInterpolationEpsilon)
        {
            result = from.data;
            return;
        }

        Glacier::vcross(result.data + 3, result.data, result.data + 6);
    }
}

namespace Hitman
{
    CDoorAnim::CDoorAnim(Glacier::ZBaseGeom* collision, Glacier::ZBaseGeom* base)
        : m_pCollision(collision)
        , m_pBase(base)
    {
        m_pBase->GetGeom()->SetMoving(true);
    }

    float CDoorAnim::CheckMovement(
        const Glacier::ZMat3x3& oldMat,
        const Glacier::ZVector3& oldPos,
        Glacier::ZMat3x3& newMat,
        Glacier::ZVector3& newPos)
    {
        if (oldMat == newMat && oldPos == newPos)
            return 1.0f;

        Glacier::ZPlayer* player = Glacier::g_pGameData->GetPlayer(0);
        if (!player)
            return 1.0f;

        Glacier::ZMat3x3 playerMat;
        Glacier::ZVector3 playerPos;
        player->GetCenterMatPos(playerMat, playerPos);

        Glacier::ZVector3 rootPos = newPos;
        m_pBase->GetRootPoint(rootPos);
        if (Glacier::vdist(rootPos, playerPos) > m_pCollision->Radius() + 500.0f)
            return 1.0f;

        Glacier::ZMoveNotify notify;
        notify.m_bDeny = false;
        notify.m_pBaseGeom = m_pCollision;
        notify.m_fWeight = 0.0f;
        notify.m_m0 = oldMat.data;
        notify.m_p0 = oldPos;
        notify.m_m1 = newMat.data;
        notify.m_p1 = newPos;

        if (m_pBase->IsDerivedFrom<Glacier::ZGROUP>())
        {
            ZASSERT(m_pCollision->Parent() == m_pBase);

            Glacier::ZMat3x3 savedMat;
            Glacier::ZVector3 savedPos;
            m_pBase->GetMatPos(savedMat, savedPos);

            m_pBase->SetMatPos(oldMat, oldPos);
            m_pCollision->GetMatPos(notify.m_m0, notify.m_p0);
            m_pBase->SetMatPos(newMat, newPos);
            m_pCollision->GetMatPos(notify.m_m1, notify.m_p1);
            m_pBase->SetMatPos(savedMat, savedPos);
        }
        else
        {
            ZASSERT(m_pCollision == m_pBase);
        }

        m_pCollision->GetSize(notify.m_vSize);
        notify.m_fWeight = Glacier::vdist(notify.m_p0, notify.m_p1);

        ZASSERT(static_cast<bool>(m_msgMoveModify));
        player->SendCommand(
            static_cast<Glacier::ZMSGID>(m_msgMoveModify),
            &notify,
            m_pCollision->GetGeom());

        if (!notify.m_bDeny)
            return 1.0f;

        InterpolateVector(newPos, oldPos, newPos, notify.m_t);
        InterpolateMatrix(newMat, oldMat, newMat, notify.m_t);
        return notify.m_t;
    }

    STATIC_CLASS_VAR_IMPL(CDoorAnim, Glacier::ZMessageResolver, m_msgMoveModify,
        0x009ADD60, {"MSG_MOVEMODIFY"});
}
