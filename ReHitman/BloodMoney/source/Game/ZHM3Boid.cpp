#include <BloodMoney/Game/ZHM3Boid.h>
#include <BloodMoney/Game/ZHM3HitEvent.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Geom/ZBoxPrimitive.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>
#include <cstdio>

namespace Hitman
{
    using namespace Glacier;

    namespace
    {
        uint32_t g_iBoidSequenceCounter = 0;

        // PC Send_Actordamage (0x5C70F0) sends fourteen consecutive dwords.
        struct SBoidActorDamagePayload
        {
            ZHM3HitEvent hit;
            int32_t animControl;
        };
        RE_VERIFY_SIZE(SBoidActorDamagePayload, 0x38);
        RE_VERIFY_OFFSET(SBoidActorDamagePayload, animControl, 0x34);
        RE_VERIFY_OFFSET(ZHM3HitEvent, iDamage, 0x18);
        RE_VERIFY_OFFSET(ZHM3HitEvent, rOwner, 0x1C);
        RE_VERIFY_OFFSET(ZHM3HitEvent, iBoneNum, 0x24);
        RE_VERIFY_OFFSET(ZHM3HitEvent, iDamageType, 0x28);
        RE_VERIFY_OFFSET(SHitInfo, rWeaponOwner, 0xC);

        void Constrain(ZVector3& vector, const ZVector3& constraint)
        {
            vector.x *= constraint.x;
            vector.y *= constraint.y;
            vector.z *= constraint.z;
        }

        void Truncate(ZVector3& vector, float minLength, float maxLength)
        {
            const float length = vlen(vector);
            if (length > maxLength)
                vsetlen(vector, maxLength);
            if (length < minLength)
                vsetlen(vector, minLength);
        }
    }

    STATIC_CLASS_VAR_IMPL(ZHM3Boid, ZMessageResolver, msgProjectileHit, 0x9B25A4, {"ProjectileHit"});
    STATIC_CLASS_VAR_IMPL(ZHM3Boid, ZMessageResolver, msgSound, 0x9B25B0, {"Msg_SoundEvent"});

    // PC 0x658450. Fields not written by the constructor are supplied by level properties.
    ZHM3Boid::ZHM3Boid(const char* name, ZBaseGeom* base) : ZIKLNKOBJ(name, base)
    {
        m_fMinForce = 0.0f;
        m_fWanderAngle = 0.0f;
        m_fWanderSide = 0.0f;
        m_BehaviorMask = LOCAL_SPACE;
        m_fRadius = 30.0f;
        m_fVisionRange = 400.0f;
        m_fVisionAngle = 270.0f;
        m_fCosVisionAngle = static_cast<float>(std::cos(2.35619455575943));
        m_fMinSpeed = 50.0f;
        m_fWanderRadius = 50.0f;
        m_fWanderForward = 100.0f;
        m_vForceConstraint = {1.0f, 1.0f, 1.0f};
        m_vConstantForce.Reset();
        m_vFall.Reset();
        m_vPreviousForce.Reset();
        m_vBankingUp = {0.0f, 1.0f, 0.0f};
        m_vSphere.Reset();
        m_iSequence = g_iBoidSequenceCounter++ & 7;
    }

    ZHM3Boid::~ZHM3Boid() = default; // PC 0x65A7C0
    const RTP::ZPropertyInfo& ZHM3Boid::GetProperties() const { return Info; }
    uint32_t ZHM3Boid::GetObjectId() const { return m_Id; }
    void ZHM3Boid::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const { id = m_Id; mask = ZHM3Boid::m_Mask; }
    ZGEOMCLASSINFO* ZHM3Boid::GetOldClassInfo() const { return m_OldClassInfo; }

    void ZHM3Boid::ClassInit() { ZIKLNKOBJ::ClassInit(); }

    // PC 0x6585B0
    void ZHM3Boid::ClassInit2()
    {
        ZIKLNKOBJ::ClassInit2();
        EnableClassCall(16);
        if (g_pSysInterface->m_pSoundDll)
            static_cast<ZSoundDllBase*>(g_pSysInterface->m_pSoundDll)->ActorRegister(this);
        m_pBoidList = m_rBoidList ? static_cast<ZLIST*>(ZGEOM::RefToPtr(m_rBoidList)) : nullptr;
        m_pMover = BaseGeom()->ParentGroup();
        m_pMover->GetRootTM(m_mLocalSpace, m_vPosition);
        m_vPreviousPosition = m_vPosition;
        m_eBoidState = ALIVE;
        m_vBoxForce.Reset();
        m_vVelocity = m_mLocalSpace.ZAxis();
        vneg(m_vVelocity);
        m_vFacing = m_vVelocity;
        vsetlen(m_vVelocity, m_fSpeed);
    }

