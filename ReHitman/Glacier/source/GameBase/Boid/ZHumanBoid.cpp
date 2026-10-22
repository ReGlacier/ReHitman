#include <Glacier/GameBase/Boid/ZHumanBoid.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/PF4/ZDynamicObstacle.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/ZMessageResolver.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>


namespace Glacier
{
    namespace
    {
        float Distance2D(const ZVector3& a, const ZVector3& b)
        {
            const float dx = a.x - b.x;
            const float dz = a.z - b.z;
            return sqrt(dx * dx + dz * dz);
        }

        float Distance2DSq(const ZVector3& a, const ZVector3& b)
        {
            const float dx = a.x - b.x;
            const float dz = a.z - b.z;
            return dx * dx + dz * dz;
        }

        float Normalize2D(ZVector3& value)
        {
            const float length = std::sqrt(value.x * value.x + value.z * value.z);
            if (length > 0.0f)
            {
                value.x /= length;
                value.y = 0.0f;
                value.z /= length;
            }
            return length;
        }

        float MoveTowards2D(ZVector3& position, const ZVector3& center, const ZVector3& target,
            float radius, float maxDistance)
        {
            ZVector3 direction(target.x - position.x, 0.0f, target.z - position.z);
            const float targetDistance = Normalize2D(direction);
            if (targetDistance <= 0.0f)
                return 0.0f;

            const float centerX = position.x - center.x;
            const float centerZ = position.z - center.z;
            const float projection = 2.0f * (direction.x * centerX + direction.z * centerZ);
            const float discriminant = projection * projection
                - 4.0f * (centerX * centerX + centerZ * centerZ - radius * radius);
            if (discriminant <= 0.0f)
                return 0.0f;

            const float root = std::sqrt(discriminant);
            float distance = (-projection + root) * 0.5f;
            if (distance <= 0.0f)
                distance = (-projection - root) * 0.5f;
            if (distance <= 0.0f)
                return 0.0f;

            distance = std::min(distance, std::min(targetDistance, maxDistance));
            position.x += direction.x * distance;
            position.z += direction.z * distance;
            return distance;
        }

        ZMessageResolver g_msgHitByAWarningDynamicObstacle("HitByAWarningDynamicObstacle");
        ZMessageResolver g_msgHitByASolidDynamicObstacle("HitByASolidDynamicObstacle");
    }

    ZHumanBoid::ZHumanBoid(int lID, PF4::ZInterface* pPathFinder, PF4::ZMetaNode* pMetaNode, ZLNKWHANDS* pActor)
        : ZBoid(lID, ZVector3(0.f))
    {
        Initialize(lID, pPathFinder, pMetaNode, pActor);
    }

    void ZHumanBoid::Initialize(int lID, PF4::ZInterface* pPathFinder, PF4::ZMetaNode* pMetaNode, ZLNKWHANDS* pActor)
    {
        m_iID = lID;
        m_pActor = pActor;
        m_pMetaNode = pMetaNode;
        m_pkPathfinder = pPathFinder;

        m_Displacement.x = 0.0f;
        m_Displacement.y = 0.0f;
        m_ActualSpeed = 0.0f;
        m_fMaxSpeed = 170.0f;
        m_fLookAheadDistance = 100.0f;
        m_PathRamaining = 0.0f;
        m_SubTarget = ZVector3(0.0f);
        m_fSpeedMultiplier = 1.0f;
        m_fEndSpeed = 0.0f;
        m_vEndDir.x = 0.0f;
        m_vEndDir.y = 0.0f;
        m_fRemaining = 0.0f;
        m_fPauseMovementAtDistanc = -1.0f;
        m_bFollowSubTarget = false;
        m_bSkipTargets = false;
        m_PathEndsInObstacle = false;
        m_AvoidSide = 0;
        m_eState = ePassivePushable;

        const float randomZ = static_cast<float>(std::rand()) * (20.0f / 32767.0f) - 10.0f;
        const float randomX = -100.0f - static_cast<float>(std::rand()) * (20.0f / 32767.0f);
        m_kPosition = ZVector3(randomX, 0.0f, randomZ);
        m_Tracker = m_kPosition;

        m_Targets[0] = {};
        m_Targets[1] = {};

        ZVector3 vTarget(0.0f);
        ZVector3 vNormal(0.0f);
        SetTarget(vTarget, vNormal, 0.0f, true);
        SetTarget(vTarget, vNormal, 0.0f, true);
    }

