#include <Tests/EngineFixture.h>
#include <BloodMoney/Game/Doors/CDoorBase.h>
#include <BloodMoney/Game/Elevator/CRequestElevatorManager.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/ZSTL/TIMETYPE.h>
#include <BloodMoney/Game/Elevator/CElevatorHouse.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GameBase/Boid/ZHumanBoid.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZUniMemory.h>
#include <cstddef>
#include <limits>
#include <vector>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    // Explicit instantiation permits private-member access without changing the
    // declaration: MSVC mangles public/private member functions differently.
    struct ElevatorArrivalAccess
    {
        using Member = void (CElevatorHouse::*)(uint32_t);
        friend Member GetArrivalMember(ElevatorArrivalAccess);
    };

    template <ElevatorArrivalAccess::Member Member>
    struct ElevatorArrivalMember
    {
        friend ElevatorArrivalAccess::Member GetArrivalMember(ElevatorArrivalAccess) { return Member; }
    };
    template struct ElevatorArrivalMember<&CElevatorHouse::ElevatorStoppedAtFloor>;

    void ArriveAtFloor(CElevatorHouse* elevator, uint32_t floor)
    {
        (elevator->*GetArrivalMember(ElevatorArrivalAccess{}))(floor);
    }

    template <typename T> struct SavedDoorElevatorValue
    {
        T& Value;
        T Previous;
        explicit SavedDoorElevatorValue(T& value) : Value(value), Previous(value) {}
        ~SavedDoorElevatorValue() { Value = Previous; }
    };

    struct DoorElevatorMaterials
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};
        DoorElevatorMaterials()
        {
            Root.m_MaterialDefinition.Offset = offsetof(DoorElevatorMaterials, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(DoorElevatorMaterials, Properties);
            Root.m_EnumDefinition.Offset = offsetof(DoorElevatorMaterials, Enums);
            Root.m_StringDB.Offset = offsetof(DoorElevatorMaterials, Strings);
            Root.m_MaterialData.Offset = offsetof(DoorElevatorMaterials, Data);
        }
    };

    class ElevatorSender final : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        using ZGROUP::SendCommand;
        void CalcCenSize() override {}
        void SendCommand(ZMSGID message, void* data, ZGEOM* target) override
        {
            EXPECT_EQ(target, nullptr);
            SendCommand(GetRef(), message, data);
        }
        void SendCommand(ZREF target, ZMSGID message, void* data) override
        {
            ++Commands;
            Target = target;
            Message = message;
            if (message == CElevatorHouse::m_msgGetActionForFloor.m_MessageID)
            {
                auto* request = static_cast<ZREF*>(data);
                Floor = request[0];
                request[1] = Action;
            }
            else if (message == g_pEngineData->RegisterZMsg("DoorStatus", 0, __FILE__, __LINE__))
            {
                ++DoorQueries;
                *static_cast<int32_t*>(data) = DoorState;
            }
            else if (message == 0x82A)
            {
                ASSERT_NE(data, nullptr);
                EXPECT_EQ(*static_cast<int32_t*>(data), 0);
                ++CloseCommands;
            }
        }
        int Commands = 0;
        ZREF Target = 0;
        ZMSGID Message = 0;
        ZREF Floor = 0;
        ZREF Action = 0;
        int32_t DoorState = 1;
        int DoorQueries = 0;
        int CloseCommands = 0;
    };

    // The native fast path asks only for class identity; it never accesses player fields.
    class PlayerRequesterIdentity final : public ZGEOM
    {
    public:
        using ZGEOM::ZGEOM;
        void CalcCenSize() override {}
        uint32_t GetObjectId() const override { return ZHitman3::m_Id; }
    };

    class MessageDoor final : public CDoorBase
    {
    public:
        ZGEOM& GetBaseGeom() override { return *Geom; }
        ZEventBase* GetBaseEvent() override { return nullptr; }
        NearbyUser& User(unsigned index) { return m_NearbyUser[index]; }
        ZGEOM* Geom = nullptr;
    };

    class DoorElevatorMessages : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            g_pGameData = nullptr;
            SysInterface().FrameTime.secs = 12345;
            // Scene loading resolves static names against this engine's registry
            // before Command dispatch; EngineFixture alone does not load a scene.
            ZMessageResolver::ResolveAll();
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 0x40000, 4096, 0x10000);
            Parent = Make<ZGROUP>("elevator_parent");
            Parent->BaseGeom()->m_vPos = {25.0f, 200.0f, -40.0f};
            Sender = Make<ElevatorSender>("elevator_sender");
            Parent->AttachGeom(Sender, false);
            Actor = Make<ZHM3Actor>("elevator_requester");
            Actor->ZIKLNKOBJ::CreateActionDispatcher();
            Elevator = ZUniMemory::New<CElevatorHouse>();
            Elevator->InitBaseConRout(&CElevatorHouse::CElevatorHouse_Producer.m_Data);
            Elevator->m_pBaseGeom = Sender;
            // Level loading supplies configuration before the native runtime Init.
            Elevator->m_eElevatorType = E_NORMAL;
            Elevator->m_fSpeed = 1.0f;
            Elevator->m_iShortDistance = 50;
            Elevator->m_iStartSound = 0;
            Elevator->m_iMovingSound = 0;
            Elevator->m_iStopSound = 0;
            Elevator->m_rSoundEmitter = 0;
            Elevator->Init();
            Elevator->m_dwMoveToMsg.m_Value = EngineData().RegisterZMsg("test_elevator_move", 0, __FILE__, __LINE__);
            Elevator->m_dwStopMsg.m_Value = EngineData().RegisterZMsg("test_elevator_stop", 0, __FILE__, __LINE__);
            Elevator->m_CurrentRequest.rRequester = Actor->GetRef();
            Elevator->m_CurrentRequest.rTargetFloor = 0x1234;
            for (const auto& resolver : ZMessageResolver::GetResolvers())
            {
                ASSERT_NE(resolver.m_MessageID, 0u) << resolver.m_MessageName;
                ASSERT_EQ(resolver.m_MessageID,
                    EngineData().RegisterZMsg(resolver.m_MessageName, 0, __FILE__, __LINE__))
                    << resolver.m_MessageName;
            }
        }

        void TearDown() override
        {
            Elevator->m_pBaseGeom = nullptr;
            ZUniMemory::Delete(Elevator);
            ZUniMemory::Delete(static_cast<ZHumanBoid*>(Actor->m_pkBoid));
            Actor->m_pkBoid = nullptr;
            // Detach the entire hierarchy before deleting tracked groups, which
            // otherwise own and destroy children that this fixture also tracks.
            for (int i = GeomCount - 1; i >= 0; --i)
            {
                auto* base = Geoms[i]->BaseGeom();
                if (auto* parent = base->ParentGroup())
                    parent->DetachGeom(base, true);
            }
            for (int i = GeomCount - 1; i >= 0; --i)
            {
                auto* base = Geoms[i]->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Geoms[i]);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers)
                saved.Resolver->m_MessageID = saved.Id;
        }

        template <typename T> T* Make(const char* name)
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            base->m_mMat.Reset();
            base->m_vPos.Reset();
            if constexpr (std::is_base_of_v<ZGROUP, T>)
            {
                geom->m_pGroupFirst = nullptr;
                geom->m_pGroupLast = nullptr;
                geom->m_NrAttachGeom = 0;
            }
            Geoms[GeomCount++] = geom;
            return geom;
        }

        void PrepareWaiting(float seconds = 2.0f)
        {
            Elevator->m_eState = ES_WAITING;
            Elevator->m_fWaitTime = seconds;
            Elevator->m_tWaitStart = SysInterface().FrameTime;
            Elevator->m_vDestination = {0.0f, 100.0f, 0.0f};
            Elevator->m_Doors.Add(Sender->GetRef());
        }

        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> Resolvers;
        DoorElevatorMaterials MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        SavedDoorElevatorValue<BS_Runtime::ZMaterialDescriptionDB*> SavedMaterials{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        SavedDoorElevatorValue<ZGameData*> SavedGame{g_pGameData};
        SavedDoorElevatorValue<ZGeomBuffer*> SavedBuffer{ZGeomBuffer::m_Instance};
        SavedDoorElevatorValue<ZEventBuffer*> SavedEvents{ZEventBuffer::m_Instance};
        SavedDoorElevatorValue<ZGeomEventListBuffers*> SavedLists{ZGeomEventList::m_pGeomEventListBuffers};
        SavedDoorElevatorValue<uint32_t> SavedDeleteType{ZGeomBuffer::m_lDeleteGeomType};
        SavedDoorElevatorValue<const char*> SavedName{g_pGeomName};
        SavedDoorElevatorValue<ZBaseGeom*> SavedBase{g_pBaseGeom};
        SavedDoorElevatorValue<TScenePropertyID> SavedDust{ZIKLNKOBJ::ContactDepris};
        SavedDoorElevatorValue<TAudioPropertyID> SavedContact{ZLNKWHANDS::m_MaterialProperty_SoundContact};
        SavedDoorElevatorValue<TAudioPropertyID> SavedSound{ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        ZGROUP* Parent = nullptr;
        ElevatorSender* Sender = nullptr;
        ZHM3Actor* Actor = nullptr;
        CElevatorHouse* Elevator = nullptr;
        ZGEOM* Geoms[8]{};
        int GeomCount = 0;
    };
}