    // PC 0x65AE10: state and flags supplement the inherited property serialization.
    void ZHM3Boid::ExchangeBoidState(ISerializerStream& stream)
    {
        char state = static_cast<char>(m_eBoidState);
        stream.Exchange("m_eBoidState", state);
        stream.Exchange("Mask", m_BehaviorMask);
        m_eBoidState = static_cast<BOIDSTATE>(state);
    }

    void ZHM3Boid::PostSave(ISerializerStream& stream)
    {
        if (stream.m_Content == ISerializerStream::CONTENT_SavedGame)
            ExchangeBoidState(stream);
    }

    bool ZHM3Boid::PostLoad(ISerializerStream& stream)
    {
        const bool result = ZLNKOBJ::PostLoad(stream);
        if (stream.m_Content == ISerializerStream::CONTENT_SavedGame)
            ExchangeBoidState(stream);
        return result;
    }

    // PC 0x658E20, inherited slot 89 (0x164); PS2 0x5FC8A0.
    int32_t ZHM3Boid::ClassCommand(ZMSGID message, void* data)
    {
        if (msgProjectileHit == message)
        {
            ProcessProjectileHit(static_cast<SHitInfo*>(data));
        }
        else if (msgSound == message && data)
        {
            auto* sounds = static_cast<REFTAB*>(data);
            RefRun run{};
            sounds->RunInitNxtRef(&run);
            for (uint32_t* event = sounds->RunNxtRefPtr(&run); event; event = sounds->RunNxtRefPtr(&run))
            {
                switch (event[3])
                {
                    case 1:
                    case 4:
                    case 5:
                    case 11:
                    case 14:
                    case 15:
                    case 17:
                        SendCommand(2063, nullptr, nullptr);
                        break;
                    default:
                        break;
                }
            }
        }
        return ZGEOM::ClassCommand(message, data);
    }

    // PC 0x658D30, native slot 239 (0x3BC).
    void ZHM3Boid::ProcessProjectileHit(SHitInfo* hit)
    {
        GetLocalPoint(hit->pColi->cp);
        int bone = 0;
        switch (GetBoneFromPoint(hit->pColi->cp))
        {
            case 1: bone = 2; break;
            case 2: bone = 1; break;
            case 5: bone = 3; break;
            case 6: bone = 5; break;
            case 8: bone = 4; break;
            case 9: bone = 6; break;
            default: break;
        }

        SBoidActorDamagePayload payload{};
        payload.hit.fHitPos = hit->pColi->cp;
        payload.hit.fHitDir = hit->pColi->ln;
        payload.hit.iDamage = 10;
        payload.hit.rOwner = hit->rWeaponOwner;
        payload.hit.szAnimName = "";
        payload.hit.iBoneNum = bone;
        payload.hit.iDamageType = 1;
        payload.hit.iBigForce = 0;
        payload.hit.rWeapon = 0;
        payload.animControl = 1;
        SendCommand(0x921, &payload, nullptr);
    }

    void ZHM3Boid::EnableBehavior(uint32_t bit, bool enabled)
    {
        const bool wasEnabled = (m_BehaviorMask & bit) != 0;
        if (wasEnabled != enabled)
        {
            const uint32_t count = ((m_BehaviorMask >> 17) + (enabled ? 1u : -1u)) & 31u;
            m_BehaviorMask = (m_BehaviorMask & ~BEHAVIOR_COUNT) | (count << 17);
        }
        m_BehaviorMask = enabled ? m_BehaviorMask | bit : m_BehaviorMask & ~bit;
    }

    void ZHM3Boid::DisableAllBehaviors() // PC 0x6586B0
    {
        m_BehaviorMask &= ~(FLEE | WANDER | SEPARATION | COHESION | ALLIGNMENT | FALL | BOX | WAYPOINTS
            | SEEK | SPHERE | CONSTANT_FORCE | BEHAVIOR_COUNT);
        m_vForceConstraint = {1.0f, 1.0f, 1.0f};
        m_vConstantForce.Reset();
        m_vBoxForce.Reset();
    }