    void ZHumanBoid::FrameUpdate(const stlp::vector<ZBoid*>& aBoids, float fTimeDelta)
    {
        ZASSERT(!std::isnan(fTimeDelta));
        ZASSERT(fTimeDelta > 0.0f);

        m_Displacement = ZVector2(0.0f);
        m_Mask &= ~0xC;
        if (m_eState == ePassivePushable)
            m_Mask |= 8;

        if (!m_pMetaNode || !m_pMetaNode->m_Location.Inside())
            return;

        if (m_eState == eFollowPath)
            m_fLookAheadDistance = std::min(m_fMaxSpeed,
                Distance2D(m_Targets[0].m_vPos, m_kPosition) + m_Targets[0].m_fRemaining);
        else
            m_fLookAheadDistance = 0.0f;

        m_fSpeedMultiplier = m_fPauseMovementAtDistanc == 0.0f ? 0.0f : 1.0f;

        if (m_pActor)
        {
            const uint32_t obstacleTypes = AvoidDynamicObstacles();
            if ((obstacleTypes & PF4::eWarning) != 0)
            {
                ZASSERT(g_msgHitByAWarningDynamicObstacle);
                m_pActor->SendCommand(static_cast<ZMSGID>(g_msgHitByAWarningDynamicObstacle), nullptr, nullptr);
            }
            if ((obstacleTypes & PF4::eSolid) != 0)
            {
                ZASSERT(g_msgHitByASolidDynamicObstacle);
                m_pActor->SendCommand(static_cast<ZMSGID>(g_msgHitByASolidDynamicObstacle), nullptr, nullptr);
            }
        }

        if (m_eState == eFollowPath)
        {
            float collisionTime = 1.0f;
            AvoidObstacles();
            AvoidBoids(aBoids, fTimeDelta, collisionTime);
            FollowPath(fTimeDelta);
        }
    }

    void ZHumanBoid::Move(const stlp::vector<ZBoid*>& aBoids, float fTimeDelta)
    {
        ZASSERT(!std::isnan(fTimeDelta));
        ZASSERT(fTimeDelta > 0.0f);

        if (!m_pMetaNode || !m_pMetaNode->m_Location.Inside())
            return;

        Collision(aBoids, fTimeDelta);
        if (m_eState == eHero)
            return;

        m_pkPathfinder->PushOutOfObstacles(m_pMetaNode, 1, m_kPosition);
        ZASSERT(m_pMetaNode->m_Location.Inside());
        if (!(m_kPosition == m_pMetaNode->m_Location.m_vPos))
            m_pkPathfinder->MoveNodeConstrained(m_pMetaNode, m_kPosition);
        ZASSERT(m_pMetaNode->m_Location.Inside());

        m_kPosition = m_pMetaNode->m_Location.m_vPos;
        m_Tracker.y = m_kPosition.y;
    }

    void ZHumanBoid::MovePosition(const ZVector3& vPos)
    {
        if (vPos == m_kPosition)
            return;

        m_kPosition = vPos;
        m_Tracker = vPos;

        if (m_pkPathfinder && m_pMetaNode)
        {
            m_pkPathfinder->MoveNodeConstrained(m_pMetaNode, m_kPosition.Get());
            m_kPosition = m_pMetaNode->m_Location.m_vPos;
        }
    }

    bool ZHumanBoid::TeleportPosition(const ZVector3& vPos)
    {
        if (!(vPos == m_kPosition))
        {
            m_kPosition = vPos;

            if (m_pkPathfinder && m_pMetaNode)
            {
                m_pkPathfinder->TeleportNode(m_pMetaNode, m_kPosition.Get());
                m_kPosition = m_pMetaNode->m_Location.m_vPos;
            }

            m_Tracker = m_kPosition;
        }

        ZVector3 vRot(0.0f);
        SetTarget(m_kPosition, vRot, 0.0f, true);
        SetTarget(m_kPosition, vRot, 0.0f, true);

        return m_pMetaNode ? m_pMetaNode->m_Location.Inside() != 0 : true;
    }

    void ZHumanBoid::SetSpeed(float fSpeed)
    {
        ZASSERT(!isnan(fSpeed) && isfinite(fSpeed));

        m_fSpeed = fSpeed;
        m_ActualSpeed = fSpeed;
    }

    void ZHumanBoid::LoadSave(ISerializerStream& stream, bool bSaving)
    {
        ZBoid::LoadSave(stream, bSaving);

        stream.Exchange("m_ActualSpeed", m_ActualSpeed);
        stream.Exchange("m_fMaxSpeed", m_fMaxSpeed);
        stream.Exchange("m_PathRemaining", m_PathRamaining);
        stream.Exchange("m_fSpeedMultiplier", m_fSpeedMultiplier);
        stream.Exchange("m_fEndSpeed", m_fEndSpeed);
        stream.ExchangeArray("m_vEndDir", &m_vEndDir.x, 2);
        bool pathEndsInObstacle = m_PathEndsInObstacle;
        stream.Exchange("m_PathEndsInObstacle", pathEndsInObstacle);
        m_PathEndsInObstacle = pathEndsInObstacle;
        stream.Exchange("m_fPauseMovementAtDistance", m_fPauseMovementAtDistanc);

        if (!bSaving)
        {
            ZVector3 vRot(0.0f);
            SetTarget(m_kPosition, vRot, 0.0f, true);
            SetTarget(m_kPosition, vRot, 0.0f, true);
        }
    }

