#include <BloodMoney/Game/Elevator/CRequestElevatorManager.h>

#include "ElevatorSerialization.h"

#include <BloodMoney/Game/Globals.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace
    {
        namespace RequestProperties
        {
            Glacier::RTP::ZDataProperty<int32_t> Direction{
                .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
                .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
                .m_Offset = CLASS_PROPERTY(sRequest, nDirection)};
            Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> TargetFloor{
                .m_Node = {.m_Next = Direction, .m_Name = nullptr, .m_Filter = 2},
                .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
                .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(sRequest, rTargetFloor))};
            Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> Requester{
                .m_Node = {.m_Next = TargetFloor, .m_Name = nullptr, .m_Filter = 2},
                .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
                .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(sRequest, rRequester))};
        }

        namespace ManagerProperties
        {
            Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> ElevatorHouse{
                .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
                .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
                .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CRequestElevatorManager, m_rElevatorHouse))};
            Glacier::RTP::ZDataProperty<sRequest> HitmanRequest{
                .m_Node = {.m_Next = ElevatorHouse, .m_Name = nullptr, .m_Filter = 2},
                .m_VirtualTable = &ElevatorSerialization::Request,
                .m_Offset = CLASS_PROPERTY(CRequestElevatorManager, m_sHitmanRequest)};
            Glacier::RTP::ZDataProperty<Glacier::ZStackArray<50, sRequest>> RequestArray{
                .m_Node = {.m_Next = HitmanRequest, .m_Name = nullptr, .m_Filter = 2},
                .m_VirtualTable = &ElevatorSerialization::RequestArray,
                .m_Offset = CLASS_PROPERTY(CRequestElevatorManager, m_RequestArray)};
        }
    }

    STATIC_CLASS_VAR_IMPL(sRequest, const char*, FactoryName, 0, "sRequest");
    STATIC_CLASS_VAR_IMPL(sRequest, Glacier::RTP::ZPropertyInfo, Info, 0x00808534,
        (Glacier::RTP::ZPropertyInfo{RequestProperties::Requester, nullptr, nullptr}));

    STATIC_CLASS_VAR_IMPL(CRequestElevatorManager, const char*, FactoryName, 0, "CRequestElevatorManager");
    STATIC_CLASS_VAR_IMPL(CRequestElevatorManager, Glacier::RTP::ZPropertyInfo, Info, 0x0080857C,
        (Glacier::RTP::ZPropertyInfo{ManagerProperties::RequestArray, &Glacier::RTP::cBase::Info, nullptr}));

    sRequest::sRequest()
        : rRequester(0)
        , rTargetFloor(0)
        , nDirection(0)
    {
    }

    const Glacier::RTP::ZPropertyInfo& sRequest::Properties() { return Info; }
    const Glacier::RTP::ZPropertyInfo& sRequest::GetProperties() const { return Info; }

    bool sRequest::operator==(const sRequest& other) const
    {
        return rRequester == other.rRequester && rTargetFloor == other.rTargetFloor && nDirection == other.nDirection;
    }

    CRequestElevatorManager::CRequestElevatorManager()
        : m_RequestArray()
        , m_sHitmanRequest()
        , m_rElevatorHouse(0)
    {
    }

    const Glacier::RTP::ZPropertyInfo& CRequestElevatorManager::Properties() { return Info; }
    const Glacier::RTP::ZPropertyInfo& CRequestElevatorManager::GetProperties() const { return Info; }

    void CRequestElevatorManager::PlaceActorRequest(Glacier::ZREF rActor, Glacier::ZREF rTargetFloor)
    {
        for (uint32_t i = 0; i < m_RequestArray.Count(); ++i)
        {
            sRequest* request = m_RequestArray.Get(i);
            if (request->rRequester == rActor)
            {
                request->rRequester = rActor;
                request->rTargetFloor = rTargetFloor;
                request->nDirection = DecideDirection(rActor);
                return;
            }
        }

        sRequest request;
        request.rRequester = rActor;
        request.rTargetFloor = rTargetFloor;
        request.nDirection = DecideDirection(rActor);
        m_RequestArray.Push(request);
    }

    bool CRequestElevatorManager::RemoveActorRequest(Glacier::ZREF rActor)
    {
        for (uint32_t i = 0; i < m_RequestArray.Count(); ++i)
        {
            if (m_RequestArray.Get(i)->rRequester == rActor)
            {
                m_RequestArray.Remove(i);
                return true;
            }
        }
        return false;
    }

    void CRequestElevatorManager::RemoveHitmanRequest()
    {
        m_sHitmanRequest.rTargetFloor = 0;
        m_sHitmanRequest.rRequester = 0;
        m_sHitmanRequest.nDirection = 0;
    }

    void CRequestElevatorManager::PlaceHitmanRequest(Glacier::ZREF rTargetFloor)
    {
        const auto* gameData = static_cast<const ZHM3GameData*>(Glacier::g_pGameData);
        m_sHitmanRequest.rRequester = gameData->m_rPlayer;
        m_sHitmanRequest.rTargetFloor = rTargetFloor;
        m_sHitmanRequest.nDirection = 0;
    }

    bool CRequestElevatorManager::GetNextActorRequest(sRequest& request)
    {
        if (!IsActorRequestPresent())
            return false;

        request.nDirection = m_RequestArray.Get(0)->nDirection;
        request.rRequester = m_RequestArray.Get(0)->rRequester;
        request.rTargetFloor = m_RequestArray.Get(0)->rTargetFloor;
        m_RequestArray.Remove(0);
        return true;
    }

    bool CRequestElevatorManager::GetHitmanRequest(sRequest& request)
    {
        if (!IsHitmanRequestPresent())
            return false;

        request.nDirection = m_sHitmanRequest.nDirection;
        request.rRequester = m_sHitmanRequest.rRequester;
        request.rTargetFloor = m_sHitmanRequest.rTargetFloor;
        RemoveHitmanRequest();
        return true;
    }

    void CRequestElevatorManager::SetElevatorHouse(Glacier::ZREF rElevatorHouse)
    {
        m_rElevatorHouse = rElevatorHouse;
    }

    bool CRequestElevatorManager::IsHitmanRequestPresent() const
    {
        return m_sHitmanRequest.rTargetFloor != 0;
    }

    bool CRequestElevatorManager::IsActorRequestPresent() const
    {
        return !m_RequestArray.IsEmpty();
    }

    int CRequestElevatorManager::DecideDirection(Glacier::ZREF rRequester) const
    {
        Glacier::ZGEOM* requester = Glacier::ZGEOM::RefToPtr(rRequester);
        if (!requester)
            return 0;

        const auto* actor = static_cast<const ZHM3Actor*>(requester);
        return actor->m_sActorElevatorInfo.eAEState == AE_WAITING_FORELEVATOR ? 1 : 2;
    }
}
