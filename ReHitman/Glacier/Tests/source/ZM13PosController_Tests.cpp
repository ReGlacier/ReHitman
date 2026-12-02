#include <BloodMoney/Game/OnLevel/ZM13PosController.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/PF4/ZData.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;
    using Hitman::ZM13PosController;

    static_assert(sizeof(ZM13PosController) == 0x5C);
    static_assert(std::is_base_of_v<CBaseEvent<ZGEOM>, ZM13PosController>);
    static_assert(offsetof(ZM13PosController, m_aActors) == 0x30);
    static_assert(offsetof(ZM13PosController, m_iNrOfActors) == 0x58);
    static_assert(std::extent_v<decltype(ZM13PosController::m_aActors)> == 10);
    static_assert(std::is_same_v<decltype(&ZM13PosController::AddActor), void (ZM13PosController::*)(ZGEOM*)>);
    static_assert(std::is_same_v<decltype(&ZM13PosController::RemoveActor), void (ZM13PosController::*)(ZGEOM*)>);
    static_assert(std::is_same_v<decltype(&ZM13PosController::GetPosition), void (ZM13PosController::*)(ZGEOM*, ZVector3&)>);
    static_assert(std::is_same_v<decltype(&ZM13PosController::AdjustPosToPathfinder), void (ZM13PosController::*)(ZVector3&)>);

    void ExpectPosition(const ZVector3& actual, const ZVector3& expected, float tolerance = 0.001f)
    {
        EXPECT_NEAR(actual.x, expected.x, tolerance);
        EXPECT_NEAR(actual.y, expected.y, tolerance);
        EXPECT_NEAR(actual.z, expected.z, tolerance);
    }

    // Only the two real PF virtual seams are replaced, not the controller helpers.
    class M13Pathfinder final : public PF4::ZData
    {
    public:
        bool MapLocation(const ZVector3& origin, PF4::ZLocation& source) override
        {
            ++Maps;
            Origin = origin;
            EXPECT_EQ(Queries, Maps - 1);
            EXPECT_EQ(source.Component(), -1);
            EXPECT_EQ(source.Graph(), -1);
            EXPECT_EQ(source.Inside(), 0);

            // Even a false return may have populated source; the caller must forward it.
            if (WriteLocation) source.Set(origin, 7, 11, true);
            return MapResult;
        }

        float FindWallIntersection(const PF4::ZLocation& source, const float endpointXZ[2],
            float maxDistance, float wall[2][3], float selected[3], bool& hitWall,
            PF4::ZLocation* endLocation, bool reportDoorsAsWalls, bool ignoreObstacles) override
        {
            ++Queries;
            EXPECT_EQ(Maps, Queries);
            EXPECT_EQ(source.Component(), WriteLocation ? 11 : -1);
            EXPECT_EQ(source.Graph(), WriteLocation ? 7 : -1);
            EXPECT_EQ(source.Inside(), WriteLocation ? 1 : 0);
            if (WriteLocation) ExpectPosition(source.m_vPos, Origin);
            Endpoint = ZVector2(endpointXZ[0], endpointXZ[1]);
            Maximum = maxDistance;
            EXPECT_EQ(endLocation, nullptr);
            EXPECT_FALSE(reportDoorsAsWalls);
            EXPECT_FALSE(ignoreObstacles);
            const auto wallBegin = reinterpret_cast<uintptr_t>(wall);
            const auto selectedBegin = reinterpret_cast<uintptr_t>(selected);
            EXPECT_TRUE(selectedBegin + sizeof(float[3]) <= wallBegin ||
                wallBegin + sizeof(float[2][3]) <= selectedBegin);
            // Deliberately unrelated outputs: adjustment must use the returned distance,
            // not either wall endpoint or the routing waypoint.
            for (int i = 0; i < 3; ++i)
            {
                wall[0][i] = 10000.0f + i;
                wall[1][i] = -20000.0f - i;
                selected[i] = 30000.0f + i;
            }
            hitWall = HitWall;
            return Distance;
        }

        bool MapResult = true;
        bool WriteLocation = true;
        bool HitWall = false;
        float Distance = -1.0f;
        int Maps = 0;
        int Queries = 0;
        ZVector3 Origin{0.0f};
        ZVector2 Endpoint{0.0f, 0.0f};
        float Maximum = -1.0f;
    };

    struct M13PoisonedController
    {
        explicit M13PoisonedController(unsigned char poison) : Bytes{}
        {
            // Keep the base's event bookkeeping valid while poisoning every own byte.
            std::memset(Bytes + 0x30, poison, sizeof(Bytes) - 0x30);
            znew_placement(&Controller);
            Controller.InitBaseConRout(&ZM13PosController::ZM13PosController_Producer.m_Data);
        }
        ~M13PoisonedController() { Controller.~ZM13PosController(); }
        union { unsigned char Bytes[sizeof(ZM13PosController)]; ZM13PosController Controller; };
    };

    class M13Input : public IInputSerializerStream
    {
    public:
        bool Visit(ISerializerVisitor*) override { ADD_FAILURE(); return false; }
    };

    // Exercise the production property callbacks and real ZGEOM reference conversion.
    template <bool Saving>
    class M13Stream final : public std::conditional_t<Saving, IOutputSerializerStream, M13Input>
    {
    public:
        explicit M13Stream(ISerializerStream::EContent content = ISerializerStream::CONTENT_SavedGame)
        {
            this->m_Type = ISerializerStream::TYPE_TagsAndDictionary;
            this->m_Content = content;
        }
        ~M13Stream() override { this->End(); }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override { EXPECT_EQ(name, nullptr); return ZToken::Void; }
        void BeginArray(ZToken, unsigned int count) override
        {
            EXPECT_FALSE(InArray);
            EXPECT_EQ(count, 10u);
            InArray = true;
            ArrayStart = ValuesReadOrWritten();
            ++Arrays;
        }
        void EndArray() override
        {
            EXPECT_TRUE(InArray);
            EXPECT_EQ(ValuesReadOrWritten() - ArrayStart, 10u);
            InArray = false;
            ++ArrayEnds;
        }
        void ExchangeHeader(ZToken, ISerializerStream::EPropertyType type) override { Types.push_back(type); }
        void ExchangeFooter(ISerializerStream::EPropertyType type) override { Footers.push_back(type); }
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
        void ExchangeData(uint32_t& value) override { Number(value); }
        void ExchangeData(int32_t& value) override { Number(value); }
        void ExchangeData(bool&) override { ADD_FAILURE(); }
        template <typename T> void Number(T& value)
        {
            if constexpr (Saving) Values.push_back(static_cast<uint32_t>(value));
            else
            {
                ASSERT_LT(Cursor, Values.size());
                value = static_cast<T>(Values[Cursor++]);
            }
        }
        size_t ValuesReadOrWritten() const { return Saving ? Values.size() : Cursor; }
        std::vector<uint32_t> Values;
        std::vector<ISerializerStream::EPropertyType> Types;
        std::vector<ISerializerStream::EPropertyType> Footers;
        size_t Cursor = 0;
        size_t ArrayStart = 0;
        unsigned Arrays = 0;
        unsigned ArrayEnds = 0;
        bool InArray = false;
    };

    class ZM13PosControllerTest : public Tests::EngineFixture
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
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 32, 32768, 4096, 8192);
            Pathfinder = ZUniMemory::New<M13Pathfinder>();
            EngineData().m_pPathfinder4Data = Pathfinder;
            Root = MakeGeom();
            Host = MakeGeom();
            Host->BaseGeom()->SetParent(Root->BaseGeom());
        }
        void TearDown() override
        {
            for (auto* event : Events)
            {
                event->m_pBaseGeom = nullptr;
                event->Delete();
            }
            for (auto it = Geoms.rbegin(); it != Geoms.rend(); ++it)
            {
                auto* base = (*it)->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(*it);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineData().m_pPathfinder4Data = nullptr;
            ZUniMemory::Delete(Pathfinder);
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            ZEventBase::m_DirectRef = PreviousDirectRef;
            ZEventBase::m_LockCreation = PreviousLock;
        }
        ZGEOM* MakeGeom()
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<ZSTDOBJ>("M13 position controller test", base);
            Geoms.push_back(geom);
            return geom;
        }
        ZM13PosController* Create(const char* name = "M13PosController")
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            if (!event) return nullptr;
            Events.push_back(event);
            auto* controller = dynamic_cast<ZM13PosController*>(event);
            if (controller) controller->m_pBaseGeom = Host;
            return controller;
        }
        std::array<ZGEOM*, 10> Actors()
        {
            std::array<ZGEOM*, 10> actors;
            for (auto& actor : actors) actor = MakeGeom();
            return actors;
        }
        void ExpectQuery(const ZVector3& origin, const ZVector3& endpoint, float distance)
        {
            ExpectPosition(Pathfinder->Origin, origin);
            EXPECT_NEAR(Pathfinder->Endpoint.x, endpoint.x, 0.001f);
            EXPECT_NEAR(Pathfinder->Endpoint.y, endpoint.z, 0.001f);
            EXPECT_NEAR(Pathfinder->Maximum, distance, 0.001f);
        }
        ZGEOM* Root = nullptr;
        ZGEOM* Host = nullptr;
        M13Pathfinder* Pathfinder = nullptr;
        std::vector<ZGEOM*> Geoms;
        std::vector<ZBaseConRout*> Events;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        uint32_t PreviousDirectRef = 0;
        bool PreviousLock = false;
    };
}