TEST_F(DoorElevatorMessages, ActorRequestConsumesExactlyTargetThenRequesterRefs)
{
    Elevator->DeactivateFrameUpdate();
    ASSERT_EQ(Elevator->m_lRoutCases & 0x10u, 0u);
    Actor->m_sActorElevatorInfo.eAEState = AE_WAITING_FORELEVATOR;
    ZREF request[2] = {0x3456, Actor->GetRef()};
    EXPECT_EQ(Elevator->Command(CElevatorHouse::m_msgActorRequestElevator.m_MessageID, request), 0);
    EXPECT_EQ(Elevator->rRequestedFloor, request[0]);
    EXPECT_EQ(Elevator->rActorRequester, request[1]);
    ASSERT_EQ(Elevator->m_ReqManager.m_RequestArray.Count(), 1u);
    const auto* queued = Elevator->m_ReqManager.m_RequestArray.Get(0);
    EXPECT_EQ(queued->rTargetFloor, request[0]);
    EXPECT_EQ(queued->rRequester, request[1]);
    EXPECT_EQ(queued->nDirection, 1);
    EXPECT_EQ(Elevator->m_lRoutCases & 0x10u, 0x10u);
    EXPECT_EQ(request[0], 0x3456u);
    EXPECT_EQ(request[1], Actor->GetRef());
}

