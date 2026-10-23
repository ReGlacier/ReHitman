#include <Glacier/ZActorHeroCheckInside.h>
#include <Glacier/Geom/ZCubeGrid.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZEntityTracker.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <cstring>
#include <initializer_list>
#include <vector>

namespace
{
    using namespace Glacier;

    // PC 0x5D4BF0/0x5D4DF0: only mapping and FindNodes are used by this event.
    struct InsidePathFinder final : PF4::ZInterface
    {
        float* MapNodeIdx(PF4::ZDataRef, float*, float*, PF4::EPathWayActions&, unsigned int&) override { return nullptr; }
        int GetMetaId() override { return NextType++; }
        void AddNode(PF4::ZMetaNode*, const PF4::ZLocation&) override {}
        PF4::ZMetaNode* RemoveNode(PF4::ZMetaNode* node) override { return node; }
        void MoveNodeConstrained(PF4::ZMetaNode*, const ZVector3&) override {}
        bool TeleportNode(PF4::ZMetaNode*, const ZVector3&) override { return false; }
        int FindNodes(const PF4::ZLocation& source, ZResult* results, int capacity, float distance, int type) override
        {
            ++Queries;
            Source = &source;
            Output = results;
            Capacity = capacity;
            Distance = distance;
            Type = type;
            for (size_t i = 0; i < Nodes.size(); ++i)
                results[i] = {static_cast<float>(i), Nodes[i]};
            return static_cast<int>(Nodes.size());
        }
        void AddObstacle(PF4::ZDynamicObstacle*, const PF4::ZLocation&) override {}
        void RemoveObstacle(PF4::ZDynamicObstacle*) override {}
        void MoveObstacle(PF4::ZDynamicObstacle*, const PF4::ZLocation&) override {}
        void AddObstacle(PF4::ZDynamicObstacle*, const ZVector3&) override {}
        void MoveObstacle(PF4::ZDynamicObstacle*, const ZVector3&) override {}
        void PushOutOfObstacles(PF4::ZMetaNode*, int, ZVector3&) override {}
        bool HasObstacles() override { return false; }
        bool FindPath(PF4::ZPathRequest*) override { return false; }
        void FreePath(PF4::ZPath*) override {}
        bool AllocateBufferPath(const PF4::ZPath&, PF4::ZPath*) override { return false; }
        float FindPathLength(PF4::ZPathRequest*) override { return 0.0f; }
        bool PositionInside(const ZVector3&) override { return false; }
        bool MapLocation(const ZVector3& position, PF4::ZLocation& location) override
        {
            ++Mappings;
            MappedPosition = position;
            location.Set(position, 7, 9, true);
            return MapResult;
        }
        bool MapValidLocation(const ZVector3&, PF4::ZLocation&) override { return false; }
        bool MapInside(const PF4::ZLocation&, PF4::ZLocation&, bool) override { return false; }
        float ComponentHeight(int, float, float) override { return 0.0f; }
        bool MapOntoComponent(const PF4::ZLocation&, PF4::ZLocation&) override { return false; }
        int FindComponents(const PF4::ZLocation&, int*, int, float) override { return 0; }
        int CloseExit(float*) override { return 0; }
        int CloseLinks(const ZVector3&, const ZVector3&, uint32_t) override { return 0; }
        int OpenLinks(const ZVector3&, const ZVector3&, uint32_t) override { return 0; }
        int GraphCount() override { return 0; }
        void FindCornersInGraph(int, int&, float*) override {}
        float FindWallIntersection(const PF4::ZLocation&, const float[2], float, float[2][3], float[3], bool&,
            PF4::ZLocation*, bool, bool) override { return 0.0f; }
        int FindWalls(const PF4::ZLocation&, float, float*) override { return 0; }
        int FindObstacles(const PF4::ZLocation&, PF4::ZDynamicObstacle**, int) override { return 0; }
        void RemapDoorRefs(ZREF*, uint32_t) override {}

