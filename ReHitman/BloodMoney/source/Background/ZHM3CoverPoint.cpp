#include <BloodMoney/Background/ZHM3CoverPoint.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/ScriptEngine/ScriptEngine.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniAssert.h>
#include <cmath>

namespace Hitman
{
    using namespace Glacier;
    namespace
    {
        ZVector3 AddScaled(const ZVector3& a, const ZVector3& b, float scale)
        {
            ZVector3 result;
            vaddscalar(result, a, b, scale);
            return result;
        }
        ZVector3 Cross(const ZVector3& a, const ZVector3& b)
        {
            ZVector3 result;
            vcross(result, a, b);
            return result;
        }
        double Dot(const ZVector3& a, const ZVector3& b)
        {
            return static_cast<double>(a.y) * b.y + static_cast<double>(a.z) * b.z + static_cast<double>(a.x) * b.x;
        }
        ZVector3 WorldPosition(ZGEOM* geom)
        {
            ZVector3 position;
            geom->GetWorldPosition(position);
            return position;
        }
        ZVector3 ThreatPosition(ZHM3CoverPoint* point, const ZVector3* position)
        {
            ZVector3 result;
            if (point->m_pThreat)
                point->m_pThreat->GetWorldPosition(result);
            else if (position)
                result = *position;
            return result;
        }
        void SendCoverUpdate(ZGEOM* owner, const sCover& cover)
        {
            struct Payload { ZVector3 position; ZVector3 facing; eDirection direction; float distance; };
            RE_VERIFY_SIZE(Payload, 0x20);
            Payload data{cover.position, cover.facing, cover.movedirection, cover.distance};
            ScriptSendCommand(owner, 0x94D, &data);
        }
    }

    ZHM3CoverPoint::ZHM3CoverPoint() : m_iType(0) {}
    void ZHM3CoverPoint::Init(const ZVector3& position, const ZVector3& directionA, const ZVector3& directionB)
    {
        m_vPosition = position;
        m_vDirectionA = directionA;
        m_vDirectionB = directionB;
        m_pOwner = nullptr;
        m_pThreat = nullptr;
    }
    bool ZHM3CoverPoint::InPositiveHalfPlane(const ZVector3& point, const ZVector3& origin, const ZVector3& normal)
    {
        auto direction = point - origin;
        vnorm(direction);
        return Dot(direction, normal) >= -0.05f;
    }
    bool ZHM3CoverPoint::IsCover(const ZVector3& threat)
    {
        const bool first = InPositiveHalfPlane(threat, m_vPosition, m_vDirectionA);
        const bool second = InPositiveHalfPlane(threat, m_vPosition, m_vDirectionB);
        return first && second;
    }
    float ZHM3CoverPoint::GetQuality(const ZVector3& threat)
    {
        const bool first = InPositiveHalfPlane(threat, m_vPosition, m_vDirectionA);
        const bool second = InPositiveHalfPlane(threat, m_vPosition, m_vDirectionB);
        if (!first || !second)
            return -1.0f;
        const auto direction = threat - m_vPosition;
        double height = std::fabs(static_cast<double>(m_vPosition.y) - threat.y);
        if (height < 200.0)
            height = 1.0;
        const double a = Dot(direction, m_vDirectionA);
        const double b = Dot(direction, m_vDirectionB);
        return static_cast<float>(1.0 - std::fabs(a - b) / (b + a) / height);
    }
    void ZHM3CoverPoint::CheckCover()
    {
        if (m_pThreat)
        {
            const auto threat = WorldPosition(m_pThreat);
            const bool cover = IsCover(threat);
            if (GetQuality(threat) < 0.1 || !cover)
                ScriptSendCommand(m_pOwner, 2379, nullptr);
        }
    }
    // The PC base entries at slots 3 and 6 are no-ops (0x6F7540 / 0x43E3B0).
    void ZHM3CoverPoint::GetPissPosDir(ZREF, sCover&) {}
    void ZHM3CoverPoint::GetIntermediatePos(const ZVector3&, const ZVector3&, float, ZVector3&) {}
    void ZHM3CoverPoint::GetCoverPosDir(sCover& cover, const ZVector3* position)
    {
        const auto threat = ThreatPosition(this, position);
        cover.position = m_vPosition;
        cover.facing = threat - m_vPosition;
        cover.facing.y = 0.0f;
        vnorm(cover.facing);
        cover.movedirection = eDirection_DOWN;
        cover.distance = 0.0f;
    }
    void ZHM3CoverPoint::GetShootPosDir(sCover& cover, const ZVector3* position, bool)
    {
        const auto threat = ThreatPosition(this, position);
        cover.position = m_vPosition;
        cover.facing = threat - m_vPosition;
        cover.facing.y = 0.0f;
        vnorm(cover.facing);
        cover.movedirection = eDirection_UP;
        cover.distance = 0.0f;
    }
    bool ZHM3CoverPoint::IsCoverBetween(const ZVector3& actor, const ZVector3& threat)
    {
        auto toCover = m_vPosition - actor;
        auto toThreat = threat - actor;
        auto fromThreat = m_vPosition - threat;
        const float coverDistance = vnorm(toCover);
        if (vnorm(toThreat) >= coverDistance && Dot(toCover, toThreat) > 0.2)
        {
            vnorm(fromThreat);
            if (Dot(fromThreat, toThreat) <= -0.1)
                return true;
        }
        return false;
    }
    bool ZHM3CoverPoint::IsCoverAwayFromThreat(const ZVector3& actor, const ZVector3& threat)
    {
        return Dot(m_vPosition - actor, threat - actor) <= 0.0;
    }
    bool ZHM3CoverPoint::IsCoverFlankingThreat(const ZVector3& actor, const ZVector3& threat, ZGEOM* target)
    {
        auto toCover = m_vPosition - threat;
        ZVector3 forward;
        if (target)
        {
            ZMat3x3 matrix;
            ZVector3 position;
            target->GetRootTM(matrix, position);
            forward = ZVector3(matrix.data);
        }
        else
        {
            forward = actor - threat;
            vnorm(forward);
        }
        vnorm(toCover);
        const double dot = Dot(toCover, forward);
        return dot > -0.4f && dot < 0.4f;
    }
    bool ZHM3CoverPoint::IsCoverFree() const { return !m_pOwner; }
    int ZHM3CoverPoint::GetCoverType() const { return m_iType; }
    void ZHM3CoverPoint::OccupyCover(ZGEOM* owner, ZGEOM* threat)
    {
        ZASSERT(!m_pOwner);
        m_pOwner = owner;
        m_pThreat = threat;
    }
    void ZHM3CoverPoint::ReleaseCover() { m_pOwner = nullptr; m_pThreat = nullptr; }