    void ZHM3Boid::DisableBoid()
    {
        DisableAllBehaviors();
        DisableClassCall(16);
        m_eBoidState = DEAD;
    }

    void ZHM3Boid::SetMinMaxSpeed(float minSpeed, float maxSpeed)
    { m_fMinSpeed = minSpeed; m_fMaxSpeed = maxSpeed; }
    void ZHM3Boid::ResetSpeed() { m_vVelocity.Reset(); }
    void ZHM3Boid::SetMinMaxForce(float minForce, float maxForce)
    { m_fMinForce = minForce; m_fMaxForce = maxForce; }
    void ZHM3Boid::SetVisionRangeAndAngle(float range, float angle)
    {
        m_fVisionRange = range;
        m_fVisionAngle = angle;
        m_fCosVisionAngle = static_cast<float>(std::cos(angle * 0.0087266462));
    }
    void ZHM3Boid::ApplyConstantForce(float x, float y, float z, bool enabled)
    {
        m_vConstantForce = {x, y, z};
        m_BehaviorMask = enabled ? m_BehaviorMask | CONSTANT_FORCE : m_BehaviorMask & ~CONSTANT_FORCE;
    }
    void ZHM3Boid::EnableBanking(bool enabled)
    { m_BehaviorMask = enabled ? m_BehaviorMask | BANKING : m_BehaviorMask & ~BANKING; }
    void ZHM3Boid::UpdateLocalSpace(bool enabled)
    { m_BehaviorMask = enabled ? m_BehaviorMask | LOCAL_SPACE : m_BehaviorMask & ~LOCAL_SPACE; }
    void ZHM3Boid::SetForceConstraint(float x, float y, float z)
    {
        m_vForceConstraint = {x, y, z};
        Constrain(m_vVelocity, m_vForceConstraint);
    }
    void ZHM3Boid::EnableSeparation(float weight, int enabled)
    {
        EnableBehavior(SEPARATION, enabled != 0);
        if (enabled) m_fSeparation = weight;
    }
    void ZHM3Boid::EnableCohesion(int enabled) { EnableBehavior(COHESION, enabled != 0); }
    void ZHM3Boid::EnableAllignment(int enabled) { EnableBehavior(ALLIGNMENT, enabled != 0); }
    void ZHM3Boid::EnableFlee(ZREF target, float distance, int enabled)
    {
        EnableBehavior(FLEE, enabled != 0);
        if (enabled) m_fFleeDistance = distance;
        m_pFlee = enabled ? ZGEOM::RefToPtr(target) : nullptr;
    }
    void ZHM3Boid::EnableFall(float x, float y, float z, int enabled)
    {
        EnableBehavior(FALL, enabled != 0);
        if (enabled) m_vFall = {x, y, z};
    }
    void ZHM3Boid::EnableStayInBox(ZREF box, int enabled)
    {
        if (!box) return;
        EnableBehavior(BOX, enabled != 0);
        if (enabled)
        {
            m_pBox = ZGEOM::RefToPtr(box);
            m_vBoxSize = m_pBox->Size();
            m_mBox.Reset();
            m_pBox->BaseGeom()->GetRootMat(m_mBox);
        }
        else
        {
            m_pBox = nullptr;
            m_vBoxSize.Reset();
        }
    }
    void ZHM3Boid::EnableStayInSphere(ZREF sphere, float radius, int enabled)
    {
        EnableBehavior(SPHERE, enabled != 0);
        if (enabled)
        {
            m_pSphere = ZGEOM::RefToPtr(sphere);
            ZASSERT(m_pSphere);
            m_pSphere->GetRootPoint(m_vSphere);
            m_fSphereRadius = radius;
        }
        else
        {
            m_pSphere = nullptr;
            m_fSphereRadius = 0.0f;
        }
    }
    void ZHM3Boid::EnableStayInSphere(const ZVector3& position, float radius, int enabled)
    {
        EnableBehavior(SPHERE, enabled != 0);
        m_pSphere = nullptr;
        if (enabled) m_vSphere = position;
        m_fSphereRadius = enabled ? radius : 0.0f;
    }
    void ZHM3Boid::EnableWander2D(float jitter, float radius, float side, float forward, int enabled)
    {
        EnableBehavior(WANDER, enabled != 0);
        if (enabled)
        {
            m_fWanderJitter = jitter;
            m_fWanderRadius = radius;
            m_fWanderForward = forward;
            m_fWanderSide = side;
            SetUpVector(0.0f, 1.0f, 0.0f);
        }
    }
    void ZHM3Boid::EnableSeek(ZREF target, const ZVector3& position, int enabled)
    {
        EnableBehavior(SEEK, enabled != 0);
        if (enabled)
        {
            if (target) m_pSeek = ZGEOM::RefToPtr(target);
            else m_vSeek = position;
        }
        else m_pSeek = nullptr;
    }

