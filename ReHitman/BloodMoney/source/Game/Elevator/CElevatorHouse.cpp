#include <BloodMoney/Game/Elevator/CElevatorHouse.h>

#include <BloodMoney/Game/Elevator/CElevatorPanel.h>
#include <BloodMoney/Game/Elevator/CElevatorShaft.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Geom/ZELEVATORBOUND.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/ZSTL/StringUtils.h>
#include "ElevatorSerialization.h"
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZParticleEmitter.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZUniAssert.h>

#include <bit>
#include <cmath>

#include <limits>

namespace Hitman
{
    namespace ElevatorProperties
    {
        static Glacier::ZEnumEntry TypeEntries[] = {
            {nullptr, E_NORMAL, "E_NORMAL"},
            {&TypeEntries[0], E_FOODELEVATOR, "E_FOODELEVATOR"}};
        static Glacier::ZEnumInfo TypeInfo{&TypeEntries[1], "EElevatorType", sizeof(EElevatorType)};
        static Glacier::ZEnumEntry StateEntries[] = {
            {nullptr, ES_STOPPED, "ES_STOPPED"},
            {&StateEntries[0], ES_MOVING_UP, "ES_MOVING_UP"},
            {&StateEntries[1], ES_MOVING_DOWN, "ES_MOVING_DOWN"},
            {&StateEntries[2], ES_WAITING, "ES_WAITING"},
            {&StateEntries[3], ES_PAUSED, "ES_PAUSED"},
            {&StateEntries[4], ES_ARRIVED, "ES_ARRIVED"},
            {&StateEntries[5], ES_NOTINIT, "ES_NOTINIT"},
            {&StateEntries[6], ES_INITFOOD, "ES_INITFOOD"}};
        static Glacier::ZEnumInfo StateInfo{&StateEntries[7], "EELEVATORSTATE", sizeof(EELEVATORSTATE)};

