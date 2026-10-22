#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/Actions/ZHitmanNativeItemActions.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplate.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Action/ActionInterface.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZLnkActionQueue.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZMovementBase.h>
#include <Glacier/ZSTL/LINKREFTAB.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <cstddef>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    struct EquipMaterials
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};
        EquipMaterials()
        {
            Root.m_MaterialDefinition.Offset = offsetof(EquipMaterials, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(EquipMaterials, Properties);
            Root.m_EnumDefinition.Offset = offsetof(EquipMaterials, Enums);
            Root.m_StringDB.Offset = offsetof(EquipMaterials, Strings);
            Root.m_MaterialData.Offset = offsetof(EquipMaterials, Data);
        }
    };

    class EquipInput final : public ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };

    struct EquipObservation
    {
        int Created = 0;
        int Executed = 0;
        int Callbacks = 0;
        ZItem* Item = nullptr;
        bool DisableControlsOnExecute = false;
    };

    class ObservedGetItem final : public ZHitmanActionGetItem
    {
    public:
        ObservedGetItem(ZHitman3* player, EquipObservation& observation)
            : ZHitmanActionGetItem(8, player, player->GetRHand(), nullptr, nullptr, true)
            , Observation(observation)
            , Player(player)
        {
        }
        bool Execute() override
        {
            ++Observation.Executed;
            Observation.Item = GetItem();
            if (Observation.DisableControlsOnExecute)
                Player->m_bControlsEnabled = false;
            return ZHitmanActionGetItem::Execute();
        }
        // Stop at the attachment boundary: no skeleton/OSD is fabricated.
        bool CallBack() override { ++Observation.Callbacks; return true; }
    private:
        EquipObservation& Observation;
        ZHitman3* Player;
    };

    class EquipPlayer final : public ZHitman3
    {
    public:
        using ZHitman3::ZHitman3;
        ZLnkAction* CreateLnkAction(uint32_t id) override
        {
            if (id != 8)
                return ZHitman3::CreateLnkAction(id);
            ++Observation.Created;
            return ZUniMemory::New<ObservedGetItem>(this, Observation);
        }
        void UpdateCurrentLnkAction() override
        {
            ++DispatcherUpdates;
            ZIKLNKOBJ::UpdateCurrentLnkAction();
        }
        void UpdateTargets() override { ++TargetUpdates; }
        bool GetDialog() const override { ++DialogQueries; return Dialog; }
        EquipObservation Observation;
        int DispatcherUpdates = 0;
        int TargetUpdates = 0;
        mutable int DialogQueries = 0;
        bool Dialog = false;
    };

    class EquipItem final : public ZHM3Item
    {
    public:
        using ZHM3Item::ZHM3Item;
        ZItemTemplate* GetItemTemplate() override { return Template; }
        EHM3ItemType GetHM3ItemType() override { return EHM3ItemType::eHM3Sausages; }
        ZHM3ItemTemplate* Template = nullptr;
    };

    class EquipMovement final : public ZMovementBase
    {
    public:
        explicit EquipMovement(ZPlayer* player) : ZMovementBase(player, 3) {}
        float GetActiveAnim(Animation::Header** header, const float*, const float*,
            const float*, const float*, int&) override
        {
            ++Queries;
            *header = Header;
            return 0.5f;
        }
        int Queries = 0;
        Animation::Header* Header = nullptr;
    };

    class InventoryEquipDispatchTest : public Tests::EngineFixture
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
            PreviousGame = g_pGameData;
            PreviousInput = SysInput::instance;
            PreviousActions = Action::instance;
            PreviousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 0;
            SysInterface().m_fRealTime.secs = 0;
            SysInterface().m_bUseGameController = false;
            PreviousConfiguration = SysInterface().m_pConfiguration;
            const bool init = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = init;
            SysInterface().m_pConfiguration = Configuration;
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            Input = ZUniMemory::New<EquipInput>();
            SysInput::instance = Input;
            Actions = ZUniMemory::New<ZActionManager>();
            Actions->SetJoinControllers(false, -1);
            Action::instance = Actions;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 0x20000, 4096, 0x10000);
            Game = ZUniMemory::New<ZHM3GameData>();
            Game->m_pTotalWeaponPrims = Game->m_pUsedWeaponPrims = Game->m_pBigWeaponPrims = nullptr;
            Game->m_LevelControl = nullptr;
            Game->m_OSD = nullptr;
            Root = Geom<ZROOM>("Root");
            EngineData().m_pRoot = Root;
            Player = Geom<EquipPlayer>("Ground");
            Player->BaseGeom()->SetParent(Root->BaseGeom());
            Player->m_pActionDispatcher = ZUniMemory::New<ZLnkActionQueue>(Player);
            Player->m_bControlUseOneAloneDisabled = false;
            Player->m_pDualWeaponsPickupItem = nullptr;
            Player->m_CurrentStatus = Player->m_CurrentStatusExtended = 0;
            Player->m_pRemLastAnim = nullptr;
            Player->m_fLastAnimPrc = 0.0f;
            Player->m_pHumanShieldTarget = nullptr;
            Camera = ZUniMemory::New<ZHM3Camera>();
            Camera->InitBaseConRout(&ZHM3Camera::ZHM3Camera_Producer.m_Data);
            Camera->m_pBaseGeom = Root;
            Camera->m_eActiveMode = eCameraMode_Console;
            Player->m_pCameraControl = Camera;
            Template = Geom<ZHM3ItemTemplate>("Sausages");
            Template->m_eHM3ItemType = EHM3ItemType::eHM3Sausages;
            Template->m_eItemHands = IH_ONEHANDED;
            Template->m_eItemSize = eITEMSIZE_SMALL;
            Item = Geom<EquipItem>("Item");
            Item->Template = Template;
            Movement = ZUniMemory::New<EquipMovement>(Player);
            Player->m_pActiveMovement = Movement;
        }

        void TearDown() override
        {
            Player->m_pActiveMovement = nullptr;
            ZUniMemory::Delete(Movement);
            auto* queue = static_cast<ZLnkActionQueue*>(Player->m_pActionDispatcher);
            // Queue destruction does not own its pending-list storage in current code.
            while (queue->m_pActionQueue && queue->m_pActionQueue->Count())
                queue->Update();
            ZUniMemory::Delete(queue->m_pActionQueue);
            queue->m_pActionQueue = nullptr;
            EngineData().m_pRoot = nullptr;
            auto* consoleStrafe = static_cast<ZHitman3ControlConsoleStrafe*>(Player->m_pControlConsoleStrafe);
            Player->m_pCameraControl = nullptr;
            Camera->m_pBaseGeom = nullptr;
            ZUniMemory::Delete(Camera);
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
            ZUniMemory::Delete(consoleStrafe);
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            ZUniMemory::Delete(Actions);
            Action::instance = PreviousActions;
            ZUniMemory::Delete(Input);
            SysInput::instance = PreviousInput;
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers)
                saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T> T* Geom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            base->m_mMat.Reset();
            base->m_vPos = ZVector3(0.0f);
            Geoms[GeomCount++] = geom;
            return geom;
        }

        void AdvanceBones()
        {
            ZMat3x3 matrix;
            matrix.Reset();
            const ZVector3 position(0.0f);
            // Keep virtual dispatch: Hitman owns this slot and never calls the base.
            Player->CalcBonesFromMotion(matrix.data, position.Get(), matrix.data, position.Get());
        }

        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZGameData* PreviousGame = nullptr;
        SysInput::ZInterface* PreviousInput = nullptr;
        ZActionManager* PreviousActions = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        struct ResolverState { ZMessageResolver* Resolver; uint32_t Id; };
        stlp::vector<ResolverState> Resolvers;
        EquipMaterials MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        CConfiguration* Configuration = nullptr;
        EquipInput* Input = nullptr;
        ZActionManager* Actions = nullptr;
        ZHM3GameData* Game = nullptr;
        ZROOM* Root = nullptr;
        EquipPlayer* Player = nullptr;
        ZHM3Camera* Camera = nullptr;
        ZHM3ItemTemplate* Template = nullptr;
        EquipItem* Item = nullptr;
        EquipMovement* Movement = nullptr;
        ZGEOM* Geoms[4]{};
        int GeomCount = 0;
    };

    TEST_F(InventoryEquipDispatchTest, UseItemReachesGetItemExecuteOnBoneUpdate)
    {
        Player->UseItem(Item);
        ASSERT_TRUE(Player->CheckActionQueueForId(8));
        EXPECT_EQ(Player->Observation.Created, 1);
        EXPECT_EQ(Player->Observation.Executed, 0);
        EXPECT_EQ(Player->m_pActionDispatcher->m_pCurrentAction, nullptr);
        AdvanceBones();
        EXPECT_EQ(Movement->Queries, 1);
        EXPECT_EQ(Player->DispatcherUpdates, 1);
        EXPECT_EQ(Player->TargetUpdates, 0);
        EXPECT_EQ(Player->Observation.Executed, 1);
        EXPECT_EQ(Player->Observation.Callbacks, 1);
        EXPECT_EQ(Player->Observation.Item, Item);
        EXPECT_FALSE(Player->CheckActionQueueForId(8));
        AdvanceBones();
        EXPECT_EQ(Player->DispatcherUpdates, 2);
        EXPECT_EQ(Player->Observation.Executed, 1);
    }

    TEST_F(InventoryEquipDispatchTest, DeadStatusStillReachesNativeDispatcherTail)
    {
        Animation::Header header{};
        Movement->Header = &header;
        Player->m_CurrentStatus |= 0x40000u;
        AdvanceBones();
        EXPECT_EQ(Movement->Queries, 1);
        EXPECT_EQ(Player->DispatcherUpdates, 1);
        EXPECT_EQ(Player->TargetUpdates, 0);
    }

    TEST_F(InventoryEquipDispatchTest, GroundAnimationSkipsMotionButDispatchesQueuedGetItem)
    {
        Player->UseItem(Item);
        ASSERT_TRUE(Player->CheckActionQueueForId(8));
        Animation::Header header{};
        header.m_Mask = 0x40;
        Animation::Model model;
        model.m_ActiveAnims[0].header = &header;
        model.m_ActiveAnims[0].mode = 0x8001;
        auto* previousModel = Player->m_Model;
        Player->m_Model = &model;
        AdvanceBones();
        Player->m_Model = previousModel;
        EXPECT_EQ(Movement->Queries, 0);
        EXPECT_EQ(Player->DispatcherUpdates, 1);
        EXPECT_EQ(Player->TargetUpdates, 0);
        EXPECT_EQ(Player->Observation.Executed, 1);
        EXPECT_EQ(Player->Observation.Callbacks, 1);
        EXPECT_FALSE(Player->CheckActionQueueForId(8));
    }

    TEST_F(InventoryEquipDispatchTest, ActionDisablingControlsSetsTransitionOnlyForThatUpdate)
    {
        Player->m_bControlsEnabled = true;
        Player->Observation.DisableControlsOnExecute = true;
        Player->UseItem(Item);
        ASSERT_TRUE(Player->CheckActionQueueForId(8));
        AdvanceBones();
        EXPECT_EQ(Player->Observation.Executed, 1);
        EXPECT_FALSE(Player->ControlsEnabled());
        EXPECT_TRUE(Player->m_bControlGotDisabled);
        AdvanceBones();
        EXPECT_EQ(Player->DispatcherUpdates, 2);
        EXPECT_FALSE(Player->m_bControlGotDisabled);
    }

    TEST_F(InventoryEquipDispatchTest, DialogStateIsNotUsedForControlTransition)
    {
        Player->Dialog = true;
        Player->m_bControlsEnabled = true;
        Player->m_bControlGotDisabled = true;
        AdvanceBones();
        EXPECT_EQ(Player->DispatcherUpdates, 1);
        EXPECT_EQ(Player->DialogQueries, 0);
        EXPECT_TRUE(Player->ControlsEnabled());
        EXPECT_FALSE(Player->m_bControlGotDisabled);
    }

    TEST_F(InventoryEquipDispatchTest, DisabledUseDoesNotCreateOrExecuteGetItem)
    {
        Player->m_bControlUseOneAloneDisabled = true;
        Player->UseItem(Item);
        EXPECT_FALSE(Player->CheckActionQueueForId(8));
        AdvanceBones();
        EXPECT_EQ(Player->DispatcherUpdates, 1);
        EXPECT_EQ(Player->Observation.Created, 0);
        EXPECT_EQ(Player->Observation.Executed, 0);
    }

    TEST_F(InventoryEquipDispatchTest, PendingItemActionRetainsBusyGate)
    {
        Player->UseItem(Item);
        Player->UseItem(Item);
        ASSERT_TRUE(Player->CheckActionQueueForId(8));
        EXPECT_EQ(Player->Observation.Created, 1);
        EXPECT_EQ(Player->Observation.Executed, 0);
        AdvanceBones();
        EXPECT_EQ(Player->Observation.Executed, 1);
        EXPECT_EQ(Player->Observation.Callbacks, 1);
        EXPECT_FALSE(Player->CheckActionQueueForId(8));
    }
}