    void ZHM3Boid::EnableFollowWaypoints(ZREF list, float distance, int loop, int enabled)
    {
        ZLIST* waypoints = enabled ? ref_cast<ZLIST>(list) : nullptr;
        if (!waypoints)
        {
            EnableBehavior(WAYPOINTS, false);
            m_pWaypoints = nullptr;
            return;
        }
        m_pWaypoints = waypoints;
        EnableBehavior(WAYPOINTS, true);
        m_iWaypoint = 0;
        m_fWaypointDistance = distance;
        m_iWaypointLoop = static_cast<uint8_t>(loop);
        m_iWaypointStep = 1;
        m_iWaypointCount = static_cast<uint8_t>(waypoints->m_pZList ? waypoints->m_pZList->Count() : 0);
        if (m_iWaypointCount)
        {
            m_pWaypoint = ZGEOM::RefToPtr((*waypoints->m_pZList)[m_iWaypoint]);
            GetWayPointPos();
        }
        else
        {
            printf("Warning: empty waypoint list\n");
            EnableBehavior(WAYPOINTS, false);
        }
    }

    // PC 0x658F90 and PS2 0x5FD7F8 both use the stored drag bone, not boneId.
    float ZHM3Boid::GetDistanceFromBoneToObject(int, ZREF target) const
    {
        ZGEOM* object = ZGEOM::RefToPtr(target);
        if (!object) return -1.0f;
        ZMat3x3 matrix;
        ZVector3 position, targetPosition;
        m_pBoneModify->GetIKBoneMatPos(matrix, position, m_iDragBone, this, nullptr);
        GetRootPoint(position);
        object->GetRootPoint(targetPosition);
        return vdist(position, targetPosition);
    }

    void ZHM3Boid::SetDragTarget(ZREF target, int boneId, const ZVector3& offset)
    {
        if (target)
        {
            m_pDragTarget = static_cast<ZIKLNKOBJ*>(ZGEOM::RefToPtr(target));
            m_vDragOffset = offset;
            m_iDragBone = static_cast<uint8_t>(boneId);
            m_BehaviorMask &= ~RELEASE_DRAG;
            ZCheckVisible::m_pCheckVisible->RemoveSeer(ZGEOM::RefToPtr(target));
            ZCheckVisible::m_pCheckVisible->RemoveSeeableActor(static_cast<ZLNKWHANDS*>(ZGEOM::RefToPtr(target)));
        }
        else m_BehaviorMask |= RELEASE_DRAG;
    }
    void ZHM3Boid::ReleaseDragTarget(bool disableRagdoll)
    {
        m_BehaviorMask |= RELEASE_DRAG;
        m_BehaviorMask = disableRagdoll ? m_BehaviorMask | DISABLE_DRAG_RAGDOLL : m_BehaviorMask & ~DISABLE_DRAG_RAGDOLL;
    }
    void ZHM3Boid::SetGlobalBoneScale(float scale) { m_pBoneModify->m_fGlobalScale = scale; }

    void ZHM3Boid::UpdateDrag() // PC 0x659020
    {
        if (!m_pDragTarget->ActivateRagdoll(true, true, true)) return;
        ZBoneModifyBase* modifier = m_pDragTarget->m_pBoneModify;
        if (!(m_BehaviorMask & RELEASE_DRAG))
        {
            ZMat3x3 matrix;
            ZVector3 bonePosition, points[3];
            m_pBoneModify->GetIKBoneMatPos(matrix, bonePosition, m_iDragBone, this, nullptr);
            modifier->GetParticlePos(points[0], 5);
            modifier->GetParticlePos(points[1], 6);
            modifier->GetParticlePos(points[2], 8);
            const float width = vdist(points[0], points[1]);
            const float height = vdist(points[0], points[2]);
            points[0] = m_vDragOffset;
            points[1] = m_vDragOffset;
            points[1].x += width;
            points[2] = m_vDragOffset;
            points[2].y += height;
            const int particles[] = {5, 6, 8};
            for (int i = 0; i < 3; ++i)
            {
                TransformRootVector(points[i], matrix);
                v3add(points[i], bonePosition);
                GetRootPoint(points[i]);
                modifier->FixParticle(particles[i], points[i]);
            }
        }
        else
        {
            modifier->UnfixParticle(5);
            modifier->UnfixParticle(6);
            modifier->UnfixParticle(8);
            if (m_BehaviorMask & DISABLE_DRAG_RAGDOLL)
                modifier->ActivateRagdoll(m_pDragTarget, false, true, false);
            m_pDragTarget = nullptr;
        }
    }

