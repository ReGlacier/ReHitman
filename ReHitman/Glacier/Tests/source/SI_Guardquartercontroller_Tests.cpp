#include <SI/SI_Guardquartercontroller.h>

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
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZEntityTracker.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(std::is_same_v<v3, ZVector3>);
    static_assert(std::is_same_v<decltype(&Guardquartercontroller__Getstorageposdirref),
        void (*)(ZREF, ZVector3&, ZVector3&, ZREF&)>);
    static_assert(std::is_same_v<decltype(&Guardquartercontroller__Delegatetask), void (*)(ZREF, sGQCTask)>);
    static_assert(std::is_same_v<decltype(&Guardquartercontroller__Accepttask), void (*)(ZREF, sGQCTask)>);
    static_assert(std::is_same_v<decltype(&Guardquartercontroller__Getclosestbodybagbox), ZREF (*)(ZREF, ZREF)>);

    constexpr sGQCTask ScriptTask{eGQCTaskType_PickUpSuitcase, 0x12345678u};

    class ScriptGuardGame final : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return TEnumID{}; }
        void AddItemOnGround(ZItem*) override {}
        void RemoveItemOnGround(ZItem*) override {}
    };

    class ScriptGuardActor final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;
        void SendCommand(ZMSGID message, void* data, ZGEOM* target) override
        {
            EXPECT_EQ(message, 0x801);
            EXPECT_EQ(target, nullptr);
            ++Calls;
            Received = *static_cast<sGQCTask*>(data);
            if (Accept)
                Guardquartercontroller__Accepttask(ControllerRef, Received);
        }
        ZREF ControllerRef = 0;
        int Calls = 0;
        bool Accept = false;
        sGQCTask Received{};
    };

    class ScriptGuardTemplate final : public ZHM3ItemTemplateWeapon
    {
    public:
        using ZHM3ItemTemplateWeapon::ZHM3ItemTemplateWeapon;
        bool CanFireProjectiles() override { return Projectile; }
        int GetWeaponType() override { return WeaponType; }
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
        int IdentityCalls = 0;
        int Creates = 0;
        ZGROUP* ExpectedRoot = nullptr;
        ZItem* Result = nullptr;
    };

    class ScriptGuardWeapon final : public ZHM3ItemWeapon
    {
    public:
        ScriptGuardWeapon(const char* name, ZBaseGeom* base) : ZHM3ItemWeapon(name, base) { m_rMuzzleLight = 0; }
        ZItemTemplateWeapon* GetWeaponTemplate() override { return Template; }
        EHM3ItemType GetHM3ItemType() override { return Identity; }
        ZGEOM* GetItemOwner() const override { return nullptr; }
        void Place(const ZMat3x3&, const ZVector3&) override { ++Placements; }
        ScriptGuardTemplate* Template = nullptr;
        EHM3ItemType Identity = static_cast<EHM3ItemType>(37);
        int Placements = 0;
    };

    class ScriptGuardPathfinder final : public PF4::ZInterface
    {
    public:
        bool MapLocation(const ZVector3& position, PF4::ZLocation& location) override
        {
            Position = position;
            ++Maps;
            location.Set(position, 7, 11, true);
            return true;
        }
        int FindNodes(const PF4::ZLocation& location, ZResult* list, int maximum, float distance, int type) override
        {
            EXPECT_EQ(location.Component(), 11);
            EXPECT_EQ(maximum, 20);
            EXPECT_FLOAT_EQ(distance, 7000.0f);
            EXPECT_EQ(type, 37);
            ++Queries;
            if (!Node) return 0;
            list[0] = {10.0f, Node};
            return 1;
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
        PF4::ZMetaNode* Node = nullptr;
        ZVector3 Position;
        int Maps = 0;
        int Queries = 0;
    };

    class GuardQuarterScriptTest : public Tests::EngineFixture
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
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 32, 32768, 4096, 16384);
            Game = ZUniMemory::New<ScriptGuardGame>();
            g_pGameData = Game;
            Root = MakeGeom<ZSTDOBJ>();
            Host = MakeGeom<ZBoxPrimitive>();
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
            auto* geom = ZUniMemory::New<T>("guard script test", base);
            if (Root) base->SetParent(Root->BaseGeom());
            Geoms.push_back(geom);
            return geom;
        }
        ZGuardQuarterController* Controller()
        {
            auto* event = ZBaseConRout::GetFactory().Create("ZGuardQuarterController");
            if (!event) return nullptr;
            Events.push_back(event);
            auto* controller = dynamic_cast<ZGuardQuarterController*>(event);
            if (controller)
            {
                controller->m_pBaseGeom = Host;
                controller->m_rWeaponStorage = 0;
                controller->m_bTaskAccepted = false;
                controller->Init();
            }
            return controller;
        }
        ZWeaponStorage* Storage(ZGuardQuarterController* controller)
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
                controller->m_pWeaponStorage = storage;
            }
            return storage;
        }
        ScriptGuardWeapon* Weapon()
        {
            auto* weapon = MakeGeom<ScriptGuardWeapon>();
            weapon->Template = MakeGeom<ScriptGuardTemplate>();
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
        void ExpectAllNullControllerGuards(ZREF controllerRef)
        {
            auto* weapon = Weapon();
            auto* box = MakeGeom<ZBodyBagBox>();
            box->m_iCapacity = 3;
            Guardquartercontroller__Initializeweaponstorage(controllerRef, weapon->Template->GetRef());
            Guardquartercontroller__Registeractor(controllerRef, 123);
            Guardquartercontroller__Delegatetask(controllerRef, ScriptTask);
            Guardquartercontroller__Taskdone(controllerRef, 123);
            Guardquartercontroller__Accepttask(controllerRef, ScriptTask);
            Guardquartercontroller__Actornotavailable(controllerRef, 123);
            // An unresolvable controller must short-circuit before even interpreting rGeom.
            EXPECT_EQ(Guardquartercontroller__Getclosestbodybagbox(controllerRef, 0xFFFFFFFFu), 0u);
            Guardquartercontroller__Decreasebodybagboxcapacity(controllerRef, box->GetRef());
            EXPECT_FALSE(Guardquartercontroller__Canaddweapontostorage(controllerRef, weapon->GetRef()));
            Guardquartercontroller__Placeweaponinstorage(controllerRef, weapon->GetRef());
            Guardquartercontroller__Removeweaponfromstorage(controllerRef, weapon->GetRef());
            v3 position(1, 2, 3), direction(4, 5, 6);
            ZREF storageRef = 123;
            Guardquartercontroller__Getstorageposdirref(controllerRef, position, direction, storageRef);
            EXPECT_EQ(position, ZVector3(1, 2, 3));
            EXPECT_EQ(direction, ZVector3(4, 5, 6));
            EXPECT_EQ(storageRef, 123u);
            EXPECT_FALSE(Guardquartercontroller__Isweaponinstorage(controllerRef, weapon->Template->GetRef()));
            EXPECT_EQ(Guardquartercontroller__Getweaponreffromstorage(controllerRef, weapon->Template->GetRef()), 0u);
            EXPECT_EQ(weapon->Template->Creates, 0);
            EXPECT_EQ(weapon->Template->IdentityCalls, 0);
            EXPECT_EQ(weapon->Placements, 0);
            EXPECT_EQ(box->m_iCapacity, 3);
        }
        ZGEOM* Root = nullptr;
        ZGEOM* Host = nullptr;
        std::vector<ZGEOM*> Geoms;
        std::vector<ZBaseConRout*> Events;
        ScriptGuardPathfinder Pathfinder;
        ZEntityTracker* Tracker = nullptr;
        ScriptGuardGame* Game = nullptr;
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

    TEST_F(GuardQuarterScriptTest, All14WrappersIgnoreNullEventRefAndPreserveOutputs)
    {
        auto* controller = Controller();
        ASSERT_NE(controller, nullptr);
        EXPECT_NE(controller->GetRef(), 0u);
        ExpectAllNullControllerGuards(0);
        EXPECT_EQ(controller->m_cActorCount, 0);
        EXPECT_FALSE(controller->m_bTaskAccepted);
    }

    TEST_F(GuardQuarterScriptTest, All14WrappersIgnoreStaleEventRefAndPreserveOutputs)
    {
        auto* controller = Controller();
        ASSERT_NE(controller, nullptr);
        const ZREF stale = controller->GetRef();
        controller->m_pBaseGeom = nullptr;
        controller->Delete();
        Events.pop_back();
        EXPECT_EQ(ZEventBuffer::Instance().ConvEventRefToPtr(stale), nullptr);
        ExpectAllNullControllerGuards(stale);
    }

    TEST_F(GuardQuarterScriptTest, RegistrationResolvesEventNotOverlappingGeomRefAndSelectsRequestedController)
    {
        auto* first = Controller();
        auto* second = Controller();
        ASSERT_NE(first, nullptr);
        ASSERT_NE(second, nullptr);
        ASSERT_EQ(first->GetRef(), Root->GetRef());
        EXPECT_EQ(ZGEOM::RefToPtr(first->GetRef()), Root);
        EXPECT_EQ(ZEventBuffer::Instance().ConvEventRefToPtr(first->GetRef()), first);
        Guardquartercontroller__Registeractor(second->GetRef(), 0x123456u);
        EXPECT_EQ(first->m_Actors.Count(), 0);
        EXPECT_EQ(second->m_Actors.Count(), 1);
        EXPECT_EQ(second->m_Actors.GetRefNr(0), 0x123456u);
        EXPECT_EQ(second->m_cAvailableActors, 1);
        // Registration forwards the raw actor REF, without trying to resolve it in the wrapper.
        Guardquartercontroller__Registeractor(first->GetRef(), 0);
        EXPECT_EQ(first->m_Actors.GetRefNr(0), 0u);
    }

    TEST_F(GuardQuarterScriptTest, TaskWrappersForwardByValueAndAcceptSynchronouslyThroughScript)
    {
        auto* controller = Controller();
        ASSERT_NE(controller, nullptr);
        auto* actor = MakeGeom<ScriptGuardActor>();
        actor->ControllerRef = controller->GetRef();
        actor->Accept = true;
        Guardquartercontroller__Registeractor(controller->GetRef(), actor->GetRef());
        Guardquartercontroller__Delegatetask(controller->GetRef(), ScriptTask);
        EXPECT_EQ(actor->Calls, 1);
        EXPECT_EQ(actor->Received.type, ScriptTask.type);
        EXPECT_EQ(actor->Received.rtarget, ScriptTask.rtarget);
        EXPECT_TRUE(controller->m_bTaskAccepted);
        EXPECT_EQ(controller->m_cAvailableActors, 0);
        Guardquartercontroller__Taskdone(controller->GetRef(), actor->GetRef());
        EXPECT_EQ(controller->m_cAvailableActors, 1);
        Guardquartercontroller__Actornotavailable(controller->GetRef(), actor->GetRef());
        EXPECT_EQ(controller->m_cAvailableActors, 0);
        Guardquartercontroller__Delegatetask(controller->GetRef(), ScriptTask);
        EXPECT_EQ(actor->Calls, 1);
        EXPECT_FALSE(controller->m_bTaskAccepted);
        Guardquartercontroller__Accepttask(controller->GetRef(), {eGQCTaskType_None, 0});
        EXPECT_TRUE(controller->m_bTaskAccepted);
    }

    TEST_F(GuardQuarterScriptTest, StorageAdmissionAndPlacementRemovalUseExistingControllerMethods)
    {
        auto* controller = Controller();
        ASSERT_NE(controller, nullptr);
        auto* storage = Storage(controller);
        ASSERT_NE(storage, nullptr);
        auto* weapon = Weapon();
        const ZREF control = controller->GetRef();
        EXPECT_TRUE(Guardquartercontroller__Canaddweapontostorage(control, weapon->GetRef()));
        weapon->Template->Projectile = false;
        EXPECT_FALSE(Guardquartercontroller__Canaddweapontostorage(control, weapon->GetRef()));
        // PC placement does not gate on the separate CanAdd result.
        Guardquartercontroller__Placeweaponinstorage(control, weapon->GetRef());
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 1);
        EXPECT_EQ(storage->m_aWeapons[0], weapon);
        EXPECT_EQ(weapon->Placements, 1);
        Guardquartercontroller__Removeweaponfromstorage(control, weapon->GetRef());
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 0);
        EXPECT_EQ(storage->m_aWeapons[0], nullptr);
    }

    TEST_F(GuardQuarterScriptTest, StorageIdentityQueriesForwardTemplateRefNotLiveWeaponRef)
    {
        auto* controller = Controller();
        ASSERT_NE(controller, nullptr);
        auto* storage = Storage(controller);
        ASSERT_NE(storage, nullptr);
        auto* weapon = Weapon();
        const ZREF control = controller->GetRef();
        const ZREF typeRef = weapon->Template->GetRef();
        EXPECT_FALSE(Guardquartercontroller__Isweaponinstorage(control, typeRef));
        EXPECT_EQ(Guardquartercontroller__Getweaponreffromstorage(control, typeRef), 0u);
        Guardquartercontroller__Placeweaponinstorage(control, weapon->GetRef());
        EXPECT_TRUE(Guardquartercontroller__Isweaponinstorage(control, typeRef));
        EXPECT_EQ(Guardquartercontroller__Getweaponreffromstorage(control, typeRef), weapon->GetRef());
        EXPECT_EQ(weapon->Template->IdentityCalls, 4);
        weapon->Template->Identity = static_cast<EHM3ItemType>(38);
        EXPECT_FALSE(Guardquartercontroller__Isweaponinstorage(control, typeRef));
        EXPECT_EQ(Guardquartercontroller__Getweaponreffromstorage(control, typeRef), 0u);
    }

    TEST_F(GuardQuarterScriptTest, InitializationForwardsTemplateAndNativeTargetTwo)
    {
        auto* controller = Controller();
        ASSERT_NE(controller, nullptr);
        auto* storage = Storage(controller);
        ASSERT_NE(storage, nullptr);
        auto* weapon = Weapon();
        auto* second = Weapon();
        const ZREF control = controller->GetRef();
        auto* type = weapon->Template;
        type->Result = weapon;
        Guardquartercontroller__Initializeweaponstorage(control, type->GetRef());
        EXPECT_EQ(type->Creates, 1);
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 1);
        type->Result = second;
        Guardquartercontroller__Initializeweaponstorage(control, type->GetRef());
        EXPECT_EQ(type->Creates, 2);
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 2);
        Guardquartercontroller__Initializeweaponstorage(control, type->GetRef());
        EXPECT_EQ(type->Creates, 2);
    }

    TEST_F(GuardQuarterScriptTest, ValidControllerDelegatesNullSecondaryRefsToNativeGuards)
    {
        auto* controller = Controller();
        ASSERT_NE(controller, nullptr);
        auto* storage = Storage(controller);
        ASSERT_NE(storage, nullptr);
        const ZREF control = controller->GetRef();
        Guardquartercontroller__Initializeweaponstorage(control, 0);
        Guardquartercontroller__Placeweaponinstorage(control, 0);
        Guardquartercontroller__Removeweaponfromstorage(control, 0);
        Guardquartercontroller__Decreasebodybagboxcapacity(control, 0);
        EXPECT_FALSE(Guardquartercontroller__Canaddweapontostorage(control, 0));
        EXPECT_FALSE(Guardquartercontroller__Isweaponinstorage(control, 0));
        EXPECT_EQ(Guardquartercontroller__Getweaponreffromstorage(control, 0), 0u);
        EXPECT_EQ(storage->m_iNrOfPistolsInBox, 0);
        EXPECT_EQ(storage->m_iNrOfRiflesInBox, 0);
    }

    TEST_F(GuardQuarterScriptTest, StorageVectorsAreWrittenDirectlyAndStorageOverrideIsPreserved)
    {
        auto* controller = Controller();
        ASSERT_NE(controller, nullptr);
        Host->BaseGeom()->m_vPos = ZVector3(7, 8, 9);
        Host->BaseGeom()->m_mMat = ZMat3x3(0, 0, 1, 0, 1, 0, -1, 0, 0);
        controller->m_rWeaponStorage = 789;
        v3 position(1, 2, 3), direction(4, 5, 6);
        ZREF ref = 123;
        Guardquartercontroller__Getstorageposdirref(controller->GetRef(), position, direction, ref);
        EXPECT_EQ(position, ZVector3(7, 8, 9));
        EXPECT_EQ(direction, ZVector3(0, 0, 1));
        EXPECT_EQ(ref, 789u);
        auto* storage = Storage(controller);
        ASSERT_NE(storage, nullptr);
        auto* transform = MakeGeom<ZSTDOBJ>();
        transform->BaseGeom()->m_vPos = ZVector3(21, 22, 23);
        transform->BaseGeom()->m_mMat = ZMat3x3(1, 0, 0, 0, 0, 1, 0, -1, 0);
        storage->m_rStoragePosDir = transform->GetRef();
        Guardquartercontroller__Getstorageposdirref(controller->GetRef(), position, direction, ref);
        EXPECT_EQ(position, ZVector3(21, 22, 23));
        EXPECT_EQ(direction, ZVector3(-1, 0, 0));
        EXPECT_EQ(ref, 789u);
    }

    TEST_F(GuardQuarterScriptTest, ClosestBodyBagWrapperRejectsNullOrStaleGeomWithoutCallingController)
    {
        auto* controller = Controller();
        ASSERT_NE(controller, nullptr);
        // No game/PF4 context is installed: reaching native search here would dereference it.
        EXPECT_EQ(Guardquartercontroller__Getclosestbodybagbox(controller->GetRef(), 0), 0u);
        auto* geom = MakeGeom<ZSTDOBJ>();
        const ZREF stale = geom->GetRef();
        auto* base = geom->BaseGeom();
        base->SetParent(nullptr);
        base->SetPrev(nullptr);
        base->SetNext(nullptr);
        base->m_lControl |= 0x80000000u;
        ZUniMemory::Delete(geom);
        base->m_pExtraGeom = nullptr;
        base->~ZBaseGeom();
        Geoms.pop_back();
        EXPECT_EQ(Guardquartercontroller__Getclosestbodybagbox(controller->GetRef(), stale), 0u);
    }

    TEST_F(GuardQuarterScriptTest, ClosestBodyBagWrapperConvertsGeomRefAndReturnsSelectedOrFallbackRef)
    {
        InstallPathfinder();
        auto* controller = Controller();
        ASSERT_NE(controller, nullptr);
        auto* query = MakeGeom<ZSTDOBJ>();
        query->BaseGeom()->m_vPos = ZVector3(4, 5, 6);
        auto* box = MakeGeom<ZBodyBagBox>();
        box->m_iCapacity = 2;
        box->m_MetaNode.m_Data = box;
        box->m_MetaNode.m_Type = 37;
        Pathfinder.Node = &box->m_MetaNode;
        EXPECT_EQ(Guardquartercontroller__Getclosestbodybagbox(controller->GetRef(), query->GetRef()), box->GetRef());
        EXPECT_EQ(Pathfinder.Position, ZVector3(4, 5, 6));
        EXPECT_EQ(Pathfinder.Maps, 1);
        EXPECT_EQ(Pathfinder.Queries, 1);
        Guardquartercontroller__Decreasebodybagboxcapacity(controller->GetRef(), box->GetRef());
        EXPECT_EQ(box->m_iCapacity, 1);
        Guardquartercontroller__Decreasebodybagboxcapacity(controller->GetRef(), Host->GetRef());
        EXPECT_EQ(box->m_iCapacity, 1);
        Pathfinder.Node = nullptr;
        EXPECT_EQ(Guardquartercontroller__Getclosestbodybagbox(controller->GetRef(), query->GetRef()), Host->GetRef());
    }
}
