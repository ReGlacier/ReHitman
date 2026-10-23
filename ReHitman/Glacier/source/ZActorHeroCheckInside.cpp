#include <Glacier/ZActorHeroCheckInside.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZCubeGrid.h>
#include <Glacier/ZEntityTracker.h>
#include <Glacier/PF4/ZMetaNode.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/RTP/VirtualTables.h>


namespace Glacier
{
    // Default-initialize the base: value-initialization would zero the size word
    // already written by ZEventBuffer::AllocEventRam (PC 0x4611F0).
    ZActorHeroCheckInside::ZActorHeroCheckInside()
        : m_rReceiver(0)
        , m_MapLocation()
    {
    }

    bool ZActorHeroCheckInside::PostLoad(ISerializerStream& stream)
    {
        const bool bResult = ZEventBase::PostLoad(stream);
        Init();
        return bResult;
    }

    const RTP::ZPropertyInfo& ZActorHeroCheckInside::GetProperties() const
    {
        return Info;
    }

    void ZActorHeroCheckInside::Init()
    {
        ZGEOM* pGeom = GetGeom();

        // PC 0x5D4BF0: sqrt(x^2 + y^2 + z^2) of the geom size vector, plus a 200 unit margin.
        m_fCheckDist = vlen(pGeom->Size()) + 200.0f;

        ZVector3 vWorldPosition;
        pGeom->GetWorldPosition(vWorldPosition);
        g_pEngineData->m_pPathfinder4Data->MapLocation(vWorldPosition, m_MapLocation);

        m_iActorType = static_cast<uint32_t>(g_pEngineData->m_pEntityTracker->m_ActorTypeId);
        m_iHitmanType = static_cast<uint32_t>(g_pEngineData->m_pEntityTracker->m_HeroTypeId);
        m_iNumberOfResults = 0;
        m_iCurrentCheckIndex = 0;
    }

    void ZActorHeroCheckInside::FrameUpdate()
    {
        if (m_iCurrentCheckIndex < m_iNumberOfResults)
        {
            CheckNearbyActors();
        }
        else
        {
            GetNearbyActors();
        }
    }

    int ZActorHeroCheckInside::Command(ZMSGID command, ZDATA data)
    {
        (void)data;

        if (command == kActivateFrameUpdateMsg)
            ActivateFrameUpdate(false);

        return 0;
    }

    void ZActorHeroCheckInside::GetNearbyActors()
    {
        m_iNumberOfResults = static_cast<uint32_t>(g_pEngineData->m_pEntityTracker->GetClosest(
            m_MapLocation, m_aResults, 32, m_fCheckDist, -1));
        m_iCurrentCheckIndex = 0;
    }

    void ZActorHeroCheckInside::CheckNearbyActors()
    {
        for (uint32_t i = m_iCurrentCheckIndex; i < m_iNumberOfResults; ++i)
        {
            ++m_iCurrentCheckIndex;

            PF4::ZMetaNode* pNode = m_aResults[i].pNode;
            if (pNode->m_Type != static_cast<int>(m_iActorType)
                && pNode->m_Type != static_cast<int>(m_iHitmanType))
            {
                continue;
            }

            auto* pGeom = static_cast<ZGEOM*>(pNode->m_Data);
            if (IsInside(pGeom))
            {
                DeactivateFrameUpdate();

                ZREF rGeom = pGeom->GetRef();
                ZGEOM* pReceiver = ZGEOM::RefToPtr(m_rReceiver);
                pReceiver->SendCommand(kActorHeroCheckInsideEnterMsg, &rGeom, nullptr);
            }
            return;
        }
    }

    bool ZActorHeroCheckInside::IsInside(ZGEOM* pGeom)
    {
        ZVector3 vPoint;
        pGeom->GetCen(vPoint);
        pGeom->GetRootPoint(vPoint);

        GetGeom()->GetLocalPoint(vPoint);
        ZGEOM* pReceiver = GetGeom();

        // PC 0x5430A0: a grid receiver takes the non-virtual local-point test rather
        // than the generic CheckPointInside path
        // ((GetObjectId() & ZCubeGrid::m_Mask) == ZCubeGrid::m_Id).
        if (pReceiver->IsDerivedFrom<ZCubeGrid>())
            return static_cast<ZCubeGrid*>(GetGeom())->IsLocalPointInside(&vPoint.x);

        // PC 0x543121 pushes 0xC1200000 before the local-point pointer.
        return GetGeom()->CheckPointInside(vPoint, -10.0f);
    }

#   pragma region " --- RTTI --- "
    namespace ActorHeroCheckInsideProperties
    {
        // PC 0x809580: offset 0x2C is relative to ZSerializableBase (+4),
        // so this is the receiver at object +0x30, not the rout class-info pointer.
        static RTP::ZDataProperty<ZGEOMREF> Receiver{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<ZGEOMREF*>(CLASS_PROPERTY(ZActorHeroCheckInside, m_rReceiver))};
    }

    // PC 0x744880/0x7448C0/0x7448E0: class info 0x9AFB98, two aliases.
    DEFINE_ROUT_CLASS_NAMED(ZActorHeroCheckInside, ZGEOM, ActorHeroCheckInside, 48, 0,
        0x809594, ActorHeroCheckInsideProperties::Receiver, ZEventBase, nullptr);
#   pragma endregion
}