    ZVector3 ZHumanBoid::AvoidBoids(const stlp::vector<ZBoid*>& aBoids, float, float& fCollisionTime)
    {
        ZVector3 result(0.0f);
        if (m_eState != eFollowPath || m_fLookAheadDistance == 0.0f)
            return result;

        const ZVector3& target = m_bFollowSubTarget ? m_SubTarget : m_Targets[0].m_vPos;
        ZVector3 pathDirection(target.x - m_kPosition.x, 0.0f, target.z - m_kPosition.z);
        const float targetDistance = Normalize2D(pathDirection);
        if (targetDistance == 0.0f)
            return result;

        m_fLookAheadDistance = std::min(targetDistance, std::max(150.0f, m_fMaxSpeed * 0.6f));
        pathDirection.x *= m_fLookAheadDistance;
        pathDirection.z *= m_fLookAheadDistance;

        PF4::ZInterface::ZResult nearby[15];
        const int count = m_pkPathfinder->FindNodes(m_pMetaNode->m_Location, nearby, 15,
            m_fLookAheadDistance + 100.0f, -1);
        if (count <= 1 || m_fSpeedMultiplier == 0.0f)
        {
            m_AvoidSide = 0;
            return result;
        }

        bool haveCandidates = false;
        ZVector3 candidates[2] = {};
        bool blocked[2] = {};

        for (int i = 0; i < count; ++i)
        {
            ZBoid* other = nearby[i].pNode ? nearby[i].pNode->m_pBoid : nullptr;
            if (!other || other == this || other->m_eState == eInActive)
                continue;

            m_bSkipTargets = true;
            const float distance = Distance2D(m_kPosition, other->m_kPosition);
            if (distance < 0.00012207031f)
            {
                result.x = static_cast<float>(std::rand()) * (20.0f / 32767.0f) - 10.0f;
                result.z = static_cast<float>(std::rand()) * (20.0f / 32767.0f) - 10.0f;
                return result;
            }

            ZVector3 otherVelocity(0.0f);
            float otherSpeed = other->GetSpeed();
            if (other->m_eState == eFollowPath && otherSpeed > 0.0f)
            {
                ZHumanBoid* human = static_cast<ZHumanBoid*>(other);
                const ZVector3& otherTarget = human->m_bFollowSubTarget
                    ? human->m_SubTarget : human->m_Targets[0].m_vPos;
                otherVelocity = otherTarget - other->m_kPosition;
                Normalize2D(otherVelocity);
                otherVelocity.x *= otherSpeed;
                otherVelocity.z *= otherSpeed;
            }

            ZVector3 ownVelocity(pathDirection);
            Normalize2D(ownVelocity);
            ownVelocity.x *= m_fMaxSpeed * m_fSpeedMultiplier;
            ownVelocity.z *= m_fMaxSpeed * m_fSpeedMultiplier;

            const float collisionTime = MovingPointCircleIntersection(
                other->m_kPosition, otherVelocity, m_kPosition, ownVelocity, 70.0f);
            if (collisionTime < 0.0f || collisionTime > fCollisionTime)
                continue;

            fCollisionTime = collisionTime;
            ZVector3 collisionPoint(
                other->m_kPosition.x + otherVelocity.x * collisionTime,
                other->m_kPosition.y,
                other->m_kPosition.z + otherVelocity.z * collisionTime);
            ZVector3 toCollision = collisionPoint - m_kPosition;
            const float collisionDistance = Normalize2D(toCollision);
            if (collisionDistance < 70.5f)
                continue;

            ZVector3 perpendicular(-toCollision.z, 0.0f, toCollision.x);
            const float tangent = std::sqrt(collisionDistance * collisionDistance - 70.0f * 70.0f);
            float lateral = tangent * 70.0f * 0.6f / (collisionDistance
                - std::sqrt(std::max(0.0f, 70.0f * 70.0f
                    - tangent * tangent * 70.0f * 70.0f / (collisionDistance * collisionDistance))));
            float forward = std::min(100.0f, collisionDistance * 0.5f);
            const float candidateLength = std::sqrt(lateral * lateral + forward * forward);
            if (candidateLength > 120.0f)
            {
                const float scale = 120.0f / candidateLength;
                lateral *= scale;
                forward *= scale;
            }

            candidates[0] = ZVector3(m_kPosition.x + perpendicular.x * lateral + toCollision.x * forward,
                m_kPosition.y, m_kPosition.z + perpendicular.z * lateral + toCollision.z * forward);
            candidates[1] = ZVector3(m_kPosition.x - perpendicular.x * lateral + toCollision.x * forward,
                m_kPosition.y, m_kPosition.z - perpendicular.z * lateral + toCollision.z * forward);
            haveCandidates = true;
            break;
        }

        if (!haveCandidates)
            return result;

        for (int side = 0; side < 2; ++side)
        {
            PF4::ZLocation candidateLocation;
            if (!m_pkPathfinder->MapLocation(candidates[side], candidateLocation))
            {
                blocked[side] = true;
                continue;
            }
            blocked[side] = !HasDirectPathTo(candidateLocation);
        }

        if (blocked[0] && blocked[1])
        {
            m_bFollowSubTarget = false;
            return result;
        }

        if (blocked[0])
            m_AvoidSide = 1;
        else if (blocked[1])
            m_AvoidSide = -1;
        else
        {
            const float leftLength = Distance2D(m_kPosition, candidates[0])
                + Distance2D(candidates[0], m_Targets[0].m_vPos);
            const float rightLength = Distance2D(m_kPosition, candidates[1])
                + Distance2D(candidates[1], m_Targets[0].m_vPos);
            m_AvoidSide = leftLength < rightLength ? -1 : 1;
        }

        m_SubTarget = m_AvoidSide == 1 ? candidates[1] : candidates[0];
        m_bFollowSubTarget = true;
        return result;
    }