TEST_F(ZM13PosControllerTest, FactoryAliasesUseNativeSizePriorityCasesAndGeometry)
{
    for (const char* name : {"ZGEOM_M13PosController", "M13PosController"})
    {
        SCOPED_TRACE(name);
        const auto* producer = ZBaseConRout::GetFactory().Find(name);
        ASSERT_NE(producer, nullptr);
        EXPECT_EQ(producer->Size(), 92u);
        EXPECT_EQ(producer->m_lPrio, 0);
        EXPECT_EQ(producer->RoutCases(), 0u);
        EXPECT_STREQ(producer->RoutName(), "M13PosController");
        EXPECT_STREQ(producer->m_szGeomName, "ZGEOM");
        auto* controller = Create(name);
        ASSERT_NE(controller, nullptr);
        EXPECT_EQ(controller->GetRoutClassInfo(), producer);
        EXPECT_STREQ(controller->EventName(), "M13PosController");
        EXPECT_EQ(ZEventBase::RefToPtr(controller->GetRef()), controller);
        EXPECT_EQ(controller->m_iNrOfActors, 0);
        for (auto* actor : controller->m_aActors) EXPECT_EQ(actor, nullptr);
        const ZEventBase& base = *controller;
        EXPECT_EQ(&base.GetProperties(), &ZM13PosController::Info);
    }
}

