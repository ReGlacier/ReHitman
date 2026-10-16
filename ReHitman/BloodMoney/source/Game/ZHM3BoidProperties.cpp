#include <BloodMoney/Game/ZHM3Boid.h>
#include <Glacier/RTP/VirtualTables.h>

namespace Hitman
{
    using namespace Glacier;

    namespace
    {
        // PC 0x812814..0x812C5F: 55 unnamed properties, in this exact linked-list order.
        // Shipped offsets are relative to ZSerializableBase at +4, not the complete object.
        template <typename T, typename U>
        RTP::ZDataProperty<T> Property(RTP::cNode* next,
            RTP::tVirtualTable<RTP::ZDataProperty<T>>* table, U* offset, uint32_t filter = 2)
        {
            return {{next, nullptr, filter}, table, reinterpret_cast<T*>(offset)};
        }

        auto DragBone = Property(nullptr, &RTP::VirtualTables::Data_uchar, CLASS_PROPERTY(ZHM3Boid, m_iDragBone));
        auto DragOffset = Property(&DragBone.m_Node, &RTP::VirtualTables::Data_float_3, CLASS_PROPERTY(ZHM3Boid, m_vDragOffset));
        auto DragTarget = Property(&DragOffset.m_Node, &RTP::VirtualTables::Data_ZIKLNKOBJ_ptr, CLASS_PROPERTY(ZHM3Boid, m_pDragTarget));
        auto SphereForce = Property(&DragTarget.m_Node, &RTP::VirtualTables::Data_float_3, CLASS_PROPERTY(ZHM3Boid, m_vSphereForce));
        auto SphereRadius = Property(&SphereForce.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fSphereRadius));
        auto SpherePosition = Property(&SphereRadius.m_Node, &RTP::VirtualTables::Data_float_3, CLASS_PROPERTY(ZHM3Boid, m_vSphere));
        auto Sphere = Property(&SpherePosition.m_Node, &RTP::VirtualTables::Data_ZGEOM_ptr, CLASS_PROPERTY(ZHM3Boid, m_pSphere));
        auto SeekPosition = Property(&Sphere.m_Node, &RTP::VirtualTables::Data_float_3, CLASS_PROPERTY(ZHM3Boid, m_vSeek));
        auto SeekTarget = Property(&SeekPosition.m_Node, &RTP::VirtualTables::Data_ZGEOM_ptr, CLASS_PROPERTY(ZHM3Boid, m_pSeek));
        auto WaypointCount = Property(&SeekTarget.m_Node, &RTP::VirtualTables::Data_uchar, CLASS_PROPERTY(ZHM3Boid, m_iWaypointCount));
        auto WaypointStep = Property(&WaypointCount.m_Node, &RTP::VirtualTables::Data_char, CLASS_PROPERTY(ZHM3Boid, m_iWaypointStep));
        auto WaypointIndex = Property(&WaypointStep.m_Node, &RTP::VirtualTables::Data_uchar, CLASS_PROPERTY(ZHM3Boid, m_iWaypoint));
        auto WaypointLoop = Property(&WaypointIndex.m_Node, &RTP::VirtualTables::Data_uchar, CLASS_PROPERTY(ZHM3Boid, m_iWaypointLoop));
        auto WaypointDistance = Property(&WaypointLoop.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fWaypointDistance));
        auto WaypointPosition = Property(&WaypointDistance.m_Node, &RTP::VirtualTables::Data_float_3, CLASS_PROPERTY(ZHM3Boid, m_vWaypoint));
        auto Waypoint = Property(&WaypointPosition.m_Node, &RTP::VirtualTables::Data_ZGEOM_ptr, CLASS_PROPERTY(ZHM3Boid, m_pWaypoint));
        auto Waypoints = Property(&Waypoint.m_Node, &RTP::VirtualTables::Data_ZGEOM_ptr, CLASS_PROPERTY(ZHM3Boid, m_pWaypoints));
        auto BoxMatrix = Property(&Waypoints.m_Node, &RTP::VirtualTables::Data_float_9, CLASS_PROPERTY(ZHM3Boid, m_mBox));
        auto BoxForceAge = Property(&BoxMatrix.m_Node, &RTP::VirtualTables::Data_uchar, CLASS_PROPERTY(ZHM3Boid, m_iBoxForceAge));
        auto BoxForce = Property(&BoxForceAge.m_Node, &RTP::VirtualTables::Data_float_3, CLASS_PROPERTY(ZHM3Boid, m_vBoxForce));
        auto BoxSize = Property(&BoxForce.m_Node, &RTP::VirtualTables::Data_float_3, CLASS_PROPERTY(ZHM3Boid, m_vBoxSize));
        auto Box = Property(&BoxSize.m_Node, &RTP::VirtualTables::Data_ZGEOM_ptr, CLASS_PROPERTY(ZHM3Boid, m_pBox));
        auto FallForce = Property(&Box.m_Node, &RTP::VirtualTables::Data_float_3, CLASS_PROPERTY(ZHM3Boid, m_vFall));
        auto Separation = Property(&FallForce.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fSeparation));
        auto WanderSide = Property(&Separation.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fWanderSide));
        auto WanderForward = Property(&WanderSide.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fWanderForward));
        auto WanderRadius = Property(&WanderForward.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fWanderRadius));
        auto WanderJitter = Property(&WanderRadius.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fWanderJitter));
        auto WanderAngle = Property(&WanderJitter.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fWanderAngle));
        auto FleeTarget = Property(&WanderAngle.m_Node, &RTP::VirtualTables::Data_ZGEOM_ptr, CLASS_PROPERTY(ZHM3Boid, m_pFlee));
        auto FleeDistance = Property(&FleeTarget.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fFleeDistance));
        auto VisionCosine = Property(&FleeDistance.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fCosVisionAngle));
        auto VisionAngle = Property(&VisionCosine.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fVisionAngle));
        auto VisionRange = Property(&VisionAngle.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fVisionRange));
        auto BankingUp = Property(&VisionRange.m_Node, &RTP::VirtualTables::Data_float_3, CLASS_PROPERTY(ZHM3Boid, m_vBankingUp));
        auto ConstantForce = Property(&BankingUp.m_Node, &RTP::VirtualTables::Data_float_3, CLASS_PROPERTY(ZHM3Boid, m_vConstantForce));
        auto ForceConstraint = Property(&ConstantForce.m_Node, &RTP::VirtualTables::Data_float_3, CLASS_PROPERTY(ZHM3Boid, m_vForceConstraint));
        auto PreviousForce = Property(&ForceConstraint.m_Node, &RTP::VirtualTables::Data_float_3, CLASS_PROPERTY(ZHM3Boid, m_vPreviousForce));
        auto Force = Property(&PreviousForce.m_Node, &RTP::VirtualTables::Data_float_3, CLASS_PROPERTY(ZHM3Boid, m_vForce));
        auto Facing = Property(&Force.m_Node, &RTP::VirtualTables::Data_float_3, CLASS_PROPERTY(ZHM3Boid, m_vFacing));
        auto Velocity = Property(&Facing.m_Node, &RTP::VirtualTables::Data_float_3, CLASS_PROPERTY(ZHM3Boid, m_vVelocity));
        auto Radius = Property(&Velocity.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fRadius));
        auto LocalSpace = Property(&Radius.m_Node, &RTP::VirtualTables::Data_float_9, CLASS_PROPERTY(ZHM3Boid, m_mLocalSpace));
        auto PreviousPosition = Property(&LocalSpace.m_Node, &RTP::VirtualTables::Data_float_3, CLASS_PROPERTY(ZHM3Boid, m_vPreviousPosition));
        auto Position = Property(&PreviousPosition.m_Node, &RTP::VirtualTables::Data_float_3, CLASS_PROPERTY(ZHM3Boid, m_vPosition));
        auto Mover = Property(&Position.m_Node, &RTP::VirtualTables::Data_ZGEOM_ptr, CLASS_PROPERTY(ZHM3Boid, m_pMover));
        auto BoidList = Property(&Mover.m_Node, &RTP::VirtualTables::Data_ZGEOM_ptr, CLASS_PROPERTY(ZHM3Boid, m_pBoidList));
        auto Type = Property(&BoidList.m_Node, &RTP::VirtualTables::Data_uint, CLASS_PROPERTY(ZHM3Boid, m_iType), 1);
        auto BoidListRef = Property(&Type.m_Node, &RTP::VirtualTables::Data_ZGEOMREF, CLASS_PROPERTY(ZHM3Boid, m_rBoidList), 1);
        auto Mass = Property(&BoidListRef.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fMass), 3);
        auto MaxForce = Property(&Mass.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fMaxForce), 3);
        auto MinForce = Property(&MaxForce.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fMinForce));
        auto MaxSpeed = Property(&MinForce.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fMaxSpeed), 3);
        auto MinSpeed = Property(&MaxSpeed.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fMinSpeed));
        auto Speed = Property(&MinSpeed.m_Node, &RTP::VirtualTables::Data_float, CLASS_PROPERTY(ZHM3Boid, m_fSpeed), 3);
    }

    // PC registration 0x747340 and factory allocation 0x65AEA0, not an inferred type ID.
    DECLARE_GEOM_CLASS_IMPL(ZHM3Boid, ZIKLNKOBJ, 0x9B25A0,
        "ZHM3Boid", 0x79E580, &Speed.m_Node, 0x812C60, 0x9B2540, 0x9B2544);
}