    void ZHumanBoid::LoadSaveSubTarget(ISerializerStream& stream, bool bSaving)
    {
        bool followSubTarget = m_bFollowSubTarget;
        stream.Exchange("m_bFollowSubTarget", followSubTarget);
        m_bFollowSubTarget = followSubTarget;
        stream.ExchangeArray("m_SubTarget", m_SubTarget, 3);
    }

    void ZHumanBoid::SetTarget(ZVector3& vPosition, Vector3& vRotation, float a4, bool bForced)
    {
        SetTarget();

        if (bForced)
            m_Mask &= ~2;

        m_Targets[1].m_vPos = vPosition;
        m_Targets[1].m_vNormal = vRotation;
        m_Targets[1].m_bEndPoint = bForced;
        m_Targets[1].m_fRemaining = a4;

        if (m_pkPathfinder)
            m_pkPathfinder->MapLocation(vPosition.Get(), m_Targets[1].m_Loc);
    }

    void ZHumanBoid::SetTarget()
    {
        m_Targets[0] = m_Targets[1];
        m_bFollowSubTarget = false;
        m_PathEndsInObstacle = false;
    }

    void ZHumanBoid::GetLocomotionInfo(float& currentSpeed, float* pCurrentDirection,
        float* pWantedDirection, float& distanceToMotionChange,
        float& nextSpeed, float* pNextDirection)
    {
        currentSpeed = 0.0f;
        pCurrentDirection[0] = 0.0f;
        pCurrentDirection[1] = 0.0f;
        pWantedDirection[0] = 0.0f;
        pWantedDirection[1] = 0.0f;
        distanceToMotionChange = 0.0f;
        nextSpeed = 0.0f;
        pNextDirection[0] = 0.0f;
        pNextDirection[1] = 0.0f;

        currentSpeed = m_ActualSpeed;
        pCurrentDirection[0] = m_kPosition.x - m_Tracker.x;
        pCurrentDirection[1] = m_kPosition.z - m_Tracker.z;
        const float currentLength = std::sqrt(pCurrentDirection[0] * pCurrentDirection[0]
            + pCurrentDirection[1] * pCurrentDirection[1]);
        if (currentLength > 0.0f)
        {
            pCurrentDirection[0] /= currentLength;
            pCurrentDirection[1] /= currentLength;
        }

        if (m_fSpeedMultiplier <= 0.0f || m_eState != eFollowPath)
        {
            pWantedDirection[0] = m_kPosition.x - m_Tracker.x;
            pWantedDirection[1] = m_kPosition.z - m_Tracker.z;
            const float wantedLength = std::sqrt(pWantedDirection[0] * pWantedDirection[0]
                + pWantedDirection[1] * pWantedDirection[1]);
            if (wantedLength > 0.0f)
            {
                pWantedDirection[0] /= wantedLength;
                pWantedDirection[1] /= wantedLength;
            }
            distanceToMotionChange = wantedLength;
            nextSpeed = 0.0f;
            return;
        }

        const ZVector3& target = IsFollowingSubTarget() ? m_SubTarget : m_Targets[0].m_vPos;
        pWantedDirection[0] = target.x - m_kPosition.x;
        pWantedDirection[1] = target.z - m_kPosition.z;
        if (pWantedDirection[0] * pWantedDirection[0]
            + pWantedDirection[1] * pWantedDirection[1] <= 1.0f)
        {
            pWantedDirection[0] = m_kPosition.x - m_Tracker.x;
            pWantedDirection[1] = m_kPosition.z - m_Tracker.z;
        }
        const float wantedLength = std::sqrt(pWantedDirection[0] * pWantedDirection[0]
            + pWantedDirection[1] * pWantedDirection[1]);
        if (wantedLength > 0.0f)
        {
            pWantedDirection[0] /= wantedLength;
            pWantedDirection[1] /= wantedLength;
        }

        const float trackerDistance = TrackerDistance();
        if (m_bFollowSubTarget)
        {
            distanceToMotionChange = Distance2D(m_SubTarget, m_Targets[0].m_vPos)
                + m_Targets[0].m_fRemaining + Distance2D(m_kPosition, m_SubTarget) + trackerDistance;
        }
        else
        {
            distanceToMotionChange = Distance2D(m_kPosition, m_Targets[0].m_vPos)
                + m_Targets[0].m_fRemaining + trackerDistance;
        }
        nextSpeed = m_fEndSpeed;
        pNextDirection[0] = m_vEndDir.x;
        pNextDirection[1] = m_vEndDir.y;
        if (m_fPauseMovementAtDistanc >= 0.0f)
        {
            const float pauseDistance = trackerDistance + m_fPauseMovementAtDistanc;
            if (pauseDistance <= distanceToMotionChange)
            {
                distanceToMotionChange = pauseDistance;
                nextSpeed = 0.0f;
            }
        }
    }