TEST_F(ZM13PosControllerTest, ConstructorClearsAllTenActorsAndCountOverPoisonedStorage)
{
    for (unsigned char poison : {0xA5, 0x5A})
    {
        SCOPED_TRACE(static_cast<unsigned>(poison));
        M13PoisonedController storage(poison);
        EXPECT_EQ(storage.Controller.m_iNrOfActors, 0);
        for (auto* actor : storage.Controller.m_aActors) EXPECT_EQ(actor, nullptr);
    }
}

TEST_F(ZM13PosControllerTest, DestructionReleasesEventWithoutOwningRegisteredActors)
{
    auto* controller = Create();
    ASSERT_NE(controller, nullptr);
    auto* actor = MakeGeom();
    const auto actorRef = actor->GetRef();
    controller->AddActor(actor);
    const auto eventRef = controller->GetRef();
    auto& buffer = ZEventBuffer::Instance();
    auto* refSlot = buffer.m_EventRefs->REF2Ptr(eventRef - 1);
    const auto count = buffer.m_lNrAllocatedEvents;
    const auto ram = buffer.m_lAllocatedEventsRam;
    controller->m_pBaseGeom = nullptr;
    controller->Delete();
    Events.pop_back();
    EXPECT_EQ(buffer.m_lNrAllocatedEvents, count - 1);
    EXPECT_EQ(buffer.m_lAllocatedEventsRam, ram - sizeof(ZM13PosController));
    EXPECT_FALSE(buffer.m_EventRefs->IsAllocated(refSlot));
    EXPECT_EQ(ZGEOM::RefToPtr(actorRef), actor);
}