        int NextType = 11, Queries = 0, Mappings = 0, Capacity = 0, Type = 0;
        float Distance = 0.0f;
        bool MapResult = true;
        ZVector3 MappedPosition;
        const PF4::ZLocation* Source = nullptr;
        ZResult* Output = nullptr;
        std::vector<PF4::ZMetaNode*> Nodes;
    };

    class InsideGeom final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;
        bool CheckPointInside(ZVector3& point, float margin) override
        {
            ++Checks;
            Point = point;
            Margin = margin;
            return Inside;
        }
        void SendCommand(ZMSGID message, void* data, ZGEOM* caller) override
        {
            ASSERT_NE(Watched, nullptr);
            EXPECT_EQ(message, ZActorHeroCheckInside::kActorHeroCheckInsideEnterMsg);
            EXPECT_EQ(caller, nullptr);
            EXPECT_EQ(Watched->m_lRoutCases & 0x10u, 0u);
            EXPECT_EQ(Watched->m_lEventLists & EV_FRMUPD, 0u);
            ASSERT_NE(data, nullptr);
            std::memcpy(&LastReference, data, sizeof(LastReference));
            ++Notifications;
            IndexAtSend = Watched->m_iCurrentCheckIndex;
            if (Rearm)
                Watched->Command(ZActorHeroCheckInside::kActivateFrameUpdateMsg, nullptr);
        }
        bool Inside = false, Rearm = false;
        unsigned Checks = 0, Notifications = 0, IndexAtSend = 0;
        float Margin = 0.0f;
        ZVector3 Point;
        ZREF LastReference = 0;
        ZActorHeroCheckInside* Watched = nullptr;
    };

    class InsideGrid final : public ZCubeGrid
    {
    public:
        using ZCubeGrid::ZCubeGrid;
        bool CheckPointInside(ZVector3&, float) override { ++Fallbacks; return true; }
        unsigned Fallbacks = 0;
    };

    class InsideInitProbe final : public ZActorHeroCheckInside
    {
    public:
        void Init() override { ++Calls; }
        unsigned Calls = 0;
    };

    // Exercises the real data-property callback independently of the stream filter.
    class InsideRefStream final : public ISerializerStream
    {
    public:
        explicit InsideRefStream(bool saving)
            : ISerializerStream(TYPE_DataOnly, CONTENT_SavedGame), Saving(saving) {}
        ~InsideRefStream() override { End(); }
        bool IsSaving() const override { return Saving; }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB*) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override { EXPECT_EQ(name, nullptr); return ZToken(0); }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, EPropertyType type) override { EXPECT_EQ(type, PT_UInt32); }
        void ExchangeFooter(EPropertyType type) override { EXPECT_EQ(type, PT_UInt32); }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float&) override { ADD_FAILURE(); }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t& value) override
        {
            ++Exchanges;
            if (Saving) Value = value;
            else value = Value;
        }
        void ExchangeData(int32_t&) override { ADD_FAILURE(); }
        void ExchangeData(bool&) override { ADD_FAILURE(); }
        bool Saving;
        uint32_t Value = 0;
        unsigned Exchanges = 0;
    };

    class ZActorHeroCheckInsideTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousDirectRef = ZEventBase::m_DirectRef;
            PreviousLock = ZEventBase::m_LockCreation;
            PreviousStatus = ZEventBase::m_DefaultStatus;
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds.push_back({&resolver, resolver.m_MessageID});
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pPathfinder4Data = &PathFinder;
            EngineData().m_pEntityTracker = &Tracker;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 32768, 4096, 8192);
            Root = MakeGeom<ZGROUP>("inside root");
            Root->m_pGroupFirst = nullptr;
            Root->m_pGroupLast = nullptr;
            Root->m_LightList = 0;
            Root->m_NrAttachGeom = 0;
            Owner = MakeGeom<InsideGeom>("inside owner");
            Target = MakeGeom<InsideGeom>("inside target");
            Receiver = MakeGeom<InsideGeom>("inside receiver");
            Owner->BaseGeom()->SetParent(Root->BaseGeom());
            Target->BaseGeom()->SetParent(Root->BaseGeom());
            Actor.m_Data = Target;
            Actor.m_Type = Tracker.ActorType();
            Hero.m_Data = Target;
            Hero.m_Type = Tracker.HeroType();
            Reservation.m_Type = Tracker.ReservedType();
        }
        void TearDown() override
        {
            for (auto* event : Events)
                event->Delete();
            while (!Geoms.empty())
            {
                auto* geom = Geoms.back();
                Geoms.pop_back();
                auto* base = geom->BaseGeom();
                base->SetParent(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineData().m_pEntityTracker = nullptr;
            EngineData().m_pPathfinder4Data = nullptr;
            EngineFixture::TearDown();
            for (const auto& saved : ResolverIds)
                saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            ZEventBase::m_DirectRef = PreviousDirectRef;
            ZEventBase::m_LockCreation = PreviousLock;
            ZEventBase::m_DefaultStatus = PreviousStatus;
        }
        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            base->m_mMat.Reset();
            base->m_vPos.Reset();
            base->m_vCen.Reset();
            base->m_vSize.Reset();
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms.push_back(geom);
            return geom;
        }
        ZActorHeroCheckInside* Create(const char* alias = "ActorHeroCheckInside")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (event) Events.push_back(event);
            return dynamic_cast<ZActorHeroCheckInside*>(event);
        }
        ZActorHeroCheckInside* Attach()
        {
            auto* event = Create();
            if (event)
            {
                Owner->AttachEvent(*event);
                event->m_rReceiver = Receiver->GetRef();
                Receiver->Watched = event;
                event->Init();
            }
            return event;
        }
        InsidePathFinder PathFinder;
        ZEntityTracker Tracker{&PathFinder};
        ZGROUP* Root = nullptr;
        InsideGeom *Owner = nullptr, *Target = nullptr, *Receiver = nullptr;
        PF4::ZMetaNode Actor, Hero, Reservation;
        std::vector<ZBaseConRout*> Events;
    private:
        std::vector<ZGEOM*> Geoms;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> ResolverIds;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0, PreviousDirectRef = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        bool PreviousLock = false;
        ZEventBase::EStatus PreviousStatus{};
    };

    TEST_F(ZActorHeroCheckInsideTest, BothNativeAliasesCreateTheSameEventContract)
    {
        auto& factory = ZBaseConRout::GetFactory();
        const auto* qualified = factory.Find("ZGEOM_ActorHeroCheckInside");
        const auto* shortName = factory.Find("ActorHeroCheckInside");
        ASSERT_NE(qualified, nullptr);
        ASSERT_NE(shortName, nullptr);
        EXPECT_EQ(qualified->m_pCreator, shortName->m_pCreator);
        for (const char* alias : {"ZGEOM_ActorHeroCheckInside", "ActorHeroCheckInside"})
        {
            auto* event = Create(alias);
            ASSERT_NE(event, nullptr);
            EXPECT_STREQ(event->EventName(), "ActorHeroCheckInside");
            EXPECT_EQ(event->m_lRoutCases, 48u);
            EXPECT_EQ(event->m_lEventAllocSize, 0x15Cu / 4);
            EXPECT_EQ(event->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
            const auto* info = event->GetRoutClassInfo();
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_ActorHeroCheckInside");
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
            EXPECT_EQ(info->m_lSize, 0x15Cu);
            EXPECT_EQ(info->m_lPrio, 0);
            EXPECT_EQ(info->RoutCases(), 48u);
            EXPECT_EQ(event->m_rReceiver, 0u);
            EXPECT_EQ(event->m_MapLocation.Component(), -1);
            EXPECT_EQ(event->m_MapLocation.Graph(), -1);
            EXPECT_EQ(event->m_MapLocation.Inside(), 0u);
        }
    }

    TEST_F(ZActorHeroCheckInsideTest, FactoryLeavesUninitializedRuntimeScanStorageUntouched)
    {
        auto& buffer = ZEventBuffer::Instance();
        ASSERT_EQ(buffer.m_lNrAllocatedEvents, 0u);
        ASSERT_NE(buffer.m_pEventRam, nullptr);
        std::memset(buffer.m_pEventRam, 0xA5, buffer.m_lEventRamSize);
        const auto allocatedBytes = buffer.m_lAllocatedEventsRam;
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        // PC 0x4611F0 writes +0x22 before construction; 0x5D4D50 preserves it.
        EXPECT_EQ(event->m_lEventAllocSize, 0x15Cu / 4);
        EXPECT_EQ(buffer.m_lAllocatedEventsRam, allocatedBytes + 0x15Cu);
        EXPECT_EQ(buffer.m_lNrAllocatedEvents, 1u);
        EXPECT_EQ(event->m_rReceiver, 0u);
        const auto* bytes = reinterpret_cast<const unsigned char*>(event);
        for (size_t offset = 0x34; offset < 0x38; ++offset)
            EXPECT_EQ(bytes[offset], 0xA5u);
        for (size_t offset = 0x4C; offset < 0x15C; ++offset)
        {
            SCOPED_TRACE(offset);
            EXPECT_EQ(bytes[offset], 0xA5u);
        }
    }

    TEST_F(ZActorHeroCheckInsideTest, ReceiverPropertyTargetsReceiverNotRoutClassInfo)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        const auto& info = event->GetProperties();
        EXPECT_EQ(&info, &ZActorHeroCheckInside::Info);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        EXPECT_EQ(info.Name, nullptr);
        ASSERT_NE(info.First, nullptr);
        auto* property = reinterpret_cast<RTP::ZDataProperty<ZGEOMREF>*>(info.First);
        EXPECT_EQ(property->m_Node.m_Next, nullptr);
        EXPECT_EQ(property->m_Node.m_Name, nullptr);
        EXPECT_EQ(property->m_Node.m_Filter, 1u);
        ASSERT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Data_ZGEOMREF);
        auto& serializable = static_cast<ZSerializableBase&>(*event);
        EXPECT_EQ(reinterpret_cast<unsigned char*>(&serializable) + reinterpret_cast<uintptr_t>(property->m_Offset),
            reinterpret_cast<unsigned char*>(&event->m_rReceiver));
        const auto* routInfo = event->GetRoutClassInfo();
        InsideRefStream input(false);
        input.Value = Receiver->GetRef();
        property->m_VirtualTable->Load(property, input, serializable);
        EXPECT_EQ(input.Exchanges, 1u);
        EXPECT_EQ(event->m_rReceiver, input.Value);
        EXPECT_EQ(event->GetRoutClassInfo(), routInfo);
        InsideRefStream output(true);
        property->m_VirtualTable->Save(property, output, serializable);
        EXPECT_EQ(output.Exchanges, 1u);
        EXPECT_EQ(output.Value, input.Value);
    }

    TEST_F(ZActorHeroCheckInsideTest, InitUsesSizeLengthAndWorldOriginAndResetsOnlyScanState)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        Root->BaseGeom()->m_vPos = ZVector3(100.0f, 20.0f, -30.0f);
        Owner->BaseGeom()->m_vPos = ZVector3(3.0f, 4.0f, 5.0f);
        Owner->BaseGeom()->m_vCen = ZVector3(90.0f, 80.0f, 70.0f);
        Owner->BaseGeom()->m_vSize = ZVector3(3.0f, 4.0f, 12.0f);
        event->m_iNumberOfResults = 8;
        event->m_iCurrentCheckIndex = 5;
        event->m_aResults[0] = {123.0f, &Hero};
        const auto cases = event->m_lRoutCases;
        PathFinder.MapResult = false;
        event->Init();
        EXPECT_FLOAT_EQ(event->m_fCheckDist, 213.0f);
        EXPECT_FLOAT_EQ(PathFinder.MappedPosition.x, 103.0f);
        EXPECT_FLOAT_EQ(PathFinder.MappedPosition.y, 24.0f);
        EXPECT_FLOAT_EQ(PathFinder.MappedPosition.z, -25.0f);
        EXPECT_EQ(event->m_MapLocation.Graph(), 7);
        EXPECT_EQ(event->m_MapLocation.Component(), 9);
        EXPECT_EQ(event->m_iActorType, static_cast<uint32_t>(Tracker.ActorType()));
        EXPECT_EQ(event->m_iHitmanType, static_cast<uint32_t>(Tracker.HeroType()));
        EXPECT_EQ(event->m_iNumberOfResults, 0u);
        EXPECT_EQ(event->m_iCurrentCheckIndex, 0u);
        EXPECT_EQ(event->m_aResults[0].pNode, &Hero);
        EXPECT_EQ(event->m_rReceiver, Receiver->GetRef());
        EXPECT_EQ(event->m_lRoutCases, cases);
    }

    TEST_F(ZActorHeroCheckInsideTest, PostLoadDispatchesVirtualInitAndReturnsBaseSuccess)
    {
        const auto* info = ZBaseConRout::GetFactory().Find("ActorHeroCheckInside");
        ASSERT_NE(info, nullptr);
        auto* event = ZBaseConRout::ZRoutCreator::Create::Do<InsideInitProbe>(*info);
        ASSERT_NE(event, nullptr);
        Events.push_back(event);
        InsideRefStream stream(false);
        EXPECT_TRUE(static_cast<ZEventBase*>(event)->PostLoad(stream));
        EXPECT_EQ(event->Calls, 1u);
        EXPECT_EQ(stream.Exchanges, 0u);
    }

    TEST_F(ZActorHeroCheckInsideTest, QueryFrameDoesNotCheckCandidatesAndUsesNativeArguments)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        PathFinder.Nodes = {&Actor};
        Owner->Inside = true;
        event->FrameUpdate();
        EXPECT_EQ(PathFinder.Queries, 1);
        EXPECT_EQ(PathFinder.Source, &event->m_MapLocation);
        EXPECT_EQ(PathFinder.Output, event->m_aResults);
        EXPECT_EQ(PathFinder.Capacity, 32);
        EXPECT_FLOAT_EQ(PathFinder.Distance, event->m_fCheckDist);
        EXPECT_EQ(PathFinder.Type, -1);
        EXPECT_EQ(event->m_iNumberOfResults, 1u);
        EXPECT_EQ(event->m_iCurrentCheckIndex, 0u);
        EXPECT_EQ(Owner->Checks, 0u);
        EXPECT_EQ(Receiver->Notifications, 0u);
    }

    TEST_F(ZActorHeroCheckInsideTest, SkipsReservationsButChecksOnlyOneEligibleCandidatePerFrame)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        PathFinder.Nodes = {&Reservation, &Actor, &Hero};
        event->FrameUpdate();
        event->FrameUpdate();
        EXPECT_EQ(event->m_iCurrentCheckIndex, 2u);
        EXPECT_EQ(Owner->Checks, 1u);
        EXPECT_EQ(PathFinder.Queries, 1);
        event->FrameUpdate();
        EXPECT_EQ(event->m_iCurrentCheckIndex, 3u);
        EXPECT_EQ(Owner->Checks, 2u);
        EXPECT_EQ(Receiver->Notifications, 0u);
        PathFinder.Nodes.clear();
        event->FrameUpdate();
        EXPECT_EQ(PathFinder.Queries, 2);
        EXPECT_EQ(event->m_iNumberOfResults, 0u);
        EXPECT_EQ(event->m_iCurrentCheckIndex, 0u);
    }

    TEST_F(ZActorHeroCheckInsideTest, AllIneligibleAndEmptyQueriesNeverTestContainment)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        PathFinder.Nodes.assign(32, &Reservation);
        event->FrameUpdate();
        event->FrameUpdate();
        EXPECT_EQ(event->m_iCurrentCheckIndex, 32u);
        EXPECT_EQ(Owner->Checks, 0u);
        PathFinder.Nodes.clear();
        event->FrameUpdate();
        event->FrameUpdate();
        EXPECT_EQ(PathFinder.Queries, 3);
        EXPECT_EQ(event->m_iCurrentCheckIndex, 0u);
    }

    TEST_F(ZActorHeroCheckInsideTest, EnterDeactivatesBeforeSendingCandidateReferenceToSeparateReceiver)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        PathFinder.Nodes = {&Hero};
        Owner->Inside = true;
        event->FrameUpdate();
        event->FrameUpdate();
        EXPECT_EQ(Receiver->Notifications, 1u);
        EXPECT_EQ(Receiver->LastReference, Target->GetRef());
        EXPECT_EQ(Receiver->IndexAtSend, 1u);
        EXPECT_EQ(Owner->Notifications, 0u);
        EXPECT_EQ(event->m_lRoutCases & 0x10u, 0u);
    }

    TEST_F(ZActorHeroCheckInsideTest, ActivateClearsPauseFlagWithoutResettingExistingScan)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        event->m_iNumberOfResults = 3;
        event->m_iCurrentCheckIndex = 2;
        event->m_lRoutCases = 0x120;
        EXPECT_EQ(event->Command(0x1234, nullptr), 0);
        EXPECT_EQ(event->m_lRoutCases, 0x120u);
        EXPECT_EQ(event->Command(0x83A, nullptr), 0);
        EXPECT_EQ(event->m_lRoutCases, 0x30u);
        EXPECT_EQ(event->m_iNumberOfResults, 3u);
        EXPECT_EQ(event->m_iCurrentCheckIndex, 2u);
        EXPECT_EQ(PathFinder.Queries, 0);
        EXPECT_EQ(Owner->Checks, 0u);
    }

    TEST_F(ZActorHeroCheckInsideTest, ReceiverCanRearmAndNextFrameResumesAtFollowingCandidate)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        PathFinder.Nodes = {&Actor, &Hero};
        Owner->Inside = true;
        Receiver->Rearm = true;
        event->FrameUpdate();
        event->FrameUpdate();
        EXPECT_EQ(event->m_lRoutCases & 0x10u, 0x10u);
        EXPECT_EQ(event->m_iCurrentCheckIndex, 1u);
        event->FrameUpdate();
        EXPECT_EQ(event->m_iCurrentCheckIndex, 2u);
        EXPECT_EQ(Receiver->Notifications, 2u);
        EXPECT_EQ(PathFinder.Queries, 1);
    }

    TEST_F(ZActorHeroCheckInsideTest, IsInsideTransformsCandidateCenterAndPreservesFallbackBoolean)
    {
        auto* event = Attach();
        ASSERT_NE(event, nullptr);
        Owner->BaseGeom()->m_vPos = ZVector3(10.0f, 20.0f, 30.0f);
        Target->BaseGeom()->m_vPos = ZVector3(13.0f, 25.0f, 37.0f);
        Target->BaseGeom()->m_vCen = ZVector3(1.0f, 2.0f, 3.0f);
        EXPECT_FALSE(event->IsInside(Target));
        EXPECT_FLOAT_EQ(Owner->Point.x, 4.0f);
        EXPECT_FLOAT_EQ(Owner->Point.y, 7.0f);
        EXPECT_FLOAT_EQ(Owner->Point.z, 10.0f);
        EXPECT_FLOAT_EQ(Owner->Margin, -10.0f);
        Owner->Inside = true;
        EXPECT_TRUE(event->IsInside(Target));
        EXPECT_EQ(Owner->Checks, 2u);
    }

    TEST_F(ZActorHeroCheckInsideTest, CubeGridUsesNonvirtualLocalTestInsteadOfTrueFallback)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        auto* grid = MakeGeom<InsideGrid>("inside grid");
        grid->BaseGeom()->SetParent(Root->BaseGeom());
        event->m_pBaseGeom = grid;
        EXPECT_TRUE(grid->IsDerivedFrom<ZCubeGrid>());
        EXPECT_FALSE(event->IsInside(Target));
        EXPECT_EQ(grid->Fallbacks, 0u);
        grid->SetSubBoxes(ZRawData{});
        EXPECT_TRUE(event->IsInside(Target));
        Target->BaseGeom()->m_vPos.x = 1000.0f;
        EXPECT_FALSE(event->IsInside(Target));
        EXPECT_EQ(grid->Fallbacks, 0u);
        // The event was not attached to the grid's event list.
        event->m_pBaseGeom = nullptr;
    }
}