        Glacier::RTP::ZDataProperty<bool> Active{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_bActive)};
        Glacier::RTP::ZEnumProperty TemporaryState{
            .m_Node = {.m_Next = Active, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_eTmpState), .m_Info = &StateInfo};
        Glacier::RTP::ZEnumProperty State{
            .m_Node = {.m_Next = TemporaryState, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_eState), .m_Info = &StateInfo};
        Glacier::RTP::ZDataProperty<float> DeltaY{
            .m_Node = {.m_Next = State, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_fDeltaY)};
        Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> RequestedFloor{
            .m_Node = {.m_Next = DeltaY, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CElevatorHouse, rRequestedFloor))};
        Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> ActorRequester{
            .m_Node = {.m_Next = RequestedFloor, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CElevatorHouse, rActorRequester))};
        Glacier::RTP::ZDataProperty<bool> MovementStarted{
            .m_Node = {.m_Next = ActorRequester, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_bMovementStarted)};
        Glacier::RTP::ZDataProperty<float> PivotDelta{
            .m_Node = {.m_Next = MovementStarted, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_fPivotDelta)};
        Glacier::RTP::ZDataProperty<int32_t> HatchCell{
            .m_Node = {.m_Next = PivotDelta, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_nHatchCellIdx)};
        Glacier::RTP::ZDataProperty<Glacier::ZStackArray<64, sElevCell>> Cells{
            .m_Node = {.m_Next = HatchCell, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &ElevatorSerialization::Cells,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_sCells)};
        Glacier::RTP::ZDataProperty<Glacier::TIMETYPE> WaitStart{
            .m_Node = {.m_Next = Cells, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_TIMETYPE,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_tWaitStart)};
        Glacier::RTP::ZDataProperty<sRequest> CurrentRequest{
            .m_Node = {.m_Next = WaitStart, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &ElevatorSerialization::Request,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_CurrentRequest)};
        Glacier::RTP::ZDataProperty<CRequestElevatorManager> RequestManager{
            .m_Node = {.m_Next = CurrentRequest, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &ElevatorSerialization::Manager,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_ReqManager)};
        Glacier::RTP::ZDataProperty<Glacier::ZAction*> Action{
            .m_Node = {.m_Next = RequestManager, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZAction_ptr,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_pAction)};
        Glacier::RTP::ZDataProperty<float[3]> Destination{
            .m_Node = {.m_Next = Action, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(CElevatorHouse, m_vDestination))};
        Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> MoveToLocation{
            .m_Node = {.m_Next = Destination, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CElevatorHouse, m_rMoveToLocation))};
        Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> HiddenPanelAction{
            .m_Node = {.m_Next = MoveToLocation, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CElevatorHouse, m_rHiddenPanelAction))};
        Glacier::RTP::ZDataProperty<Glacier::REFTAB> Observers{
            .m_Node = {.m_Next = HiddenPanelAction, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_rtObservers)};
        Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> MovingSoundRef{
            .m_Node = {.m_Next = Observers, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CElevatorHouse, m_rMovingSound))};
        Glacier::RTP::ZDataProperty<float> WaitTime{
            .m_Node = {.m_Next = MovingSoundRef, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_fWaitTime)};
        Glacier::RTP::ZEnumProperty ElevatorType{
            .m_Node = {.m_Next = WaitTime, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_eElevatorType), .m_Info = &TypeInfo};
        Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF> SoundEmitter{
            .m_Node = {.m_Next = ElevatorType, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZGEOMREF,
            .m_Offset = reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(CElevatorHouse, m_rSoundEmitter))};
        Glacier::RTP::ZDataProperty<uint32_t> StopSound{
            .m_Node = {.m_Next = SoundEmitter, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_iStopSound)};
        Glacier::RTP::ZDataProperty<uint32_t> MovingSound{
            .m_Node = {.m_Next = StopSound, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_iMovingSound)};
        Glacier::RTP::ZDataProperty<uint32_t> StartSound{
            .m_Node = {.m_Next = MovingSound, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_uint,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_iStartSound)};
        Glacier::RTP::ZDataProperty<Glacier::ZMsg> StopMessage{
            .m_Node = {.m_Next = StartSound, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZMsg,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_dwStopMsg)};
        Glacier::RTP::ZDataProperty<Glacier::ZMsg> MoveMessage{
            .m_Node = {.m_Next = StopMessage, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_ZMsg,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_dwMoveToMsg)};
        Glacier::RTP::ZDataProperty<Glacier::REFTAB> Buttons{
            .m_Node = {.m_Next = MoveMessage, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_Buttons)};
        Glacier::RTP::ZDataProperty<Glacier::REFTAB> Doors{
            .m_Node = {.m_Next = Buttons, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_REFTAB,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_Doors)};
        Glacier::RTP::ZDataProperty<int32_t> ShortDistance{
            .m_Node = {.m_Next = Doors, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_int,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_iShortDistance)};
        Glacier::RTP::ZDataProperty<float> Speed{
            .m_Node = {.m_Next = ShortDistance, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float,
            .m_Offset = CLASS_PROPERTY(CElevatorHouse, m_fSpeed)};
    }

    namespace CellProperties
    {
        Glacier::RTP::ZDataProperty<bool> Occupied{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(sElevCell, bOccupied)};
        Glacier::RTP::ZDataProperty<bool> Reserved{
            .m_Node = {.m_Next = Occupied, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_bool,
            .m_Offset = CLASS_PROPERTY(sElevCell, bReserved)};
        Glacier::RTP::ZDataProperty<float[3]> Center{
            .m_Node = {.m_Next = Reserved, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &Glacier::RTP::VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(sElevCell, vCenter))};
    }

    STATIC_CLASS_VAR_IMPL(sElevCell, const char*, FactoryName, 0, "sElevCell");
    STATIC_CLASS_VAR_IMPL(sElevCell, Glacier::RTP::ZPropertyInfo, Info, 0x8085C4,
        (Glacier::RTP::ZPropertyInfo{CellProperties::Center, nullptr, nullptr}));

    DEFINE_ROUT_CLASS_NAMED(CElevatorHouse, ZGEOM, ElevatorHouse, 48, 5, 0x00808848,
        ElevatorProperties::Speed, Glacier::ZEventBase, nullptr);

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
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgGetPivotDelta, 0x009AE86C, {"GETPIVOTDELTA"});
    STATIC_CLASS_VAR_IMPL(CElevatorHouse, Glacier::ZMessageResolver, m_msgGetElevBound, 0x009AE878, {"GETELEVBOUND"});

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
        : m_Doors(3, 0)
        , m_Buttons(3, 0)
        , m_rtObservers(2, 0)
    {
    }

    const Glacier::RTP::ZPropertyInfo& CElevatorHouse::Properties() { return Info; }
    const Glacier::RTP::ZPropertyInfo& CElevatorHouse::GetProperties() const
    {
        // VERIFIED WITH PC AT 0x5C3660
        return Info;
    }

    Glacier::ZEventBase::EEventPriority CElevatorHouse::GetEventPriority()
    {
        // VERIFIED WITH PC AT 0x70F270
        return Glacier::ZEventBase::PRIORITY_Elevator;
    }

    void CElevatorHouse::Init()
    {
        // VERIFIED WITH PC AT 0x5C1880
        m_eState = ES_STOPPED;
        m_Doors.Count();
        m_rMovingSound = 0;
        m_rMoveToLocation = 0;
        m_bActive = true;
        rActorRequester = 0;
        rRequestedFloor = 0;
        m_fDeltaY = 0.0f;
        m_CurrentRequest.nDirection = 0;
        m_CurrentRequest.rTargetFloor = 0;
        m_CurrentRequest.rRequester = 0;
        m_tWaitStart.secs = 0;
        m_ReqManager.SetElevatorHouse(GetGeom()->GetRef());
        if (m_eElevatorType == E_NORMAL && m_fSpeed > 3.0f)
            m_fSpeed = 3.0f;
        m_rMainDoor = 0;
        m_rPanel = 0;
        m_rHiddenPanelAction = 0;
        m_pAction = nullptr;
        m_bMovementStarted = false;
        m_pElevatorBound = nullptr;
        m_fWaitTime = 2.0f;
        m_nHatchCellIdx = -1;
        m_fPivotDelta = -1.0f;
    }

    void CElevatorHouse::Init2()
    {
        const bool normal = m_eElevatorType == E_NORMAL;
        CloseDoors();
        if (normal)
            OpenDoors();

        bool autoClose = false;
        Glacier::RefRun run;
        m_Doors.RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_Doors.RunNxtRef(&run); run; ref = m_Doors.RunNxtRef(&run))
        {
            if (ref)
            {
                auto* door = Glacier::ZGEOM::RefToPtr(ref);
                const auto message = Glacier::g_pEngineData->RegisterZMsg(
                    normal ? "ForceFastCloseDoor" : "SetAutoClose",
                    0, __FILE__, __LINE__);
                door->SendCommand(message, normal ? nullptr : &autoClose, nullptr);
            }
        }
        if (!normal)
            m_eState = ES_INITFOOD;

        if (m_Buttons.Count())
        {
            const auto ref = GetGeom()->GetRef();
            m_Buttons.RunInitNxtRef(&run);
            for (Glacier::ZREF button = m_Buttons.RunNxtRef(&run); run; button = m_Buttons.RunNxtRef(&run))
                GetGeom()->SendCommand(button, m_msgRegisterElevator, reinterpret_cast<void*>(ref));
        }
        static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_Elevators.Add(GetGeom()->GetRef());
        SetDoorsIgnoreBlockingObject();
        CreateLinkDoors();
        InitElevatorBound();
    }

    void CElevatorHouse::PostInit2()
    {
        // VERIFIED WITH PC AT 0x5C4E00
        CreateClimbHatchAction();
        InitCells();
        InitShaftController();
        InitPivotDelta();
    }

    void CElevatorHouse::FrameUpdate()
    {
        Glacier::ZVector3 oldPosition;
        GetGeom()->GetPos(oldPosition);

        if (m_eState == ES_STOPPED)
        {
            NotifyObservers(m_msgElevatorLocation);
            NotifyButtons(m_msgElevatorStoped);
            ElevatorStoppedAtFloor(m_rMoveToLocation);
            m_rMoveToLocation = 0;

            if (!m_ReqManager.IsActorRequestPresent() && !m_ReqManager.IsHitmanRequestPresent())
            {
                DeactivateFrameUpdate();
            }
            else
            {
                if (m_ReqManager.IsActorRequestPresent())
                    m_ReqManager.GetNextActorRequest(m_CurrentRequest);
                else
                    m_ReqManager.GetHitmanRequest(m_CurrentRequest);
                OnReqMoveTo(Glacier::ZGEOM::RefToPtr(m_CurrentRequest.rTargetFloor));
            }
        }
        else if (m_eState == ES_MOVING_UP || m_eState == ES_MOVING_DOWN)
        {
            if (m_rHiddenPanelAction)
            {
                auto* action = static_cast<Glacier::ZAction*>(Glacier::ZEventBase::RefToPtr(m_rHiddenPanelAction));
                ZASSERT(action);
                action->Show();
                m_rHiddenPanelAction = 0;
            }

            Glacier::ZVector3 position;
            GetGeom()->GetPos(position);
            float delta = m_vDestination.y - position.y;
            const double step = static_cast<double>(Glacier::g_pSysInterface->DeltaFrameTime) * m_fSpeed * 10.0;
            const auto updateHitman = []
            {
                if (auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData))
                    if (game->m_Hitman3)
                        game->m_Hitman3->IsInElevator();
            };
            if (std::fabs(delta) < step * 3.0)
            {
                m_eState = ES_ARRIVED;
                updateHitman();
                if (m_iStopSound)
                    AddSound(m_iStopSound);
            }
            else if (std::fabs(delta) < m_iShortDistance)
            {
                delta = static_cast<float>((delta > 0.0f ? 3 : -3) * step);
                if (m_bMovementStarted)
                {
                    updateHitman();
                    m_bMovementStarted = false;
                }
            }
            else
            {
                delta = static_cast<float>((delta > 0.0f ? 10 : -10) * step);
            }
            position.y += delta;
            GetGeom()->SetPos(position);
        }
        else if (m_eState == ES_WAITING)
        {
            bool canDepart = m_eElevatorType != E_NORMAL;
            if (!canDepart)
            {
                // PC truncates the negative duration with __ftol2, subtracts its
                // low word with x86 wrapping, then compares signed deadlines.
                const double duration = static_cast<double>(m_fWaitTime) * -1024.0;
                const int64_t ticks = std::isfinite(duration) && duration >= -0x1p63 && duration < 0x1p63
                    ? static_cast<int64_t>(duration) : std::numeric_limits<int64_t>::min();
                const int32_t deadline = std::bit_cast<int32_t>(
                    static_cast<uint32_t>(m_tWaitStart.secs) - static_cast<uint32_t>(ticks));
                if (deadline < Glacier::g_pSysInterface->FrameTime.secs)
                    canDepart = !ActorsEnteringExitingElevator();
                if (!canDepart && !ActorsEnteringExitingElevator())
                {
                    auto* requester = Glacier::ZGEOM::RefToPtr(m_CurrentRequest.rRequester);
                    canDepart = requester && requester->IsDerivedFrom<ZHitman3>() && m_fWaitTime == 2.0f;
                }
            }

            if (canDepart)
            {
                CloseDoors();
                if (DoorsClosed())
                {
                    StartSparks();
                    Glacier::ZVector3 position;
                    GetGeom()->GetPos(position);
                    m_eState = m_vDestination.y - position.y >= 0.0f ? ES_MOVING_UP : ES_MOVING_DOWN;
                    m_bMovementStarted = true;
                    if (auto* game = static_cast<ZHM3GameData*>(Glacier::g_pGameData))
                        if (game->m_Hitman3)
                            game->m_Hitman3->IsInElevator();
                    NotifyButtons(m_msgElevatorStarted);
                    if (m_iStartSound)
                        AddSound(m_iStartSound);
                    if (!m_rMovingSound)
                        m_rMovingSound = m_iMovingSound ? AddSound(m_iMovingSound) : 0;
                    m_tWaitStart.secs = 0;
                }
            }
        }
        else if (m_eState == ES_ARRIVED)
        {
            if (m_rMovingSound)
            {
                Glacier::ZSoundObject::DestroyAndRelease(Glacier::g_pEngineData->SRefToPtr(m_rMovingSound));
                m_rMovingSound = 0;
            }
            StopSparks();
            OpenDoors();
            if (DoorsOpen())
                m_eState = ES_STOPPED;
        }
        else if (m_eState == ES_INITFOOD)
        {
            m_vDestination = {};
            GetGeom()->GetRootPoint(m_vDestination);
            m_eState = ES_WAITING;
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
                m_ReqManager.m_sHitmanRequest.nDirection = 0;
                m_ReqManager.m_sHitmanRequest.rRequester = static_cast<ZHM3GameData*>(Glacier::g_pGameData)->m_rPlayer;
                m_ReqManager.m_sHitmanRequest.rTargetFloor = static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(data));
                ActivateFrameUpdate(false);
            }
        }
        else if (command == m_dwStopMsg.m_Value)
        {
            OnReqStop(data);
        }
        else if (m_msgAddObserver == command)
        {
            m_rtObservers.Add(static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(data)));
        }
        else if (m_msgRemoveObserver == command)
        {
            m_rtObservers.RemoveIfExists(static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(data)));
        }
        else if (m_msgCanMove == command)
        {
            if (data)
                static_cast<Glacier::CCom*>(data)->SetVal("fcmpersecond", m_fSpeed * 10.0f);
        }
        else if (m_msgActive == command)
        {
            m_bActive = data != nullptr;
        }
        else if (m_msgRequestElevatorInfo == command)
        {
            auto* info = static_cast<sElevatorInfo*>(data);
            info->eState = m_eState;
            info->bDoorsClosed = DoorsClosed();
            info->pDoors = &m_Doors;
            info->eType = m_eElevatorType;
        }
        else if (m_msgRequestFloorDef == command)
        {
            auto* request = static_cast<sFloorDefRequest*>(data);
            request->rTarget = ReqFloorDefFromPos(&request->vPos.x);
        }
        else if (m_msgActorRequestElevator == command)
        {
            // PC 0x5C4A25: wire order differs from the queued sRequest layout.
            const auto* request = static_cast<const Glacier::ZREF*>(data);
            rRequestedFloor = request[0];
            if (rRequestedFloor)
            {
                rActorRequester = request[1];
                m_ReqManager.PlaceActorRequest(rActorRequester, rRequestedFloor);
                ActivateFrameUpdate(false);
            }
        }
        else if (m_msgRequestDeltaY == command)
        {
            *static_cast<float*>(data) = m_fDeltaY;
        }
        else if (m_msgGetHatchCameraGeom == command)
        {
            *static_cast<Glacier::ZREF*>(data) = LookForNamedGeom("camera");
        }
        else if (m_msgGetBodyPosGeom == command)
        {
            *static_cast<Glacier::ZREF*>(data) = LookForNamedGeom("bodypos");
        }
        else if (m_msgPauseElevator == command)
        {
            m_eTmpState = m_eState;
            m_eState = ES_PAUSED;
        }
        else if (m_msgUnpauseElevator == command)
        {
            m_eState = m_eTmpState;
        }
        else if (m_msgGetHatchGeom == command)
        {
            *static_cast<Glacier::ZREF*>(data) = LookForNamedGeom("hatch");
        }
        else if (m_msgRegisterPanel == command)
        {
            m_rPanel = static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(data));
        }
        else if (m_msgUnReserveCell == command)
        {
            const uint32_t index = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(data));
            if (index < m_sCells.Count() && index != UINT32_MAX)
                m_sCells.Get(index)->bReserved = false;
        }
        else if (m_msgReqCell == command)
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
        else if (m_msgGetPivotDelta == command)
        {
            *static_cast<float*>(data) = m_fPivotDelta;
        }
        else if (m_msgGetElevBound == command)
        {
            *static_cast<Glacier::ZELEVATORBOUND**>(data) = m_pElevatorBound;
        }
        return 0;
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
        if (m_eState != ES_STOPPED)
            return;

        m_rMoveToLocation = pTarget->GetRef();
        pTarget->GetPos(m_vDestination);
        pTarget->BaseGeom()->ParentGroup()->GetRootPoint(m_vDestination);
        GetGeom()->BaseGeom()->ParentGroup()->GetLocalPoint(m_vDestination);
        Glacier::ZVector3 position;
        GetGeom()->GetPos(position);
        if (std::fabs(position.y - m_vDestination.y) >= 10.0f)
        {
            m_eState = ES_WAITING;
            ActivateFrameUpdate(false);
            NotifyObservers(m_msgElevatorMoving);
        }
        else
        {
            m_eState = ES_ARRIVED;
        }
    }

    void CElevatorHouse::OnReqStop(void* data)
    {
        Glacier::ZGEOM::RefToPtr(static_cast<Glacier::ZREF>(reinterpret_cast<uintptr_t>(data)));
        m_eState = ES_STOPPED;
    }

    void CElevatorHouse::CloseDoors()
    {
        // VERIFIED WITH PC AT 0x5C22F0
        ClearDoorWay();
        Glacier::RefRun run;
        m_Doors.RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_Doors.RunNxtRef(&run); run; ref = m_Doors.RunNxtRef(&run))
        {
            if (ref)
            {
                int32_t mode = 0;
                Glacier::ZGEOM::RefToPtr(ref)->SendCommand(0x82A, &mode, nullptr);
            }
        }
    }

    void CElevatorHouse::OpenDoors()
    {
        // VERIFIED WITH PC AT 0x5C2140
        Glacier::ZVector3 position;
        GetGeom()->GetPos(position);
        GetGeom()->BaseGeom()->ParentGroup()->GetRootPoint(position);
        const float elevatorY = position.y;
        Glacier::RefRun run;
        m_Doors.RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_Doors.RunNxtRef(&run); run; ref = m_Doors.RunNxtRef(&run))
        {
            if (auto* door = Glacier::ZGEOM::RefToPtr(ref))
            {
                position = {};
                door->GetRootPoint(position);
                if (std::fabs(elevatorY - position.y) < 40.0f)
                {
                    int32_t mode = 0;
                    door->SendCommand(0x82F, &mode, nullptr);
                }
            }
        }
    }

    bool CElevatorHouse::DoorsOpen()
    {
        const Glacier::ZMSGID message = Glacier::g_pEngineData->RegisterZMsg("DoorStatus", 0, __FILE__, __LINE__);
        int32_t status;
        if (m_rMainDoor)
        {
            GetGeom()->SendCommand(m_rMainDoor, message, &status);
            return status != 1 && status != 2 && status != 3;
        }
        Glacier::ZVector3 position;
        GetGeom()->GetPos(position);
        GetGeom()->BaseGeom()->ParentGroup()->GetRootPoint(position);
        const float elevatorY = position.y;
        Glacier::RefRun run;
        m_Doors.RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_Doors.RunNxtRef(&run); run; ref = m_Doors.RunNxtRef(&run))
        {
            if (auto* door = Glacier::ZGEOM::RefToPtr(ref))
            {
                position = {};
                door->GetRootPoint(position);
                if (std::fabs(elevatorY - position.y) < 40.0f)
                {
                    door->SendCommand(message, &status, nullptr);
                    if (status == 1 || status == 2 || status == 3)
                        return false;
                }
            }
        }
        return true;
    }

    bool CElevatorHouse::DoorsClosed()
    {
        const Glacier::ZMSGID message = Glacier::g_pEngineData->RegisterZMsg("DoorStatus", 0, __FILE__, __LINE__);
        int32_t status;
        if (m_rMainDoor)
        {
            GetGeom()->SendCommand(m_rMainDoor, message, &status);
            return status == 1;
        }
        Glacier::RefRun run;
        m_Doors.RunInitNxtRef(&run);
        for (Glacier::ZREF door = m_Doors.RunNxtRef(&run); run; door = m_Doors.RunNxtRef(&run))
        {
            GetGeom()->SendCommand(door, message, &status);
            if (status != 1)
                return false;
        }
        return true;
    }

    Glacier::ZREF CElevatorHouse::ReqFloorDefFromPos(float* pPos)
    {
        if (!m_rPanel)
            return 0;
        Glacier::ZGEOM* panelGeom = Glacier::ZGEOM::RefToPtr(m_rPanel);
        if (!panelGeom)
            return 0;

        auto* panelEvent = panelGeom->FindEvent("ElevatorPanel");
        ZASSERT(panelEvent);

        auto* panel = static_cast<CElevatorPanel*>(panelEvent);
        Glacier::RefRun run;
        panel->m_Targets.RunInitNxtRef(&run);
        for (uint32_t* entry = panel->m_Targets.RunNxtRefPtr(&run); entry; entry = panel->m_Targets.RunNxtRefPtr(&run))
        {
            const Glacier::ZREF rFloor = entry[1];
            Glacier::ZGEOM* floor = Glacier::ZGEOM::RefToPtr(rFloor);
            if (!floor)
                continue;

            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 position;
            floor->GetRootTM(matrix, position);
            if (std::fabs(position.y - pPos[1]) < 50.0f)
                return rFloor;
        }
        return 0;
    }

    Glacier::SREF CElevatorHouse::AddSound(uint32_t sound)
    {
        if (!Glacier::g_pSysInterface->m_pSoundDll || !m_rSoundEmitter)
            return 0;

        Glacier::ZGEOM* emitter = Glacier::ZGEOM::RefToPtr(m_rSoundEmitter);
        if (!emitter)
            return 0;

        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 position;
        emitter->GetMatPos(matrix, position);
        Glacier::ZGROUP* parent = emitter->BaseGeom()->ParentGroup();
        return parent->AddSound3d(matrix.data, &position.x, sound, 0, 0, 0);
    }

    void CElevatorHouse::ElevatorStoppedAtFloor(uint32_t rFloor)
    {
        m_tWaitStart = Glacier::g_pSysInterface->FrameTime;
        m_fWaitTime = 2.0f;
        if (!rFloor)
            return;

        if (m_rPanel && m_eElevatorType == E_NORMAL)
        {
            Glacier::ZREF request[2];
            request[0] = rFloor;
            GetGeom()->SendCommand(m_rPanel, m_msgGetActionForFloor, request);
            m_rHiddenPanelAction = request[1];
            if (m_rHiddenPanelAction)
            {
                auto* action = static_cast<Glacier::ZAction*>(Glacier::ZEventBase::RefToPtr(m_rHiddenPanelAction));
                ZASSERT(action);
                action->Hide();
            }
        }

        auto* requester = Glacier::ZGEOM::RefToPtr(m_CurrentRequest.rRequester);
        if (requester->IsDerivedFrom<ZHM3Actor>() && rFloor == m_CurrentRequest.rTargetFloor)
        {
            auto& info = static_cast<ZHM3Actor*>(requester)->m_sActorElevatorInfo;
            info.eAEState = info.eAEState == AE_WAITING_FORELEVATOR
                ? AE_MOVE_INSIDEELEVATOR : AE_MOVE_OUTSIDEELEVATOR;
            m_fWaitTime = 5.0f;
        }
    }

    void CElevatorHouse::SetDoorsIgnoreBlockingObject()
    {
        bool ignore = false;
        Glacier::RefRun run;
        m_Doors.RunInitNxtRef(&run);
        for (Glacier::ZREF door = m_Doors.RunNxtRef(&run); run; door = m_Doors.RunNxtRef(&run))
            GetGeom()->SendCommand(door, m_msgSetIgnoreBlockingProperty, &ignore);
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
        Glacier::ZBaseGeom* baseGeom = GetGeom()->BaseGeom();
        while (baseGeom)
        {
            if (!baseGeom->IsDerivedFrom<Glacier::ZLNKOBJ>())
            {
                const char* name = baseGeom->GetGeom()->BaseGeom()->m_Name;
                if (Glacier::cstrcmp(name ? name : "<NONAME>", pName))
                    return baseGeom->GetRef();
            }
            GetGeom()->RecurGetNext(&baseGeom);
        }
        return 0;
    }

    void CElevatorHouse::ClearDoorWay()
    {
        // VERIFIED WITH PC AT 0x5C2240
        Glacier::ZVector3 position;
        GetGeom()->GetPos(position);
        GetGeom()->BaseGeom()->ParentGroup()->GetRootPoint(position);
        Glacier::RefRun run;
        m_Doors.RunInitNxtRef(&run);
        for (Glacier::ZREF ref = m_Doors.RunNxtRef(&run); run; ref = m_Doors.RunNxtRef(&run))
        {
            if (auto* door = Glacier::ZGEOM::RefToPtr(ref))
            {
                position = door->BaseGeom()->m_vCen;
                door->GetRootPoint(position);
            }
        }
    }

    void CElevatorHouse::CreateClimbHatchAction()
    {
        if (m_pAction)
            return;

        Glacier::ZGEOM* pHatch = Glacier::ZGEOM::RefToPtr(LookForNamedGeom("hatch"));
        if (!pHatch)
            return;

        m_pAction = Glacier::ZAction::AddAction(
            pHatch,
            "AllLevels/Actions/ClimbHatch",
            "AllLevels/Actions/ClimbHatch",
            Glacier::AT_CLIMBHATCH,
            0,
            GetGeom()->GetRef(),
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
                GetGeom()->GetRef(),
                200,
                0);
        }
    }

    void CElevatorHouse::InitCells()
    {
        if (!m_sCells.IsEmpty())
            return;

        Glacier::ZMat3x3 matrix;
        Glacier::ZVector3 center;
        GetGeom()->GetRootTM(matrix, center);
        GetGeom()->GetCen(center);
        GetGeom()->GetRootPoint(center);
        Glacier::ZVector3 size;
        GetGeom()->GetSize(size);
        size.z -= 110.0f;
        const float width = static_cast<float>(static_cast<int32_t>((size.x - 110.0) * 0.016666668f) * 60.0);
        const float depth = static_cast<float>(static_cast<int32_t>(static_cast<double>(size.z) * 0.016666668f) * 60.0);
        for (float x = static_cast<float>(static_cast<int32_t>(width)); -width <= x;
             x = static_cast<float>(static_cast<int32_t>(x - 120.0)))
        {
            for (float z = static_cast<float>(static_cast<int32_t>(depth)); -depth <= z;
                 z = static_cast<float>(static_cast<int32_t>(z - 120.0)))
            {
                sElevCell cell;
                cell.vCenter = {x, 0.0f, z};
                m_sCells.Push(cell);
            }
        }
        for (uint32_t i = 0; i < m_sCells.Count();)
        {
            auto position = m_sCells.Get(i)->vCenter;
            GetGeom()->GetRootPoint(position);
            if (!Glacier::g_pEngineData->m_pPathfinder4Data->PositionInside(position))
                m_sCells.Remove(i);
            else
                ++i;
        }
        if (const auto hatchRef = LookForNamedGeom("hatch"))
        {
            Glacier::ZVector3 position{};
            Glacier::ZGEOM::RefToPtr(hatchRef)->GetRootPoint(position);
            GetGeom()->GetLocalPoint(position);
            for (uint32_t i = 0; i < m_sCells.Count(); ++i)
            {
                const auto& center = m_sCells.Get(i)->vCenter;
                if (!(std::fabs(position.x - center.x) > 60.0f)
                    && !(std::fabs(position.z - center.z) > 60.0f))
                {
                    m_nHatchCellIdx = static_cast<int32_t>(i);
                    break;
                }
            }
        }
    }

    sElevCell* CElevatorHouse::GetFreeCell(int& index)
    {
        index = -1;
        ZHM3Actor* actors[64];
        uint32_t actorCount = 0;
        auto* base = GetGeom()->BaseGeom();
        while (base)
        {
            if (base->IsDerivedFrom<ZHM3Actor>())
            {
                auto* actor = static_cast<ZHM3Actor*>(base->GetGeom());
                if (actor->GetActorState() == Glacier::ZActor::ACTORSTATE_AWAKE)
                    actors[actorCount++] = actor;
            }
            GetGeom()->RecurGetNext(&base);
        }
        if (actorCount >= m_sCells.Count())
            return nullptr;

        ResetCellsOccupiedFlag();
        for (uint32_t actorIndex = 0; actorIndex < actorCount; ++actorIndex)
        {
            Glacier::ZVector3 position{};
            actors[actorIndex]->GetRootPoint(position);
            GetGeom()->GetLocalPoint(position);
            for (uint32_t i = 0; i < m_sCells.Count(); ++i)
            {
                auto* cell = m_sCells.Get(i);
                if (!(std::fabs(position.x - cell->vCenter.x) > 60.0f)
                    && !(std::fabs(position.z - cell->vCenter.z) > 60.0f))
                {
                    cell->bOccupied = true;
                    break;
                }
            }
        }
        if (m_nHatchCellIdx != -1)
        {
            auto* cell = m_sCells.Get(m_nHatchCellIdx);
            if (!cell->bOccupied && !cell->bReserved)
            {
                index = m_nHatchCellIdx;
                return cell;
            }
        }
        for (uint32_t i = 0; i < m_sCells.Count(); ++i)
        {
            auto* cell = m_sCells.Get(i);
            if (!cell->bOccupied && !cell->bReserved)
            {
                index = static_cast<int>(i);
                return cell;
            }
        }
        return nullptr;
    }

    void CElevatorHouse::ResetCellsOccupiedFlag()
    {
        for (uint32_t i = 0; i < m_sCells.Count(); ++i)
            m_sCells.Get(i)->bOccupied = false;
    }

    void CElevatorHouse::StartSparks()
    {
        Glacier::ZBaseGeom* baseGeom = GetGeom()->BaseGeom();
        while (baseGeom)
        {
            if (baseGeom->IsDerivedFrom<Glacier::ZParticleEmitter>())
            {
                const auto message = Glacier::g_pEngineData->RegisterZMsg("Activate", 0, __FILE__, __LINE__);
                baseGeom->GetGeom()->SendCommand(message, nullptr, nullptr);
            }
            GetGeom()->RecurGetNext(&baseGeom);
        }
    }

    void CElevatorHouse::StopSparks()
    {
        Glacier::ZBaseGeom* baseGeom = GetGeom()->BaseGeom();
        while (baseGeom)
        {
            if (baseGeom->IsDerivedFrom<Glacier::ZParticleEmitter>())
            {
                const auto message = Glacier::g_pEngineData->RegisterZMsg("Deactivate", 0, __FILE__, __LINE__);
                baseGeom->GetGeom()->SendCommand(message, nullptr, nullptr);
            }
            GetGeom()->RecurGetNext(&baseGeom);
        }
    }

    void CElevatorHouse::InitElevatorBound()
    {
        auto* base = GetGeom()->BaseGeom();
        while (base)
        {
            auto* geom = base->GetGeom();
            if (geom ? geom->IsDerivedFrom<Glacier::ZELEVATORBOUND>()
                     : base->IsDerivedFromStdObj(Glacier::ZELEVATORBOUND::m_Id))
            {
                m_pElevatorBound = static_cast<Glacier::ZELEVATORBOUND*>(base->GetGeom());
                return;
            }
            GetGeom()->RecurGetNext(&base);
        }
        m_pElevatorBound = nullptr;
    }

    void CElevatorHouse::InitPivotDelta()
    {
        if (m_fPivotDelta <= -1.0f)
        {
            Glacier::ZMat3x3 matrix;
            Glacier::ZVector3 rootPosition;
            GetGeom()->GetRootTM(matrix, rootPosition);
            Glacier::ZVector3 origin{0.0f, 100.0f, 0.0f};
            GetGeom()->GetRootPoint(origin);
            Glacier::COLI collision;
            collision.lp = origin;
            collision.m_bBothSides = true;
            collision.ln = {0.0f, -150.0f, 0.0f};
            if (Glacier::g_pEngineData->m_pRoot->ChkLineColi(
                    &collision, Glacier::GT_StdObjs, 32, -1, true, true))
            {
                m_fPivotDelta = collision.cp.y - rootPosition.y;
                if (m_fPivotDelta < 0.0f)
                    m_fPivotDelta = 0.0f;
            }
            else
            {
                m_fPivotDelta = 5.0f;
            }
        }
    }

    void CElevatorHouse::InitShaftController()
    {
        auto* parent = GetGeom()->BaseGeom()->ParentGroup();
        while (parent && !parent->IsDerivedFrom<Glacier::ZROOM>())
            parent = parent->BaseGeom()->ParentGroup();
        if (!parent || parent == Glacier::g_pEngineData->m_pRoot)
            return;
        if (!parent->FindEvent("ElevatorShaft"))
        {
            auto* shaft = static_cast<CElevatorShaft*>(parent->AddEvent("ZROOM_ElevatorShaft"));
            if (shaft)
                shaft->m_rElevatorHouse = GetGeom()->GetRef();
        }
    }

    bool CElevatorHouse::ActorsEnteringExitingElevator()
    {
        for (uint32_t i = 0; i < m_sCells.Count(); ++i)
        {
            if (m_sCells.Get(i)->bReserved)
                return true;
        }

        auto* base = GetGeom()->BaseGeom();
        while (base)
        {
            if (base->IsDerivedFrom<ZHM3Actor>())
            {
                auto* actor = static_cast<ZHM3Actor*>(base->GetGeom());
                if (actor->GetActorState() == Glacier::ZActor::ACTORSTATE_AWAKE
                    && actor->m_sActorElevatorInfo.eAEState == AE_MOVE_OUTSIDEELEVATOR
                    && actor->m_sActorElevatorInfo.bMoving)
                    return true;
            }
            GetGeom()->RecurGetNext(&base);
        }
        return false;
    }
}