TEST_F(ZM13PosControllerTest, PropertySchemaHasOnlyTwoAnonymousSavedGameFields)
{
    auto* controller = Create();
    ASSERT_NE(controller, nullptr);
    const auto& info = controller->GetProperties();
    EXPECT_EQ(&info, &ZM13PosController::Info);
    EXPECT_EQ(info.Super, &ZEventBase::Info);
    EXPECT_EQ(info.Name, nullptr);
    auto* node = info.First;
    ASSERT_NE(node, nullptr);
    EXPECT_EQ(node->m_Name, nullptr);
    EXPECT_EQ(node->m_Filter, 2u);
    auto* actors = reinterpret_cast<RTP::ZDataProperty<ZGEOM*[10]>*>(node);
    EXPECT_EQ(actors->m_VirtualTable, &RTP::VirtualTables::Data_ZGEOM_ptr_10);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(actors->m_Offset) +
        RTP::SerializableSubobjectDelta<ZM13PosController>(), 0x30u);
    node = node->m_Next;
    ASSERT_NE(node, nullptr);
    EXPECT_EQ(node->m_Name, nullptr);
    EXPECT_EQ(node->m_Filter, 2u);
    auto* count = reinterpret_cast<RTP::ZDataProperty<int>*>(node);
    EXPECT_EQ(count->m_VirtualTable, &RTP::VirtualTables::Data_int);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(count->m_Offset) +
        RTP::SerializableSubobjectDelta<ZM13PosController>(), 0x58u);
    EXPECT_EQ(node->m_Next, nullptr);
}

TEST_F(ZM13PosControllerTest, AddIgnoresDuplicatesAndStopsAtTenWithoutChangingOrder)
{
    auto* controller = Create();
    ASSERT_NE(controller, nullptr);
    const auto actors = Actors();
    for (int i = 0; i < 10; ++i)
    {
        controller->AddActor(actors[i]);
        controller->AddActor(actors[i]);
        ASSERT_EQ(controller->m_iNrOfActors, i + 1);
        for (int j = 0; j <= i; ++j) EXPECT_EQ(controller->m_aActors[j], actors[j]);
        for (int j = i + 1; j < 10; ++j) EXPECT_EQ(controller->m_aActors[j], nullptr);
    }
    controller->AddActor(MakeGeom());
    controller->AddActor(nullptr);
    controller->AddActor(actors[9]);
    EXPECT_EQ(controller->m_iNrOfActors, 10);
    for (int i = 0; i < 10; ++i) EXPECT_EQ(controller->m_aActors[i], actors[i]);
}

TEST_F(ZM13PosControllerTest, NullIsARegisteredActorNotAnUnusedSlotSentinel)
{
    auto* controller = Create();
    ASSERT_NE(controller, nullptr);
    controller->AddActor(nullptr);
    controller->AddActor(nullptr);
    ASSERT_EQ(controller->m_iNrOfActors, 1);
    auto* actor = MakeGeom();
    controller->AddActor(actor);
    controller->AddActor(nullptr);
    ASSERT_EQ(controller->m_iNrOfActors, 2);
    EXPECT_EQ(controller->m_aActors[0], nullptr);
    EXPECT_EQ(controller->m_aActors[1], actor);
    controller->RemoveActor(nullptr);
    ASSERT_EQ(controller->m_iNrOfActors, 1);
    EXPECT_EQ(controller->m_aActors[0], actor);
    EXPECT_EQ(controller->m_aActors[1], nullptr);
    controller->RemoveActor(nullptr); // Nulls outside the live prefix are not actors.
    EXPECT_EQ(controller->m_iNrOfActors, 1);
    controller->RemoveActor(actor);
    EXPECT_EQ(controller->m_iNrOfActors, 0);
    for (auto* entry : controller->m_aActors) EXPECT_EQ(entry, nullptr);
    controller->RemoveActor(nullptr);
    EXPECT_EQ(controller->m_iNrOfActors, 0);
}