    void ZHumanBoid::Collision(const stlp::vector<ZBoid*>&, float)
    {
        if (!m_pActor || m_eState == eSoftObstacle || m_eState == eInActive
            || (m_pActor->m_baseGeom->m_lControl & 0x1000) == 0
            || m_Weight == 0.0f || m_Weight == 2.0f)
        {
            return;
        }

        ZASSERT(m_pMetaNode->m_Location.Inside());
        PF4::ZInterface::ZResult nearby[10];
        const int count = m_pkPathfinder->FindNodes(m_pMetaNode->m_Location, nearby, 10, 100.0f, -1);

        ZVector2 displacement(0.0f);
        bool hitHeavyBoid = false;
        for (int i = 0; i < count; ++i)
        {
            ZBoid* other = nearby[i].pNode ? nearby[i].pNode->m_pBoid : nullptr;
            if (!other || other == this || other->m_eState == eInActive
                || other->m_eState == eSoftObstacle || other->m_Weight == 0.0f)
            {
                continue;
            }

            float dx = m_Tracker.x - other->m_kPosition.x;
            float dz = m_Tracker.z - other->m_kPosition.z;
            float distance = std::sqrt(dx * dx + dz * dz);
            if (distance >= 50.0f)
                continue;

            if (distance < 0.01f)
            {
                dx = 1.0f;
                dz = 0.0f;
                distance = 1.0f;
            }

            const float weight = other->m_Weight == 2.0f ? 1.0f : 0.5f;
            hitHeavyBoid |= other->m_Weight == 2.0f;
            const float push = (50.0f - distance) * weight / distance;
            displacement.x += dx * push;
            displacement.y += dz * push;
        }

        const float maxDisplacement = hitHeavyBoid ? 50.0f : 25.0f;
        const float length = std::sqrt(displacement.x * displacement.x + displacement.y * displacement.y);
        if (length > maxDisplacement)
        {
            const float scale = maxDisplacement / length;
            displacement.x *= scale;
            displacement.y *= scale;
        }
        m_Displacement = displacement;
    }

    EBoidState ZHumanBoid::GetMode() const
    {
        return m_eState;
    }

    void ZHumanBoid::SetMode(EBoidState eMode)
    {
        m_eState = eMode;
    }

    void ZHumanBoid::CheckMemberSanity(const ZVector3& vPosition)
    {
        ZASSERT(!isnan(vPosition.x) && isfinite(vPosition.x));
        ZASSERT(!isnan(vPosition.y) && isfinite(vPosition.y));
        ZASSERT(!isnan(vPosition.z) && isfinite(vPosition.z));
    }

    PF4::ZMetaNode* ZHumanBoid::Entity() const
    {
        return m_pMetaNode;
    }

    ETargetState ZHumanBoid::TargetState()
    {
        if (Distance2D(m_Targets[0].m_vPos, m_kPosition) < 1.0f)
        {
            if (!m_Targets[0].m_bEndPoint)
                return eSkipped;

            return Distance2D(m_Targets[0].m_vPos, m_Tracker) < 1.0f ? eReached : eInRoute;
        }

        const ZVector3 vDirection = m_Targets[0].m_vPos - m_kPosition;
        const float fDistance = sqrt(vDirection.x * vDirection.x + vDirection.z * vDirection.z);

        if (m_Targets[0].m_bEndPoint)
            return eInRoute;

        if ((m_pActor->BaseGeom()->m_lControl & ZCINVIEW) != 0
            && fDistance <= 200.0f && (m_bFollowSubTarget || m_bSkipTargets)
            && HasDirectPathTo(m_Targets[1].m_Loc))
            return eSkipped;

        m_bSkipTargets = false;
        return eInRoute;
    }

    void ZHumanBoid::TargetDirection(float* pDirection) const
    {
        const ZVector3& vTarget = m_bFollowSubTarget ? m_SubTarget : m_Targets[0].m_vPos;
        pDirection[0] = vTarget.x - m_kPosition.x;
        pDirection[1] = vTarget.z - m_kPosition.z;
    }

    void ZHumanBoid::TrackerDirection(float* pDirection) const
    {
        pDirection[0] = m_kPosition.x - m_Tracker.x;
        pDirection[1] = m_kPosition.z - m_Tracker.z;
    }