    ZHM3LowCover::ZHM3LowCover() { m_iType = 1; }
    void ZHM3LowCover::GetShootPosDir(sCover& cover, const ZVector3* threat, bool alternate)
    {
        ZHM3CoverPoint::GetShootPosDir(cover, threat, alternate);
        cover.movedirection = eDirection_DOWN;
    }

    ZHM3CoverCorner::ZHM3CoverCorner() { m_iType = 3; }
    void ZHM3CoverCorner::Init(const ZVector3& position, const ZVector3& directionA, const ZVector3& directionB, eCornerType type)
    {
        ZHM3CoverPoint::Init(position, directionA, directionB);
        m_eCornerType = type;
    }
    bool ZHM3CoverCorner::IsCover(const ZVector3& threat)
    {
        const bool first = InPositiveHalfPlane(threat, m_vPosition, m_vDirectionA);
        const bool second = InPositiveHalfPlane(threat, m_vPosition, m_vDirectionB);
        if (m_eCornerType == TYPE_0)
            return first != second;
        if (m_eCornerType == TYPE_1)
            return !first;
        return !second;
    }
    float ZHM3CoverCorner::GetQuality(const ZVector3& threat)
    {
        auto direction = threat - m_vPosition;
        vnorm(direction);
        const auto& normal = InPositiveHalfPlane(threat, m_vPosition, m_vDirectionA) ? m_vDirectionA : m_vDirectionB;
        double height = std::fabs(static_cast<double>(m_vPosition.y) - threat.y);
        if (height < 200.0)
            height = 1.0;
        return static_cast<float>((1.0 - Dot(direction, normal)) / height);
    }
    void ZHM3CoverCorner::CheckCover()
    {
        if (!m_pThreat)
            return;
        const auto threat = WorldPosition(m_pThreat);
        const bool valid = IsCover(threat);
        const double quality = GetQuality(threat);
        if (quality >= 0.1 && valid)
        {
            if (quality <= 1.2)
            {
                sCover cover;
                GetCoverPosDir(cover, nullptr);
                if (vdist(WorldPosition(m_pOwner), cover.position) > 10.0f)
                    SendCoverUpdate(m_pOwner, cover);
            }
            else
                ScriptSendCommand(m_pOwner, 2380, nullptr);
        }
        else
            ScriptSendCommand(m_pOwner, 2379, nullptr);
    }
    void ZHM3CoverCorner::GetPissPosDir(ZREF, sCover& cover)
    {
        auto direction = m_vDirectionA + m_vDirectionB;
        vnorm(direction);
        cover.position = AddScaled(m_vPosition, direction, 35.0f);
        cover.facing = Cross(ZVector3(0.0f, 1.0f, 0.0f), direction);
    }
    void ZHM3CoverCorner::GetCoverPosDir(sCover& cover, const ZVector3* position)
    {
        const auto threat = ThreatPosition(this, position);
        const bool first = InPositiveHalfPlane(threat, m_vPosition, m_vDirectionA);
        auto towards = threat - m_vPosition;
        towards.y = 0.0f;
        vnorm(towards);
        auto normal = first ? m_vDirectionA : m_vDirectionB;
        const auto other = first ? m_vDirectionB : m_vDirectionA;
        auto cross = Cross(normal, towards);
        normal = Cross(towards, cross);
        vnorm(normal);
        cover.position = other - normal;
        vnorm(cover.position);
        cover.position = AddScaled(m_vPosition, cover.position, 70.0f);
        const double projection = Dot(cover.position - m_vPosition, other);
        if (projection < 30.0)
            cover.position = AddScaled(cover.position, other, static_cast<float>(30.0 - projection));
        cover.facing = m_vPosition - cover.position;
        cover.facing.y = 0.0f;
        vnorm(cover.facing);
        if (m_pOwner)
        {
            const auto delta = cover.position - WorldPosition(m_pOwner);
            cross = Cross(delta, cover.facing);
            cover.movedirection = cross.y < 0.0f ? eDirection_RIGHT : eDirection_LEFT;
            cover.distance = vlen(delta);
        }
    }
    void ZHM3CoverCorner::GetShootPosDir(sCover& cover, const ZVector3* position, bool alternate)
    {
        const auto threat = ThreatPosition(this, position);
        const auto owner = WorldPosition(m_pOwner);
        const bool first = InPositiveHalfPlane(threat, m_vPosition, m_vDirectionA);
        auto towards = threat - m_vPosition;
        towards.y = 0.0f;
        vnorm(towards);
        auto normal = first ? m_vDirectionA : m_vDirectionB;
        auto cross = Cross(normal, towards);
        normal = Cross(towards, cross);
        vnorm(normal);
        cover.position = AddScaled(m_vPosition, towards, -70.0f);
        cover.position = AddScaled(cover.position, normal, 10.0f);
        cover.facing = threat - cover.position;
        cover.facing.y = 0.0f;
        vnorm(cover.facing);
        const auto delta = cover.position - owner;
        cross = Cross(delta, cover.facing);
        cover.distance = vlen(delta);
        if (cross.y >= 0.0f)
        {
            cover.position = AddScaled(cover.position, normal, 40.0f);
            cover.movedirection = eDirection_LEFT;
        }
        else
        {
            cover.movedirection = eDirection_RIGHT;
            if (alternate)
                cover.position = AddScaled(cover.position, normal, -10.0f);
        }
    }
    void ZHM3CoverCorner::GetIntermediatePos(const ZVector3& start, const ZVector3& target, float distance, ZVector3& result)
    {
        float length = vdist(start, target);
        if (length < distance)
            result = target;
        else
        {
            for (int i = 0; i < 5 && length > distance + 1.0f; ++i)
            {
                result = AddScaled(start, target - start, distance / length);
                auto radial = result - m_vPosition;
                vsetlen(radial, 70.0f);
                result = m_vPosition + radial;
                length = vdist(result, start);
            }
        }
    }