TEST_F(ZM13PosControllerTest, RemoveSwapsLastIntoFirstMiddleAndLastSlotsAndRestoresCapacity)
{
    auto* controller = Create();
    ASSERT_NE(controller, nullptr);
    const auto actors = Actors();
    for (auto* actor : actors) controller->AddActor(actor);
    controller->RemoveActor(MakeGeom());
    ASSERT_EQ(controller->m_iNrOfActors, 10);
    for (int i = 0; i < 10; ++i) EXPECT_EQ(controller->m_aActors[i], actors[i]);
    controller->RemoveActor(actors[0]);
    ASSERT_EQ(controller->m_iNrOfActors, 9);
    EXPECT_EQ(controller->m_aActors[0], actors[9]);
    EXPECT_EQ(controller->m_aActors[9], nullptr);
    controller->RemoveActor(actors[4]);
    ASSERT_EQ(controller->m_iNrOfActors, 8);
    EXPECT_EQ(controller->m_aActors[4], actors[8]);
    EXPECT_EQ(controller->m_aActors[8], nullptr);
    controller->RemoveActor(actors[7]);
    ASSERT_EQ(controller->m_iNrOfActors, 7);
    EXPECT_EQ(controller->m_aActors[7], nullptr);
    const ZGEOM* expected[] = {actors[9], actors[1], actors[2], actors[3], actors[8], actors[5], actors[6]};
    for (int i = 0; i < 7; ++i) EXPECT_EQ(controller->m_aActors[i], expected[i]);
    for (int i : {0, 4, 7}) controller->AddActor(actors[i]);
    EXPECT_EQ(controller->m_iNrOfActors, 10);
    EXPECT_EQ(controller->m_aActors[7], actors[0]);
    EXPECT_EQ(controller->m_aActors[8], actors[4]);
    EXPECT_EQ(controller->m_aActors[9], actors[7]);
}

TEST_F(ZM13PosControllerTest, RemoveStopsAtFirstMatchInRestoredDuplicateState)
{
    auto* controller = Create();
    ASSERT_NE(controller, nullptr);
    auto* a = MakeGeom();
    auto* b = MakeGeom();
    auto* c = MakeGeom();
    controller->m_aActors[0] = a;
    controller->m_aActors[1] = b;
    controller->m_aActors[2] = a;
    controller->m_aActors[3] = c;
    controller->m_iNrOfActors = 4;
    controller->RemoveActor(a);
    ASSERT_EQ(controller->m_iNrOfActors, 3);
    EXPECT_EQ(controller->m_aActors[0], c);
    EXPECT_EQ(controller->m_aActors[1], b);
    EXPECT_EQ(controller->m_aActors[2], a);
    EXPECT_EQ(controller->m_aActors[3], nullptr);
}

TEST_F(ZM13PosControllerTest, GetPositionUsesYawForEveryLiveIndexAndIgnoresIncomingOutput)
{
    auto* controller = Create();
    ASSERT_NE(controller, nullptr);
    const auto actors = Actors();
    Root->BaseGeom()->m_vPos = ZVector3(1000, 200, -500);
    Host->BaseGeom()->m_vPos = ZVector3(17, 23, 31);
    const ZVector3 origin(1017, 223, -469);
    for (int count : {1, 2, 3, 4, 7, 10})
    {
        SCOPED_TRACE(count);
        for (int i = 0; i < 10; ++i) controller->m_aActors[i] = i < count ? actors[i] : nullptr;
        controller->m_iNrOfActors = count;
        for (int i = 0; i < count; ++i)
        {
            SCOPED_TRACE(i);
            const float yaw = static_cast<float>(static_cast<double>(i) / count * 6.2831855f);
            const ZVector3 expected(origin.x - 300.0f * std::sin(yaw), origin.y,
                origin.z - 300.0f * std::cos(yaw));
            ZVector3 out(12345, -6789, 4321);
            const int queries = Pathfinder->Queries;
            controller->GetPosition(actors[i], out);
            ExpectPosition(out, expected);
            ExpectQuery(origin, expected, 300.0f);
            EXPECT_EQ(Pathfinder->Queries, queries + 1);
        }
    }
}