TEST_F(DoorElevatorMessages, NullTargetOnlyClearsRequestedFloorWithoutReadingRequesterOrActivating)
{
    Elevator->DeactivateFrameUpdate();
    ASSERT_EQ(Elevator->m_lRoutCases & 0x10u, 0u);
    Elevator->rRequestedFloor = 77;
    Elevator->rActorRequester = 88;
    ZREF targetOnly = 0;
    Elevator->Command(CElevatorHouse::m_msgActorRequestElevator.m_MessageID, &targetOnly);
    EXPECT_EQ(Elevator->rRequestedFloor, 0u);
    EXPECT_EQ(Elevator->rActorRequester, 88u);
    EXPECT_FALSE(Elevator->m_ReqManager.IsActorRequestPresent());
    EXPECT_EQ(Elevator->m_lRoutCases & 0x10u, 0u);
}

TEST_F(DoorElevatorMessages, ArrivalChangesWaitingRequesterToMoveInsideAndStartsFiveSecondWait)
{
    Actor->m_sActorElevatorInfo.eAEState = AE_WAITING_FORELEVATOR;
    Elevator->rActorRequester = Sender->GetRef(); // Must use the current queued request, not the last sender.
    Elevator->m_tWaitStart.secs = 0;
    Elevator->m_rMoveToLocation = 99;
    ArriveAtFloor(Elevator, 0x1234);
    EXPECT_EQ(Actor->m_sActorElevatorInfo.eAEState, AE_MOVE_INSIDEELEVATOR);
    EXPECT_EQ(Elevator->m_tWaitStart.secs, SysInterface().FrameTime.secs);
    EXPECT_FLOAT_EQ(Elevator->m_fWaitTime, 5.0f);
    EXPECT_EQ(Elevator->m_rMoveToLocation, 99u);
    EXPECT_EQ(Sender->Commands, 0);
}