    void ZHM3Boid::SetPos(float x, float y, float z) // PC 0x659270
    {
        ZMat3x3 matrix;
        ZVector3 position;
        m_pMover->GetRootTM(matrix, position);
        position = {x, y, z};
        m_pMover->SetRootTM(matrix, position);
        m_vPosition = position;
    }

    void ZHM3Boid::SetUpVector(float x, float y, float z) // PC 0x6595B0
    {
        m_mLocalSpace.YAxis() = {x, y, z};
        vnorm(m_mLocalSpace.YAxis());
        vcross(m_mLocalSpace.XAxis(), m_mLocalSpace.YAxis(), m_mLocalSpace.ZAxis());
        vnorm(m_mLocalSpace.XAxis());
        vcross(m_mLocalSpace.ZAxis(), m_mLocalSpace.XAxis(), m_mLocalSpace.YAxis());
        m_pMover->SetMat(m_mLocalSpace);
        m_vFacing = m_mLocalSpace.ZAxis();
        vneg(m_vFacing);
    }

    void ZHM3Boid::ShootIntoGround() // PC 0x659720
    {
        COLI collision;
        collision.lp = m_vPosition;
        collision.lp.y += 100.0f;
        collision.ln = {0.0f, -200.0f, 0.0f};
        collision.m_bBothSides = false;
        if (g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(&collision, GT_StdObjs, 32, -1, true, false))
        {
            m_vPosition = collision.cp;
            m_pMover->SetPos(m_vPosition);
            SetUpVector(0.0f, 1.0f, 0.0f);
        }
    }


    // PC 0x6597E0/0x659920/0x659A80/0x659B70: combined flocking has a different separation radius.
    void ZHM3Boid::Flocking(ZVector3& force, bool separation, bool cohesion, bool allignment)
    {
        if (separation && !cohesion && !allignment && !m_pBoidList) return;
        ZVector3 separationForce, center, facing;
        int neighbors = 0;
        const bool combined = separation && cohesion && allignment;
        const int count = m_pBoidList->m_pZList->Count();
        for (int i = 0; i < count; ++i)
        {
            auto* boid = static_cast<ZHM3Boid*>(ZGEOM::RefToPtr((*m_pBoidList->m_pZList)[i]));
            if (boid == this || boid->m_eBoidState == DEAD) continue;
            ZVector3 direction;
            vsub(direction, boid->m_vPosition, m_vPosition);
            const float distance = vnorm(direction);
            if (distance >= m_fVisionRange || vdot(direction, m_vFacing) <= m_fCosVisionAngle
                || (distance == 0.0f && (separation || allignment))) continue;
            if (separation)
            {
                const float radius = m_fSeparation + m_fRadius + (combined ? m_fRadius : boid->m_fRadius);
                if (distance < radius)
                {
                    ZVector3 push;
                    vscalar(push, direction, (radius / distance - 1.0f) * 100.0f);
                    v3add(separationForce, push);
                }
            }
            if (cohesion) v3add(center, boid->m_vPosition);
            if (allignment) v3add(facing, boid->m_vFacing);
            ++neighbors;
        }
        if (separation) vsub(force, force, separationForce);
        if (neighbors)
        {
            if (allignment)
            {
                vscalar(facing, 1.0f / neighbors);
                vsub(facing, facing, m_vFacing);
                vscalar(facing, 10.0f);
                v3add(force, facing);
            }
            if (cohesion)
            {
                vscalar(center, 1.0f / neighbors);
                vsub(center, center, m_vPosition);
                v3add(force, center);
            }
        }
    }