TEST_F(ZM13PosControllerTest, FourActorCardinalsUseWorldAxesRatherThanOwnerRotation)
{
    auto* controller = Create();
    ASSERT_NE(controller, nullptr);
    const auto actors = Actors();
    Root->BaseGeom()->m_vPos = ZVector3(100, 200, 300);
    Host->BaseGeom()->m_vPos = ZVector3(10, 20, 30);
    Host->BaseGeom()->m_mMat = ZMat3x3(0, 0, 1, -1, 0, 0, 0, 1, 0);
    for (int i = 0; i < 4; ++i) controller->AddActor(actors[i]);
    const ZVector3 expected[] = {{110, 220, 30}, {-190, 220, 330}, {110, 220, 630}, {410, 220, 330}};
    for (int i = 0; i < 4; ++i)
    {
        ZVector3 out(999);
        controller->GetPosition(actors[i], out);
        ExpectPosition(out, expected[i]);
    }
}

TEST_F(ZM13PosControllerTest, MissingActorAndEmptyRegistryStillMapOwnerAndQueryZeroDistance)
{
    auto* controller = Create();
    ASSERT_NE(controller, nullptr);
    auto* missing = MakeGeom();
    Root->BaseGeom()->m_vPos = ZVector3(40, 50, 60);
    Host->BaseGeom()->m_vPos = ZVector3(4, 5, 6);
    const ZVector3 origin(44, 55, 66);
    for (int count : {0, 1})
    {
        if (count) controller->AddActor(MakeGeom());
        for (auto* query : {missing, static_cast<ZGEOM*>(nullptr)})
        {
            ZVector3 out(std::numeric_limits<float>::quiet_NaN());
            const int calls = Pathfinder->Queries;
            controller->GetPosition(query, out);
            ExpectPosition(out, origin);
            ExpectQuery(origin, origin, 0.0f);
            EXPECT_EQ(Pathfinder->Queries, calls + 1);
        }
    }
}

TEST_F(ZM13PosControllerTest, RegisteredNullGetsItsAngleAndCompactedActorGetsItsNewIndex)
{
    auto* controller = Create();
    ASSERT_NE(controller, nullptr);
    auto* a = MakeGeom();
    auto* b = MakeGeom();
    controller->AddActor(a);
    controller->AddActor(nullptr);
    controller->AddActor(b);
    controller->RemoveActor(a);
    ZVector3 out(999);
    controller->GetPosition(b, out);
    ExpectPosition(out, ZVector3(0, 0, -300));
    controller->GetPosition(nullptr, out);
    ExpectPosition(out, ZVector3(0, 0, 300));
}

TEST_F(ZM13PosControllerTest, GetPositionUsesFirstMatchingRestoredActor)
{
    auto* controller = Create();
    ASSERT_NE(controller, nullptr);
    auto* a = MakeGeom();
    controller->m_aActors[0] = a;
    controller->m_aActors[1] = MakeGeom();
    controller->m_aActors[2] = a;
    controller->m_iNrOfActors = 3;
    ZVector3 out(999);
    controller->GetPosition(a, out);
    ExpectPosition(out, ZVector3(0, 0, -300));
}

TEST_F(ZM13PosControllerTest, AdjustForwardsAbsoluteXZFull3dDistanceAndReturnedSource)
{
    auto* controller = Create();
    ASSERT_NE(controller, nullptr);
    Root->BaseGeom()->m_vPos = ZVector3(100, 200, -300);
    Host->BaseGeom()->m_vPos = ZVector3(10, 20, -30);
    const ZVector3 origin(110, 220, -330);
    const ZVector3 endpoint(410, 620, -330); // length 500, horizontal length 300
    Pathfinder->Distance = 200.0f;
    Pathfinder->HitWall = true;
    ZVector3 position = endpoint;
    controller->AdjustPosToPathfinder(position);
    ExpectQuery(origin, endpoint, 500.0f);
    ExpectPosition(position, ZVector3(218, 364, -330)); // 180 * (0.6, 0.8, 0)
    EXPECT_EQ(Pathfinder->Maps, 1);
    EXPECT_EQ(Pathfinder->Queries, 1);
}