TEST_F(DoorElevatorMessages, ArrivalChangesEveryNonWaitingStateToMoveOutside)
{
    for (auto state : {AE_NONE, AE_MOVE_INSIDEELEVATOR, AE_INSIDE_ELEVATOR, AE_MOVE_OUTSIDEELEVATOR})
    {
        Actor->m_sActorElevatorInfo.eAEState = state;
        ArriveAtFloor(Elevator, 0x1234);
        EXPECT_EQ(Actor->m_sActorElevatorInfo.eAEState, AE_MOVE_OUTSIDEELEVATOR);
        EXPECT_FLOAT_EQ(Elevator->m_fWaitTime, 5.0f);
    }
}

TEST_F(DoorElevatorMessages, DifferentFloorOrNonActorRequesterKeepsTwoSecondWait)
{
    Actor->m_sActorElevatorInfo.eAEState = AE_WAITING_FORELEVATOR;
    ArriveAtFloor(Elevator, 0x5678);
    EXPECT_EQ(Actor->m_sActorElevatorInfo.eAEState, AE_WAITING_FORELEVATOR);
    EXPECT_FLOAT_EQ(Elevator->m_fWaitTime, 2.0f);
    Elevator->m_CurrentRequest.rRequester = Sender->GetRef();
    ArriveAtFloor(Elevator, 0x1234);
    EXPECT_EQ(Actor->m_sActorElevatorInfo.eAEState, AE_WAITING_FORELEVATOR);
    EXPECT_FLOAT_EQ(Elevator->m_fWaitTime, 2.0f);
}

TEST_F(DoorElevatorMessages, NullArrivalResetsTimerWithoutResolvingRequesterOrPanel)
{
    Elevator->m_CurrentRequest.rRequester = 0;
    Elevator->m_rPanel = 9;
    Elevator->m_rHiddenPanelAction = 77;
    Elevator->m_fWaitTime = 99.0f;
    ArriveAtFloor(Elevator, 0);
    EXPECT_EQ(Elevator->m_tWaitStart.secs, SysInterface().FrameTime.secs);
    EXPECT_FLOAT_EQ(Elevator->m_fWaitTime, 2.0f);
    EXPECT_EQ(Elevator->m_rHiddenPanelAction, 77u);
    EXPECT_EQ(Sender->Commands, 0);
}

TEST_F(DoorElevatorMessages, NormalArrivalQueriesFloorActionAndHidesReturnedEvent)
{
    ZAction action;
    action.m_lActionControl = 0xA0;
    Sender->Action = action.GetRef();
    Elevator->m_rPanel = 0x4567;
    ArriveAtFloor(Elevator, 0x1234);
    EXPECT_EQ(Sender->Commands, 1);
    EXPECT_EQ(Sender->Target, Elevator->m_rPanel);
    EXPECT_EQ(Sender->Message, CElevatorHouse::m_msgGetActionForFloor.m_MessageID);
    EXPECT_EQ(Sender->Floor, 0x1234u);
    EXPECT_EQ(Elevator->m_rHiddenPanelAction, action.GetRef());
    EXPECT_EQ(action.m_lActionControl, 0xA1u);
}

TEST_F(DoorElevatorMessages, NoPanelActionClearsPreviousRefAndFoodElevatorSkipsPanel)
{
    Elevator->m_rPanel = 9;
    Elevator->m_rHiddenPanelAction = 77;
    ArriveAtFloor(Elevator, 0x1234);
    EXPECT_EQ(Elevator->m_rHiddenPanelAction, 0u);
    EXPECT_EQ(Sender->Commands, 1);
    Elevator->m_eElevatorType = E_FOODELEVATOR;
    Elevator->m_rHiddenPanelAction = 88;
    ArriveAtFloor(Elevator, 0x1234);
    EXPECT_EQ(Elevator->m_rHiddenPanelAction, 88u);
    EXPECT_EQ(Sender->Commands, 1);
}

TEST_F(DoorElevatorMessages, UnregisterCommandConsumesDirectActorPointerAndPreservesOtherUsers)
{
    MessageDoor door;
    door.Geom = Sender;
    door.RegisterNearbyUser(Actor, 1, true);
    door.RegisterNearbyUser(Sender, 0, false);
    ASSERT_EQ(door.User(0).m_rActor, Actor->GetRef());
    const ZMSGID message = EngineData().RegisterZMsg("UnregisterNearbyUser", 0, __FILE__, __LINE__);
    EXPECT_EQ(door.Command(message, Actor), 0);
    EXPECT_EQ(door.User(0).m_rActor, 0u);
    EXPECT_EQ(door.User(0).m_lTime, 0);
    EXPECT_EQ(door.User(0).m_lDirection & 1u, 0u);
    EXPECT_EQ(door.User(0).m_bKeepDoorOpen & 1u, 0u);
    EXPECT_EQ(door.User(1).m_rActor, Sender->GetRef());
    EXPECT_TRUE(door.HasNearbyUser());
    door.Command(message, Actor); // Repeated unregister is harmless.
    EXPECT_EQ(door.User(1).m_rActor, Sender->GetRef());
}

