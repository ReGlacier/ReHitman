#include <BloodMoney/Game/Elevator/CRequestElevatorManager.h>

#include <BloodMoney/Game/Globals.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniAssert.h>

namespace Hitman
{
    namespace RequestProperties
    {
        Glacier::RTP::ZDataProperty<int32_t> Direction{
            .m_Node = {.m_Next = nullptr, .m_Name = "nDirection", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(sRequest, nDirection)};
        Glacier::RTP::ZDataProperty<uint32_t> TargetFloor{
            .m_Node = {.m_Next = Direction, .m_Name = "rTargetFloor", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(sRequest, rTargetFloor)};
        Glacier::RTP::ZDataProperty<uint32_t> Requester{
            .m_Node = {.m_Next = TargetFloor, .m_Name = "rRequester", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(sRequest, rRequester)};
    }

    STATIC_CLASS_VAR_IMPL(sRequest, const char*, FactoryName, 0, "sRequest");
    STATIC_CLASS_VAR_IMPL(sRequest, Glacier::RTP::ZPropertyInfo, Info, 0,
        (Glacier::RTP::ZPropertyInfo{RequestProperties::Requester, nullptr, sRequest::FactoryName}));

    STATIC_CLASS_VAR_IMPL(CRequestElevatorManager, const char*, FactoryName, 0, "CRequestElevatorManager");
    STATIC_CLASS_VAR_IMPL(CRequestElevatorManager, Glacier::RTP::ZPropertyInfo, Info, 0,
        (Glacier::RTP::ZPropertyInfo{nullptr, &Glacier::RTP::cBase::Info, CRequestElevatorManager::FactoryName}));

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
        m_sHitmanRequest = sRequest{};
    }

    void CRequestElevatorManager::PlaceHitmanRequest(Glacier::ZREF rTargetFloor)
    {
        const auto* gameData = static_cast<const ZHM3GameData*>(Glacier::g_pGameData);
        m_sHitmanRequest.rRequester = gameData ? gameData->m_rPlayer : 0;
        m_sHitmanRequest.rTargetFloor = rTargetFloor;
        m_sHitmanRequest.nDirection = DecideDirection(m_sHitmanRequest.rRequester);
    }

    bool CRequestElevatorManager::GetNextActorRequest(sRequest& request)
    {
        if (!IsActorRequestPresent())
            return false;

        request = *m_RequestArray.Get(0);
        m_RequestArray.Remove(0);
        return true;
    }

    bool CRequestElevatorManager::GetHitmanRequest(sRequest& request)
    {
        if (!IsHitmanRequestPresent())
            return false;

        request = m_sHitmanRequest;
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
        if (!requester || !requester->IsDerivedFrom<ZHM3Actor>())
            return 0;

        const auto* actor = static_cast<const ZHM3Actor*>(requester);
        return actor->m_sActorElevatorInfo.eAEState == AE_WAITING_FORELEVATOR ? 1 : 2;
    }
}
