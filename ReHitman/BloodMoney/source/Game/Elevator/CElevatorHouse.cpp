#include <BloodMoney/Game/Elevator/CElevatorHouse.h>

#include <BloodMoney/Game/Elevator/CElevatorPanel.h>
#include <BloodMoney/Game/Elevator/CElevatorShaft.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZParticleEmitter.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZUniAssert.h>

#include <cmath>
#include <cstring>

namespace Hitman
{
    namespace ElevatorProperties
    {
        Glacier::RTP::ZDataProperty<bool> Active{
            .m_Node = {.m_Next = nullptr, .m_Name = "m_bActive", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_bActive)};
        Glacier::RTP::ZDataProperty<int32_t> TemporaryState{
            .m_Node = {.m_Next = Active, .m_Name = "m_eTmpState", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = reinterpret_cast<int32_t*>(CLASS_PROPERTY(CElevatorHouse, m_eTmpState))};
        Glacier::RTP::ZDataProperty<int32_t> State{
            .m_Node = {.m_Next = TemporaryState, .m_Name = "m_eState", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = reinterpret_cast<int32_t*>(CLASS_PROPERTY(CElevatorHouse, m_eState))};
        Glacier::RTP::ZDataProperty<float> DeltaY{
            .m_Node = {.m_Next = State, .m_Name = "m_fDeltaY", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_fDeltaY)};
        Glacier::RTP::ZDataProperty<float> WaitTime{
            .m_Node = {.m_Next = DeltaY, .m_Name = "m_fWaitTime", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_fWaitTime)};
        Glacier::RTP::ZDataProperty<int32_t> ElevatorType{
            .m_Node = {.m_Next = WaitTime, .m_Name = "m_eElevatorType", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = reinterpret_cast<int32_t*>(CLASS_PROPERTY(CElevatorHouse, m_eElevatorType))};
        Glacier::RTP::ZDataProperty<Glacier::REFTAB> Buttons{
            .m_Node = {.m_Next = ElevatorType, .m_Name = "m_Buttons", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_Buttons)};
        Glacier::RTP::ZDataProperty<Glacier::REFTAB> Doors{
            .m_Node = {.m_Next = Buttons, .m_Name = "m_Doors", .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_Doors)};
        Glacier::RTP::ZDataProperty<int32_t> ShortDistance{
            .m_Node = {.m_Next = Doors, .m_Name = "m_iShortDistance", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_iShortDistance)};
        Glacier::RTP::ZDataProperty<float> Speed{
            .m_Node = {.m_Next = ShortDistance, .m_Name = "m_fSpeed", .m_Filter = 3},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_fSpeed)};
    }

    namespace CellProperties
    {
        Glacier::RTP::ZDataProperty<bool> Occupied{
            .m_Node = {.m_Next = nullptr, .m_Name = "bOccupied", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(sElevCell, bOccupied)};
        Glacier::RTP::ZDataProperty<bool> Reserved{
            .m_Node = {.m_Next = Occupied, .m_Name = "bReserved", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(sElevCell, bReserved)};
        Glacier::RTP::ZDataProperty<float[3]> Center{
            .m_Node = {.m_Next = Reserved, .m_Name = "vCenter", .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(sElevCell, vCenter))};
    }

    STATIC_CLASS_VAR_IMPL(sElevCell, const char*, FactoryName, 0, "sElevCell");
    STATIC_CLASS_VAR_IMPL(sElevCell, Glacier::RTP::ZPropertyInfo, Info, 0,
        (Glacier::RTP::ZPropertyInfo{CellProperties::Center, nullptr, sElevCell::FactoryName}));

    DEFINE_ROUT_CLASS(CElevatorHouse, ZGEOM, Elevator, 0, 0, 0x00808848,
        ElevatorProperties::Speed, Glacier::ZEventBase);

    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgAddObserver, 0x009AE758, {"MSG_ADDOBSERVER"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgRemoveObserver, 0x009AE764, {"MSG_REMOVEOBSERVER"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgElevatorLocation, 0x009AE770, {"MSG_ELEVATOR_LOCATION"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgElevatorMoving, 0x009AE77C, {"MSG_ELEVATOR_MOVING"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgCanMove, 0x009AE788, {"MSG_CANMOVE"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgRegisterElevator, 0x009AE7A0, {"RegisterElevator"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgActive, 0x009AE794, {"MSG_ACTIVE"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgRequestElevatorInfo, 0x009AE7AC, {"RequestElevatorInfo"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgElevatorStarted, 0x009AE7B8, {"ElevatorStarted"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgElevatorStoped, 0x009AE7C4, {"ElevatorStopped"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgRequestFloorDef, 0x009AE7DC, {"RequestFloorDef"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgActorRequestElevator, 0x009AE7D0, {"ActorRequestElevator"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgRequestDeltaY, 0x009AE7E8, {"RequestDeltaY"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgSetIgnoreBlockingProperty, 0x009AE7F4, {"SetIgnoreBlockingProperty"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgGetHatchCameraGeom, 0x009AE800, {"GetHatchCameraGeom"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgGetBodyPosGeom, 0x009AE80C, {"GetBodyPosGeom"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgPauseElevator, 0x009AE818, {"PauseElevator"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgUnpauseElevator, 0x009AE824, {"UnPauseElevator"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgGetHatchGeom, 0x009AE830, {"GetHatchGeom"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgRegisterPanel, 0x009AE83C, {"REGISTERPANEL"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgGetActionForFloor, 0x009AE848, {"GETACTIONFORFLOOR"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgReqCell, 0x009AE854, {"REQCELL"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgUnReserveCell, 0x009AE860, {"UNRESERVECELL"});

    sElevCell::sElevCell()
        : vCenter()
        , bReserved(false)
        , bOccupied(false)
    {
    }

    const Glacier::RTP::ZPropertyInfo& sElevCell::Properties() { return Info; }
    const Glacier::RTP::ZPropertyInfo& sElevCell::GetProperties() const { return Info; }

    bool sElevCell::IsPointInside(const float* pPoint) const
    {
        ZASSERT(pPoint);
        return std::fabs(pPoint[0] - vCenter.x) <= 60.0f && std::fabs(pPoint[2] - vCenter.z) <= 60.0f;
    }

    bool sElevCell::operator==(const sElevCell& other) const
    {
        return vCenter.x == other.vCenter.x && vCenter.y == other.vCenter.y && vCenter.z == other.vCenter.z
            && bReserved == other.bReserved && bOccupied == other.bOccupied;
    }

    CElevatorHouse::CElevatorHouse()
        : m_fSpeed(0.0f)
        , m_iShortDistance(0)
        , m_Doors(3, 0)
        , m_Buttons(3, 0)
        , m_dwMoveToMsg()
        , m_dwStopMsg()
        , m_iStartSound(0)
        , m_iMovingSound(0)
        , m_iStopSound(0)
        , m_rSoundEmitter(0)
        , m_eElevatorType(E_NORMAL)
        , m_fWaitTime(0.0f)
        , m_rMovingSound(0)
        , m_rtObservers(2, 0)
        , m_rPanel(0)
        , m_rHiddenPanelAction(0)
        , m_rMoveToLocation(0)
        , m_vDestination()
        , m_pAction(nullptr)
        , m_ReqManager()
        , m_CurrentRequest()
        , m_tWaitStart()
        , m_sCells()
        , m_nHatchCellIdx(-1)
        , rActorRequester(0)
        , rRequestedFloor(0)
        , m_fDeltaY(0.0f)
        , m_rMainDoor(0)
        , m_eState(ES_NOTINIT)
        , m_eTmpState(ES_NOTINIT)
        , m_bActive(true)
    {
    }

    const Glacier::RTP::ZPropertyInfo& CElevatorHouse::Properties() { return Info; }
    const Glacier::RTP::ZPropertyInfo& CElevatorHouse::GetProperties() const { return Info; }
    Glacier::ZEventBase::EEventPriority CElevatorHouse::GetEventPriority() { return Glacier::ZEventBase::PRIORITY_Elevator; }

    void CElevatorHouse::Init()
    {
        m_ReqManager.SetElevatorHouse(GetGeom()->GetRef());
        m_CurrentRequest = sRequest{};
        m_rMovingSound = 0;
        m_eState = ES_STOPPED;
        m_eTmpState = ES_STOPPED;
        m_fDeltaY = 0.0f;
        m_nHatchCellIdx = -1;
    }

    void CElevatorHouse::Init2()
    {
        SetDoorsIgnoreBlockingObject();
        CreateLinkDoors();
        InitShaftController();
        InitCells();
    }

    void CElevatorHouse::PostInit2()
    {
        CreateClimbHatchAction();
    }

    void CElevatorHouse::FrameUpdate()
    {
        Glacier::ZVector3 oldPosition;
        GetGeom()->GetPos(oldPosition);

        if (m_eState == ES_STOPPED)
        {
            NotifyObservers(m_msgElevatorLocation.m_MessageID);
            NotifyButtons(m_msgElevatorStoped.m_MessageID);

            const bool hasActorRequest = m_ReqManager.GetNextActorRequest(m_CurrentRequest);
            const bool hasHitmanRequest = !hasActorRequest && m_ReqManager.GetHitmanRequest(m_CurrentRequest);
            if (!hasActorRequest && !hasHitmanRequest)
            {
                DeactivateFrameUpdate();
            }
            else if (Glacier::ZGEOM* target = Glacier::ZGEOM::RefToPtr(m_CurrentRequest.rTargetFloor))
            {
                OnReqMoveTo(target);
            }
        }
        else if (m_eState == ES_MOVING_UP || m_eState == ES_MOVING_DOWN)
        {
            Glacier::ZVector3 position;
            GetGeom()->GetPos(position);
            const float remaining = m_vDestination.y - position.y;
            const float step = Glacier::g_pSysInterface->DeltaFrameTime * m_fSpeed * 10.0f;
            if (std::fabs(remaining) <= step)
            {
                position.y = m_vDestination.y;
                m_eState = ES_ARRIVED;
            }
            else
            {
                position.y += remaining > 0.0f ? step : -step;
            }
            GetGeom()->SetPos(position);
        }
        else if (m_eState == ES_WAITING)
        {
            CloseDoors();
            if (DoorsClosed())
            {
                StartSparks();
                m_eState = m_vDestination.y >= oldPosition.y ? ES_MOVING_UP : ES_MOVING_DOWN;
                NotifyButtons(m_msgElevatorStarted.m_MessageID);
                m_rMovingSound = AddSound(m_iMovingSound);
            }
        }
        else if (m_eState == ES_ARRIVED)
        {
            StopSparks();
            OpenDoors();
            if (DoorsOpen())
            {
                ElevatorStoppedAtFloor(m_CurrentRequest.rTargetFloor);
                m_eState = ES_STOPPED;
            }
        }

        Glacier::ZVector3 newPosition;
        GetGeom()->GetPos(newPosition);
        m_fDeltaY = newPosition.y - oldPosition.y;
    }

    int32_t CElevatorHouse::Command(Glacier::ZMSGID command, Glacier::ZDATA data)
    {
        if (command == m_dwMoveToMsg.m_Value)
        {
            if (m_bActive)
            {
                m_ReqManager.PlaceHitmanRequest(static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(data)));
                ActivateFrameUpdate(false);
            }
        }
        else if (command == m_dwStopMsg.m_Value)
        {
            OnReqStop(data);
        }
        else if (command == m_msgAddObserver.m_MessageID)
        {
            m_rtObservers.AddUnique(static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(data)));
        }
        else if (command == m_msgRemoveObserver.m_MessageID)
        {
            m_rtObservers.RemoveIfExists(static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(data)));
        }
        else if (command == m_msgActive.m_MessageID)
        {
            m_bActive = data != nullptr;
        }
        else if (command == m_msgRequestElevatorInfo.m_MessageID && data)
        {
            auto* info = static_cast<sElevatorInfo*>(data);
            info->eState = m_eState;
            info->bDoorsClosed = DoorsClosed();
            info->pDoors = &m_Doors;
            info->eType = m_eElevatorType;
        }
        else if (command == m_msgRequestFloorDef.m_MessageID && data)
        {
            auto* request = static_cast<sFloorDefRequest*>(data);
            request->rTarget = ReqFloorDefFromPos(&request->vPos.x);
        }
        else if (command == m_msgActorRequestElevator.m_MessageID && data)
        {
            const auto* request = static_cast<const sRequest*>(data);
            rRequestedFloor = request->rTargetFloor;
            rActorRequester = request->rRequester;
            m_ReqManager.PlaceActorRequest(request->rRequester, request->rTargetFloor);
            ActivateFrameUpdate(false);
        }
        else if (command == m_msgRequestDeltaY.m_MessageID && data)
        {
            *static_cast<float*>(data) = m_fDeltaY;
        }
        else if (command == m_msgGetHatchCameraGeom.m_MessageID && data)
        {
            *static_cast<Glacier::ZREF*>(data) = LookForNamedGeom("camera");
        }
        else if (command == m_msgGetBodyPosGeom.m_MessageID && data)
        {
            *static_cast<Glacier::ZREF*>(data) = LookForNamedGeom("bodypos");
        }
        else if (command == m_msgPauseElevator.m_MessageID)
        {
            m_eTmpState = m_eState;
            m_eState = ES_PAUSED;
        }
        else if (command == m_msgUnpauseElevator.m_MessageID)
        {
            m_eState = m_eTmpState;
        }
        else if (command == m_msgGetHatchGeom.m_MessageID && data)
        {
            *static_cast<Glacier::ZREF*>(data) = LookForNamedGeom("hatch");
        }
        else if (command == m_msgRegisterPanel.m_MessageID)
        {
            m_rPanel = static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(data));
        }
        else if (command == m_msgUnReserveCell.m_MessageID)
        {
            const uint32_t index = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(data));
            if (index < m_sCells.Count())
                m_sCells.Get(index)->bReserved = false;
        }
        else if (command == m_msgReqCell.m_MessageID && data)
        {
            auto* request = static_cast<sElevCellRequest*>(data);
            int index = -1;
            if (sElevCell* cell = GetFreeCell(index))
            {
                request->vPos = cell->vCenter;
                GetGeom()->GetRootPoint(request->vPos);
                request->nCellIdx = index;
                cell->bReserved = true;
            }
            else
            {
                request->vPos = Glacier::ZVector3 {};
                request->nCellIdx = -1;
            }
        }
        return 0;
    }

    void CElevatorHouse::End()
    {
        StopSparks();
        m_rMovingSound = 0;
    }

    void CElevatorHouse::NotifyObservers(Glacier::ZMSGID message)
    {
        if (!m_rMoveToLocation)
            return;
        Glacier::RefRun run;
        m_rtObservers.RunInitNxtRef(&run);
        for (Glacier::ZREF observer = m_rtObservers.RunNxtRef(&run); run; observer = m_rtObservers.RunNxtRef(&run))
            GetGeom()->SendCommand(observer, message, reinterpret_cast<void*>(m_rMoveToLocation));
    }

    void CElevatorHouse::NotifyButtons(Glacier::ZMSGID message)
    {
        Glacier::RefRun run;
        m_Buttons.RunInitNxtRef(&run);
        for (Glacier::ZREF button = m_Buttons.RunNxtRef(&run); run; button = m_Buttons.RunNxtRef(&run))
            GetGeom()->SendCommand(button, message, nullptr);
    }

    void CElevatorHouse::OnReqMoveTo(Glacier::ZGEOM* pTarget)
    {
        if (!pTarget || m_eState != ES_STOPPED)
            return;

        m_rMoveToLocation = pTarget->GetRef();
        pTarget->GetPos(m_vDestination);
        if (std::fabs(m_vDestination.y) < 10.0f)
            m_eState = ES_ARRIVED;
        else
            m_eState = ES_WAITING;
        ActivateFrameUpdate(false);
        NotifyObservers(m_msgElevatorMoving.m_MessageID);
    }

    void CElevatorHouse::OnReqStop(void*)
    {
        m_ReqManager.RemoveHitmanRequest();
        m_eState = ES_STOPPED;
    }

    void CElevatorHouse::CloseDoors()
    {
        const Glacier::ZMSGID message = Glacier::g_pEngineData->RegisterZMsg("ForceFastCloseDoor", 0, __FILE__, __LINE__);
        Glacier::RefRun run;
        m_Doors.RunInitNxtRef(&run);
        for (Glacier::ZREF door = m_Doors.RunNxtRef(&run); run; door = m_Doors.RunNxtRef(&run))
            GetGeom()->SendCommand(door, message, nullptr);
    }

    void CElevatorHouse::OpenDoors()
    {
        constexpr Glacier::ZMSGID message = 0x82F; // PC OpenDoors sends this registered door command.
        Glacier::RefRun run;
        m_Doors.RunInitNxtRef(&run);
        for (Glacier::ZREF door = m_Doors.RunNxtRef(&run); run; door = m_Doors.RunNxtRef(&run))
            GetGeom()->SendCommand(door, message, nullptr);
    }

    bool CElevatorHouse::DoorsOpen()
    {
        const Glacier::ZMSGID message = Glacier::g_pEngineData->RegisterZMsg("DoorStatus", 0, __FILE__, __LINE__);
        Glacier::RefRun run;
        m_Doors.RunInitNxtRef(&run);
        for (Glacier::ZREF door = m_Doors.RunNxtRef(&run); run; door = m_Doors.RunNxtRef(&run))
        {
            int32_t status = 0;
            GetGeom()->SendCommand(door, message, &status);
            if (status == 1 || status == 2 || status == 3)
                return false;
        }
        return true;
    }

    bool CElevatorHouse::DoorsClosed()
    {
        const Glacier::ZMSGID message = Glacier::g_pEngineData->RegisterZMsg("DoorStatus", 0, __FILE__, __LINE__);
        Glacier::RefRun run;
        m_Doors.RunInitNxtRef(&run);
        for (Glacier::ZREF door = m_Doors.RunNxtRef(&run); run; door = m_Doors.RunNxtRef(&run))
        {
            int32_t status = 0;
            GetGeom()->SendCommand(door, message, &status);
            if (status != 1)
                return false;
        }
        return true;
    }

    Glacier::ZREF CElevatorHouse::ReqFloorDefFromPos(float* pPos)
    {
        Glacier::ZGEOM* panelGeom = Glacier::ZGEOM::RefToPtr(m_rPanel);
        if (!panelGeom || !pPos)
            return 0;

        auto* panelEvent = panelGeom->FindEvent("ElevatorPanel");
        if (!panelEvent)
            return 0;

        auto* panel = static_cast<CElevatorPanel*>(panelEvent);
        Glacier::RefRun run;
        panel->m_Targets.RunInitNxtRef(&run);
        for (uint32_t* entry = panel->m_Targets.RunNxtRefPtr(&run); run; entry = panel->m_Targets.RunNxtRefPtr(&run))
        {
            const Glacier::ZREF rFloor = entry[1];
            Glacier::ZGEOM* floor = Glacier::ZGEOM::RefToPtr(rFloor);
            if (!floor)
                continue;

            Glacier::ZVector3 position;
            floor->GetRootPoint(position);
            if (std::fabs(position.y - pPos[1]) < 50.0f)
                return rFloor;
        }
        return 0;
    }

    Glacier::SREF CElevatorHouse::AddSound(uint32_t sound)
    {
        if (!Glacier::g_pSysInterface->m_pSoundDll || !m_rSoundEmitter || !sound)
            return 0;

        Glacier::ZGEOM* emitter = Glacier::ZGEOM::RefToPtr(m_rSoundEmitter);
        if (!emitter)
            return 0;

        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        emitter->GetMatPos(matrix, position);
        Glacier::ZGROUP* parent = emitter->BaseGeom()->ParentGroup();
        return parent ? parent->AddSound3d(matrix.data, &position.x, sound, 0, 0, 0) : 0;
    }

    void CElevatorHouse::ElevatorStoppedAtFloor(uint32_t rFloor)
    {
        m_rMoveToLocation = rFloor;
        NotifyObservers(m_msgElevatorLocation.m_MessageID);
        NotifyButtons(m_msgElevatorStoped.m_MessageID);
        if (m_iStopSound)
            AddSound(m_iStopSound);
    }

    void CElevatorHouse::SetDoorsIgnoreBlockingObject()
    {
        bool ignore = false;
        Glacier::RefRun run;
        m_Doors.RunInitNxtRef(&run);
        for (Glacier::ZREF door = m_Doors.RunNxtRef(&run); run; door = m_Doors.RunNxtRef(&run))
            GetGeom()->SendCommand(door, m_msgSetIgnoreBlockingProperty.m_MessageID, &ignore);
    }

    void CElevatorHouse::CreateLinkDoors()
    {
        Glacier::RefRun run;
        m_Doors.RunInitNxtRef(&run);
        for (Glacier::ZREF doorRef = m_Doors.RunNxtRef(&run); run; doorRef = m_Doors.RunNxtRef(&run))
        {
            Glacier::ZGEOM* door = Glacier::ZGEOM::RefToPtr(doorRef);
            if (door && door->BaseGeom()->ParentGroup() == GetGeom())
            {
                m_rMainDoor = doorRef;
                break;
            }
        }

        if (!m_rMainDoor)
            return;

        const Glacier::ZMSGID message = Glacier::g_pEngineData->RegisterZMsg("SetLinkedDoor", 0, __FILE__, __LINE__);
        m_Doors.RunInitNxtRef(&run);
        for (Glacier::ZREF doorRef = m_Doors.RunNxtRef(&run); run; doorRef = m_Doors.RunNxtRef(&run))
        {
            if (doorRef != m_rMainDoor)
                GetGeom()->SendCommand(doorRef, message, reinterpret_cast<void*>(m_rMainDoor));
        }
    }

    Glacier::ZREF CElevatorHouse::LookForNamedGeom(const char* pName)
    {
        if (!pName)
            return 0;

        Glacier::ZBaseGeom* baseGeom = GetGeom()->BaseGeom();
        while (baseGeom)
        {
            if (baseGeom->m_pExtraGeom && std::strcmp(baseGeom->Name(), pName) == 0)
                return baseGeom->m_pExtraGeom->GetRef();
            GetGeom()->RecurGetNext(&baseGeom);
        }
        return 0;
    }

    // PC 0x5C2240 / PS2 0x4BDCAC.
    void CElevatorHouse::ClearDoorWay()
    {
        Glacier::ZVector3 elevatorPosition;
        GetGeom()->GetPos(elevatorPosition);
        if (Glacier::ZGROUP* pParent = GetGeom()->Parent())
            pParent->GetRootPoint(elevatorPosition);

        const float elevatorY = elevatorPosition.y;
        Glacier::RefRun run;
        m_Doors.RunInitNxtRef(&run);
        for (Glacier::ZREF doorRef = m_Doors.RunNxtRef(&run); run; doorRef = m_Doors.RunNxtRef(&run))
        {
            Glacier::ZGEOM* pDoor = Glacier::ZGEOM::RefToPtr(doorRef);
            if (!pDoor)
                continue;

            Glacier::ZVector3 doorCenter;
            Glacier::ZVector3 doorSize;
            pDoor->GetCen(doorCenter);
            pDoor->GetSize(doorSize);
            pDoor->GetRootPoint(doorCenter);
            const float doorBottomY = doorCenter.y - doorSize.y;
            static_cast<void>(std::fabs(elevatorY - doorBottomY));
        }
    }

    // PC 0x5C4320 / PS2 0x4BC440.
    void CElevatorHouse::CreateClimbHatchAction()
    {
        if (m_pAction)
            return;

        Glacier::ZGEOM* pHatch = Glacier::ZGEOM::RefToPtr(LookForNamedGeom("hatch"));
        if (!pHatch)
            return;

        const Glacier::ZREF receiver = GetGeom()->GetRef();
        m_pAction = Glacier::ZAction::AddAction(
            pHatch,
            "AllLevels/Actions/ClimbHatch",
            "AllLevels/Actions/ClimbHatch",
            Glacier::AT_CLIMBHATCH,
            0,
            receiver,
            200,
            0);

        if (m_pAction)
        {
            Glacier::ZAction::AddAction(
                pHatch,
                "AllLevels/Actions/Strangle",
                "AllLevels/Actions/Strangle",
                Glacier::AT_STRANGELINELEVATOR,
                0,
                receiver,
                200,
                0);
        }
    }

    void CElevatorHouse::InitCells()
    {
        if (!m_sCells.IsEmpty())
            return;

        Glacier::ZVector3 size;
        GetGeom()->GetSize(size);
        const float width = std::floor((size.x - 110.0f) / 60.0f) * 60.0f;
        const float depth = std::floor((size.z - 110.0f) / 60.0f) * 60.0f;
        for (float x = width; x >= -width && m_sCells.Count() < 25; x -= 120.0f)
        {
            for (float z = depth; z >= -depth && m_sCells.Count() < 25; z -= 120.0f)
            {
                sElevCell cell;
                cell.vCenter = {x, 0.0f, z};
                m_sCells.Push(cell);
            }
        }
    }

    sElevCell* CElevatorHouse::GetFreeCell(int& index)
    {
        for (uint32_t i = 0; i < m_sCells.Count(); ++i)
        {
            sElevCell* cell = m_sCells.Get(i);
            if (!cell->bReserved && !cell->bOccupied)
            {
                index = static_cast<int>(i);
                return cell;
            }
        }
        index = -1;
        return nullptr;
    }

    void CElevatorHouse::ResetCellsOccupiedFlag()
    {
        for (uint32_t i = 0; i < m_sCells.Count(); ++i)
            m_sCells.Get(i)->bOccupied = false;
    }

    void CElevatorHouse::StartSparks()
    {
        const Glacier::ZMSGID message = Glacier::g_pEngineData->RegisterZMsg("Activate", 0, __FILE__, __LINE__);
        Glacier::ZBaseGeom* baseGeom = GetGeom()->BaseGeom();
        while (baseGeom)
        {
            if (baseGeom->m_pExtraGeom && baseGeom->m_pExtraGeom->IsDerivedFrom<Glacier::ZParticleEmitter>())
                baseGeom->m_pExtraGeom->SendCommand(message, nullptr, nullptr);
            GetGeom()->RecurGetNext(&baseGeom);
        }
    }

    void CElevatorHouse::StopSparks()
    {
        const Glacier::ZMSGID message = Glacier::g_pEngineData->RegisterZMsg("Deactivate", 0, __FILE__, __LINE__);
        Glacier::ZBaseGeom* baseGeom = GetGeom()->BaseGeom();
        while (baseGeom)
        {
            if (baseGeom->m_pExtraGeom && baseGeom->m_pExtraGeom->IsDerivedFrom<Glacier::ZParticleEmitter>())
                baseGeom->m_pExtraGeom->SendCommand(message, nullptr, nullptr);
            GetGeom()->RecurGetNext(&baseGeom);
        }
    }

    void CElevatorHouse::InitShaftController()
    {
        Glacier::ZROOM* room = GetGeom()->BaseGeom()->GetOwnerRoom();
        if (!room || room == Glacier::g_pEngineData->m_pRoot)
            return;

        auto* shaft = static_cast<CElevatorShaft*>(room->FindEvent("ElevatorShaft"));
        if (!shaft)
            shaft = static_cast<CElevatorShaft*>(room->AddEvent("ZROOM_ElevatorShaft"));
        if (shaft)
            shaft->m_rElevatorHouse = GetGeom()->GetRef();
    }

    bool CElevatorHouse::ActorsEnteringExitingElevator()
    {
        for (uint32_t i = 0; i < m_sCells.Count(); ++i)
        {
            if (m_sCells.Get(i)->bOccupied)
                return true;
        }
        return false;
    }
}
