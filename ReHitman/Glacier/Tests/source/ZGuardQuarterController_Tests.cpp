#include <BloodMoney/Game/ZGuardQuarterController.h>
#include <BloodMoney/Game/ZWeaponStorage.h>
#include <BloodMoney/Game/ZBodyBagBox.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZBoxPrimitive.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZEntityTracker.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZGuardQuarterController) == 0xE8);
    static_assert(std::is_base_of_v<CBaseEvent<ZBoxPrimitive>, ZGuardQuarterController>);
    static_assert(std::is_signed_v<char>);
    static_assert(sizeof(sGQCTask) == 8);

    static_assert(std::is_same_v<decltype(&ZGuardQuarterController::DelegateTask), void (ZGuardQuarterController::*)(sGQCTask)>);
    static_assert(std::is_same_v<decltype(&ZGuardQuarterController::AcceptTask), void (ZGuardQuarterController::*)(sGQCTask)>);
    static_assert(std::is_same_v<decltype(&ZGuardQuarterController::GetClosestBodyBagBox), ZREF (ZGuardQuarterController::*)(ZGEOM*)>);
    static_assert(std::is_same_v<decltype(&ZGuardQuarterController::LoadObject), decltype(&ZBaseConRout::LoadObject)>);
    static_assert(std::is_same_v<decltype(&ZGuardQuarterController::UnknownCommand), decltype(&ZBaseConRout::UnknownCommand)>);

    constexpr sGQCTask Task{eGQCTaskType_PickUpDeadBody, 0x12345678u};

    class GuardGame final : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return TEnumID{}; }
        void AddItemOnGround(ZItem*) override {}
        void RemoveItemOnGround(ZItem*) override {}
    };

    class GuardActor final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;
        void SendCommand(ZMSGID message, void* data, ZGEOM* target) override
        {
            EXPECT_EQ(message, 0x801);
            EXPECT_EQ(target, nullptr);
            ++Calls;
            Received = *static_cast<sGQCTask*>(data);
            if (MutatePayload)
                *static_cast<sGQCTask*>(data) = {eGQCTaskType_None, 0};
            if (StopRegistration)
                Controller->m_cActorCount = 0;
            if (Accept)
                Controller->AcceptTask(Received);
        }
        ZEventBase* FindEvent(const char* name) const override
        {
            EXPECT_STREQ(name, "ZWeaponStorage");
            ++Finds;
            return Found;
        }
        ZGuardQuarterController* Controller = nullptr;
        ZEventBase* Found = nullptr;
        mutable int Finds = 0;
        int Calls = 0;
        bool Accept = false;
        bool MutatePayload = false;
        bool StopRegistration = false;
        sGQCTask Received{};
    };

    class GuardTemplate final : public ZHM3ItemTemplateWeapon
    {
    public:
        using ZHM3ItemTemplateWeapon::ZHM3ItemTemplateWeapon;
        bool CanFireProjectiles() override { ++ProjectileCalls; return Projectile; }
        int GetWeaponType() override { ++TypeCalls; return WeaponType; }
        EHM3ItemType GetHM3ItemType() override { ++IdentityCalls; return Identity; }
        ZItem* CreateItem(ZGROUP* group, unsigned int id, bool overrideVisible, bool visible) override
        {
            ++Creates;
            EXPECT_EQ(group, ExpectedRoot);
            EXPECT_EQ(id, ZItemTemplate::kItemGroupId);
            EXPECT_FALSE(overrideVisible);
            EXPECT_FALSE(visible);
            return Result;
        }
        bool Projectile = true;
        int WeaponType = 1;
        EHM3ItemType Identity = static_cast<EHM3ItemType>(37);
        int ProjectileCalls = 0;
        int TypeCalls = 0;
        int IdentityCalls = 0;
        int Creates = 0;
        ZGROUP* ExpectedRoot = nullptr;
        ZItem* Result = nullptr;
    };

    class GuardWeapon final : public ZHM3ItemWeapon
    {
    public:
        GuardWeapon(const char* name, ZBaseGeom* base) : ZHM3ItemWeapon(name, base) { m_rMuzzleLight = 0; }
        ZItemTemplateWeapon* GetWeaponTemplate() override { ++TemplateCalls; return Template; }
        EHM3ItemType GetHM3ItemType() override { return Identity; }
        ZGEOM* GetItemOwner() const override { return Owner; }
        void Place(const ZMat3x3&, const ZVector3&) override { ++Placements; }
        GuardTemplate* Template = nullptr;
        EHM3ItemType Identity = static_cast<EHM3ItemType>(37);
        ZGEOM* Owner = nullptr;
        int TemplateCalls = 0;
        int Placements = 0;
    };

    class GuardPathfinder final : public PF4::ZInterface
    {
    public:
        bool MapLocation(const ZVector3& position, PF4::ZLocation& location) override
        {
            ++Maps;
            Position = position;
            EXPECT_EQ(location.Component(), -1);
            EXPECT_EQ(location.Graph(), -1);
            EXPECT_EQ(location.Inside(), 0);
            if (MapSucceeds) location.Set(position, 7, 11, true);
            return MapSucceeds;
        }
        int FindNodes(const PF4::ZLocation& location, ZResult* list, int maximum, float distance, int type) override
        {
            ++Queries;
            EXPECT_EQ(maximum, 20);
            EXPECT_FLOAT_EQ(distance, 7000.0f);
            EXPECT_EQ(type, 37);
            EXPECT_EQ(location.Component(), MapSucceeds ? 11 : -1);
            EXPECT_LE(Results.size(), static_cast<size_t>(maximum));
            for (size_t i = 0; i < Results.size(); ++i) list[i] = Results[i];
            return static_cast<int>(Results.size());
        }
        float* MapNodeIdx(PF4::ZDataRef, float*, float*, PF4::EPathWayActions&, unsigned int&) override { return nullptr; }
        int GetMetaId() override { return 0; }
        void AddNode(PF4::ZMetaNode*, const PF4::ZLocation&) override {}
        PF4::ZMetaNode* RemoveNode(PF4::ZMetaNode*) override { return nullptr; }
        void MoveNodeConstrained(PF4::ZMetaNode*, const ZVector3&) override {}
        bool TeleportNode(PF4::ZMetaNode*, const ZVector3&) override { return false; }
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
        float FindPathLength(PF4::ZPathRequest*) override { return 0; }
        bool PositionInside(const ZVector3&) override { return false; }
        bool MapValidLocation(const ZVector3&, PF4::ZLocation&) override { return false; }
        bool MapInside(const PF4::ZLocation&, PF4::ZLocation&, bool) override { return false; }
        float ComponentHeight(int, float, float) override { return 0; }
        bool MapOntoComponent(const PF4::ZLocation&, PF4::ZLocation&) override { return false; }
        int FindComponents(const PF4::ZLocation&, int*, int, float) override { return 0; }
        int CloseExit(float*) override { return 0; }
        int CloseLinks(const ZVector3&, const ZVector3&, uint32_t) override { return 0; }
        int OpenLinks(const ZVector3&, const ZVector3&, uint32_t) override { return 0; }
        int GraphCount() override { return 0; }
        void FindCornersInGraph(int, int&, float*) override {}
        float FindWallIntersection(const PF4::ZLocation&, const float[2], float, float[2][3], float[3], bool&,
            PF4::ZLocation*, bool, bool) override { return 0; }
        int FindWalls(const PF4::ZLocation&, float, float*) override { return 0; }
        int FindObstacles(const PF4::ZLocation&, PF4::ZDynamicObstacle**, int) override { return 0; }
        void RemapDoorRefs(ZREF*, uint32_t) override {}
        bool MapSucceeds = true;
        int Maps = 0;
        int Queries = 0;
        ZVector3 Position;
        std::vector<ZResult> Results;
    };

    class GuardInput : public IInputSerializerStream
    {
    public:
        bool Visit(ISerializerVisitor*) override { return true; }
    };

    template <bool Saving>
    class GuardStream final : public std::conditional_t<Saving, IOutputSerializerStream, GuardInput>
    {
    public:
        explicit GuardStream(ISerializerStream::EContent content = ISerializerStream::CONTENT_SavedGame)
        {
            this->m_Type = ISerializerStream::TYPE_TagsAndDictionary;
            this->m_Content = content;
        }
        ~GuardStream() override { this->End(); }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int* count) override { Number(*count); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override { EXPECT_EQ(name, nullptr); return ZToken::Void; }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, ISerializerStream::EPropertyType type) override { Types.push_back(type); }
        void ExchangeFooter(ISerializerStream::EPropertyType) override { ++Footers; }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*& value) override { value = String; ++Strings; }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float&) override { ADD_FAILURE(); }
        void ExchangeData(uint8_t& value) override { Number(value); }
        void ExchangeData(int8_t& value) override { Number(value); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t& value) override { Number(value); }
        void ExchangeData(int32_t& value) override { Number(value); }
        void ExchangeData(bool& value) override { Number(value); }
        template <typename T> void Number(T& value)
        {
            if constexpr (Saving) Values.push_back(static_cast<uint32_t>(value));
            else
            {
                ASSERT_LT(Cursor, Values.size());
                value = static_cast<T>(Values[Cursor++]);
            }
        }
        std::vector<uint32_t> Values;
        std::vector<ISerializerStream::EPropertyType> Types;
        size_t Cursor = 0;
        int Footers = 0;
        int Strings = 0;
        const char* String = nullptr;
    };

    class GuardQuarterTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousGame = g_pGameData;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 128, 131072, 8192, 32768);
            Game = ZUniMemory::New<GuardGame>();
            g_pGameData = Game;
            Root = MakeGeom<ZSTDOBJ>();
            Host = MakeGeom<ZBoxPrimitive>();
            CreateGuard();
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
            EngineData().m_pEntityTracker = nullptr;
            ZUniMemory::Delete(Tracker);
            ZUniMemory::Delete(FullGame);
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            if (Configuration)
            {
                SysInterface().m_pConfiguration = PreviousConfiguration;
                ZUniMemory::Delete(Configuration);
            }
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }
        template <typename T> T* MakeGeom()
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>("guard quarter test", base);
            if (Root) base->SetParent(Root->BaseGeom());
            Geoms.push_back(geom);
            return geom;
        }
        ZGuardQuarterController* CreateGuard(const char* name = "ZGuardQuarterController", bool init = true)
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            if (!event) return nullptr;
            Events.push_back(event);
            auto* guard = dynamic_cast<ZGuardQuarterController*>(event);
            if (guard)
            {
                guard->m_pBaseGeom = Host;
                guard->m_rWeaponStorage = 0;
                guard->m_bTaskAccepted = false;
                if (init) guard->Init();
            }
            return guard;
        }
        ZWeaponStorage* CreateStorage()
        {
            auto* event = ZBaseConRout::GetFactory().Create("ZWeaponStorage");
            if (!event) return nullptr;
            Events.push_back(event);
            auto* storage = dynamic_cast<ZWeaponStorage*>(event);
            if (storage)
            {
                storage->m_pBaseGeom = Host;
                storage->m_rStoragePosDir = 0;
                storage->Init();
            }
            return storage;
        }
        GuardActor* Actor(ZGuardQuarterController* guard)
        {
            auto* actor = MakeGeom<GuardActor>();
            actor->Controller = guard;
            guard->RegisterActor(actor->GetRef());
            return actor;
        }
        GuardWeapon* Weapon(int type = 1, int identity = 37)
        {
            auto* weapon = MakeGeom<GuardWeapon>();
            weapon->Template = MakeGeom<GuardTemplate>();
            weapon->Template->WeaponType = type;
            weapon->Template->Identity = static_cast<EHM3ItemType>(identity);
            weapon->Identity = static_cast<EHM3ItemType>(identity);
            weapon->Template->ExpectedRoot = EngineData().m_pRoot;
            return weapon;
        }
        void InstallPathfinder()
        {
            PreviousConfiguration = SysInterface().m_pConfiguration;
            const bool initConfig = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = initConfig;
            SysInterface().m_pConfiguration = Configuration;
            FullGame = ZUniMemory::New<ZHM3GameData>();
            FullGame->m_pTotalWeaponPrims = FullGame->m_pUsedWeaponPrims = FullGame->m_pBigWeaponPrims = nullptr;
            FullGame->m_iPFBodyBagBoxTypeId = 37;
            g_pGameData = FullGame;
            Tracker = ZUniMemory::New<ZEntityTracker>(&Pathfinder);
            EngineData().m_pEntityTracker = Tracker;
            EngineData().m_pPathfinder4Data = &Pathfinder;
        }
        ZBodyBagBox* Box(int capacity, int type = 37)
        {
            auto* box = MakeGeom<ZBodyBagBox>();
            box->m_iCapacity = capacity;
            box->m_MetaNode.m_Type = type;
            box->m_MetaNode.m_Data = box;
            return box;
        }
        ZGEOM* Root = nullptr;
        ZGEOM* Host = nullptr;
        std::vector<ZGEOM*> Geoms;
        std::vector<ZBaseConRout*> Events;
        GuardPathfinder Pathfinder;
        ZEntityTracker* Tracker = nullptr;
        GuardGame* Game = nullptr;
        ZHM3GameData* FullGame = nullptr;
        CConfiguration* Configuration = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        ZGameData* PreviousGame = nullptr;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };

    TEST_F(GuardQuarterTest, FactoryUsesNativeBaseSizeNamesAndMetadata)
    {
        auto* guard = CreateGuard("ZGuardQuarterController", false);
        ASSERT_NE(guard, nullptr);
        EXPECT_EQ(guard->m_pWeaponStorage, nullptr);
        EXPECT_EQ(guard->m_Actors.Count(), 0);
        EXPECT_STREQ(guard->EventName(), "ZGuardQuarterController");
        EXPECT_EQ(guard->GetEventPriority(), ZEventBase::PRIORITY_Normal);
        EXPECT_EQ(guard->GetRoutClassInfo()->RoutCases(), 0u);
        EXPECT_EQ(guard->GetRoutClassInfo()->m_lPrio, 0);
        EXPECT_STREQ(guard->GetRoutClassInfo()->m_szGeomName, "ZBoxPrimitive");
        EXPECT_EQ(&guard->GetProperties(), &ZGuardQuarterController::Info);
        EXPECT_EQ(ZEventBase::RefToPtr(guard->GetRef()), guard);
        EXPECT_NE(CreateGuard("ZBoxPrimitive_ZGuardQuarterController"), nullptr);
        EXPECT_EQ(offsetof(sGQCTask, type), 0u);
        EXPECT_EQ(offsetof(sGQCTask, rtarget), 4u);
        EXPECT_EQ(offsetof(ZGuardQuarterController, m_Actors), 0x30u);
        EXPECT_EQ(offsetof(ZGuardQuarterController, m_cAvailableActors), 0xDCu);
        EXPECT_EQ(offsetof(ZGuardQuarterController, m_cActorCount), 0xDDu);
        EXPECT_EQ(offsetof(ZGuardQuarterController, m_bTaskAccepted), 0xDEu);
        EXPECT_EQ(offsetof(ZGuardQuarterController, m_rWeaponStorage), 0xE0u);
        EXPECT_EQ(offsetof(ZGuardQuarterController, m_pWeaponStorage), 0xE4u);
    }

    TEST_F(GuardQuarterTest, DestructionReleasesEventRamAndDoesNotOwnRegisteredActors)
    {
        auto* guard = CreateGuard();
        ASSERT_NE(guard, nullptr);
        auto* actor = Actor(guard);
        const auto actorRef = actor->GetRef();
        auto& buffer = ZEventBuffer::Instance();
        const auto beforeCount = buffer.m_lNrAllocatedEvents;
        const auto beforeRam = buffer.m_lAllocatedEventsRam;
        const auto eventRef = guard->GetRef();
        ASSERT_NE(eventRef, 0u);
                auto* refSlot = buffer.m_EventRefs->REF2Ptr(eventRef - 1);
        guard->m_pBaseGeom = nullptr;
        guard->Delete();
        Events.pop_back();
        EXPECT_EQ(buffer.m_lNrAllocatedEvents, beforeCount - 1);
        EXPECT_EQ(buffer.m_lAllocatedEventsRam, beforeRam - sizeof(ZGuardQuarterController));
        EXPECT_FALSE(buffer.m_EventRefs->IsAllocated(refSlot));
        EXPECT_EQ(ZGEOM::RefToPtr(actorRef), actor);
    }

    TEST_F(GuardQuarterTest, InitOnlyClearsMaskAndCountAndRetainsStorageForUnresolvedRef)
    {
        auto* guard = CreateGuard();
        auto* storage = CreateStorage();
        ASSERT_NE(guard, nullptr);
        ASSERT_NE(storage, nullptr);
        guard->RegisterActor(123);
        guard->m_bTaskAccepted = true;
        guard->m_pWeaponStorage = storage;
        guard->m_rWeaponStorage = 0;
        ZEventBase* event = guard;
        event->Init();
        EXPECT_EQ(guard->m_cActorCount, 0);
        EXPECT_EQ(guard->m_cAvailableActors, 0);
        EXPECT_EQ(guard->m_Actors.Count(), 1);
        EXPECT_EQ(guard->m_Actors.GetRefNr(0), 123u);
        EXPECT_TRUE(guard->m_bTaskAccepted);
        EXPECT_EQ(guard->m_pWeaponStorage, storage);
        EXPECT_EQ(guard->m_rWeaponStorage, 0u);
    }

    TEST_F(GuardQuarterTest, InitLooksUpNamedStorageAndStoresNullWhenEventIsAbsent)
    {
        auto* guard = CreateGuard();
        auto* storage = CreateStorage();
        auto* geom = MakeGeom<GuardActor>();
        ASSERT_NE(guard, nullptr);
        ASSERT_NE(storage, nullptr);
        geom->Found = storage;
        guard->m_rWeaponStorage = geom->GetRef();
        guard->Init();
        EXPECT_EQ(guard->m_pWeaponStorage, storage);
        EXPECT_EQ(geom->Finds, 1);
        geom->Found = nullptr;
        guard->Init();
        EXPECT_EQ(guard->m_pWeaponStorage, nullptr);
        EXPECT_EQ(geom->Finds, 2);
    }

    TEST_F(GuardQuarterTest, InitResolvesAnActuallyAttachedNativeStorageEvent)
    {
        auto* guard = CreateGuard();
        auto* storage = CreateStorage();
        ASSERT_NE(guard, nullptr);
        ASSERT_NE(storage, nullptr);
        Host->AttachEvent(*storage);
        guard->m_rWeaponStorage = Host->GetRef();
        guard->Init();
        EXPECT_EQ(guard->m_pWeaponStorage, storage);
        Host->RemoveEventFromList(storage);
        storage->m_pBaseGeom = nullptr;
    }

    TEST_F(GuardQuarterTest, RegistrationAllowsDuplicatesStopsAt32AndTruncatesMask)
    {
        auto* guard = CreateGuard();
        ASSERT_NE(guard, nullptr);
        for (int i = 0; i < 32; ++i)
        {
            guard->RegisterActor(i < 2 ? 99 : static_cast<ZREF>(i));
            const unsigned mask = i < 7 ? (1u << (i + 1)) - 1u : 0xFFu;
            EXPECT_EQ(static_cast<unsigned char>(guard->m_cAvailableActors), mask);
        }
        guard->RegisterActor(555);
        EXPECT_EQ(guard->m_cActorCount, 32);
        EXPECT_EQ(guard->m_Actors.Count(), 32);
        EXPECT_EQ(guard->m_Actors.GetRefNr(0), 99u);
        EXPECT_EQ(guard->m_Actors.GetRefNr(1), 99u);
        EXPECT_EQ(guard->m_Actors.GetRefNr(31), 31u);
    }

    TEST_F(GuardQuarterTest, DoneAndUnavailableAffectOnlyFirstMatchingRegisteredBit)
    {
        auto* guard = CreateGuard();
        ASSERT_NE(guard, nullptr);
        guard->RegisterActor(91);
        guard->RegisterActor(91);
        guard->RegisterActor(92);
        guard->ActorNotAvailable(91);
        EXPECT_EQ(guard->m_cAvailableActors, 6);
        guard->ActorNotAvailable(92);
        EXPECT_EQ(guard->m_cAvailableActors, 2);
        guard->TaskDone(91);
        EXPECT_EQ(guard->m_cAvailableActors, 3);
        EXPECT_EQ(guard->m_cActorCount, 3);
        EXPECT_EQ(guard->m_Actors.Count(), 3);
    }

    TEST_F(GuardQuarterTest, DelegateStopsAtFirstSynchronousAcceptanceAndClearsOnlyItsBit)
    {
        auto* guard = CreateGuard();
        ASSERT_NE(guard, nullptr);
        auto* first = Actor(guard);
        auto* second = Actor(guard);
        auto* third = Actor(guard);
        second->Accept = third->Accept = true;
        guard->DelegateTask(Task);
        EXPECT_EQ(first->Calls, 1);
        EXPECT_EQ(second->Calls, 1);
        EXPECT_EQ(third->Calls, 0);
        EXPECT_EQ(second->Received.type, Task.type);
        EXPECT_EQ(second->Received.rtarget, Task.rtarget);
        EXPECT_EQ(guard->m_cAvailableActors, 5);
        EXPECT_TRUE(guard->m_bTaskAccepted);
    }

    TEST_F(GuardQuarterTest, DelegateResetsAcceptanceSkipsUnavailableAndRefreshesEachPayload)
    {
        auto* guard = CreateGuard();
        ASSERT_NE(guard, nullptr);
        auto* first = Actor(guard);
        auto* unavailable = Actor(guard);
        auto* last = Actor(guard);
        first->MutatePayload = true;
        guard->ActorNotAvailable(unavailable->GetRef());
        guard->AcceptTask(Task);
        guard->DelegateTask(Task);
        EXPECT_EQ(first->Calls, 1);
        EXPECT_EQ(unavailable->Calls, 0);
        EXPECT_EQ(last->Calls, 1);
        EXPECT_EQ(last->Received.type, Task.type);
        EXPECT_EQ(last->Received.rtarget, Task.rtarget);
        EXPECT_FALSE(guard->m_bTaskAccepted);
        EXPECT_EQ(guard->m_cAvailableActors, 5);
        guard->DelegateTask(Task);
        EXPECT_EQ(first->Calls, 2);
        EXPECT_EQ(last->Calls, 2);
    }

    TEST_F(GuardQuarterTest, DelegateRereadsLiveCountAfterCallback)
    {
        auto* guard = CreateGuard();
        ASSERT_NE(guard, nullptr);
        auto* first = Actor(guard);
        auto* last = Actor(guard);
        first->StopRegistration = true;
        guard->DelegateTask(Task);
        EXPECT_EQ(first->Calls, 1);
        EXPECT_EQ(last->Calls, 0);
        EXPECT_EQ(guard->m_cActorCount, 0);
        EXPECT_FALSE(guard->m_bTaskAccepted);
    }

    TEST_F(GuardQuarterTest, DelegatePreservesSignedByteEligibilityForHighActorIndices)
    {
        auto* guard = CreateGuard();
        ASSERT_NE(guard, nullptr);
        GuardActor* actors[9];
        for (auto& actor : actors) actor = Actor(guard);
        guard->m_cAvailableActors = static_cast<char>(0x80);
        actors[8]->Accept = true;
        guard->DelegateTask(Task);
        for (int i = 0; i < 7; ++i) EXPECT_EQ(actors[i]->Calls, 0);
        EXPECT_EQ(actors[7]->Calls, 1);
        EXPECT_EQ(actors[8]->Calls, 1);
        EXPECT_EQ(static_cast<unsigned char>(guard->m_cAvailableActors), 0x80u);
        guard->ActorNotAvailable(actors[7]->GetRef());
        guard->DelegateTask(Task);
        EXPECT_FALSE(guard->m_bTaskAccepted);
        EXPECT_EQ(actors[8]->Calls, 1);
    }

    TEST_F(GuardQuarterTest, SignedMaskReachesActor31AndCannotClearItsHighBit)
    {
        auto* guard = CreateGuard();
        ASSERT_NE(guard, nullptr);
        GuardActor* last = nullptr;
        for (int i = 0; i < 32; ++i) last = Actor(guard);
        guard->m_cAvailableActors = static_cast<char>(0x80);
        last->Accept = true;
        guard->DelegateTask(Task);
        EXPECT_EQ(last->Calls, 1);
        EXPECT_TRUE(guard->m_bTaskAccepted);
        EXPECT_EQ(static_cast<unsigned char>(guard->m_cAvailableActors), 0x80u);
        guard->ActorNotAvailable(last->GetRef());
        EXPECT_EQ(static_cast<unsigned char>(guard->m_cAvailableActors), 0x80u);
        guard->TaskDone(last->GetRef());
        EXPECT_EQ(static_cast<unsigned char>(guard->m_cAvailableActors), 0x80u);
    }

    TEST_F(GuardQuarterTest, EmptyOrNegativeCountStillResetsAcceptance)
    {
        auto* guard = CreateGuard();
        ASSERT_NE(guard, nullptr);
        guard->AcceptTask(Task);
        guard->DelegateTask(Task);
        EXPECT_FALSE(guard->m_bTaskAccepted);
        guard->m_cActorCount = -1;
        guard->AcceptTask(Task);
        guard->DelegateTask(Task);
        EXPECT_FALSE(guard->m_bTaskAccepted);
    }

    TEST_F(GuardQuarterTest, AdmissionChecksTemplatePredicateAndExactCounterBoundaries)
    {
        auto* guard = CreateGuard();
        auto* storage = CreateStorage();
        ASSERT_NE(guard, nullptr);
        ASSERT_NE(storage, nullptr);
        auto* weapon = Weapon();
        EXPECT_FALSE(guard->CanAddWeaponToStorage(weapon->GetRef()));
        EXPECT_EQ(weapon->TemplateCalls, 0);
        guard->m_pWeaponStorage = storage;
        EXPECT_FALSE(guard->CanAddWeaponToStorage(0));
        weapon->Template->Projectile = false;
        EXPECT_FALSE(guard->CanAddWeaponToStorage(weapon->GetRef()));
        EXPECT_EQ(weapon->TemplateCalls, 1);
        EXPECT_EQ(weapon->Template->TypeCalls, 0);
        weapon->Template->Projectile = true;
        weapon->TemplateCalls = 0;
        EXPECT_TRUE(guard->CanAddWeaponToStorage(weapon->GetRef()));
        EXPECT_EQ(weapon->TemplateCalls, 2);
        EXPECT_EQ(weapon->Template->TypeCalls, 1);
        storage->m_iNrOfRiflesInBox = 14;
        storage->m_iNrOfPistolsInBox = 13;
        for (int type : {1, 2, 6, 7})
        {
            weapon->Template->WeaponType = type;
            EXPECT_EQ(guard->CanAddWeaponToStorage(weapon->GetRef()), type == 1 || type == 7);
        }
        storage->m_iNrOfRiflesInBox = 13;
        weapon->Template->WeaponType = 2;
        EXPECT_TRUE(guard->CanAddWeaponToStorage(weapon->GetRef()));
        storage->m_iNrOfPistolsInBox = 14;
        EXPECT_FALSE(guard->CanAddWeaponToStorage(weapon->GetRef()));
        weapon->Template->WeaponType = 1;
        EXPECT_FALSE(guard->CanAddWeaponToStorage(weapon->GetRef()));
        storage->m_iNrOfRiflesInBox = 15;
        storage->m_iNrOfPistolsInBox = 13;
        const int typeCalls = weapon->Template->TypeCalls;
        EXPECT_FALSE(guard->CanAddWeaponToStorage(weapon->GetRef()));
        EXPECT_EQ(weapon->Template->TypeCalls, typeCalls);
        storage->m_iNrOfRiflesInBox = storage->m_iNrOfPistolsInBox = 0;
    }

    TEST_F(GuardQuarterTest, IdentityQueriesUseTemplateRefAndCallItsVirtualEvenWithoutStorage)
    {
        auto* guard = CreateGuard();
        ASSERT_NE(guard, nullptr);
        auto* type = MakeGeom<GuardTemplate>();
        EXPECT_FALSE(guard->IsWeaponInStorage(0));
        EXPECT_EQ(guard->GetWeaponRefFromStorage(0), 0u);
        EXPECT_FALSE(guard->IsWeaponInStorage(type->GetRef()));
        EXPECT_EQ(guard->GetWeaponRefFromStorage(type->GetRef()), 0u);
        EXPECT_EQ(type->IdentityCalls, 2);
        auto* storage = CreateStorage();
        ASSERT_NE(storage, nullptr);
        guard->m_pWeaponStorage = storage;
        auto* first = Weapon(1, 37);
        auto* duplicate = Weapon(1, 37);
        storage->m_iNrOfPistolsInBox = 2;
        storage->m_aWeapons[0] = first;
        storage->m_aWeapons[1] = duplicate;
        EXPECT_TRUE(guard->IsWeaponInStorage(type->GetRef()));
        EXPECT_EQ(guard->GetWeaponRefFromStorage(type->GetRef()), first->GetRef());
        type->Identity = static_cast<EHM3ItemType>(38);
        EXPECT_FALSE(guard->IsWeaponInStorage(type->GetRef()));
        EXPECT_EQ(guard->GetWeaponRefFromStorage(type->GetRef()), 0u);
    }

    TEST_F(GuardQuarterTest, TransformUsesAttachedGeomBasisThenOptionalStorageOverride)
    {
        auto* guard = CreateGuard();
        auto* storage = CreateStorage();
        ASSERT_NE(guard, nullptr);
        ASSERT_NE(storage, nullptr);
        Host->BaseGeom()->m_vPos = ZVector3(7, 8, 9);
        Host->BaseGeom()->m_mMat = ZMat3x3(0, 0, 1, 0, 1, 0, -1, 0, 0);
        guard->m_rWeaponStorage = 123;
        ZVector3 position, direction;
        ZREF ref = 0;
        guard->GetStoragePosDirRef(position, direction, ref);
        EXPECT_EQ(ref, 123u);
        EXPECT_EQ(position, ZVector3(7, 8, 9));
        EXPECT_EQ(direction, ZVector3(0, 0, 1));
        guard->m_pWeaponStorage = storage;
        guard->GetStoragePosDirRef(position, direction, ref);
        EXPECT_EQ(position, ZVector3(7, 8, 9));
        EXPECT_EQ(direction, ZVector3(0, 0, 1));
        auto* overrideGeom = MakeGeom<ZSTDOBJ>();
        overrideGeom->BaseGeom()->m_vPos = ZVector3(21, 22, 23);
        overrideGeom->BaseGeom()->m_mMat = ZMat3x3(1, 0, 0, 0, 0, 1, 0, -1, 0);
        storage->m_rStoragePosDir = overrideGeom->GetRef();
        guard->GetStoragePosDirRef(position, direction, ref);
        EXPECT_EQ(ref, 123u);
        EXPECT_EQ(position, ZVector3(21, 22, 23));
        EXPECT_EQ(direction, ZVector3(-1, 0, 0));
    }

    TEST_F(GuardQuarterTest, PlacementDoesNotAddControllerAdmissionChecksAndRemovalRepositionsOnSuccess)
    {
        auto* guard = CreateGuard();
        auto* storage = CreateStorage();
        ASSERT_NE(guard, nullptr);
        ASSERT_NE(storage, nullptr);
        guard->m_pWeaponStorage = storage;
        auto* first = Weapon();
        auto* second = Weapon();
        first->Template->Projectile = false;
        EXPECT_FALSE(guard->CanAddWeaponToStorage(first->GetRef()));
        guard->PlaceWeaponInStorage(first->GetRef());
        guard->PlaceWeaponInStorage(second->GetRef());
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 2);
        EXPECT_EQ(first->Placements, 2);
        EXPECT_EQ(second->Placements, 1);
        auto* absent = Weapon();
        guard->RemoveWeaponFromStorage(absent->GetRef());
        EXPECT_EQ(first->Placements, 2);
        EXPECT_EQ(second->Placements, 1);
        guard->RemoveWeaponFromStorage(first->GetRef());
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 1);
        EXPECT_EQ(storage->m_aWeapons[0], second);
        EXPECT_EQ(second->Placements, 2);
    }

    TEST_F(GuardQuarterTest, RemovalUpdatesOwnedWeaponsBeforeAttemptingRequestedRemoval)
    {
        auto* guard = CreateGuard();
        auto* storage = CreateStorage();
        ASSERT_NE(guard, nullptr);
        ASSERT_NE(storage, nullptr);
        guard->m_pWeaponStorage = storage;
        auto* first = Weapon();
        auto* second = Weapon();
        guard->PlaceWeaponInStorage(first->GetRef());
        guard->PlaceWeaponInStorage(second->GetRef());
        first->Owner = Host;
        guard->RemoveWeaponFromStorage(first->GetRef());
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 1);
        EXPECT_EQ(storage->m_aWeapons[0], second);
        EXPECT_EQ(second->Placements, 2);
    }

    TEST_F(GuardQuarterTest, InitializePassesTemplateAndTargetTwoButAttemptsOneCreationPerCall)
    {
        auto* guard = CreateGuard();
        auto* storage = CreateStorage();
        ASSERT_NE(guard, nullptr);
        ASSERT_NE(storage, nullptr);
        guard->m_pWeaponStorage = storage;
        auto* first = Weapon();
        auto* second = Weapon();
        auto* type = first->Template;
        type->Result = first;
        guard->InitializeWeaponStorage(type->GetRef());
        EXPECT_EQ(type->Creates, 1);
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 1);
        type->Result = second;
        guard->InitializeWeaponStorage(type->GetRef());
        EXPECT_EQ(type->Creates, 2);
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 2);
        guard->InitializeWeaponStorage(type->GetRef());
        EXPECT_EQ(type->Creates, 2);
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 2);
    }

    TEST_F(GuardQuarterTest, StorageMutatorsIgnoreUnresolvedRefsAndAbsentStorage)
    {
        auto* guard = CreateGuard();
        ASSERT_NE(guard, nullptr);
        auto* weapon = Weapon();
        guard->PlaceWeaponInStorage(weapon->GetRef());
        guard->RemoveWeaponFromStorage(weapon->GetRef());
        guard->InitializeWeaponStorage(weapon->Template->GetRef());
        EXPECT_EQ(weapon->Placements, 0);
        EXPECT_EQ(weapon->Template->Creates, 0);
        auto* storage = CreateStorage();
        ASSERT_NE(storage, nullptr);
        guard->m_pWeaponStorage = storage;
        guard->PlaceWeaponInStorage(0);
        guard->RemoveWeaponFromStorage(0);
        guard->InitializeWeaponStorage(0);
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 0);
        EXPECT_EQ(storage->m_iNrOfRiflesInBox, 0);
    }

    TEST_F(GuardQuarterTest, BodyBagSelectionFiltersTypeCapacityDistanceAndKeepsFirstTie)
    {
        InstallPathfinder();
        auto* guard = CreateGuard();
        ASSERT_NE(guard, nullptr);
        auto* query = MakeGeom<ZSTDOBJ>();
        query->BaseGeom()->m_vPos = ZVector3(4, 5, 6);
        auto* wrongType = Box(9, 38);
        auto* empty = Box(0);
        auto* negative = Box(-1);
        auto* boundary = Box(1);
        auto* fartherBox = Box(1);
        auto* closest = Box(1);
        auto* tie = Box(1);
        Pathfinder.Results = {{1, &wrongType->m_MetaNode}, {2, &empty->m_MetaNode},
            {3, &negative->m_MetaNode}, {7000, &boundary->m_MetaNode},
            {90, &fartherBox->m_MetaNode}, {40, &closest->m_MetaNode}, {40, &tie->m_MetaNode}};
        EXPECT_EQ(guard->GetClosestBodyBagBox(query), closest->GetRef());
        EXPECT_EQ(Pathfinder.Maps, 1);
        EXPECT_EQ(Pathfinder.Queries, 1);
        EXPECT_EQ(Pathfinder.Position, ZVector3(4, 5, 6));
        EXPECT_EQ(closest->m_iCapacity, 1);
    }

    TEST_F(GuardQuarterTest, BodyBagSelectionUsesAll20ResultsAndIgnoresNanDistance)
    {
        InstallPathfinder();
        auto* guard = CreateGuard();
        ASSERT_NE(guard, nullptr);
        auto* empty = Box(0);
        auto* candidate = Box(1);
        auto* nan = Box(1);
        Pathfinder.Results.assign(18, {1, &empty->m_MetaNode});
        Pathfinder.Results.push_back({std::numeric_limits<float>::quiet_NaN(), &nan->m_MetaNode});
        Pathfinder.Results.push_back({12, &candidate->m_MetaNode});
        EXPECT_EQ(guard->GetClosestBodyBagBox(Root), candidate->GetRef());
    }

    TEST_F(GuardQuarterTest, BodyBagSelectionFallsBackToAttachedGeomEvenIfMappingFails)
    {
        InstallPathfinder();
        auto* guard = CreateGuard();
        ASSERT_NE(guard, nullptr);
        EXPECT_EQ(guard->GetClosestBodyBagBox(Root), Host->GetRef());
        auto* boundary = Box(1);
        auto* beyond = Box(1);
        Pathfinder.MapSucceeds = false;
        Pathfinder.Results = {{7000, &boundary->m_MetaNode}, {8000, &beyond->m_MetaNode}};
        EXPECT_EQ(guard->GetClosestBodyBagBox(Root), Host->GetRef());
        EXPECT_EQ(Pathfinder.Queries, 2);
    }

    TEST_F(GuardQuarterTest, DecreaseCapacityUsesBodyBagTypeCheckAndDoesNotUnregisterNode)
    {
        auto* guard = CreateGuard();
        ASSERT_NE(guard, nullptr);
        auto* box = Box(2);
        ASSERT_TRUE(box->IsDerivedFrom<ZBodyBagBox>());
        guard->DecreaseBodyBagBoxCapacity(box->GetRef());
        guard->DecreaseBodyBagBoxCapacity(box->GetRef());
        EXPECT_EQ(box->m_iCapacity, 0);
        EXPECT_EQ(box->m_MetaNode.m_Data, box);
        EXPECT_EQ(box->m_MetaNode.m_Type, 37);
        guard->DecreaseBodyBagBoxCapacity(0);
        guard->DecreaseBodyBagBoxCapacity(Host->GetRef());
        EXPECT_EQ(box->m_iCapacity, 0);
    }

    TEST_F(GuardQuarterTest, AnonymousRtpChainUsesCompiledSerializableSubobjectOffsets)
    {
        auto* guard = CreateGuard();
        ASSERT_NE(guard, nullptr);
        const auto& info = guard->GetProperties();
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        const uintptr_t physical[] = {0x30, 0xDC, 0xDD, 0xDE, 0xE0, 0xE4};
        const void* tables[] = {&RTP::VirtualTables::Data_REFTAB32, &RTP::VirtualTables::Data_char,
            &RTP::VirtualTables::Data_char, &RTP::VirtualTables::Data_bool, &RTP::VirtualTables::Data_ZGEOMREF};
        int i = 0;
        for (auto* node = info.First; node; node = node->m_Next, ++i)
        {
            ASSERT_LT(i, 6);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, i == 4 ? 1u : 2u);
            auto* property = reinterpret_cast<RTP::ZDataProperty<int>*>(node);
            EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset) +
                RTP::SerializableSubobjectDelta<ZGuardQuarterController>(), physical[i]);
            if (i < 5) EXPECT_EQ(static_cast<const void*>(property->m_VirtualTable), tables[i]);
            else ASSERT_NE(property->m_VirtualTable, nullptr);
        }
        EXPECT_EQ(i, 6);
    }

    TEST_F(GuardQuarterTest, SavedGameRtpRoundTripPreservesActorsSignedMaskAcceptanceAndEventRef)
    {
        auto* source = CreateGuard();
        auto* target = CreateGuard();
        auto* storage = CreateStorage();
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        ASSERT_NE(storage, nullptr);
        auto* actor = Actor(source);
        source->RegisterActor(actor->GetRef());
        source->m_cAvailableActors = static_cast<char>(0x80);
        source->m_bTaskAccepted = true;
        source->m_rWeaponStorage = Host->GetRef();
        source->m_pWeaponStorage = storage;
        target->m_rWeaponStorage = 999;
        target->RegisterActor(123);
        auto info = source->GetProperties();
        info.Super = nullptr;
        GuardStream<true> output;
        RTP::SaveSerializable(source, &info, output);
        const std::vector<uint32_t> expected = {2, actor->GetRef(), actor->GetRef(),
            static_cast<uint32_t>(static_cast<int32_t>(static_cast<char>(0x80))), 2, 1, storage->GetRef()};
        EXPECT_EQ(output.Values, expected);
        const std::vector<ISerializerStream::EPropertyType> expectedTypes = {
            ISerializerStream::PT_UInt32, ISerializerStream::PT_UInt32,
            ISerializerStream::PT_Char, ISerializerStream::PT_Char,
            ISerializerStream::PT_Bool, ISerializerStream::PT_UInt32};
        EXPECT_EQ(output.Types, expectedTypes);
        EXPECT_EQ(output.Footers, 6);
        GuardStream<false> input;
        input.Values = output.Values;
        RTP::LoadSerializable(target, &info, input);
        EXPECT_EQ(input.Cursor, expected.size());
        EXPECT_EQ(target->m_Actors.Count(), 2);
        EXPECT_EQ(target->m_Actors.GetRefNr(0), actor->GetRef());
        EXPECT_EQ(target->m_Actors.GetRefNr(1), actor->GetRef());
        EXPECT_EQ(static_cast<unsigned char>(target->m_cAvailableActors), 0x80u);
        EXPECT_EQ(target->m_cActorCount, 2);
        EXPECT_TRUE(target->m_bTaskAccepted);
        EXPECT_EQ(target->m_pWeaponStorage, storage);
        EXPECT_EQ(target->m_rWeaponStorage, 999u);
    }

    TEST_F(GuardQuarterTest, PointerRtpCallbackUsesEventRefAndRoundTripsNull)
    {
        auto* guard = CreateGuard();
        auto* storage = CreateStorage();
        ASSERT_NE(guard, nullptr);
        ASSERT_NE(storage, nullptr);
        auto* node = guard->GetProperties().First;
        for (int i = 0; i < 5; ++i) node = node->m_Next;
        auto* property = reinterpret_cast<RTP::ZDataProperty<ZWeaponStorage*>*>(node);
        guard->m_pWeaponStorage = storage;
        GuardStream<true> output;
        ZSerializableBase& serializable = *guard;
        property->m_VirtualTable->Save(property, output, serializable);
        ASSERT_EQ(output.Values.size(), 1u);
        EXPECT_EQ(output.Values[0], storage->GetRef());
        ASSERT_EQ(output.Types.size(), 1u);
        EXPECT_EQ(output.Types[0], ISerializerStream::PT_UInt32);
        GuardStream<false> input;
        input.Values = {0};
        property->m_VirtualTable->Load(property, input, serializable);
        EXPECT_EQ(guard->m_pWeaponStorage, nullptr);
        GuardStream<true> nullOutput;
        property->m_VirtualTable->Save(property, nullOutput, serializable);
        ASSERT_EQ(nullOutput.Values.size(), 1u);
        EXPECT_EQ(nullOutput.Values[0], 0u);
    }

    TEST_F(GuardQuarterTest, LevelRtpLoadsOnlyAuthoredStorageGeomRefAndSimpleRepackSkipsAll)
    {
        auto* guard = CreateGuard();
        ASSERT_NE(guard, nullptr);
        guard->m_Actors.Add(77);
        guard->m_cActorCount = 9;
        guard->m_cAvailableActors = 5;
        guard->m_bTaskAccepted = true;
        auto info = guard->GetProperties();
        info.Super = nullptr;
        GuardStream<false> input(ISerializerStream::CONTENT_LevelFile);
        input.String = "";
        RTP::LoadSerializable(guard, &info, input);
        EXPECT_EQ(input.Strings, 1);
        EXPECT_TRUE(input.Values.empty());
        EXPECT_EQ(guard->m_rWeaponStorage, 0u);
        EXPECT_EQ(guard->m_Actors.Count(), 1);
        EXPECT_EQ(guard->m_cActorCount, 9);
        EXPECT_EQ(guard->m_cAvailableActors, 5);
        EXPECT_TRUE(guard->m_bTaskAccepted);
        GuardStream<true> repack(ISerializerStream::CONTENT_SimpleRepack);
        RTP::SaveSerializable(guard, &info, repack);
        EXPECT_TRUE(repack.Values.empty());
        EXPECT_TRUE(repack.Types.empty());
    }
}
