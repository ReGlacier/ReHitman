#include <BloodMoney/Game/CCheat.h>
#include <BloodMoney/Game/CInventory.h>
#include <BloodMoney/Game/CTelePortList.h>
#include <BloodMoney/Game/ZCheatMenu.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Debug/ZDebugInt.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GameBase/ZActor.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZMessageResolver.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>
#include <cstddef>
#include <climits>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;
    using Hitman::CCheat;
    using Hitman::CInventory;
    using Hitman::CTelePortList;
    using Hitman::ZCheatMenu;

    static_assert(sizeof(ZPlayer) == 0x768);
    static_assert(sizeof(ZCheckVisible) == 0x13A8C);
    static_assert(sizeof(CTelePortList) == 0x3C);
    static_assert(sizeof(CInventory) == 0x1A8);

    template <typename T>
    class ScopedValue
    {
    public:
        ScopedValue(T& value, T replacement) : Value(value), Previous(value) { Value = replacement; }
        ~ScopedValue() { Value = Previous; }
    private:
        T& Value;
        T Previous;
    };

    // Same valid empty material stream used by InventoryCommands_Tests for player construction.
    struct EmptyMaterialStream
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};
        EmptyMaterialStream()
        {
            Root.m_MaterialDefinition.Offset = static_cast<uint32_t>(offsetof(EmptyMaterialStream, Materials));
            Root.m_PropertyDefinition.Offset = static_cast<uint32_t>(offsetof(EmptyMaterialStream, Properties));
            Root.m_EnumDefinition.Offset = static_cast<uint32_t>(offsetof(EmptyMaterialStream, Enums));
            Root.m_StringDB.Offset = static_cast<uint32_t>(offsetof(EmptyMaterialStream, Strings));
            Root.m_MaterialData.Offset = static_cast<uint32_t>(offsetof(EmptyMaterialStream, Data));
        }
    };

    class TestGame : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return TEnumID{}; }
        void AddItemOnGround(ZItem*) override {}
        void RemoveItemOnGround(ZItem*) override {}
    };

    struct MoveCapture
    {
        void Capture(const float* matrix, const float* position)
        {
            ++Calls;
            for (int i = 0; i < 9; ++i) Matrix.data[i] = matrix[i];
            Position = position;
        }
        int Calls = 0;
        ZMat3x3 Matrix{};
        ZVector3 Position;
    };

    class PlayerProbe : public ZPlayer
    {
    public:
        using ZPlayer::ZPlayer;
        void ControlBody() override {}
        void MoveToMatPos(const float* matrix, const float* position) override { Move.Capture(matrix, position); }
        void SetRootTM(const ZMat3x3&, const ZVector3&) override { ++WrongDispatch; }
        MoveCapture Move;
        int WrongDispatch = 0;
    };

    class ActorProbe : public ZActor
    {
    public:
        using ZActor::ZActor;
        void SetActorRootTM(const float* matrix, const float* position) override { Move.Capture(matrix, position); }
        void MoveToMatPos(const float*, const float*) override { ++WrongDispatch; }
        void SetRootTM(const ZMat3x3&, const ZVector3&) override { ++WrongDispatch; }
        MoveCapture Move;
        int WrongDispatch = 0;
    };

    class GeomProbe : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        void SetRootTM(const ZMat3x3& matrix, const ZVector3& position) override { Move.Capture(matrix, position); }
        void SendCommand(ZMSGID message, void*, ZGEOM*) override { LastMessage = message; ++Messages; }
        MoveCapture Move;
        ZMSGID LastMessage = 0;
        int Messages = 0;
    };

    class InventoryRouter : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        void SendCommand(ZGEOM* target, ZMSGID message, void* data) override
        {
            EXPECT_EQ(target, this);
            if (message == AddMessage)
            {
                ++Adds;
                AddedRef = reinterpret_cast<ZREF>(data);
            }
            else
            {
                EXPECT_EQ(message, ListMessage);
                ++Queries;
                if (AnswerQuery)
                {
                    if (MockListResponse)
                    {
                        ++MockResponses;
                        *static_cast<REFTAB**>(data) = &Inventory->m_Inventory;
                    }
                    else
                        Inventory->Command(message, data);
                }
            }
        }
        CInventory* Inventory = nullptr;
        ZMSGID AddMessage = 0;
        ZMSGID ListMessage = 0;
        bool AnswerQuery = true;
        bool MockListResponse = false;
        int MockResponses = 0;
        int Queries = 0;
        int Adds = 0;
        ZREF AddedRef = 0;
    };

    class CheatIntegrationTest : public Tests::EngineFixture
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
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds.push_back({&resolver, resolver.m_MessageID});
            MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 0;
            // Command dispatch normally follows scene-wide message resolution.
            ZMessageResolver::ResolveAll();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 64, 65536, 8192, 65536);
            // Standalone event buffers do not reserve the null REF used by scene lookups.
            ReservedNullRef = ZEventBuffer::Instance().AllocRef(nullptr);
            OwnsNullRef = true;
            ASSERT_EQ(ReservedNullRef, 0u);
            ASSERT_EQ(ZEventBase::RefToPtr(0), nullptr);
            Game = ZUniMemory::New<TestGame>();
            g_pGameData = Game;
            Inventory = ZUniMemory::New<CInventory>();
            Inventory->InitBaseConRout(&CInventory::CInventory_Producer.m_Data);
            Router = Make<InventoryRouter>("cheat inventory router");
            Router->Inventory = Inventory;
            Router->ListMessage = EngineData().RegisterZMsg("MSG_GETINVENTORYLIST2", 0, __FILE__, __LINE__);
            Router->AddMessage = EngineData().RegisterZMsg("MSG_ADDITEMTOINVENTORY", 0, __FILE__, __LINE__);
        }

        void TearDown() override
        {
            ZUniMemory::Delete(Teleport);
            ZUniMemory::Delete(Menu);
            ZUniMemory::Delete(Visibility);
            ZCheckVisible::m_pCheckVisible = PreviousVisibility;
            ZUniMemory::Delete(Inventory);
            for (int i = 0; i < GeomCount; ++i)
            {
                auto* base = Geoms[i]->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                if (auto* group = geom_cast<ZGROUP>(Geoms[i]))
                {
                    group->m_pGroupFirst = group->m_pGroupLast = nullptr;
                    group->m_NrAttachGeom = 0;
                }
            }
            for (int i = GeomCount - 1; i >= 0; --i)
            {
                auto* base = Geoms[i]->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Geoms[i]);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            if (OwnsNullRef)
            {
                EXPECT_EQ(ZEventBuffer::Instance().ConvEventRefToPtr(ReservedNullRef), nullptr);
                EXPECT_EQ(ZEventBuffer::Instance().m_EventRefs->Count(), 1u);
                ZEventBuffer::Instance().FreeRef(ReservedNullRef);
            }
            EngineFixture::TearDown();
            for (const auto& saved : ResolverIds)
                saved.Resolver->m_MessageID = saved.MessageID;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T>
        T* Make(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            if constexpr (std::is_base_of_v<ZGROUP, T>)
            {
                geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
                geom->m_NrAttachGeom = 0;
            }
            Geoms[GeomCount++] = geom;
            return geom;
        }

        CTelePortList& MakeTeleport()
        {
            auto* list = Make<ZLIST>("teleport points");
            list->m_pZList = ZUniMemory::New<REFTAB>(8, 0);
            Teleport = ZUniMemory::New<CTelePortList>();
            Teleport->InitBaseConRout(&CTelePortList::CTelePortList_Producer.m_Data);
            list->AttachEvent(*Teleport);
            Teleport->m_iCurPos = 0;
            Teleport->m_iKey = 0;
            Teleport->m_rObject = 0;
            Points = list->m_pZList;
            return *Teleport;
        }

        void MakeMenu()
        {
            Menu = ZUniMemory::New<ZCheatMenu>();
            Menu->InitBaseConRout(&ZCheatMenu::ZCheatMenu_Producer.m_Data);
        }

        static void ExpectMove(const MoveCapture& move, const ZMat3x3& matrix, const ZVector3& position)
        {
            EXPECT_EQ(move.Calls, 1);
            for (int i = 0; i < 9; ++i) EXPECT_FLOAT_EQ(move.Matrix.data[i], matrix.data[i]);
            EXPECT_EQ(move.Position, position);
        }


        struct ResolverState
        {
            ZMessageResolver* Resolver;
            uint32_t MessageID;
        };
        std::vector<ResolverState> ResolverIds;
        ZREF ReservedNullRef = 0;
        bool OwnsNullRef = false;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        ZGameData* PreviousGame = nullptr;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        TestGame* Game = nullptr;
        CInventory* Inventory = nullptr;
        InventoryRouter* Router = nullptr;
        CTelePortList* Teleport = nullptr;
        REFTAB* Points = nullptr;
        ZCheatMenu* Menu = nullptr;
        ZCheckVisible* Visibility = nullptr;
        ZCheckVisible* PreviousVisibility = ZCheckVisible::m_pCheckVisible;
        ZGEOM* Geoms[64]{};
        int GeomCount = 0;
        EmptyMaterialStream MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB MaterialDatabase;
        ScopedValue<BS_Runtime::ZMaterialDescriptionDB*> MaterialBinding{
            BS_Runtime::ZMaterialDescriptionDB::m_Instance, &MaterialDatabase};
        ScopedValue<int32_t> GodMode{g_iPlayerGodMode, g_iPlayerGodMode};
        ScopedValue<int32_t> Invisible{g_lInvisible.m_iValue, g_lInvisible.m_iValue};
        ScopedValue<TScenePropertyID> ContactDust{ZIKLNKOBJ::ContactDepris, ZIKLNKOBJ::ContactDepris};
        ScopedValue<TAudioPropertyID> ContactSound{
            ZLNKWHANDS::m_MaterialProperty_SoundContact, ZLNKWHANDS::m_MaterialProperty_SoundContact};
        ScopedValue<TAudioPropertyID> SoundMaterial{
            ZLNKWHANDS::m_MaterialProperty_SoundMaterial, ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        ScopedValue<ZMSGID> CutSequenceEnd{ZLNKWHANDS::s_msgCutSequenceEnd, ZLNKWHANDS::s_msgCutSequenceEnd};
        ScopedValue<bool> StaticAnims{
            ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS, ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS};
    };

    TEST_F(CheatIntegrationTest, GodModeSharesDwordAcrossPlayersAndCheatEntry)
    {
        auto* first = Make<PlayerProbe>("first player");
        auto* second = Make<PlayerProbe>("second player");
        for (int32_t value : {0, 1, -1, 256, INT_MIN})
        {
            g_iPlayerGodMode = value;
            EXPECT_EQ(first->GodMode(), value != 0);
            EXPECT_EQ(second->GodMode(), value != 0);
        }
        first->SetGodMode(true);
        EXPECT_EQ(g_iPlayerGodMode, 1);
        EXPECT_TRUE(second->GodMode());
        MakeMenu();
        Menu->Execute(5, 1);
        EXPECT_EQ(g_iPlayerGodMode, 0);
        EXPECT_FALSE(first->GodMode());
        Menu->Execute(5, 1);
        EXPECT_TRUE(second->GodMode());
        second->SetGodMode(false);
        EXPECT_EQ(g_iPlayerGodMode, 0);
    }

    TEST_F(CheatIntegrationTest, InvisibleEntryMutatesTheValueConsumedByVisibility)
    {
        MakeMenu();
        Visibility = ZUniMemory::New<ZCheckVisible>();
        Visibility->InitBaseConRout(&ZCheckVisible::ZCheckVisible_Producer.m_Data);
        auto* owner = Make<ZLIST>("visibility owner");
        owner->AttachEvent(*Visibility);
        auto* seer = Make<GeomProbe>("seer");
        auto* player = Make<GeomProbe>("seeable player");
        Visibility->m_Seers[0].pSeer = seer;
        Visibility->m_Seeables[0].pSeeable = player;
        Visibility->m_Seeables[0].type = Vision::PLAYER;
        auto& state = Visibility->m_Seers[0].Objects[0];
        state.SetVisible(false);
        g_lInvisible.m_iValue = 0;
        Visibility->UpdateVisible(0, 0, true, false);
        EXPECT_TRUE(state.GetVisible());
        EXPECT_EQ(seer->LastMessage, 2056);
        Menu->Execute(6, 1);
        EXPECT_EQ(g_lInvisible.m_iValue, 1);
        Visibility->UpdateVisible(0, 0, true, false);
        EXPECT_FALSE(state.GetVisible());
        EXPECT_EQ(seer->LastMessage, 2057);
        Menu->Execute(6, 1);
        Visibility->UpdateVisible(0, 0, true, false);
        EXPECT_TRUE(state.GetVisible());
    }

    TEST_F(CheatIntegrationTest, NativeList2IsUnhandledAndHelperDoesNotAdd)
    {
        Inventory->m_Inventory.Add(11);
        Inventory->m_Inventory.Add(22);
        REFTAB* output = nullptr;
        EXPECT_EQ(Inventory->Command(Router->ListMessage, &output), 0);
        EXPECT_EQ(output, nullptr);
        REFTAB sentinel(8, 0);
        output = &sentinel;
        EXPECT_EQ(Inventory->Command(Router->ListMessage, &output), 0);
        EXPECT_EQ(output, &sentinel);
        auto* itemTemplate = Make<ZItemTemplate>("requested template");
        CCheat::AddGeomToInventory(Router, itemTemplate);
        EXPECT_EQ(Router->Queries, 1);
        EXPECT_EQ(Router->MockResponses, 0);
        EXPECT_EQ(Router->Adds, 0);
        EXPECT_EQ(Router->AddedRef, 0u);
        EXPECT_EQ(Inventory->m_Inventory.Count(), 2);
        EXPECT_EQ(Inventory->m_Inventory.GetRefNr(0), 11u);
        EXPECT_EQ(Inventory->m_Inventory.GetRefNr(1), 22u);
        EXPECT_EQ(sentinel.Count(), 0);
    }

    TEST_F(CheatIntegrationTest, ListPtrWritesLiveTableAndListCopiesWithoutServingList2)
    {
        Inventory->m_Inventory.Add(11);
        Inventory->m_Inventory.Add(22);
        REFTAB32* legacyOutput = nullptr;
        const auto ptrMessage = EngineData().RegisterZMsg("MSG_GETINVENTORYLISTPTR", 0, __FILE__, __LINE__);
        EXPECT_NE(ptrMessage, Router->ListMessage);
        Inventory->Command(ptrMessage, &legacyOutput);
        EXPECT_EQ(legacyOutput, &Inventory->m_Inventory);
        ASSERT_NE(legacyOutput, nullptr);
        EXPECT_EQ(legacyOutput->Count(), 2);
        legacyOutput->Add(33);
        EXPECT_EQ(Inventory->m_Inventory.Count(), 3);
        REFTAB copy(8, 0);
        const auto copyMessage = EngineData().RegisterZMsg("MSG_GETINVENTORYLIST", 0, __FILE__, __LINE__);
        EXPECT_NE(copyMessage, Router->ListMessage);
        Inventory->Command(copyMessage, &copy);
        EXPECT_EQ(copy.Count(), 3);
        copy.Add(44);
        EXPECT_EQ(Inventory->m_Inventory.Count(), 3);
    }

    TEST_F(CheatIntegrationTest, MockList2ResponseLetsHelperAddTemplateRefWhenEmpty)
    {
        Router->MockListResponse = true;
        auto* itemTemplate = Make<ZItemTemplate>("requested template");
        CCheat::AddGeomToInventory(Router, itemTemplate);
        EXPECT_EQ(Router->Queries, 1);
        EXPECT_EQ(Router->Adds, 1);
        EXPECT_EQ(Router->MockResponses, 1);
        EXPECT_EQ(Router->AddedRef, itemTemplate->GetRef());
    }

    TEST_F(CheatIntegrationTest, MockList2ResponseLetsHelperSuppressDuplicateAcrossBlocks)
    {
        Router->MockListResponse = true;
        auto* itemTemplate = Make<ZItemTemplate>("requested template");
        auto* otherTemplate = Make<ZItemTemplate>("other template");
        auto* other = Make<ZItem>("other item");
        other->m_rItemTemplate = otherTemplate->GetRef();
        for (int i = 0; i < 33; ++i) Inventory->m_Inventory.Add(other->GetRef());
        auto* duplicate = Make<ZItem>("duplicate item");
        duplicate->m_rItemTemplate = itemTemplate->GetRef();
        Inventory->m_Inventory.Add(duplicate->GetRef());
        CCheat::AddGeomToInventory(Router, itemTemplate);
        EXPECT_EQ(Router->Queries, 1);
        EXPECT_EQ(Router->Adds, 0);
        EXPECT_EQ(Router->MockResponses, 1);
        EXPECT_EQ(Inventory->m_Inventory.Count(), 34);
    }

    TEST_F(CheatIntegrationTest, MockList2ResponseLetsHelperSkipStaleNonItemAndOtherTemplateRefs)
    {
        Router->MockListResponse = true;
        auto* itemTemplate = Make<ZItemTemplate>("requested template");
        auto* otherTemplate = Make<ZItemTemplate>("other template");
        auto* other = Make<ZItem>("other item");
        other->m_rItemTemplate = otherTemplate->GetRef();
        Inventory->m_Inventory.Add(0);
        Inventory->m_Inventory.Add(otherTemplate->GetRef());
        Inventory->m_Inventory.Add(other->GetRef());
        CCheat::AddGeomToInventory(Router, itemTemplate);
        EXPECT_EQ(Router->Adds, 1);
        EXPECT_EQ(Router->AddedRef, itemTemplate->GetRef());
        EXPECT_EQ(Router->Queries, 1);
        EXPECT_EQ(Router->MockResponses, 1);
        EXPECT_EQ(Inventory->m_Inventory.Count(), 3);
    }

    TEST_F(CheatIntegrationTest, HelperDoesNotAddWhenPlayerOrListResponseIsAbsent)
    {
        auto* itemTemplate = Make<ZItemTemplate>("requested template");
        CCheat::AddGeomToInventory(nullptr, itemTemplate);
        EXPECT_EQ(Router->Queries, 0);
        Router->AnswerQuery = false;
        CCheat::AddGeomToInventory(Router, itemTemplate);
        EXPECT_EQ(Router->Queries, 1);
        EXPECT_EQ(Router->Adds, 0);
    }

    TEST_F(CheatIntegrationTest, TeleportRegistrationPropertiesInitAndCopyMatchPc)
    {
        auto* qualified = ZBaseConRout::GetFactory().Find("ZLIST_TeleportList");
        auto* plain = ZBaseConRout::GetFactory().Find("TeleportList");
        ASSERT_NE(qualified, nullptr);
        ASSERT_NE(plain, nullptr);
        EXPECT_EQ(plain->m_lSize, 0x3Cu);
        EXPECT_EQ(plain->m_lPrio, 0);
        EXPECT_EQ(plain->m_lRoutCases, 0x10u);
        EXPECT_EQ(qualified->m_pCreator, plain->m_pCreator);
        auto& teleport = MakeTeleport();
        teleport.m_iCurPos = 7;
        teleport.m_iKey = 123;
        teleport.m_rObject = Router->GetRef();
        teleport.Init();
        EXPECT_EQ(teleport.m_iCurPos, 0);
        EXPECT_EQ(teleport.m_iKey, 123u);
        EXPECT_EQ(teleport.m_rObject, Router->GetRef());
        EXPECT_EQ(EngineData().GetSceneVar("rTeleportList"), teleport.GetRef());
        EXPECT_EQ(&teleport.GetProperties(), &CTelePortList::Info);
        EXPECT_EQ(CTelePortList::Info.Super, &ZEventBase::Info);
        EXPECT_EQ(CTelePortList::Info.Name, nullptr);
        const auto* current = reinterpret_cast<const RTP::ZDataProperty<int32_t>*>(CTelePortList::Info.First);
        ASSERT_NE(current, nullptr);
        EXPECT_EQ(current->m_Node.m_Filter, 2u);
        EXPECT_EQ(current->m_Node.m_Name, nullptr);
        EXPECT_EQ(current->m_VirtualTable, &RTP::VirtualTables::Data_int);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(current->m_Offset), 0x2Cu);
        const auto* key = reinterpret_cast<const RTP::ZDataProperty<uint32_t>*>(current->m_Node.m_Next);
        ASSERT_NE(key, nullptr);
        EXPECT_EQ(key->m_Node.m_Filter, 3u);
        EXPECT_EQ(key->m_Node.m_Name, nullptr);
        EXPECT_EQ(key->m_VirtualTable, &RTP::VirtualTables::Data_uint);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(key->m_Offset), 0x30u);
        const auto* object = reinterpret_cast<const RTP::ZDataProperty<ZGEOMREF>*>(key->m_Node.m_Next);
        ASSERT_NE(object, nullptr);
        EXPECT_EQ(object->m_Node.m_Filter, 3u);
        EXPECT_EQ(object->m_Node.m_Name, nullptr);
        EXPECT_EQ(object->m_VirtualTable, &RTP::VirtualTables::Data_ZGEOMREF);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(object->m_Offset), 0x34u);
        EXPECT_EQ(object->m_Node.m_Next, nullptr);
        CTelePortList source;
        source.InitBaseConRout(&CTelePortList::CTelePortList_Producer.m_Data);
        source.m_iCurPos = 5;
        source.m_iKey = 456;
        source.m_rObject = 0;
        teleport.m_iCurPos = 77;
        teleport.CopyData(&source);
        EXPECT_EQ(teleport.m_iCurPos, 77);
        EXPECT_EQ(teleport.m_iKey, 456u);
        EXPECT_EQ(teleport.m_rObject, 0u);
    }

    TEST_F(CheatIntegrationTest, EmptyTeleportListLeavesSelectionAndTargetAlone)
    {
        auto& teleport = MakeTeleport();
        auto* target = Make<GeomProbe>("target");
        teleport.m_rObject = target->GetRef();
        teleport.m_iCurPos = 9;
        teleport.TeleportToPointAtIndex(1);
        EXPECT_EQ(teleport.m_iCurPos, 9);
        EXPECT_EQ(target->Move.Calls, 0);
    }

    TEST_F(CheatIntegrationTest, TeleportStepsWrapSignedDirectionAndRetainStepNotAbsoluteIndex)
    {
        auto& teleport = MakeTeleport();
        auto* target = Make<GeomProbe>("target");
        teleport.m_rObject = target->GetRef();
        for (int i = 0; i < 3; ++i) Points->Add(Make<ZGROUP>("point")->GetRef());
        teleport.TeleportToPointAtIndex(-1);
        EXPECT_EQ(teleport.m_iCurPos, 2);
        teleport.TeleportToPointAtIndex(7);
        EXPECT_EQ(teleport.m_iCurPos, 0);
        teleport.TeleportToPointAtIndex(-7);
        EXPECT_EQ(teleport.m_iCurPos, 2);
        teleport.TeleportToPointAtIndex(INT_MAX);
        EXPECT_EQ(teleport.m_iCurPos, 0);
        teleport.TeleportToPointAtIndex(INT_MIN);
        EXPECT_EQ(teleport.m_iCurPos, 1);
        EXPECT_EQ(target->Move.Calls, 5);
    }

    TEST_F(CheatIntegrationTest, MissingTeleportPointOrTargetStillAdvancesSelection)
    {
        auto& teleport = MakeTeleport();
        auto* target = Make<GeomProbe>("target");
        Points->Add(0);
        Points->Add(0);
        teleport.m_rObject = target->GetRef();
        teleport.TeleportToPointAtIndex(1);
        EXPECT_EQ(teleport.m_iCurPos, 1);
        EXPECT_EQ(target->Move.Calls, 0);
        Points->Clear();
        Points->Add(Make<ZGROUP>("point")->GetRef());
        teleport.m_iCurPos = 0;
        teleport.m_rObject = 0;
        EXPECT_NO_THROW(teleport.TeleportToPointAtIndex(1));
    }

    TEST_F(CheatIntegrationTest, TeleportUsesWorldTransformAndAllThreeNativeDispatchBranches)
    {
        auto& teleport = MakeTeleport();
        auto* parent = Make<ZGROUP>("point parent");
        auto* point = Make<ZGROUP>("local point");
        point->BaseGeom()->SetParent(parent->BaseGeom());
        ZMat3x3 matrix;
        mreset(matrix);
        parent->BaseGeom()->SetMatPos(matrix, ZVector3(20.0f, 40.0f, 60.0f));
        point->BaseGeom()->SetMatPos(matrix, ZVector3(1.0f, 2.0f, 3.0f));
        Points->Add(point->GetRef());
        ZMat3x3 worldMatrix;
        ZVector3 worldPosition;
        point->GetRootTM(worldMatrix, worldPosition);
        EXPECT_NE(worldPosition, ZVector3(1.0f, 2.0f, 3.0f));
        EXPECT_EQ(worldPosition, ZVector3(21.0f, 42.0f, 63.0f));
        auto* generic = Make<GeomProbe>("generic target");
        auto* player = Make<PlayerProbe>("player target");
        auto* actor = Make<ActorProbe>("actor target");
        for (auto* object : {static_cast<ZGEOM*>(generic), static_cast<ZGEOM*>(player), static_cast<ZGEOM*>(actor)})
        {
            teleport.m_rObject = object->GetRef();
            teleport.TeleportToPointAtIndex(1);
        }
        ExpectMove(generic->Move, worldMatrix, worldPosition);
        ExpectMove(player->Move, worldMatrix, worldPosition);
        ExpectMove(actor->Move, worldMatrix, worldPosition);
        EXPECT_EQ(player->WrongDispatch, 0);
        EXPECT_EQ(actor->WrongDispatch, 0);
    }

    TEST_F(CheatIntegrationTest, TeleportCallbackResolvesEventAndAdvancesByOne)
    {
        auto& teleport = MakeTeleport();
        auto* target = Make<GeomProbe>("target");
        Points->Add(Make<ZGROUP>("first point")->GetRef());
        Points->Add(Make<ZGROUP>("second point")->GetRef());
        teleport.m_rObject = target->GetRef();
        teleport.Init();
        EXPECT_EQ(EngineData().GetSceneVar("rTeleportList"), teleport.GetRef());
        CCheat::Teleport();
        EXPECT_EQ(teleport.m_iCurPos, 1);
        EXPECT_EQ(target->Move.Calls, 1);
    }
}
