#pragma once

#include <Glacier/IK/ZIKLNKOBJ.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Physics/SHitInfo.h>
#include <Glacier/ZMessageResolver.h>

namespace Hitman
{
    class ZHM3Boid : public Glacier::ZIKLNKOBJ
    {
    public:
        DECLARE_GEOM_CLASS(ZHM3Boid, 0x200449u);
        STATIC_CLASS_VAR(ZHM3Boid, Glacier::ZMessageResolver, msgProjectileHit);
        STATIC_CLASS_VAR(ZHM3Boid, Glacier::ZMessageResolver, msgSound);

        enum BOIDSTATE : int32_t { DEAD = 0, ALIVE = 1 };

        ZHM3Boid(const char* name, Glacier::ZBaseGeom* base);
        ~ZHM3Boid() override;
        const Glacier::RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        Glacier::ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void ClassInit() override;
        void ClassInit2() override;
        void ClassFrameUpdate() override;
        int32_t ClassCommand(Glacier::ZMSGID message, void* data) override;
        void PostSave(Glacier::ISerializerStream& stream) override;
        bool PostLoad(Glacier::ISerializerStream& stream) override;

        // Native PC tail at 0x79E4D8: slots 239..242, offsets 0x3BC..0x3C8.
        virtual void ProcessProjectileHit(Glacier::SHitInfo* hit);
        virtual void SetPos(float x, float y, float z);
        virtual void SetUpVector(float x, float y, float z);
        virtual void ShootIntoGround();

        BOIDSTATE GetBoidState() const { return m_eBoidState; }
        void SetBoidState(BOIDSTATE state) { m_eBoidState = state; }
        void DisableBoid();
        void DisableAllBehaviors();
        void SetMinMaxSpeed(float minSpeed, float maxSpeed);
        void ResetSpeed();
        void SetMinMaxForce(float minForce, float maxForce);
        void SetVisionRangeAndAngle(float range, float angle);
        void ApplyConstantForce(float x, float y, float z, bool enabled);
        void EnableBanking(bool enabled);
        void UpdateLocalSpace(bool enabled);
        void SetForceConstraint(float x, float y, float z);
        void EnableSeparation(float weight, int enabled);
        void EnableCohesion(int enabled);
        void EnableAllignment(int enabled);
        void EnableFlee(Glacier::ZREF target, float distance, int enabled);
        void EnableFall(float x, float y, float z, int enabled);
        void EnableStayInBox(Glacier::ZREF box, int enabled);
        void EnableStayInSphere(Glacier::ZREF sphere, float radius, int enabled);
        void EnableStayInSphere(const Glacier::ZVector3& position, float radius, int enabled);
        void EnableFollowWaypoints(Glacier::ZREF list, float distance, int loop, int enabled);
        void EnableWander2D(float jitter, float radius, float side, float forward, int enabled);
        void EnableSeek(Glacier::ZREF target, const Glacier::ZVector3& position, int enabled);
        float GetDistanceFromBoneToObject(int boneId, Glacier::ZREF target) const;
        void SetDragTarget(Glacier::ZREF target, int boneId, const Glacier::ZVector3& offset);
        void ReleaseDragTarget(bool disableRagdoll);
        void SetGlobalBoneScale(float scale);

