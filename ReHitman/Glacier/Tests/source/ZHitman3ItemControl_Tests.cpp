#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3Item.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <Glacier/Action/ActionInterface.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/GameBase/Action/ZActionDropItem.h>
#include <Glacier/IK/ZLnkActionQueue.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Glacier/ZAction.h>
#include <Glacier/Com/CCom.h>
#include <Tests/EngineFixture.h>
#include <cstddef>
#include <type_traits>

namespace Hitman::ItemControl
{
    bool CanUseAlone(EHM3ItemType type);
}

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZHitman3) == 0x1478);
    static_assert(std::is_same_v<decltype(&ZHitman3::ControlPickup), HANDSPICKUP (ZHitman3::*)(ZItem*)>);
    static_assert(std::is_same_v<decltype(&ZHitman3::ControlUseOneAlone), void (ZHitman3::*)(ZREF)>);
    static_assert(std::is_same_v<decltype(&ZHitman3::ControlDrop), void (ZHitman3::*)(ZItem*)>);
    static_assert(std::is_same_v<decltype(&ZHitman3::GetAimAnim), Animation::Header* (ZHitman3::*)(Animation::Header**, uint32_t&) const>);
    static_assert(std::is_same_v<decltype(&ZHitman3::DontAnimateAttachers), int (ZHitman3::*)()>);
    static_assert(std::is_same_v<decltype(&ZHitman3::EmptyHands), void (ZHitman3::*)()>);
    RE_VERIFY_OFFSET(ZHitman3, m_DontAnimateAttachers, 0xFF6);
    RE_VERIFY_OFFSET(ZHitman3, m_pAnimAimAnimHumanShield, 0xBBC);
    RE_VERIFY_OFFSET(ZHitman3, m_pAnimAimAnimHumanShieldRecoil, 0xBC0);
    RE_VERIFY_OFFSET(ZHitman3, m_pAnim1StHoldCustomSMGNoUpgrade, 0xDE8);
    RE_VERIFY_OFFSET(ZHitman3, m_pAnim1StRecoilCustomSMGNoUpgrade, 0xDEC);
    RE_VERIFY_OFFSET(ZHitman3, m_pAnim1StHoldCustomAssaultUpgrade, 0xDF0);
    RE_VERIFY_OFFSET(ZHitman3, m_pAnim1StRecoilCustomAssaultUpgrade, 0xDF4);
    RE_VERIFY_OFFSET(ZHitman3, m_pAnim1StCHBDualRecoilAuto, 0xE00);
    RE_VERIFY_OFFSET(ZHitman3, m_pDualWeaponAimAnim, 0xF0C);
    RE_VERIFY_OFFSET(ZHitman3, m_pDualWeaponRecoilAnim, 0xF10);

    TEST(ZHitman3ItemControlFilter, MatchesEveryNativeExcludedTypeAndItsNeighbors)
    {
        constexpr int excluded[] = {52, 62, 88, 90, 91, 98, 100, 102,
            144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156,
            157, 158, 159, 161, 163, 164, 185, 208, 213, 224, 227, 236,
            247, 249, 250, 251, 252, 253, 293, 302, 310, 312};
        for (int value = -1; value != 321; ++value)
        {
            bool allowed = true;
            for (const int blocked : excluded)
                if (blocked == value)
                    allowed = false;
            EXPECT_EQ(ItemControl::CanUseAlone(static_cast<EHM3ItemType>(value)), allowed) << value;
        }
    }

    struct ItemMaterials
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};
        ItemMaterials()
        {
            Root.m_MaterialDefinition.Offset = offsetof(ItemMaterials, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(ItemMaterials, Properties);
            Root.m_EnumDefinition.Offset = offsetof(ItemMaterials, Enums);
            Root.m_StringDB.Offset = offsetof(ItemMaterials, Strings);
            Root.m_MaterialData.Offset = offsetof(ItemMaterials, Data);
        }
    };

    class ItemInput final : public ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };

    class ItemQueue final : public ZLnkActionQueue
    {
    public:
        using ZLnkActionQueue::ZLnkActionQueue;
        bool CheckActionQueueForId(uint32_t id) override
        {
            ++Queries;
            return id == Blocked;
        }
        uint32_t Blocked = 0;
        int Queries = 0;
    };

    class ItemPlayer final : public ZHitman3
    {
    public:
        using ZHitman3::ZHitman3;
        ZItem* GetRHandItem() const override { ++RightQueries; return Right; }
        ZItem* GetLHandItem() const override { ++LeftQueries; return Left; }
        ZItemWeapon* GetRHandWeapon() const override { return RightWeapon; }
        ZItemWeapon* GetLHandWeapon() const override { return LeftWeapon; }
        uint32_t CurrentLnkActionId() const override { return 0; }
        int GetActiveMovementType() override { return 3; }
        void DragBody(ZGEOM* body) override { ++BodyDrops; DroppedBody = body; }
        bool IsRunning() const override { return false; }
        int32_t PelvisBoneIndex() const override { return 0; }
        bool GetIKBoneMatPos(int, ZMat3x3& matrix, ZVector3& position) const override
        {
            ++PickupPoseQueries;
            matrix.Reset();
            position = ZVector3(0.0f);
            return true;
        }
        void GetItemAssignedUBAnim(ZItem*, Animation::Header** headers, unsigned int*, float*) override
        {
            ++AssignedQueries;
            headers[0] = headers[1] = nullptr;
        }
        void AddAction(int id, ZREF ref) override
        {
            ASSERT_LT(ActionCount, 16);
            ActionIds[ActionCount] = id;
            ActionRefs[ActionCount++] = ref;
        }
        ZREF AttachItemToHand(ZIKHAND* hand, ZREF ref) override
        {
            if (!ProbeDrop)
                return ZHitman3::AttachItemToHand(hand, ref);
            EXPECT_FALSE(hand->IsEnabled());
            EXPECT_EQ(ref, 0u);
            DropSteps.push_back(1);
            const ZREF previous = hand->m_HandInfo.m_rItem;
            hand->m_HandInfo = {};
            return previous;
        }
        void PerformDrop(ZItem* item, bool rigidBody, bool silent) override
        {
            if (!ProbeDrop)
                return ZHitman3::PerformDrop(item, rigidBody, silent);
            EXPECT_EQ(item, DropItem);
            EXPECT_EQ(item->GetState(), eIS_NORMAL);
            EXPECT_EQ(m_LHand.GetItem(), nullptr);
            EXPECT_EQ(m_RHand.GetItem(), nullptr);
            EXPECT_TRUE(rigidBody);
            EXPECT_FALSE(silent);
            DropSteps.push_back(2);
        }
        bool ProbeDrop = false;
        ZItem* DropItem = nullptr;
        stlp::vector<int> DropSteps;
        ZItem* Right = nullptr;
        ZItem* Left = nullptr;
        ZItemWeapon* RightWeapon = nullptr;
        ZItemWeapon* LeftWeapon = nullptr;
        mutable int PickupPoseQueries = 0;
        mutable int RightQueries = 0;
        mutable int LeftQueries = 0;
        int AssignedQueries = 0;
        int BodyDrops = 0;
        ZGEOM* DroppedBody = nullptr;
        int ActionCount = 0;
        int ActionIds[16]{};
        ZREF ActionRefs[16]{};
    };

    class SelectedAction final : public ZAction
    {
    public:
        SelectedAction(ZGEOM* owner, EActionType type)
        {
            InitBaseConRout(&ZAction::ZAction_Producer.m_Data);
            m_pBaseGeom = owner;
            m_eType = type;
        }
        ~SelectedAction() override { m_pBaseGeom = nullptr; }
    };

    class ActionDoorReceiver final : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        int32_t ClassCommand(ZMSGID message, void* data) override
        {
            if (message != 0x82F && message != 0x82A)
                return ZGROUP::ClassCommand(message, data);
            ++Calls;
            Message = message;
            Picker = *static_cast<ZREF*>(data);
            *static_cast<ZREF*>(data) = 0; // The command must receive a stack copy.
            return 0;
        }
        int Calls = 0;
        ZMSGID Message = 0;
        ZREF Picker = 0;
    };

    class ControlItem final : public ZHM3Item
    {
    public:
        using ZHM3Item::ZHM3Item;
        ZItemTemplate* GetItemTemplate() override { return Template; }
        EHM3ItemType GetHM3ItemType() override { return Type; }
        ZItemTemplate* Template = nullptr;
        EHM3ItemType Type = EHM3ItemType::eHM3Sausages;
    };

    class ControlWeapon final : public ZHM3ItemWeapon
    {
    public:
        using ZHM3ItemWeapon::ZHM3ItemWeapon;
        ZItemTemplate* GetItemTemplate() override { return Template; }
        ZItemTemplateWeapon* GetWeaponTemplate() override { ++WeaponTemplateQueries; return Template; }
        ZHM3ItemTemplateWeapon* Template = nullptr;
        int WeaponTemplateQueries = 0;
    };

    class ItemControlTest : public Tests::EngineFixture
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
            Input = ZUniMemory::New<ItemInput>();
            SysInput::instance = Input;
            Actions = ZUniMemory::New<ZActionManager>();
            Actions->SetJoinControllers(false, -1);
            Action::instance = Actions;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 0x20000, 4096, 0x10000);
            Game = ZUniMemory::New<ZHM3GameData>();
            Game->m_pTotalWeaponPrims = Game->m_pUsedWeaponPrims = Game->m_pBigWeaponPrims = nullptr;
            Game->m_LevelControl = nullptr;
            Root = Geom<ZROOM>("Root");
            EngineData().m_pRoot = Root;
            Player = Geom<ItemPlayer>("Ground");
            Queue = ZUniMemory::New<ItemQueue>(Player);
            Player->m_pActionDispatcher = Queue;
            Player->BaseGeom()->SetParent(Root->BaseGeom());
            Player->m_bLeftDualWeaponUnequipInProgress = false;
            Player->m_bRightDualWeaponUnequipInProgress = false;
            Player->m_bControlUseOneAloneDisabled = false;
            Player->m_bFakeScopeMode = false;
            Player->m_pHumanShieldTarget = nullptr;
            Player->m_pDualWeaponsPickupItem = nullptr;
            Player->m_pLastPlaceBombGeom = nullptr;
            Player->m_SoundDef.m_iSoundDefinitionIndex = 0;
            Player->m_MaterialDef.m_iSoundDefinitionIndex = 0;
            Player->m_iAnimVariationFlags = 0;
            Player->m_CurrentStatus = Player->m_CurrentStatusExtended = 0;
            Camera = ZUniMemory::New<ZHM3Camera>();
            Camera->InitBaseConRout(&ZHM3Camera::ZHM3Camera_Producer.m_Data);
            Camera->m_pBaseGeom = Root;
            Player->m_pCameraControl = Camera;
            Player->m_pCameraControl->m_eActiveMode = eCameraMode_Console;
            Player->m_pCameraControl->m_aModeStack[0] = eCameraMode_Console;
            Template = Geom<ZHM3ItemTemplate>("Sausages");
            Template->m_eHM3ItemType = EHM3ItemType::eHM3Sausages;
            Template->m_eItemHands = IH_ONEHANDED;
            Template->m_eItemSize = eITEMSIZE_SMALL;
            Item = Geom<ControlItem>("Item");
            Item->Template = Template;
        }

        void TearDown() override
        {
            EngineData().m_pRoot = nullptr;
            auto* consoleStrafe = Player ? static_cast<ZHitman3ControlConsoleStrafe*>(Player->m_pControlConsoleStrafe) : nullptr;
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
        ItemMaterials MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        CConfiguration* Configuration = nullptr;
        ItemInput* Input = nullptr;
        ZActionManager* Actions = nullptr;
        ZHM3GameData* Game = nullptr;
        ZROOM* Root = nullptr;
        ItemPlayer* Player = nullptr;
        ItemQueue* Queue = nullptr;
        ZHM3Camera* Camera = nullptr;
        ZHM3ItemTemplate* Template = nullptr;
        ControlItem* Item = nullptr;
        ZGEOM* Geoms[16]{};
        int GeomCount = 0;
    };

    TEST_F(ItemControlTest, DropCallbackDetachesNormalizesAndPerformsPhysicalDropForEitherHand)
    {
        SysInterface().FrameTime.secs = 1024;
        Player->ProbeDrop = true;
        Player->DropItem = Item;
        for (auto* hand : {Player->GetLHand(), Player->GetRHand()})
        {
            hand->m_HandInfo.m_rItem = Item->GetRef();
            hand->m_HandInfo.m_bIKItemEnabled = true;
            hand->Enable(true);
            Player->DropSteps.clear();
            ZActionDropItem action(hand == Player->GetLHand() ? 9 : 10, Player, hand, nullptr);
            EXPECT_FALSE(action.CallBack());
            ASSERT_EQ(Player->DropSteps.size(), 2u);
            EXPECT_EQ(Player->DropSteps[0], 1);
            EXPECT_EQ(Player->DropSteps[1], 2);
            EXPECT_EQ(hand->GetItem(), nullptr);
        }
    }

    TEST_F(ItemControlTest, DropWithoutAnimationExecutesTheReleaseCallback)
    {
        Player->ProbeDrop = true;
        Player->DropItem = Item;
        auto* hand = Player->GetRHand();
        hand->m_HandInfo.m_rItem = Item->GetRef();
        hand->m_HandInfo.m_bIKItemEnabled = true;
        ZActionDropItem action(10, Player, hand, nullptr);
        EXPECT_FALSE(action.Execute());
        ASSERT_EQ(Player->DropSteps.size(), 2u);
        EXPECT_EQ(hand->GetItem(), nullptr);
    }

    TEST_F(ItemControlTest, SelectedOwnerlessGroundPickupQueuesRealHandActions)
    {
        ZMessageResolver::ResolveAll();
        Game->m_OSD = nullptr;
        Item->m_rItemOwner = 0;
        ASSERT_EQ(Item->GetItemOwner(), nullptr);
        SelectedAction selected(Item, AT_PICKUP);
        auto& control = static_cast<ZHM3ActionControl&>(*Player);
        control.m_pHitman = Player;
        control.m_eCurrentAction = control.GetActionEnumType(selected.m_eType, &selected, true);
        ASSERT_EQ(control.m_eCurrentAction, ePickup);
        // Native GUI dispatch falls back to OperateObject for pickup; it must
        // reach PickupItem -> ClassCommand -> real ControlPickup -> AddAction.
        if (!control.ActOnCurrentAction()) Player->OperateObject(&selected);
        EXPECT_EQ(Player->PickupPoseQueries, 1);
        EXPECT_EQ(Player->AssignedQueries, 1);
        ASSERT_EQ(Player->ActionCount, 2);
        EXPECT_EQ(Player->ActionIds[0], 3);
        EXPECT_EQ(Player->ActionRefs[0], Item->GetRef());
        EXPECT_EQ(Player->ActionIds[1], 5);
        EXPECT_EQ(Player->ActionRefs[1], 0u);
    }

    TEST_F(ItemControlTest, SelectedGroundPickupRetainsTemplateHandsAndHeightGates)
    {
        ZMessageResolver::ResolveAll();
        Game->m_OSD = nullptr;
        Item->m_rItemOwner = 0;
        SelectedAction selected(Item, AT_PICKUP);
        Template->m_eItemHands = IH_NONE;
        Player->OperateObject(&selected);
        EXPECT_EQ(Player->PickupPoseQueries, 0);
        EXPECT_EQ(Player->ActionCount, 0);
        Template->m_eItemHands = IH_ONEHANDED;
        Item->BaseGeom()->m_vPos.y = 200.0f; // PC uses a strict < 200 height gate.
        Player->OperateObject(&selected);
        EXPECT_EQ(Player->PickupPoseQueries, 1);
        EXPECT_EQ(Player->AssignedQueries, 0);
        EXPECT_EQ(Player->ActionCount, 0);
    }

    TEST_F(ItemControlTest, GroundPickupPermissionQueryDoesNotEnqueueActions)
    {
        ZMessageResolver::ResolveAll();
        Item->m_rItemOwner = 0;
        CCom request;
        request.SetVal("rItem", Item->GetRef(), CCOM_TYPE_GEOMREF);
        Player->ClassCommand(static_cast<ZMSGID>(ZLNKWHANDS::m_msgCanPickupItem), &request);
        int grey = -1;
        ASSERT_TRUE(request.GetVal("lGrey", &grey));
        EXPECT_EQ(grey, 0);
        EXPECT_EQ(Player->PickupPoseQueries, 1);
        EXPECT_EQ(Player->AssignedQueries, 0);
        EXPECT_EQ(Player->ActionCount, 0);
    }

    TEST_F(ItemControlTest, SelectedOpenCloseDoorDispatchesNativeCommandAndRefCopy)
    {
        auto* door = Geom<ActionDoorReceiver>("Door");
        SelectedAction selected(door, AT_OPENDOOR);
        auto& control = static_cast<ZHM3ActionControl&>(*Player);
        control.m_pHitman = Player;
        control.m_rHitman = Player->GetRef();
        control.m_pCurrentActionObject = door;
        const EActionType types[]{AT_OPENDOOR, AT_CLOSEDOOR};
        const ZMSGID messages[]{0x82F, 0x82A};
        for (int i = 0; i != 2; ++i)
        {
            control.m_eCurrentAction = control.GetActionEnumType(types[i], &selected, true);
            EXPECT_TRUE(control.ActOnCurrentAction());
            EXPECT_EQ(door->Calls, i + 1);
            EXPECT_EQ(door->Message, messages[i]);
            EXPECT_EQ(door->Picker, Player->GetRef());
            EXPECT_EQ(control.m_rHitman, Player->GetRef());
        }
    }

    TEST_F(ItemControlTest, PickupBusyGatePrecedesTheNonNullItemAssertion)
    {
        Queue->Blocked = 3;
        ZLNKWHANDS* base = Player;
        EXPECT_EQ(base->ControlPickup(nullptr), BP_NONE);
        EXPECT_EQ(Player->RightQueries, 0);
        EXPECT_EQ(Player->AssignedQueries, 0);
    }

    TEST_F(ItemControlTest, PickupSmallItemWithEmptyHandsUsesNativeLeftHideResult)
    {
        EXPECT_EQ(Player->ControlPickup(Item), BP_LEFT_HIDE);
        EXPECT_EQ(Player->AssignedQueries, 1);
        EXPECT_EQ(Player->ActionCount, 0);
    }

    TEST_F(ItemControlTest, PickupLargeOneHandItemUsesLeftHand)
    {
        Template->m_eItemSize = ITEMSIZE_LARGE;
        EXPECT_EQ(Player->ControlPickup(Item), BP_LEFT);
        EXPECT_EQ(Player->ActionCount, 0);
    }

    TEST_F(ItemControlTest, PickupSmallItemWithOnlyLeftHandOccupiedUsesRightHide)
    {
        Player->Left = Item;
        auto* pickup = Geom<ControlItem>("Pickup");
        pickup->Template = Template;
        EXPECT_EQ(Player->ControlPickup(pickup), BP_RIGHT_HIDE);
        EXPECT_EQ(Player->AssignedQueries, 2);
    }

    TEST_F(ItemControlTest, UseDisabledGateDoesNotInspectHandsOrTheActionQueue)
    {
        Player->m_bControlUseOneAloneDisabled = true;
        Player->ControlUseOneAlone(Item->GetRef());
        EXPECT_EQ(Queue->Queries, 0);
        EXPECT_EQ(Player->RightQueries, 0);
        EXPECT_EQ(Player->ActionCount, 0);
    }

    TEST_F(ItemControlTest, UseExcludedItemReturnsBeforeUnequippingHands)
    {
        Item->Type = EHM3ItemType::eHM3Key;
        Player->Right = Item;
        Player->ControlUseOneAlone(Item->GetRef());
        EXPECT_EQ(Player->ActionCount, 0);
    }

    TEST_F(ItemControlTest, UseWithEmptyHandsQueuesRightHandDraw)
    {
        Player->ControlUseOneAlone(Item->GetRef());
        ASSERT_EQ(Player->ActionCount, 1);
        EXPECT_EQ(Player->ActionIds[0], 8);
        EXPECT_EQ(Player->ActionRefs[0], Item->GetRef());
    }

    TEST_F(ItemControlTest, UseWithSmallRightItemQueuesHolsterBeforeDraw)
    {
        auto* held = Geom<ControlItem>("Held");
        held->Template = Template;
        Player->Right = held;
        Player->ControlUseOneAlone(Item->GetRef());
        ASSERT_EQ(Player->ActionCount, 2);
        EXPECT_EQ(Player->ActionIds[0], 6);
        EXPECT_EQ(Player->ActionIds[1], 8);
        EXPECT_EQ(Player->ActionRefs[1], Item->GetRef());
    }

    TEST_F(ItemControlTest, UseAlreadyHeldRightItemDoesNotQueueAnAction)
    {
        Player->Right = Item;
        Player->ControlUseOneAlone(Item->GetRef());
        EXPECT_EQ(Player->ActionCount, 0);
    }

    TEST_F(ItemControlTest, UseZeroReferenceHolstersRightHandWithoutDrawing)
    {
        Player->Right = Item;
        Player->ControlUseOneAlone(0);
        ASSERT_EQ(Player->ActionCount, 1);
        EXPECT_EQ(Player->ActionIds[0], 6);
    }

    TEST_F(ItemControlTest, DropQueuesTheMatchingHandAndRequestsZoneValidation)
    {
        Player->Left = Item;
        Player->m_bRequestZoneValidate = false;
        Player->ControlDrop(Item);
        ASSERT_EQ(Player->ActionCount, 1);
        EXPECT_EQ(Player->ActionIds[0], 9);
        EXPECT_EQ(Player->ActionRefs[0], 0u);
        EXPECT_TRUE(Player->m_bRequestZoneValidate);
        Player->Left = nullptr;
        Player->Right = Item;
        Player->ControlDrop(Item);
        ASSERT_EQ(Player->ActionCount, 2);
        EXPECT_EQ(Player->ActionIds[1], 10);
    }

    TEST_F(ItemControlTest, DropNullWhileDraggingReleasesBodyBeforeItemWork)
    {
        Player->m_CurrentStatus = 0x800u;
        Player->ControlDrop(nullptr);
        EXPECT_EQ(Player->BodyDrops, 1);
        EXPECT_EQ(Player->DroppedBody, nullptr);
        EXPECT_EQ(Player->ActionCount, 0);
    }

    TEST_F(ItemControlTest, DropUnheldItemStillNotifiesReleaseButDoesNotQueueDrop)
    {
        Player->m_bRequestZoneValidate = false;
        Player->ControlDrop(Item);
        EXPECT_TRUE(Player->m_bRequestZoneValidate);
        EXPECT_EQ(Player->ActionCount, 0);
    }

    TEST_F(ItemControlTest, AimWithoutWeaponClearsBothOutputs)
    {
        Animation::Header previous{};
        auto* recoil = &previous;
        uint32_t flags = 0xFFFFFFFFu;
        const ZLNKWHANDS* base = Player;
        EXPECT_EQ(base->GetAimAnim(&recoil, flags), nullptr);
        EXPECT_EQ(recoil, nullptr);
        EXPECT_EQ(flags, 0u);
    }

    TEST_F(ItemControlTest, HumanShieldAimReturnsSeparateHoldAndRecoilAndNativeFlag)
    {
        Animation::Header hold{}, recoilHeader{};
        Player->m_pHumanShieldTarget = Geom<ZHM3Actor>("Shield");
        Player->m_pAnimAimAnimHumanShield = &hold;
        Player->m_pAnimAimAnimHumanShieldRecoil = &recoilHeader;
        Animation::Header* recoil = nullptr;
        uint32_t flags = 0;
        const ZLNKWHANDS* base = Player;
        EXPECT_EQ(base->GetAimAnim(&recoil, flags), &hold);
        EXPECT_EQ(recoil, &recoilHeader);
        EXPECT_EQ(flags, 0x800000u);
    }

    TEST_F(ItemControlTest, AimInvalidHandlesFallBackThroughTheWeaponTemplateGetter)
    {
        auto* weaponTemplate = Geom<ZHM3ItemTemplateWeapon>("Rifle");
        weaponTemplate->m_eHM3ItemType = EHM3ItemType::eHM3Rifle_M14_01;
        weaponTemplate->m_eWeaponType = WT_RIFLE;
        weaponTemplate->m_1stPersonAimId.iIndex = -1;
        weaponTemplate->m_1stPersonRecoilId.iIndex = -1;
        auto* weapon = Geom<ControlWeapon>("Weapon");
        weapon->Template = weaponTemplate;
        Player->RightWeapon = weapon;
        Animation::Header previous{};
        auto* recoil = &previous;
        uint32_t flags = 0xFFFFFFFFu;
        EXPECT_EQ(Player->GetAimAnim(&recoil, flags), nullptr);
        EXPECT_EQ(recoil, nullptr);
        EXPECT_EQ(flags, 0u);
        EXPECT_EQ(weapon->WeaponTemplateQueries, 2);
    }

    TEST_F(ItemControlTest, DropBusyGatePreventsReleaseNotification)
    {
        Queue->Blocked = 3;
        Player->m_bRequestZoneValidate = false;
        Player->Left = Item;
        Player->ControlDrop(Item);
        EXPECT_FALSE(Player->m_bRequestZoneValidate);
        EXPECT_EQ(Player->ActionCount, 0);
        EXPECT_EQ(Player->LeftQueries, 0);
    }

    TEST_F(ItemControlTest, DontAnimateAttachersSignExtendsRatherThanNormalizingTheByte)
    {
        ZLNKWHANDS* base = Player;
        for (const int value : {0, 1, 2, 127, -1, -128})
        {
            Player->m_DontAnimateAttachers = static_cast<int8_t>(value);
            EXPECT_EQ(base->DontAnimateAttachers(), value);
        }
    }

    TEST_F(ItemControlTest, EmptyHandsDoesNotShortCircuitWhenRightHandIsBlocked)
    {
        Player->Right = Item;
        Player->Left = Item;
        Queue->Blocked = 10;
        ZLNKWHANDS* base = Player;
        base->EmptyHands();
        ASSERT_EQ(Player->ActionCount, 1);
        EXPECT_EQ(Player->ActionIds[0], 5);
    }
}