    ZHM3CylindricalCover::ZHM3CylindricalCover() { m_iType = 2; }
    void ZHM3CylindricalCover::Init(const ZVector3& position, float radius)
    {
        m_vPosition = position;
        m_fRadius = radius;
        m_pOwner = nullptr;
        m_pThreat = nullptr;
    }
    bool ZHM3CylindricalCover::IsCover(const ZVector3&) { return true; }
    float ZHM3CylindricalCover::GetQuality(const ZVector3& threat)
    {
        double height = std::fabs(static_cast<double>(m_vPosition.y) - threat.y);
        if (height < 200.0)
            height = 1.0;
        return static_cast<float>(1.0 / height);
    }
    void ZHM3CylindricalCover::CheckCover()
    {
        if (m_pThreat)
        {
            const auto owner = WorldPosition(m_pOwner);
            sCover cover;
            GetCoverPosDir(cover, nullptr);
            if (vdist(owner, cover.position) > 10.0f)
                SendCoverUpdate(m_pOwner, cover);
        }
    }
    bool ZHM3CylindricalCover::ShootIntoGround(ZVector3& position)
    {
        COLI collision;
        collision.lp = position;
        collision.ln = ZVector3(0.0f, -100.0f, 0.0f);
        collision.lp -= collision.ln;
        vscalar(collision.ln, 3.0f);
        collision.m_bBothSides = true;
        if (!g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(&collision, GT_StdObjs, 2, -1, true, false))
            return false;
        position = collision.cp;
        return true;
    }
    void ZHM3CylindricalCover::GetCoverPlanes(const ZVector3& threat, ZVector3 (&points)[2], ZVector3 (&normals)[2])
    {
        auto towards = m_vPosition - threat;
        towards.y = 0.0f;
        const double distance = vnorm(towards);
        const double radiusSquared = static_cast<double>(m_fRadius) * m_fRadius;
        const float offset = static_cast<float>(m_fRadius / std::sqrt(distance * distance - radiusSquared) * distance);
        const ZVector3 up(0.0f, 1.0f, 0.0f);
        auto tangent = Cross(up, towards);
        vnorm(tangent);
        vscalar(tangent, offset);
        points[0] = m_vPosition + tangent;
        points[1] = AddScaled(m_vPosition, tangent, -1.0f);
        points[0].y = 0.0f;
        points[1].y = 0.0f;
        normals[0] = Cross(points[0] - threat, up);
        normals[1] = Cross(up, points[1] - threat);
        vnorm(normals[0]);
        vnorm(normals[1]);
    }
    void ZHM3CylindricalCover::GetPissPosDir(ZREF actor, sCover& cover)
    {
        ZVector3 position;
        ZGEOM::RefToPtr(actor)->GetRootPoint(position);
        auto direction = position - m_vPosition;
        vnorm(direction);
        cover.position = AddScaled(m_vPosition, direction, 35.0f);
        cover.facing = Cross(ZVector3(0.0f, 1.0f, 0.0f), direction);
    }
    void ZHM3CylindricalCover::GetCoverPosDir(sCover& cover, const ZVector3* position)
    {
        const auto threat = ThreatPosition(this, position);
        auto direction = m_vPosition - threat;
        direction.y = 0.0f;
        vnorm(direction);
        vscalar(cover.facing, direction, -1.0f);
        cover.position = AddScaled(m_vPosition, direction, m_fRadius + 70.0f);
        ShootIntoGround(cover.position);
        if (m_pOwner)
        {
            const auto owner = WorldPosition(m_pOwner);
            auto delta = cover.position - owner;
            cover.distance = vdist(cover.position, owner);
            delta = Cross(delta, cover.facing);
            cover.movedirection = delta.y < 0.0f ? eDirection_RIGHT : eDirection_LEFT;
        }
    }
    void ZHM3CylindricalCover::GetShootPosDir(sCover& cover, const ZVector3* position, bool alternate)
    {
        const auto threat = ThreatPosition(this, position);
        const auto owner = WorldPosition(m_pOwner);
        ZVector3 points[2], normals[2];
        GetCoverPlanes(threat, points, normals);
        const double first = Dot(normals[0], owner - points[0]);
        double second = Dot(normals[1], owner - points[1]);
        if (first >= second)
        {
            if (!alternate)
                second += 30.0;
            cover.position = AddScaled(owner, normals[1], static_cast<float>(-second));
            cover.movedirection = eDirection_RIGHT;
        }
        else
        {
            cover.position = AddScaled(owner, normals[0], static_cast<float>(-(first + 50.0)));
            cover.movedirection = eDirection_LEFT;
        }
        auto radial = m_vPosition - cover.position;
        radial.y = 0.0f;
        const double length = std::sqrt(static_cast<double>(radial.z) * radial.z + static_cast<double>(radial.x) * radial.x);
        cover.position = AddScaled(cover.position, radial, static_cast<float>((length - (m_fRadius + 70.0f)) / length));
        cover.distance = vdist(owner, cover.position);
        cover.facing = threat - cover.position;
        cover.facing.y = 0.0f;
        vnorm(cover.facing);
    }
    void ZHM3CylindricalCover::GetIntermediatePos(const ZVector3& start, const ZVector3& target, float distance, ZVector3& result)
    {
        float length = vdist(start, target);
        result = target;
        if (length >= distance)
        {
            const ZVector3 center(m_vPosition.x, start.y, m_vPosition.z);
            for (int i = 0; i < 10 && length > distance + 5.0f; ++i)
            {
                result = AddScaled(start, result - start, distance / length);
                auto radial = result - center;
                const float radius = m_fRadius + 70.0f;
                if (vlen(radial) < radius)
                    vsetlen(radial, radius);
                result = center + radial;
                length = vdist(result, start);
            }
        }
    }
}