TEST_F(DoorElevatorMessages, ReservedCellGateIgnoresOccupiedOnlyCells)
{
    sElevCell cell;
    cell.bOccupied = true;
    Elevator->m_sCells.Push(cell);
    EXPECT_FALSE(Elevator->ActorsEnteringExitingElevator());
    Elevator->m_sCells.Get(0)->bReserved = true;
    EXPECT_TRUE(Elevator->ActorsEnteringExitingElevator());
    Elevator->m_sCells.Get(0)->bReserved = false;
    EXPECT_FALSE(Elevator->ActorsEnteringExitingElevator());
}

TEST_F(DoorElevatorMessages, GateTraversesNestedCabinForAwakeMovingExitingActors)
{
    auto* nested = Make<ZGROUP>("cabin_nested");
    Sender->AttachGeom(nested, false);
    nested->AttachGeom(Actor, false);
    Actor->m_ActorState = ZActor::ACTORSTATE_AWAKE;
    Actor->m_sActorElevatorInfo.eAEState = AE_MOVE_OUTSIDEELEVATOR;
    Actor->m_sActorElevatorInfo.bMoving = true;
    EXPECT_TRUE(Elevator->ActorsEnteringExitingElevator());
    for (auto state : {AE_NONE, AE_WAITING_FORELEVATOR, AE_MOVE_INSIDEELEVATOR, AE_INSIDE_ELEVATOR})
    {
        Actor->m_sActorElevatorInfo.eAEState = state;
        EXPECT_FALSE(Elevator->ActorsEnteringExitingElevator());
    }
    Actor->m_sActorElevatorInfo.eAEState = AE_MOVE_OUTSIDEELEVATOR;
    for (auto state : {ZActor::ACTORSTATE_DEAD, ZActor::ACTORSTATE_UNCONSCIOUS, ZActor::ACTORSTATE_SLEEPING})
    {
        Actor->m_ActorState = state;
        EXPECT_FALSE(Elevator->ActorsEnteringExitingElevator());
    }
    Actor->m_ActorState = ZActor::ACTORSTATE_AWAKE;
    Actor->m_sActorElevatorInfo.bMoving = false;
    EXPECT_FALSE(Elevator->ActorsEnteringExitingElevator());
    nested->DetachGeom(Actor->BaseGeom(), true);
    Actor->m_sActorElevatorInfo.bMoving = true;
    EXPECT_FALSE(Elevator->ActorsEnteringExitingElevator());
}

TEST_F(DoorElevatorMessages, WaitingRequiresStrictDeadlineAndClosedDoors)
{
    PrepareWaiting();
    const int start = Elevator->m_tWaitStart.secs;
    SysInterface().FrameTime.secs = start + 2048;
    Elevator->FrameUpdate();
    EXPECT_EQ(Elevator->m_eState, ES_WAITING);
    EXPECT_EQ(Sender->CloseCommands, 0);
    EXPECT_EQ(Sender->DoorQueries, 0);
    EXPECT_EQ(Elevator->m_tWaitStart.secs, start);
    EXPECT_FLOAT_EQ(Elevator->m_fDeltaY, 0.0f);

    ++SysInterface().FrameTime.secs;
    Sender->DoorState = 0;
    Elevator->FrameUpdate();
    EXPECT_EQ(Sender->CloseCommands, 1);
    EXPECT_EQ(Elevator->m_eState, ES_WAITING);
    EXPECT_EQ(Elevator->m_tWaitStart.secs, start);

    Sender->DoorState = 1;
    Elevator->m_rMovingSound = 77;
    Elevator->FrameUpdate();
    EXPECT_EQ(Sender->CloseCommands, 2);
    EXPECT_EQ(Elevator->m_eState, ES_MOVING_UP);
    EXPECT_EQ(Elevator->m_tWaitStart.secs, 0);
    EXPECT_EQ(Elevator->m_rMovingSound, 77u);
}