TEST_F(ZM13PosControllerTest, AdjustRequiresStrictlyMoreThan100AndARealWall)
{
    auto* controller = Create();
    ASSERT_NE(controller, nullptr);
    Host->BaseGeom()->m_vPos = ZVector3(10, 20, 30);
    const ZVector3 origin(10, 20, 30);
    const ZVector3 endpoint(310, 420, 30);
    struct Case { float Distance; bool Wall; bool Adjusted; };
    const Case cases[] = {
        {-1, true, false}, {0, true, false}, {99.999f, true, false},
        {100, true, false}, {std::nextafter(100.0f, 101.0f), true, true},
        {200, false, false}, {200, true, true},
        {std::numeric_limits<float>::quiet_NaN(), true, false},
        {800, true, true} // No invented clamp to the original endpoint distance.
    };
    for (const auto& test : cases)
    {
        SCOPED_TRACE(test.Distance);
        SCOPED_TRACE(test.Wall);
        Pathfinder->Distance = test.Distance;
        Pathfinder->HitWall = test.Wall;
        ZVector3 position = endpoint;
        controller->AdjustPosToPathfinder(position);
        ExpectQuery(origin, endpoint, 500.0f);
        if (test.Adjusted)
        {
            const float length = test.Distance * 0.9f;
            ExpectPosition(position, ZVector3(origin.x + 0.6f * length, origin.y + 0.8f * length, origin.z));
        }
        else ExpectPosition(position, endpoint);
    }
}

TEST_F(ZM13PosControllerTest, FailedMapStillForwardsWrittenOrResetLocationAndPerformsAdjustment)
{
    auto* controller = Create();
    ASSERT_NE(controller, nullptr);
    Pathfinder->MapResult = false;
    Pathfinder->HitWall = true;
    Pathfinder->Distance = 200;
    Host->BaseGeom()->m_vPos = ZVector3(-100, 25, 600);
    for (bool write : {true, false})
    {
        Pathfinder->WriteLocation = write;
        ZVector3 position(200, 425, 600);
        controller->AdjustPosToPathfinder(position);
        ExpectQuery(ZVector3(-100, 25, 600), ZVector3(200, 425, 600), 500);
        ExpectPosition(position, ZVector3(8, 169, 600));
    }
    EXPECT_EQ(Pathfinder->Queries, 2);
}

TEST_F(ZM13PosControllerTest, GetPositionActuallyAppliesPathfinderAdjustmentAndRefreshesOwnerOrigin)
{
    auto* controller = Create();
    ASSERT_NE(controller, nullptr);
    auto* actor = MakeGeom();
    controller->AddActor(actor);
    Pathfinder->Distance = 200;
    Pathfinder->HitWall = true;
    for (const auto& origin : {ZVector3(100, 20, 300), ZVector3(-400, 80, 900)})
    {
        Host->BaseGeom()->m_vPos = origin;
        ZVector3 out(999);
        controller->GetPosition(actor, out);
        ExpectQuery(origin, ZVector3(origin.x, origin.y, origin.z - 300), 300);
        ExpectPosition(out, ZVector3(origin.x, origin.y, origin.z - 180));
    }
}

TEST_F(ZM13PosControllerTest, ArrayCallbacksExchangeExactlyTenRealRefsAndDoNotTouchAdjacentFields)
{
    auto* source = Create();
    auto* target = Create();
    ASSERT_NE(source, nullptr);
    ASSERT_NE(target, nullptr);
    const auto actors = Actors();
    for (int i = 0; i < 10; ++i) source->m_aActors[i] = i == 3 ? nullptr : actors[i];
    source->m_aActors[8] = actors[0]; // Stored duplicates, nulls, and tail entries are not normalized.
    source->m_iNrOfActors = 2;
    target->m_iNrOfActors = 0x12345678;
    unsigned char before[0x30];
    std::memcpy(before, target, sizeof(before));
    auto* property = reinterpret_cast<RTP::ZDataProperty<ZGEOM*[10]>*>(source->GetProperties().First);
    ASSERT_NE(property, nullptr);
    ASSERT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Data_ZGEOM_ptr_10);
    M13Stream<true> output;
    property->m_VirtualTable->Save(property, output, *source);
    ASSERT_EQ(output.Values.size(), 10u);
    for (int i = 0; i < 10; ++i)
        EXPECT_EQ(output.Values[i], source->m_aActors[i] ? source->m_aActors[i]->GetRef() : 0u);
    EXPECT_EQ(source->m_iNrOfActors, 2);
    EXPECT_EQ(output.Arrays, 1u);
    EXPECT_EQ(output.ArrayEnds, 1u);
    EXPECT_FALSE(output.InArray);
    EXPECT_EQ(output.Types, std::vector<ISerializerStream::EPropertyType>(10, ISerializerStream::PT_UInt32));
    EXPECT_EQ(output.Footers, output.Types);
    M13Stream<false> input;
    input.Values = output.Values;
    input.Values.push_back(0xDEADBEEF); // Must remain unread by the fixed-size array callback.
    property->m_VirtualTable->Load(property, input, *target);
    EXPECT_EQ(input.Cursor, 10u);
    EXPECT_EQ(input.Arrays, 1u);
    EXPECT_EQ(input.ArrayEnds, 1u);
    EXPECT_FALSE(input.InArray);
    EXPECT_EQ(input.Types, output.Types);
    EXPECT_EQ(input.Footers, input.Types);
    for (int i = 0; i < 10; ++i) EXPECT_EQ(target->m_aActors[i], source->m_aActors[i]);
    EXPECT_EQ(target->m_iNrOfActors, 0x12345678);
    EXPECT_EQ(std::memcmp(before, target, sizeof(before)), 0);
}