    float ZHumanBoid::TrackerDistance() const
    {
        return Distance2D(m_Tracker, m_kPosition);
    }

    float ZHumanBoid::Remaining() const
    {
        if (m_eState)
            return 0.0f;

        if (!m_bFollowSubTarget)
            return Distance2D(m_Tracker, m_Targets[0].m_vPos) + m_Targets[0].m_fRemaining;

        float fD0 = Distance2D(m_Tracker, m_SubTarget);
        return Distance2D(m_SubTarget, m_Targets[0].m_vPos) + fD0 + m_Targets[0].m_fRemaining;
    }

    float ZHumanBoid::TotalRemaining() const
    {
        return Remaining() + m_PathRamaining;
    }

    float ZHumanBoid::BoidRemaining() const
    {
        if (m_eState)
            return 0.0f;

        float fRemaining;

        if (m_bFollowSubTarget)
        {
            fRemaining = Distance2D(m_kPosition, m_SubTarget) + Distance2D(m_SubTarget, m_Targets[0].m_vPos);
        }
        else
        {
            fRemaining = Distance2D(m_kPosition, m_Targets[0].m_vPos);
        }

        return fRemaining + m_Targets[0].m_fRemaining;
    }

    void ZHumanBoid::SetPathRemaining(float fRem)
    {
        m_PathRamaining = fRem;
    }

    void ZHumanBoid::SetMaxSpeed(float fMaxSpeed)
    {
        m_fMaxSpeed = fMaxSpeed;
    }

    float ZHumanBoid::GetMaxSpeed() const
    {
        return m_fMaxSpeed;
    }

    void ZHumanBoid::SetEndSpeed(float fEndSpeed)
    {
        m_fEndSpeed = fEndSpeed;
    }

    float ZHumanBoid::GetEndSpeed() const
    {
        return m_fEndSpeed;
    }

    void ZHumanBoid::SetEndDirection(const float* pEndDir)
    {
        m_vEndDir.x = pEndDir[0];
        m_vEndDir.y = pEndDir[1];
    }

    float ZHumanBoid::GetSpeedMultiplier() const
    {
        return m_fSpeedMultiplier;
    }

    bool ZHumanBoid::IsFollowingSubTarget() const
    {
        return m_bFollowSubTarget;
    }

    void ZHumanBoid::PauseMovementAt(float fMoment)
    {
        m_fPauseMovementAtDistanc = fMoment;
    }

    void ZHumanBoid::UnpauseMovement()
    {
        m_fPauseMovementAtDistanc = -1.0f;
    }

    bool ZHumanBoid::IsMovementPausing() const
    {
        return m_fPauseMovementAtDistanc >= 0.0f;
    }

    bool ZHumanBoid::IsMovementPaused() const
    {
        if (IsMovementPausing())
            return m_ActualSpeed <= 0.0f;

        return false;
    }

    bool ZHumanBoid::PathEndsInObstacle() const
    {
        return m_PathEndsInObstacle;
    }

    bool ZHumanBoid::HasDirectPathTo(const PF4::ZLocation& rLoc)
    {
        if (!m_pMetaNode || !m_pMetaNode->m_Location.Inside() || !rLoc.Inside())
            return false;

        const float distance = Distance2D(m_pMetaNode->m_Location.m_vPos, rLoc.m_vPos);
        if (distance <= 1.0f)
            return true;

        const float endpointXZ[2] = {rLoc.m_vPos.x, rLoc.m_vPos.z};
        float wall[2][3];
        float selectedPoint[3];
        PF4::ZLocation endLocation;
        bool hitWall = false;
        const float hitDistance = m_pkPathfinder->FindWallIntersection(
            m_pMetaNode->m_Location, endpointXZ, distance - 1.0f,
            wall, selectedPoint, hitWall, &endLocation, false, false);
        return !hitWall && (hitDistance < 0.0f || hitDistance >= distance - 1.0f);
    }

    void ZHumanBoid::FollowPath(float fTimeDelta)
    {
        const ZVector3 target = m_bFollowSubTarget ? m_SubTarget : m_Targets[0].m_vPos;
        float movement = m_fSpeedMultiplier * m_fMaxSpeed * fTimeDelta * 2.0f;
        if (m_fPauseMovementAtDistanc >= 0.0f)
            movement = std::min(movement, m_fPauseMovementAtDistanc);

        float moved = MoveTowards2D(m_kPosition, m_Tracker, target, m_TrackerDist, movement);
        if (m_bFollowSubTarget && Distance2D(m_kPosition, m_SubTarget) < 0.1f)
        {
            m_bFollowSubTarget = false;
            const float remainingMovement = movement - moved;
            if (remainingMovement > 0.0f)
            {
                moved += MoveTowards2D(m_kPosition, m_Tracker, m_Targets[0].m_vPos,
                    m_TrackerDist, remainingMovement);
            }
        }

        if (m_fPauseMovementAtDistanc > 0.0f)
        {
            m_fPauseMovementAtDistanc -= moved;
            if (m_fPauseMovementAtDistanc <= 0.1f)
                m_fPauseMovementAtDistanc = 0.0f;
        }
    }