TEST_F(DoorElevatorMessages, WaitingTruncatesFractionalTickDeadline)
{
    PrepareWaiting(2.0f + 0.75f / 1024.0f);
    const int start = Elevator->m_tWaitStart.secs;
    SysInterface().FrameTime.secs = start + 2048;
    Elevator->FrameUpdate();
    EXPECT_EQ(Elevator->m_eState, ES_WAITING);
    ++SysInterface().FrameTime.secs;
    Elevator->FrameUpdate();
    EXPECT_EQ(Elevator->m_eState, ES_MOVING_UP);
}

TEST_F(DoorElevatorMessages, WaitingPreservesSignedWrappedDeadline)
{
    PrepareWaiting();
    Elevator->m_tWaitStart.secs = std::numeric_limits<int32_t>::max() - 1023;
    SysInterface().FrameTime.secs = std::numeric_limits<int32_t>::min() + 1024;
    Elevator->FrameUpdate();
    EXPECT_EQ(Elevator->m_eState, ES_WAITING);
    ++SysInterface().FrameTime.secs;
    Elevator->FrameUpdate();
    EXPECT_EQ(Elevator->m_eState, ES_MOVING_UP);
}

TEST_F(DoorElevatorMessages, WaitingBlocksOnReservationsUntilReleased)
{
    PrepareWaiting(5.0f);
    sElevCell cell;
    cell.bReserved = true;
    Elevator->m_sCells.Push(cell);
    SysInterface().FrameTime.secs += 5121;
    Elevator->FrameUpdate();
    EXPECT_EQ(Elevator->m_eState, ES_WAITING);
    EXPECT_EQ(Sender->CloseCommands, 0);
    Elevator->m_sCells.Get(0)->bReserved = false;
    Elevator->m_sCells.Get(0)->bOccupied = true;
    Elevator->FrameUpdate();
    EXPECT_EQ(Elevator->m_eState, ES_MOVING_UP);
}

TEST_F(DoorElevatorMessages, WaitingBlocksOnMovingExitUntilActorStops)
{
    PrepareWaiting(5.0f);
    Sender->AttachGeom(Actor, false);
    Actor->m_ActorState = ZActor::ACTORSTATE_AWAKE;
    Actor->m_sActorElevatorInfo.eAEState = AE_MOVE_OUTSIDEELEVATOR;
    Actor->m_sActorElevatorInfo.bMoving = true;
    SysInterface().FrameTime.secs += 5121;
    Elevator->FrameUpdate();
    EXPECT_EQ(Elevator->m_eState, ES_WAITING);
    EXPECT_EQ(Sender->CloseCommands, 0);
    Actor->m_sActorElevatorInfo.bMoving = false;
    Elevator->FrameUpdate();
    EXPECT_EQ(Elevator->m_eState, ES_MOVING_UP);
}

TEST_F(DoorElevatorMessages, FoodElevatorBypassesTimerAndActorGate)
{
    PrepareWaiting(5.0f);
    Elevator->m_eElevatorType = E_FOODELEVATOR;
    sElevCell cell;
    cell.bReserved = true;
    Elevator->m_sCells.Push(cell);
    Elevator->m_vDestination.y = -100.0f;
    Elevator->FrameUpdate();
    EXPECT_EQ(Elevator->m_eState, ES_MOVING_DOWN);
    EXPECT_EQ(Sender->CloseCommands, 1);
}

TEST_F(DoorElevatorMessages, PlayerTwoSecondWaitBypassesTimerButNotActorGate)
{
    PrepareWaiting();
    auto* player = Make<PlayerRequesterIdentity>("player_request_identity");
    Elevator->m_CurrentRequest.rRequester = player->GetRef();
    sElevCell cell;
    cell.bReserved = true;
    Elevator->m_sCells.Push(cell);
    Elevator->FrameUpdate();
    EXPECT_EQ(Elevator->m_eState, ES_WAITING);
    EXPECT_EQ(Sender->CloseCommands, 0);
    Elevator->m_sCells.Get(0)->bReserved = false;
    Elevator->FrameUpdate();
    EXPECT_EQ(Elevator->m_eState, ES_MOVING_UP);
    EXPECT_EQ(Sender->CloseCommands, 1);
}