TEST_F(ZM13PosControllerTest, SavedGamePropertyChainRoundTripsTenPointersThenIndependentSignedCount)
{
    auto* source = Create();
    auto* target = Create();
    ASSERT_NE(source, nullptr);
    ASSERT_NE(target, nullptr);
    const auto actors = Actors();
    for (int i = 0; i < 10; ++i) source->m_aActors[i] = i % 3 ? actors[i] : nullptr;
    // Do not run actor methods on this deliberately unusual serialized count.
    source->m_iNrOfActors = -3;
    auto info = source->GetProperties();
    info.Super = nullptr; // Test this class's real chain, not unrelated base event state.
    M13Stream<true> output;
    RTP::SaveSerializable(source, &info, output);
    ASSERT_EQ(output.Values.size(), 11u);
    EXPECT_EQ(output.Values.back(), static_cast<uint32_t>(-3));
    EXPECT_EQ(output.Arrays, 1u);
    ASSERT_EQ(output.Types.size(), 11u);
    EXPECT_EQ(output.Types.back(), ISerializerStream::PT_Int32);
    EXPECT_EQ(output.Footers, output.Types);
    M13Stream<false> input;
    input.Values = output.Values;
    RTP::LoadSerializable(target, &info, input);
    EXPECT_EQ(input.Cursor, 11u);
    EXPECT_EQ(input.Types, output.Types);
    EXPECT_EQ(input.Footers, input.Types);
    EXPECT_EQ(input.Arrays, 1u);
    EXPECT_EQ(input.ArrayEnds, 1u);
    for (int i = 0; i < 10; ++i) EXPECT_EQ(target->m_aActors[i], source->m_aActors[i]);
    EXPECT_EQ(target->m_iNrOfActors, -3);
}

TEST_F(ZM13PosControllerTest, LevelFileAndSimpleRepackFiltersSkipBothPropertiesOnLoadAndSave)
{
    auto* controller = Create();
    ASSERT_NE(controller, nullptr);
    auto* actor = MakeGeom();
    controller->AddActor(actor);
    auto info = controller->GetProperties();
    info.Super = nullptr;
    for (auto content : {ISerializerStream::CONTENT_LevelFile, ISerializerStream::CONTENT_SimpleRepack})
    {
        M13Stream<true> output(content);
        RTP::SaveSerializable(controller, &info, output);
        EXPECT_TRUE(output.Values.empty());
        EXPECT_TRUE(output.Types.empty());
        EXPECT_TRUE(output.Footers.empty());
        EXPECT_EQ(output.Arrays, 0u);
        M13Stream<false> input(content);
        RTP::LoadSerializable(controller, &info, input);
        EXPECT_EQ(input.Cursor, 0u);
        EXPECT_TRUE(input.Types.empty());
        EXPECT_TRUE(input.Footers.empty());
        EXPECT_EQ(input.Arrays, 0u);
        EXPECT_EQ(controller->m_iNrOfActors, 1);
        EXPECT_EQ(controller->m_aActors[0], actor);
        for (int i = 1; i < 10; ++i) EXPECT_EQ(controller->m_aActors[i], nullptr);
    }
}