    void ZHumanBoid::SetEndDirection(const ZVector3& vEndDir)
    {
        m_vEndDir.x = vEndDir.x;
        m_vEndDir.y = vEndDir.z;
    }

    void ZHumanBoid::GetEndDirection(ZVector3& vEndDir)
    {
        vEndDir.x = m_vEndDir.x;
        vEndDir.y = 0.0f;
        vEndDir.z = m_vEndDir.y;
    }

    ZVector3 ZHumanBoid::AvoidWallIntersections(const ZVector3& vPosition, float fDistance, float& fResult)
    {
        const float endpointXZ[2] = {vPosition.x, vPosition.z};
        float wall[2][3];
        float selectedPoint[3];
        bool hitWall = false;
        fResult = m_pkPathfinder->FindWallIntersection(m_pMetaNode->m_Location,
            endpointXZ, fDistance, wall, selectedPoint, hitWall, nullptr, false, false);
        if (!hitWall || fResult < 0.0f || fResult >= fDistance)
            return vPosition;

        ZVector3 result = vPosition;
        const ZVector3& origin = m_pMetaNode->m_Location.m_vPos;
        const float scale = std::max(0.0f, fResult - 1.0f) / fDistance;
        result.x = origin.x + (vPosition.x - origin.x) * scale;
        result.y = origin.y + (vPosition.y - origin.y) * scale;
        result.z = origin.z + (vPosition.z - origin.z) * scale;
        return result;
    }

    uint32_t ZHumanBoid::AvoidDynamicObstacles()
    {
        ZASSERT(m_pMetaNode && m_pMetaNode->m_Location.Inside());
        PF4::ZDynamicObstacle* obstacles[20];
        const int count = m_pkPathfinder->FindObstacles(m_pMetaNode->m_Location, obstacles, 20);
        uint32_t result = 0;
        for (int i = 0; i < count; ++i)
        {
            if (obstacles[i])
                result |= static_cast<uint32_t>(obstacles[i]->m_Type);
        }
        return result;
    }

    void ZHumanBoid::AvoidObstacles()
    {
        if (!m_pkPathfinder->HasObstacles() || m_eState != eFollowPath)
            return;

        const ZVector3& target = m_bFollowSubTarget ? m_SubTarget : m_Targets[0].m_vPos;
        const float targetDistance = Distance2D(m_pMetaNode->m_Location.m_vPos, target);
        if (targetDistance <= 0.0f)
            return;

        const float endpointXZ[2] = {target.x, target.z};
        float wall[2][3];
        float selectedPoint[3] = {};
        bool hitWall = false;
        const float wallDistance = m_pkPathfinder->FindWallIntersection(
            m_pMetaNode->m_Location, endpointXZ, targetDistance,
            wall, selectedPoint, hitWall, nullptr, false, false);

        if (!hitWall && wallDistance > 0.0f && wallDistance < targetDistance + 1.0f
            && wallDistance < 400.0f)
        {
            PF4::ZDynamicObstacle* obstacle = nullptr;
            if (m_pkPathfinder->FindObstacles(m_Targets[0].m_Loc, &obstacle, 1) > 0)
                m_PathEndsInObstacle = true;
        }

        if (!m_PathEndsInObstacle && !hitWall && wallDistance > 10.0f
            && wallDistance < targetDistance + 1.0f)
        {
            const float direction[2] = {
                selectedPoint[0] - m_kPosition.x,
                selectedPoint[2] - m_kPosition.z
            };
            if (CheckPathSide(direction, true) && CheckPathSide(direction, false))
            {
                m_SubTarget = ZVector3(selectedPoint[0], selectedPoint[1], selectedPoint[2]);
                m_bFollowSubTarget = true;
            }
            else
            {
                m_PathEndsInObstacle = true;
            }
        }
    }

    float ZHumanBoid::MovingPointCircleIntersection(ZVector3 vCirclePosition, ZVector3 vCircleVelocity, ZVector3 vPointPosition, ZVector3 vPointVelocity, float fRadius)
    {
        const float relPosX = vCirclePosition.x - vPointPosition.x;
        const float relPosZ = vCirclePosition.z - vPointPosition.z;
        const float relVelX = vCircleVelocity.x - vPointVelocity.x;
        const float relVelZ = vCircleVelocity.z - vPointVelocity.z;
        const float relPosSq = relPosX * relPosX + relPosZ * relPosZ;
        const float radiusSq = fRadius * fRadius;

        if (relPosSq <= radiusSq)
            return 0.0f;

        const float relVelSq = relVelX * relVelX + relVelZ * relVelZ;
        const float dot = 2.0f * (relPosX * relVelX + relPosZ * relVelZ);
        const float c = relPosSq - radiusSq;
        const float discriminant = dot * dot - 4.0f * relVelSq * c;

        if (discriminant <= 0.0f || relVelSq == 0.0f)
            return -1.0f;

        const float root = sqrt(discriminant);
        const float t0 = (root - dot) * 0.5f / relVelSq;
        const float t1 = (-root - dot) * 0.5f / relVelSq;

        if (t0 <= t1 && t0 >= 0.0f)
            return t0;

        if (t1 > t0 || t1 < 0.0f)
            return -1.0f;

        return t1;
    }