TEST_F(DoorElevatorMessages, PlayerFiveSecondWaitDoesNotBypassTimer)
{
    PrepareWaiting(5.0f);
    auto* player = Make<PlayerRequesterIdentity>("player_request_identity");
    Elevator->m_CurrentRequest.rRequester = player->GetRef();
    Elevator->FrameUpdate();
    EXPECT_EQ(Elevator->m_eState, ES_WAITING);
    EXPECT_EQ(Sender->CloseCommands, 0);
    SysInterface().FrameTime.secs += 5121;
    Elevator->FrameUpdate();
    EXPECT_EQ(Elevator->m_eState, ES_MOVING_UP);
}

TEST_F(DoorElevatorMessages, MovingShowsPanelActionOnceInBothDirections)
{
    ZAction action;
    action.m_bIsMaster = false;
    Elevator->m_fSpeed = 1.0f;
    SysInterface().DeltaFrameTime = 0.125f;
    // PC step is 1.25: near movement is 3.75, far movement is 12.5.
    struct MovementCase { int ShortDistance; float Displacement; };
    for (const auto movement : {MovementCase{100, 3.75f}, MovementCase{50, 12.5f}})
    {
        SCOPED_TRACE(movement.ShortDistance);
        Elevator->m_iShortDistance = movement.ShortDistance;
        for (auto state : {ES_MOVING_UP, ES_MOVING_DOWN})
        {
            SCOPED_TRACE(state);
            Sender->BaseGeom()->m_vPos.Reset();
            const float direction = state == ES_MOVING_UP ? 1.0f : -1.0f;
            action.m_lActionControl = 0xA1;
            Elevator->m_rHiddenPanelAction = action.GetRef();
            Elevator->m_eState = state;
            Elevator->m_vDestination = {0.0f, direction * 75.0f, 0.0f};
            Elevator->FrameUpdate();
            EXPECT_EQ(action.m_lActionControl, 0xA0u);
            EXPECT_EQ(Elevator->m_rHiddenPanelAction, 0u);
            EXPECT_EQ(Elevator->m_eState, state);
            EXPECT_FLOAT_EQ(Elevator->m_fDeltaY, direction * movement.Displacement);
            EXPECT_FLOAT_EQ(Sender->BaseGeom()->m_vPos.y, direction * movement.Displacement);
            action.Hide();
            Elevator->FrameUpdate();
            EXPECT_EQ(action.m_lActionControl, 0xA1u);
            EXPECT_EQ(Elevator->m_eState, state);
            EXPECT_FLOAT_EQ(Elevator->m_fDeltaY, direction * movement.Displacement);
        }
    }
}

TEST_F(DoorElevatorMessages, ArrivalWaitAndRequestDequeueFollowPCStoppedOrdering)
{
    Actor->m_sActorElevatorInfo.eAEState = AE_WAITING_FORELEVATOR;
    auto* nextFloor = Make<ZGROUP>("next_floor");
    Parent->AttachGeom(nextFloor, false);
    nextFloor->BaseGeom()->m_vPos.y = 100.0f;
    Elevator->m_ReqManager.PlaceActorRequest(Actor->GetRef(), nextFloor->GetRef());
    Elevator->m_rMoveToLocation = 0x1234;
    Elevator->m_eState = ES_ARRIVED;
    Elevator->m_tWaitStart.secs = 0;
    Elevator->FrameUpdate();
    EXPECT_EQ(Elevator->m_eState, ES_STOPPED);
    EXPECT_EQ(Actor->m_sActorElevatorInfo.eAEState, AE_WAITING_FORELEVATOR);
    EXPECT_EQ(Elevator->m_tWaitStart.secs, 0);

    Elevator->FrameUpdate();
    EXPECT_EQ(Actor->m_sActorElevatorInfo.eAEState, AE_MOVE_INSIDEELEVATOR);
    EXPECT_EQ(Elevator->m_tWaitStart.secs, SysInterface().FrameTime.secs);
    EXPECT_FLOAT_EQ(Elevator->m_fWaitTime, 5.0f);
    EXPECT_EQ(Elevator->m_eState, ES_WAITING);
    EXPECT_EQ(Elevator->m_CurrentRequest.rTargetFloor, nextFloor->GetRef());
    EXPECT_EQ(Elevator->m_rMoveToLocation, nextFloor->GetRef());
    Elevator->FrameUpdate();
    EXPECT_EQ(Elevator->m_eState, ES_WAITING);
}