    void ZHM3Boid::Wander2D(ZVector3& force) // PC 0x659DA0
    {
        m_fWanderAngle += (g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) - 0.5f) * m_fWanderJitter;
        ZVector3 forward{m_vFacing.x, 0.0f, m_vFacing.z};
        ZVector3 side = m_mLocalSpace.XAxis();
        vscalar(forward, std::cos(m_fWanderAngle) * m_fWanderRadius + m_fWanderForward);
        vscalar(side, std::sin(m_fWanderAngle) * m_fWanderRadius + m_fWanderSide);
        v3add(force, forward);
        v3add(force, side);
    }

    void ZHM3Boid::Flee(ZVector3& force) // PC 0x659E70
    {
        if (!m_pFlee) return;
        ZMat3x3 matrix;
        ZVector3 position, direction;
        m_pFlee->GetRootTM(matrix, position);
        vsub(direction, m_vPosition, position);
        const float distance = vlen(direction);
        if (distance < m_fFleeDistance)
        {
            vsetlen(direction, m_fMaxSpeed / distance * m_fFleeDistance);
            vsub(direction, direction, m_vVelocity);
            v3add(force, direction);
        }
    }

    void ZHM3Boid::Fall(ZVector3& force) // PC 0x659F20
    {
        COLI collision;
        collision.lp = m_vPosition;
        vsub(collision.ln, m_vPosition, m_vPreviousPosition);
        vscalar(collision.ln, 1.1f);
        collision.m_bBothSides = false;
        if (g_pSysInterface->m_pEngineData->m_pRoot->ChkLineColi(&collision, GT_StdObjs, 32, -1, true, false))
        {
            m_vPosition = collision.cp;
            m_pMover->SetPos(m_vPosition);
            SetUpVector(0.0f, 1.0f, 0.0f);
            m_vVelocity.Reset();
            m_fSpeed = 0.0f;
            m_vForce.Reset();
            DisableAllBehaviors();
            SendCommand(2050, nullptr, nullptr);
        }
        else
        {
            vscalar(m_vVelocity, 0.99f);
            m_fSpeed *= 0.99f;
            v3add(force, m_vFall);
        }
    }

    void ZHM3Boid::StayInBox(ZVector3& force) // PC 0x65A070, PS2 0x5FF6D0
    {
        ZVector3 prediction;
        vaddscalar(prediction, m_vPosition, m_vFacing, m_fVisionRange);
        m_pBox->GetLocalPoint(prediction);
        bool outside = false;
        for (int i = 0; i < 3; ++i)
        {
            const float overshoot = std::fabs(prediction[i]) - m_vBoxSize[i];
            if (overshoot > 0.0f)
            {
                outside = true;
                prediction[i] = prediction[i] <= 0.0f ? overshoot - m_vBoxSize[i] : m_vBoxSize[i] - overshoot;
            }
        }
        if (!outside) return;
        ZVector3 position = m_vPosition;
        m_pBox->GetLocalPoint(position);
        ZVector3 correction;
        bool reposition = false;
        for (int i = 0; i < 3; ++i)
        {
            ZVector3 axis = i == 0 ? m_mBox.XAxis() : i == 1 ? m_mBox.YAxis() : m_mBox.ZAxis();
            const bool negative = prediction[i] <= 0.0f;
            const float distance = std::fabs(position[i] + (negative ? m_vBoxSize[i] : -m_vBoxSize[i]));
            if (distance < m_fSpeed)
                vscalar(axis, (negative ? 1.0f : -1.0f) * m_fMaxSpeed / (distance < 1.0f ? 1.0f : distance));
            if (std::fabs(position[i]) > m_vBoxSize[i])
            {
                position[i] = position[i] <= 0.0f ? 10.0f - m_vBoxSize[i] : m_vBoxSize[i] - 10.0f;
                reposition = true;
            }
            v3add(correction, axis);
        }
        if (reposition)
        {
            m_pBox->GetRootPoint(position);
            m_vPosition = position;
        }
        m_pBox->GetRootPoint(prediction);
        ZVector3 projected;
        vaddscalar(projected, m_vPosition, m_vFacing, m_fSpeed);
        vsub(prediction, prediction, projected);
        vsetlen(prediction, m_fMaxForce);
        m_pBox->GetRootVect(correction);
        vsetlen(correction, m_fMaxForce);
        vadd(m_vBoxForce, prediction, correction);
        v3add(force, m_vBoxForce);
        m_iBoxForceAge = 0;
    }

    void ZHM3Boid::SeekPoint(ZVector3& force, const ZMat3x3& matrix, const ZVector3& point)
    {
        ZVector3 desired;
        vsub(desired, point, m_vPosition);
        vsetlen(desired, m_fMaxSpeed);
        vsub(desired, desired, m_vVelocity);
        if (vdot(desired, matrix.YAxis()) < 5.0f && vdot(desired, matrix.XAxis()) < 5.0f
            && vdot(desired, matrix.ZAxis()) < 0.0f)
            vaddscalar(desired, desired, matrix.XAxis(), 40.0f);
        v3add(force, desired);
    }

    void ZHM3Boid::Seek(ZVector3& force)
    {
        ZMat3x3 matrix;
        ZVector3 point;
        if (m_pSeek) m_pSeek->GetRootTM(matrix, point);
        else { point = m_vSeek; matrix.Reset(); }
        SeekPoint(force, matrix, point);
    }

    void ZHM3Boid::StayInSphere(ZVector3& force) // PC 0x65A5A0
    {
        ZVector3 prediction = m_vFacing;
        vsetlen(prediction, m_fVisionRange * 0.25f);
        v3add(prediction, m_vPosition);
        if (m_pSphere) m_pSphere->GetLocalPoint(prediction);
        else vsub(prediction, prediction, m_vSphere);
        const float distance = vlen(prediction);
        if (distance > m_fSphereRadius * 0.95f)
        {
            m_vSphereForce = prediction;
            if (m_pSphere) m_pSphere->GetRootVect(m_vSphereForce);
            vscalar(m_vSphereForce, -1.0f / distance);
            const float magnitude = distance > m_fSphereRadius ? m_fMaxForce
                : (m_fSphereRadius - distance) / m_fSphereRadius * m_fMaxForce;
            vscalar(m_vSphereForce, magnitude);
            v3add(force, m_vSphereForce);
        }
        vscalar(m_vSphereForce, 0.6f);
    }

    void ZHM3Boid::GetWayPointPos()
    {
        if (auto* box = geom_cast<ZBoxPrimitive>(m_pWaypoint)) box->CalcPositionInBox(m_vWaypoint);
        else { m_vWaypoint.Reset(); m_pWaypoint->GetRootPoint(m_vWaypoint); }
    }

    void ZHM3Boid::FollowWaypoints(ZVector3& force) // PC 0x65A860
    {
        ZVector3 direction;
        vsub(direction, m_vWaypoint, m_vPosition);
        if (vlen(direction) > m_fWaypointDistance)
        {
            ZMat3x3 matrix;
            matrix.Reset();
            SeekPoint(force, matrix, m_vWaypoint);
            return;
        }
        m_iWaypoint = static_cast<uint8_t>(m_iWaypoint + m_iWaypointStep);
        const char* message = nullptr;
        bool approachingEnd = false;
        if (m_iWaypoint < m_iWaypointCount) message = "SwitchingWaypoint";
        else if (m_iWaypointLoop == 0) { message = "ApproachingPathEnd"; approachingEnd = true; }
        else if (m_iWaypointLoop == 1) { m_iWaypoint = 0; message = "RestartingPath"; }
        else if (m_iWaypointLoop == 2)
        {
            m_iWaypointStep = -m_iWaypointStep;
            m_iWaypoint = static_cast<uint8_t>(m_iWaypoint + m_iWaypointStep);
            message = "ReversingPath";
        }
        if (!message) return;
        const ZMSGID command = g_pSysInterface->m_pEngineData->RegisterZMsg(message, 0, __FILE__, __LINE__);
        SendCommand(this, command, nullptr);
        if (approachingEnd) return;
        m_pWaypoint = ZGEOM::RefToPtr((*m_pWaypoints->m_pZList)[m_iWaypoint]);
        GetWayPointPos();
    }

    void ZHM3Boid::UpdatePosVel(float delta) // PC 0x659340
    {
        if (m_BehaviorMask & WANDER)
        {
            m_vVelocity.y = 0.0f;
            m_vForce.y = 0.0f;
            m_vPreviousForce.y = 0.0f;
        }
        vaddscalar(m_vPosition, m_vPosition, m_vVelocity, delta);
        ZVector3 force = m_vForce;
        if (vdot(m_vPreviousForce, force) < 0.0f) v3add(force, m_vPreviousForce);
        vaddscalar(m_vVelocity, m_vVelocity, force, delta / m_fMass);
        Truncate(m_vVelocity, m_fMinSpeed, m_fMaxSpeed);
        const float speed = vlen(m_vVelocity);
        if (speed > 0.1f) vnorm(m_vFacing, m_vVelocity);
        m_fSpeed = speed;
    }

    void ZHM3Boid::UpdateLocalSpace() // PC 0x659490
    {
        const ZVector3 oldUp = m_mLocalSpace.YAxis();
        ZVector3 facing = m_vFacing;
        vneg(facing);
        createmat(m_mLocalSpace, facing, nullptr);
        if (m_BehaviorMask & BANKING)
        {
            ZVector3 bank;
            vscalar(bank, m_mLocalSpace.XAxis(), vdot(m_mLocalSpace.XAxis(), m_vForce));
            vaddscalar(m_vBankingUp, bank, m_mLocalSpace.YAxis(), m_fMaxForce);
            vnorm(m_vBankingUp);
            vsub(bank, m_vBankingUp, oldUp);
            vaddscalar(m_mLocalSpace.YAxis(), oldUp, bank, 0.01f);
            vnorm(m_mLocalSpace.YAxis());
            vcross(m_mLocalSpace.XAxis(), m_mLocalSpace.YAxis(), m_mLocalSpace.ZAxis());
            vnorm(m_mLocalSpace.XAxis());
            vcross(m_mLocalSpace.ZAxis(), m_mLocalSpace.XAxis(), m_mLocalSpace.YAxis());
            vnorm(m_mLocalSpace.ZAxis());
        }
    }

    void ZHM3Boid::ClassFrameUpdate() // PC 0x65AB80
    {
        if (!(BaseGeom()->m_lControl & 0x1000) && (g_pSysInterface->m_lFrameCount & 7) != m_iSequence) return;
        ZIKLNKOBJ::ClassFrameUpdate();
        m_mLocalSpace = m_pMover->BaseGeom()->m_mMat;
        m_vPosition = m_pMover->Pos();
        if ((m_BehaviorMask & BEHAVIOR_COUNT) || (m_BehaviorMask & CONSTANT_FORCE))
        {
            m_vForce = m_vConstantForce;
            if (m_BehaviorMask & BOX) StayInBox(m_vForce);
            if (m_BehaviorMask & FLEE) Flee(m_vForce);
            if ((m_BehaviorMask & WANDER) && m_iBoxForceAge >= 30) Wander2D(m_vForce);
            if ((m_BehaviorMask & (SEPARATION | COHESION | ALLIGNMENT)) == (SEPARATION | COHESION | ALLIGNMENT))
                Flocking(m_vForce, true, true, true);
            else
            {
                if (m_BehaviorMask & SEPARATION) Flocking(m_vForce, true, false, false);
                if (m_BehaviorMask & COHESION) Flocking(m_vForce, false, true, false);
                if (m_BehaviorMask & ALLIGNMENT) Flocking(m_vForce, false, false, true);
            }
            if (m_BehaviorMask & FALL) Fall(m_vForce);
            if (m_BehaviorMask & WAYPOINTS) FollowWaypoints(m_vForce);
            if (m_BehaviorMask & SPHERE)
            {
                v3add(m_vForce, m_vSphereForce);
                StayInSphere(m_vForce);
            }
            if (m_BehaviorMask & SEEK) Seek(m_vForce);
            if (m_iBoxForceAge < 30) { vscalar(m_vBoxForce, 0.99f); ++m_iBoxForceAge; }
            v3add(m_vForce, m_vBoxForce);
            Constrain(m_vForce, m_vForceConstraint);
            Truncate(m_vForce, m_fMinForce, m_fMaxForce);
            m_vPreviousPosition = m_vPosition;
            UpdatePosVel(g_pSysInterface->DeltaFrameTime);
            m_pMover->SetPos(m_vPosition);
            if ((m_BehaviorMask & LOCAL_SPACE) && ((m_BehaviorMask & BEHAVIOR_COUNT) || (m_BehaviorMask & CONSTANT_FORCE)))
            {
                UpdateLocalSpace();
                m_pMover->SetMat(m_mLocalSpace);
            }
            vscalar(m_vPreviousForce, 0.5f);
            vscalar(m_vForce, 0.5f);
            v3add(m_vPreviousForce, m_vForce);
        }
        if (m_pDragTarget) UpdateDrag();
    }
}