        // PC 0x658450 / 0x65AEA0: ZIKLNKOBJ base, allocation 0x338.
        float m_fSpeed;                         // 0x190
        float m_fMinSpeed;                      // 0x194
        float m_fMaxSpeed;                      // 0x198
        float m_fMinForce;                      // 0x19C
        float m_fMaxForce;                      // 0x1A0
        float m_fMass;                          // 0x1A4
        Glacier::ZREF m_rBoidList;              // 0x1A8
        uint32_t m_iType;                       // 0x1AC
        Glacier::ZLIST* m_pBoidList;             // 0x1B0
        Glacier::ZGEOM* m_pMover;               // 0x1B4
        BOIDSTATE m_eBoidState;                 // 0x1B8
        Glacier::ZVector3 m_vPosition;          // 0x1BC
        Glacier::ZVector3 m_vPreviousPosition;  // 0x1C8
        Glacier::ZMat3x3 m_mLocalSpace;          // 0x1D4
        float m_fRadius;                        // 0x1F8
        Glacier::ZVector3 m_vVelocity;          // 0x1FC
        Glacier::ZVector3 m_vFacing;            // 0x208
        Glacier::ZVector3 m_vForce;             // 0x214
        Glacier::ZVector3 m_vPreviousForce;     // 0x220
        Glacier::ZVector3 m_vForceConstraint;   // 0x22C
        Glacier::ZVector3 m_vConstantForce;     // 0x238
        Glacier::ZVector3 m_vBankingUp;         // 0x244
        float m_fVisionRange;                   // 0x250
        float m_fVisionAngle;                   // 0x254
        float m_fCosVisionAngle;                // 0x258
        uint32_t m_BehaviorMask;                // 0x25C
        float m_fFleeDistance;                  // 0x260
        Glacier::ZGEOM* m_pFlee;                // 0x264
        float m_fWanderAngle;                   // 0x268
        float m_fWanderJitter;                  // 0x26C
        float m_fWanderRadius;                  // 0x270
        float m_fWanderForward;                 // 0x274
        float m_fWanderSide;                    // 0x278
        float m_fSeparation;                    // 0x27C
        Glacier::ZVector3 m_vFall;              // 0x280
        Glacier::ZGEOM* m_pBox;                 // 0x28C
        Glacier::ZVector3 m_vBoxSize;           // 0x290
        Glacier::ZVector3 m_vBoxForce;          // 0x29C
        uint8_t m_iBoxForceAge;                 // 0x2A8
        RE_ADD_PADDING(3);
        Glacier::ZMat3x3 m_mBox;                // 0x2AC
        Glacier::ZLIST* m_pWaypoints;           // 0x2D0
        Glacier::ZGEOM* m_pWaypoint;            // 0x2D4
        Glacier::ZVector3 m_vWaypoint;          // 0x2D8
        float m_fWaypointDistance;              // 0x2E4
        uint8_t m_iWaypointLoop;                // 0x2E8
        uint8_t m_iWaypoint;                    // 0x2E9
        int8_t m_iWaypointStep;                 // 0x2EA
        uint8_t m_iWaypointCount;               // 0x2EB
        Glacier::ZGEOM* m_pSeek;                // 0x2EC
        Glacier::ZVector3 m_vSeek;              // 0x2F0
        Glacier::ZGEOM* m_pSphere;              // 0x2FC
        Glacier::ZVector3 m_vSphere;            // 0x300
        float m_fSphereRadius;                  // 0x30C
        Glacier::ZVector3 m_vSphereForce;       // 0x310
        Glacier::ZIKLNKOBJ* m_pDragTarget;       // 0x31C
        Glacier::ZVector3 m_vDragOffset;        // 0x320
        uint8_t m_iDragBone;                    // 0x32C
        RE_ADD_PADDING(3);
        uint32_t m_iSequence;                   // 0x330
        RE_ADD_PADDING(4);

    private:
        enum : uint32_t
        {
            FLEE = 1, WANDER = 2, SEPARATION = 4, COHESION = 8, ALLIGNMENT = 0x10,
            FALL = 0x20, BOX = 0x40, WAYPOINTS = 0x80, SEEK = 0x100, SPHERE = 0x200,
            CONSTANT_FORCE = 0x8000, BANKING = 0x10000, BEHAVIOR_COUNT = 0x3E0000,
            LOCAL_SPACE = 0x400000, RELEASE_DRAG = 0x800000, DISABLE_DRAG_RAGDOLL = 0x1000000
        };
        void EnableBehavior(uint32_t bit, bool enabled);
        void ExchangeBoidState(Glacier::ISerializerStream& stream);
        void UpdateDrag();
        void UpdatePosVel(float delta);
        void UpdateLocalSpace();

        void Flocking(Glacier::ZVector3& force, bool separation, bool cohesion, bool allignment);
        void Wander2D(Glacier::ZVector3& force);
        void Flee(Glacier::ZVector3& force);
        void Fall(Glacier::ZVector3& force);
        void StayInBox(Glacier::ZVector3& force);
        void SeekPoint(Glacier::ZVector3& force, const Glacier::ZMat3x3& matrix, const Glacier::ZVector3& point);
        void Seek(Glacier::ZVector3& force);
        void StayInSphere(Glacier::ZVector3& force);
        void FollowWaypoints(Glacier::ZVector3& force);
        void GetWayPointPos();
    };
    RE_VERIFY_SIZE(ZHM3Boid, 0x338);
    RE_VERIFY_OFFSET(ZHM3Boid, m_fSpeed, 0x190);
    RE_VERIFY_OFFSET(ZHM3Boid, m_eBoidState, 0x1B8);
    RE_VERIFY_OFFSET(ZHM3Boid, m_mLocalSpace, 0x1D4);
    RE_VERIFY_OFFSET(ZHM3Boid, m_vFacing, 0x208);
    RE_VERIFY_OFFSET(ZHM3Boid, m_BehaviorMask, 0x25C);
    RE_VERIFY_OFFSET(ZHM3Boid, m_mBox, 0x2AC);
    RE_VERIFY_OFFSET(ZHM3Boid, m_pWaypoints, 0x2D0);
    RE_VERIFY_OFFSET(ZHM3Boid, m_pDragTarget, 0x31C);
    RE_VERIFY_OFFSET(ZHM3Boid, m_iSequence, 0x330);
}