    void ZHumanBoid::MovePool(const stlp::vector<ZBoid*>& aBoids, float fTimeDelta)
    {
        Move(aBoids, fTimeDelta);
    }

    ZVector3 ZHumanBoid::HardKeepInsideWalls(const ZVector3& vPosition)
    {
        ZVector3 result = vPosition;
        if (m_pkPathfinder && m_pMetaNode)
            m_pkPathfinder->PushOutOfObstacles(m_pMetaNode, 1, result);
        return result;
    }

    void ZHumanBoid::TeleportPositionBoidOnly(const ZVector3& vPos)
    {
        if (!(vPos == m_kPosition))
        {
            m_kPosition = vPos;

            if (m_pkPathfinder && m_pMetaNode)
            {
                m_pkPathfinder->TeleportNode(m_pMetaNode, m_kPosition.Get());
                m_kPosition = m_pMetaNode->m_Location.m_vPos;
            }
        }

        ZVector3 vRot(0.0f);
        SetTarget(m_kPosition, vRot, 0.0f, true);
        SetTarget(m_kPosition, vRot, 0.0f, true);
    }

    void ZHumanBoid::TeleportToPFLocation(const PF4::ZLocation& rLoc)
    {
        TeleportPosition(rLoc.m_vPos);
    }

    void ZHumanBoid::MoveTracker(float fSpeed, float fDeltaX, float fDeltaZ, float fTimeDelta)
    {
        if (fTimeDelta <= 0.0f)
            return;

        if (fSpeed == -1.0f)
        {
            m_Tracker.x += fDeltaX;
            m_Tracker.z += fDeltaZ;
            m_fSpeed = sqrt(fDeltaX * fDeltaX + fDeltaZ * fDeltaZ) / fTimeDelta;
            m_ActualSpeed = m_fSpeed;
            return;
        }

        const float dx = m_kPosition.x - m_Tracker.x;
        const float dz = m_kPosition.z - m_Tracker.z;
        const float distanceSq = dx * dx + dz * dz;

        if (distanceSq <= 0.0f)
        {
            m_fSpeed = 0.0f;
            m_ActualSpeed = 0.0f;
            return;
        }

        const float distance = sqrt(distanceSq);
        float moveDistance = fSpeed * fTimeDelta;

        if (moveDistance > distance)
            moveDistance = distance;

        const float factor = moveDistance / distance;
        m_Tracker.x += dx * factor;
        m_Tracker.z += dz * factor;
        m_fSpeed = factor * distance / fTimeDelta;
        m_ActualSpeed = m_fSpeed;
    }

    void ZHumanBoid::MoveTrackerAndSetSpeed(float fSpeed, float fDistance, float fTimeDelta)
    {
        if (fTimeDelta <= 0.0f)
            return;

        const float dx = m_kPosition.x - m_Tracker.x;
        const float dz = m_kPosition.z - m_Tracker.z;
        const float distanceSq = dx * dx + dz * dz;

        if (distanceSq <= 0.0f)
        {
            m_ActualSpeed = 0.0f;
        }
        else
        {
            const float distance = sqrt(distanceSq);

            if (distance < fDistance)
                fDistance = distance;

            const float factor = fDistance / distance;
            m_Tracker.x += dx * factor;
            m_Tracker.z += dz * factor;
            m_ActualSpeed = fDistance / fTimeDelta;
        }

        m_fSpeed = fSpeed;
    }

    void ZHumanBoid::Draw()
    {
    }

    bool ZHumanBoid::CalcPathSide(const float* pDirection)
    {
        return CheckPathSide(pDirection, true) && CheckPathSide(pDirection, false);
    }

    bool ZHumanBoid::CheckPathSide(const float* pDirection, bool bSide)
    {
        if (!pDirection || !m_pMetaNode || !m_pMetaNode->m_Location.Inside())
            return false;

        ZVector3 direction(pDirection[0], 0.0f, pDirection[1]);
        const float distance = Normalize2D(direction);
        if (distance <= 0.1f)
            return true;

        const float endpointXZ[2] = {
            m_pMetaNode->m_Location.m_vPos.x + pDirection[0],
            m_pMetaNode->m_Location.m_vPos.z + pDirection[1]
        };
        float wall[2][3];
        float selectedPoint[3];
        bool hitWall = false;
        const float hitDistance = m_pkPathfinder->FindWallIntersection(
            m_pMetaNode->m_Location, endpointXZ, distance - 0.1f,
            wall, selectedPoint, hitWall, nullptr, false, bSide);
        return !hitWall || hitDistance < 0.0f || hitDistance > distance - 0.1f;
    }
}
