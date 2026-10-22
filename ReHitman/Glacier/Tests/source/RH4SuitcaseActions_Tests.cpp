#include <BloodMoney/Game/Actions/ZHitmanActionPackUnpackSuitcase.h>
#include <BloodMoney/Game/Actions/ZHitmanActionPackUnpackRifle.h>
#include <BloodMoney/Game/Actions/ZHitmanItemPickupActions.h>
#include <BloodMoney/Game/Actions/ZHitmanActionThrowItem.h>
#include <BloodMoney/Game/Actions/ZHitmanFactoryNativeActions.h>
#include <BloodMoney/Game/Actions/ZHitmanNativeItemActions.h>
#include <BloodMoney/Game/CInventory.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/Items/ZHM3ItemAmmo.h>
#include <BloodMoney/Game/Items/ZHM3ItemContainer.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplate.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateAmmo.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateWeapon.h>
#include <BloodMoney/Game/Items/ZHM3ItemWeapon.h>
#include <BloodMoney/Engine/ZHM3Camera.h>
#include <BloodMoney/Game/Physics/CRigidBody.h>
#include <BloodMoney/Game/Items/ZHM3ItemTemplateContainer.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/Physics/SRigidBodyVelocity.h>
#include <Glacier/Physics/SExtendedImpactInfo.h>
#include <Glacier/Physics/ZOctreeCompiled.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/Prim/SPrimStrips.h>
#include <Glacier/Render/Prim/EPrimType.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/ZSTL/CObjectInfo.h>
#include <cstring>
#include <cmath>
#include <Glacier/Action/ActionInterface.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZLnkActionQueue.h>
#include <Glacier/IK/ZIKHAND.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <cstddef>
#include <typeinfo>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    template <typename T> struct RH4Saved
    {
        explicit RH4Saved(T& value) : Value(value), Previous(value) {}
        ~RH4Saved() { Value = Previous; }
        T& Value;
        T Previous;
    };
    struct RH4Materials
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};
        RH4Materials()
        {
            Root.m_MaterialDefinition.Offset = offsetof(RH4Materials, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(RH4Materials, Properties);
            Root.m_EnumDefinition.Offset = offsetof(RH4Materials, Enums);
            Root.m_StringDB.Offset = offsetof(RH4Materials, Strings);
            Root.m_MaterialData.Offset = offsetof(RH4Materials, Data);
        }
    };
    class RH4Input final : public ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };
    class RH4Queue final : public ZLnkActionQueue
    {
    public:
        using ZLnkActionQueue::ZLnkActionQueue;
        bool CheckActionQueueForId(uint32_t id) override { return Blocked && id == Blocked; }
        uint32_t Blocked = 0;
    };
    class RH4Player final : public ZHitman3
    {
    public:
        using ZHitman3::ZHitman3;
        uint32_t CurrentLnkActionId() const override { return Busy; }
        bool IsInCutsequence() override { return Cutscene; }
        bool IsInElevator() const override { return Elevator; }
        bool IsFirstPersonCamera() const override { return false; }
        void DisableControls(bool) override { ++Disables; }
        void EnableControls() override { ++Enables; }
        ZItem* GetRHandItem() const override { return Right; }
        ZItem* GetLHandItem() const override { return Left; }
        ZItemWeapon* GetRHandWeapon() const override { ++RightWeaponQueries; return geom_cast<ZItemWeapon>(Right); }
        ZItemWeapon* GetLHandWeapon() const override { return geom_cast<ZItemWeapon>(Left); }
        ZREF AttachRHandItem(ZREF ref) override { Right = static_cast<ZItem*>(ZGEOM::RefToPtr(ref)); ++RightAttachments; return ref; }
        ZREF AttachLHandItem(ZREF ref) override { Left = static_cast<ZItem*>(ZGEOM::RefToPtr(ref)); ++LeftAttachments; return ref; }
        void ForceRHandItem(ZItem* item, bool force) override { EXPECT_TRUE(force); Right = item; ++RightForces; }
        void ForceLHandItem(ZItem* item, bool force) override { EXPECT_TRUE(force); Left = item; ++LeftForces; }
        bool RunLnkAction(ZLnkAction* action) override { EXPECT_EQ(Captured, nullptr); Captured = action; return true; }
        void AddAction(int id, ZREF reference) override { LastId = id; LastRef = reference; ++ActionsAdded; }
        void GetRootCenter(ZMat3x3& matrix, ZVector3& position) const override
        {
            if (!PhysicsPose) return ZHitman3::GetRootCenter(matrix, position);
            matrix.Reset(); position = ZVector3(0.0f, 100.0f, 0.0f);
        }
        bool GetIKBoneMatPos(int bone, ZMat3x3& matrix, ZVector3& position) const override
        {
            if (!PhysicsPose) return ZHitman3::GetIKBoneMatPos(bone, matrix, position);
            PhysicsBoneNr = bone;
            matrix = PhysicsBoneMatrix; position = PhysicsBonePosition; return true;
        }
        int32_t GetBoneNrFromId(uint8_t id) const override
        {
            if (!PhysicsPose) return ZHitman3::GetBoneNrFromId(id);
            PhysicsBoneId = id;
            return 7;
        }
        ZMat3x3 PhysicsBoneMatrix{0, 0, 1, 0, 1, 0, 1, 0, 0};
        ZVector3 PhysicsBonePosition{0.0f, 100.0f, 0.0f};
        mutable int PhysicsBoneNr = -1;
        mutable uint8_t PhysicsBoneId = 0;
        bool PhysicsPose = false;
        uint32_t Busy = 0;
        bool Cutscene = false, Elevator = false;
        ZItem* Right = nullptr;
        ZItem* Left = nullptr;
        ZLnkAction* Captured = nullptr;
        int Disables = 0, Enables = 0, RightAttachments = 0, LeftAttachments = 0;
        int RightForces = 0, LeftForces = 0, ActionsAdded = 0, LastId = 0;
        mutable int RightWeaponQueries = 0;
        ZREF LastRef = 0;
    };
    class RH4Room final : public ZROOM
    {
    public:
        using ZROOM::ZROOM;
        bool ChkLineColi(COLI*, eGlobalTreeType, int32_t, int32_t, bool, bool) override { ++Probes; return false; }
        int Probes = 0;
    };
    template <typename Base> class RH4Item : public Base
    {
    public:
        using Base::Base;
        ZItemTemplate* GetItemTemplate() override { return Template; }
        ZGEOM* GetItemOwner() const override { return Owner; }
        void SetItemOwner(uint32_t owner, ZGROUP*, bool, bool) override { Owner = ZGEOM::RefToPtr(owner); ++OwnerChanges; }
        bool SetState(ITEMSTATE state, CCom*) override { State = state; ++States; return true; }
        void FreeEvent(const char*) override { ++FreedEvents; }
        ZEventBase* FindEvent(const char*) const override { return nullptr; }
        void OnMoving() override { ++Moving; }
        ZItemTemplate* Template = nullptr;
        ZGEOM* Owner = nullptr;
        ITEMSTATE State = eIS_NORMAL;
        int States = 0, OwnerChanges = 0, FreedEvents = 0, Moving = 0;
    };
    // Force the native bounding-box fallback without installing a render/mesh service.
    // The body, constraints, velocity messages and frame integration remain real.
    class RH4PhysicsItem final : public RH4Item<ZItem>
    {
    public:
        using RH4Item::RH4Item;
        void RecurGetNext(ZBaseGeom** geom) override { *geom = nullptr; }
        void GetItemRootTM(float* matrix, float* position) override
        {
            ZMat3x3 root; ZVector3 pos; GetRootTM(root, pos);
            mcpy(matrix, root.data); vcpy(position, pos.Get());
        }
    };
    class RH4PlacementItem final : public ZItem
    {
    public:
        using ZItem::ZItem;
        void Place(const ZMat3x3& matrix, const ZVector3& position) override
        {
            ++Placements;
            RequestedMatrix = matrix;
            RequestedPosition = position;
            if (ApplyPlacement) ZItem::Place(matrix, position);
        }
        void SetMatPos(const ZMat3x3& matrix, const ZVector3& position) override
        {
            ++Sets;
            ZItem::SetMatPos(matrix, position);
        }
        void GetItemRootTM(float*, float*) override { ++RootReads; }
        bool ApplyPlacement = true;
        int Placements = 0, Sets = 0, RootReads = 0;
        ZMat3x3 RequestedMatrix;
        ZVector3 RequestedPosition;
    };
    class RH4EmptyCollision final : public ZCollisionWintel
    {
    public:
        RH4EmptyCollision() : ZCollisionWintel(false) {}
        bool GetStripsInsideBox(uint32_t* count, char*, uint32_t, const float*, const float*,
            const float*, uint32_t, bool, bool, bool, eGlobalTreeType) override
        {
            *count = 0;
            return false;
        }
    };
    using RH4PlainItem = RH4Item<ZItem>;
    class RH4Case final : public RH4Item<ZHM3ItemContainer>
    {
    public:
        using RH4Item::RH4Item;
        void InsertItem(ZREF item, bool immediate) override { Inserted = item; Immediate = immediate; ++Inserts; }
        void RemoveItem(ZREF item) override { Removed = item; ++Removes; }
        ZREF Inserted = 0, Removed = 0;
        bool Immediate = false;
        int Inserts = 0, Removes = 0;
    };
    class RH4Weapon final : public RH4Item<ZHM3ItemWeapon>
    {
    public:
        using RH4Item::RH4Item;
        ZItemTemplateWeapon* GetWeaponTemplate() override { return static_cast<ZItemTemplateWeapon*>(Template); }
        int GetProjectilesInMagazine() override { return Ammo; }
        void SetProjectilesInMagazine(int count) override { Ammo = count; }
        int Ammo = 0;
    };
    class RH4WeaponTemplate final : public ZHM3ItemTemplateWeapon
    {
    public:
        using ZHM3ItemTemplateWeapon::ZHM3ItemTemplateWeapon;
        EHM3ItemType GetHM3ItemType() override { return Type; }
        bool CanHaveMagazines() override { return true; }
        ZItemTemplateAmmo* GetAmmoTemplate(int) override { return AmmoTemplate; }
        EHM3ItemType Type = EHM3ItemType::eHM3CustomHardballer;
        ZItemTemplateAmmo* AmmoTemplate = nullptr;
    };
    class RH4Inventory final : public Hitman::CInventory
    {
    public:
        ZREF GetItemFromItemTemplate(ZItemTemplate*, bool) override { return AmmoRef; }
        ZREF AmmoRef = 0;
    };
    class RH4Scene final : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        void MakeInactive() override { ++Deactivations; }
        int Deactivations = 0;
    };

    class RH4SuitcaseActionsTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers()) Resolvers.push_back({&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 0;
            SysInterface().m_fRealTime.secs = 0;
            SysInterface().m_bUseGameController = false;
            PreviousConfiguration = SysInterface().m_pConfiguration;
            { RH4Saved<bool> saved(CConfiguration::m_bInitConfig); CConfiguration::m_bInitConfig = false;
              Configuration = ZUniMemory::New<CConfiguration>(); }
            SysInterface().m_pConfiguration = Configuration;
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            Input = ZUniMemory::New<RH4Input>(); SysInput::instance = Input;
            Actions = ZUniMemory::New<ZActionManager>(); Actions->SetJoinControllers(false, -1); Action::instance = Actions;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 64, 0x40000, 4096, 0x10000);
            Game = ZUniMemory::New<ZHM3GameData>(); g_pGameData = Game;
            Game->m_pTotalWeaponPrims = Game->m_pUsedWeaponPrims = Game->m_pBigWeaponPrims = nullptr;
            Game->m_LevelControl = nullptr;
            Root = Geom<RH4Room>("Root"); EngineData().m_pRoot = Root;
            Player = Geom<RH4Player>("Ground"); Game->m_Hitman3 = Player;
            Player->BaseGeom()->SetParent(Root->BaseGeom());
            Player->m_pActionDispatcher = ZUniMemory::New<RH4Queue>(Player);
            Queue = static_cast<RH4Queue*>(Player->m_pActionDispatcher);
            Game->m_OSD = nullptr;
            Player->m_CurrentStatus = Player->m_CurrentStatusExtended = 0;
            Player->m_bLeftDualWeaponUnequipInProgress = Player->m_bRightDualWeaponUnequipInProgress = false;
            Player->m_pDualWeaponsPickupItem = nullptr;
            Player->m_bIsInWater = Player->m_bHMIsOnTopOfElevator = false;
            Player->m_iOnFirstPersonModeForceThirdPersonModeCount = 0;
            Camera = ZUniMemory::New<ZHM3Camera>();
            Camera->InitBaseConRout(&ZHM3Camera::ZHM3Camera_Producer.m_Data);
            Camera->m_pBaseGeom = Root;
            Player->m_pCameraControl = Camera;
            Player->m_pCameraControl->m_eActiveMode = eCameraMode_None;
            for (auto& mode : Player->m_pCameraControl->m_aModeStack) mode = eCameraMode_None;
            Player->m_pCameraControl->m_dwSnapFlags = 0;
            Player->m_pCameraControl->m_bIsActive = false;
            Player->m_pCameraControl->m_pActiveSubCamera = nullptr;
            Template = Geom<ZHM3ItemTemplate>("Sausages");
            Template->m_eHM3ItemType = EHM3ItemType::eHM3Sausages;
            Template->m_eItemHands = IH_ONEHANDED; Template->m_eItemSize = eITEMSIZE_SMALL;
            Item = Geom<RH4PlainItem>("Item"); Item->Template = Template;
            Case = Geom<RH4Case>("Case"); Case->Template = Template;
            Scene = Geom<RH4Scene>("Scene");
            Master = Geom<RH4WeaponTemplate>("Master"); Master->BaseGeom()->SetParent(Root->BaseGeom());
            PickupTemplate = Geom<RH4WeaponTemplate>("PickupTemplate");
            PickupTemplate->Type = EHM3ItemType::eHM3CustomHardballerPickup;
            Master->m_eItemSize = PickupTemplate->m_eItemSize = eITEMSIZE_SMALL;
            Master->m_eItemHands = PickupTemplate->m_eItemHands = IH_ONEHANDED;
            auto* ammoTemplate = Geom<ZHM3ItemTemplateAmmo>("AmmoTemplate");
            Master->AmmoTemplate = PickupTemplate->AmmoTemplate = ammoTemplate;
            Right = Geom<RH4Weapon>("Right"); Left = Geom<RH4Weapon>("Left"); Pickup = Geom<RH4Weapon>("Pickup");
            Right->Template = Left->Template = Master; Pickup->Template = PickupTemplate;
            Ammo = Geom<ZHM3ItemAmmo>("Ammo");
            Inventory = ZUniMemory::New<RH4Inventory>();
            Inventory->InitBaseConRout(&CInventory::CInventory_Producer.m_Data);
            Inventory->AmmoRef = Ammo->GetRef();
            Player->m_pInventoryEvent = Inventory;
            Player->m_pWeaponsGroup = Master;
            Root->Probes = 0;
            SDualWeapons pair{Master, Right, Left, 0, 0}; Player->m_DualWeaponsTemplateList.Add(&pair);
        }
        void TearDown() override
        {
            ClearCaptured();
            if (PhysicsItem)
            {
                PhysicsItem->FreeEvents();
                PhysicsItem->m_pGroupFirst = PhysicsItem->m_pGroupLast = nullptr;
                PhysicsItem->m_NrAttachGeom = 0;
            }
            auto* consoleStrafe = Player ? static_cast<ZHitman3ControlConsoleStrafe*>(Player->m_pControlConsoleStrafe) : nullptr;
            ZUniMemory::Delete(Inventory);
            Camera->m_pBaseGeom = nullptr;
            Player->m_pCameraControl = nullptr;
            ZUniMemory::Delete(Camera);
            for (int i = GeomCount - 1; i >= 0; --i)
            {
                auto* base = Geoms[i]->BaseGeom(); base->SetParent(nullptr); base->SetPrev(nullptr); base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u; ZUniMemory::Delete(Geoms[i]); base->m_pExtraGeom = nullptr; base->~ZBaseGeom();
            }
            ZUniMemory::Delete(consoleStrafe); EngineData().m_pRoot = nullptr;
            ZUniMemory::Delete(Game); ZUniMemory::Delete(Actions); ZUniMemory::Delete(Input);
            SysInterface().m_pConfiguration = PreviousConfiguration; ZUniMemory::Delete(Configuration);
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers) saved.Resolver->m_MessageID = saved.Id;
        }
        template <typename T> T* Geom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* object = ZUniMemory::New<T>(name, base); base->m_mMat.Reset(); base->m_vPos = ZVector3(0.0f);
            Geoms[GeomCount++] = object; return object;
        }
        void ClearCaptured() { if (Player && Player->Captured) { ZUniMemory::Delete(Player->Captured); Player->Captured = nullptr; } }
        RH4PhysicsItem* MakePhysicsItem()
        {
            Player->PhysicsPose = true;
            PhysicsItem = Geom<RH4PhysicsItem>("DroppedWeapon");
            PhysicsItem->Template = Template;
            // PC 0x433B40 intentionally ignores SetRootTM on a parentless sentinel.
            // A dropped scene item must have a parent for Move to publish its particle pose.
            PhysicsItem->BaseGeom()->SetParent(Root->BaseGeom());
            PhysicsItem->BaseGeom()->m_vPos = ZVector3(0.0f, 100.0f, 0.0f);
            PhysicsItem->BaseGeom()->m_vCen = ZVector3(0.0f);
            PhysicsItem->BaseGeom()->m_vSize = ZVector3(2.0f, 3.0f, 4.0f);
            auto* shape = Geom<ZSTDOBJ>("DropShape");
            shape->BaseGeom()->m_vCen = ZVector3(0.0f);
            shape->BaseGeom()->m_vSize = ZVector3(2.0f, 3.0f, 4.0f);
            shape->BaseGeom()->SetParent(PhysicsItem->BaseGeom());
            PhysicsItem->m_pGroupFirst = PhysicsItem->m_pGroupLast = shape->BaseGeom();
            PhysicsItem->m_NrAttachGeom = 1;
            ZMessageResolver::ResolveAll();
            return PhysicsItem;
        }
        RH4PlacementItem* MakeHandPlacementItem()
        {
            Player->PhysicsPose = true;
            Player->PhysicsBoneMatrix = ZMat3x3(0, -1, 0, 0, 0, 1, 1, 0, 0);
            Player->PhysicsBonePosition = ZVector3(2.0f, 3.0f, 5.0f);
            Root->BaseGeom()->m_vPos = ZVector3(1000.0f, 2000.0f, 3000.0f);
            Player->BaseGeom()->m_mMat = ZMat3x3(0, 0, 1, -1, 0, 0, 0, 1, 0);
            Player->BaseGeom()->m_vPos = ZVector3(10.0f, 20.0f, 30.0f);
            auto* parent = Geom<ZGROUP>("PlacementParent");
            // PC GetLocalMatPos deliberately skips a parentless root sentinel.
            parent->BaseGeom()->SetParent(Root->BaseGeom());
            parent->BaseGeom()->m_mMat = ZMat3x3(1, 0, 0, 0, 1, 0, 0, 0, -1);
            parent->BaseGeom()->m_vPos = ZVector3(-40.0f, 50.0f, 60.0f);
            auto* item = Geom<RH4PlacementItem>("PlacementItem");
            item->BaseGeom()->SetParent(parent->BaseGeom());
            return item;
        }
        void SetThrowHeaders()
        {
            Player->m_pAnimThrow = &Headers[0]; Player->m_pAnimThrowLow = &Headers[1];
            Player->m_pAnimThrowTighten = &Headers[2]; Player->m_pAnimThrowTightenBigRightHand = &Headers[3];
            Player->m_pAnimThrowSuitcase = &Headers[4]; Player->m_pAnimThrowSuitcaseTighten = &Headers[5];
            Player->m_pAnimKnifeThrowTighten = &Headers[6];
        }
        struct ResolverState { ZMessageResolver* Resolver; uint32_t Id; };
        stlp::vector<ResolverState> Resolvers;
        RH4Saved<ZGeomBuffer*> SavedBuffer{ZGeomBuffer::m_Instance};
        RH4Saved<ZEventBuffer*> SavedEvents{ZEventBuffer::m_Instance};
        RH4Saved<ZGeomEventListBuffers*> SavedLists{ZGeomEventList::m_pGeomEventListBuffers};
        RH4Saved<uint32_t> SavedDeleteType{ZGeomBuffer::m_lDeleteGeomType};
        RH4Saved<const char*> SavedName{g_pGeomName}; RH4Saved<ZBaseGeom*> SavedBase{g_pBaseGeom};
        RH4Saved<ZGameData*> SavedGame{g_pGameData}; RH4Saved<SysInput::ZInterface*> SavedInput{SysInput::instance};
        RH4Saved<ZActionManager*> SavedActions{Action::instance};
        RH4Saved<BS_Runtime::ZMaterialDescriptionDB*> SavedMaterials{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        RH4Saved<TScenePropertyID> SavedDust{ZIKLNKOBJ::ContactDepris};
        RH4Saved<TAudioPropertyID> SavedContact{ZLNKWHANDS::m_MaterialProperty_SoundContact};
        RH4Saved<TAudioPropertyID> SavedMaterial{ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        RH4Saved<ZMSGID> SavedCutSequence{ZLNKWHANDS::s_msgCutSequenceEnd};
        RH4Saved<bool> SavedStaticAnims{ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS};
        RH4Materials MaterialStream; BS_Runtime::ZMaterialDescriptionDB Materials;
        CConfiguration* PreviousConfiguration = nullptr; CConfiguration* Configuration = nullptr;
        RH4Input* Input = nullptr; ZActionManager* Actions = nullptr; ZHM3GameData* Game = nullptr;
        RH4Room* Root = nullptr; RH4Player* Player = nullptr; RH4Queue* Queue = nullptr;
        ZHM3Camera* Camera = nullptr;
        ZHM3ItemTemplate* Template = nullptr; RH4PlainItem* Item = nullptr; RH4Case* Case = nullptr; RH4Scene* Scene = nullptr;
        RH4WeaponTemplate* Master = nullptr; RH4WeaponTemplate* PickupTemplate = nullptr;
        RH4Weapon* Right = nullptr; RH4Weapon* Left = nullptr; RH4Weapon* Pickup = nullptr;
        ZHM3ItemAmmo* Ammo = nullptr; RH4Inventory* Inventory = nullptr;
        RH4PhysicsItem* PhysicsItem = nullptr;
        RH4Saved<TAudioPropertyID> SavedRigidSound{CRigidBody::m_MaterialProperty_SoundMaterial};
        Animation::Header Headers[7]{};
        ZGEOM* Geoms[32]{}; int GeomCount = 0;
    };

    TEST_F(RH4SuitcaseActionsTest, ItemPlaceTransformsMainOffsetThenCallsVirtualLocalSetter)
    {
        auto* item = Geom<RH4PlacementItem>("OffsetItem");
        auto* main = Geom<ZGROUP>("OffsetMain");
        main->BaseGeom()->m_mMat = ZMat3x3(0, 0, 1, -1, 0, 0, 0, 1, 0);
        main->BaseGeom()->m_vPos = ZVector3(2.0f, 3.0f, 5.0f);
        item->SetMain(main->GetRef());
        const ZMat3x3 requested(0, -1, 0, 0, 0, 1, 1, 0, 0);
        const ZVector3 position(101.0f, 203.0f, 307.0f);
        item->Place(requested, position);
        EXPECT_EQ(item->Sets, 1);
        EXPECT_EQ(item->RootReads, 0);
        // Independent signed-permutation golden: inverse(main Rz) * requested Rx.
        EXPECT_EQ(item->BaseGeom()->m_mMat, ZMat3x3(0, -1, 0, 1, 0, 0, 0, 0, -1));
        EXPECT_EQ(item->BaseGeom()->m_vPos, ZVector3(98.0f, 208.0f, 309.0f));
        EXPECT_EQ(position, ZVector3(101.0f, 203.0f, 307.0f));
        EXPECT_EQ(requested, ZMat3x3(0, -1, 0, 0, 0, 1, 1, 0, 0));
    }

    TEST_F(RH4SuitcaseActionsTest, ItemPlaceWithoutMainDoesNotReadOrWriteItemTransform)
    {
        auto* item = Geom<RH4PlacementItem>("NoMainItem");
        item->BaseGeom()->m_vPos = ZVector3(17.0f, 19.0f, 23.0f);
        const ZMat3x3 before = item->BaseGeom()->m_mMat;
        ZMat3x3 requested; requested.Reset();
        item->Place(requested, ZVector3(101.0f, 203.0f, 307.0f));
        EXPECT_EQ(item->Sets, 0);
        EXPECT_EQ(item->RootReads, 0);
        EXPECT_EQ(item->BaseGeom()->m_mMat, before);
        EXPECT_EQ(item->BaseGeom()->m_vPos, ZVector3(17.0f, 19.0f, 23.0f));
    }

    TEST_F(RH4SuitcaseActionsTest, HandPlaceItemReusesBonePoseThroughRootAndParentLocalConversions)
    {
        auto* item = MakeHandPlacementItem();
        item->ApplyPlacement = false; // Observe Place's parent-local input independently.
        ZIKHAND hand(32);
        hand.m_vItemOffset = ZVector3(7.0f, 11.0f, 13.0f);
        hand.PlaceItem(Player, item);
        EXPECT_EQ(Player->PhysicsBoneId, 32);
        EXPECT_EQ(Player->PhysicsBoneNr, 7);
        EXPECT_EQ(item->Placements, 1);
        // Bone world position (1007,2022,3035) -> parent local (-2975,1972,1047),
        // then offset (-11,7,13). Golden values do not call shared math helpers.
        EXPECT_EQ(item->RequestedMatrix, ZMat3x3(0, 0, 1, -1, 0, 0, 0, 1, 0));
        EXPECT_EQ(item->RequestedPosition, ZVector3(-2986.0f, 1979.0f, 1060.0f));
    }

    TEST_F(RH4SuitcaseActionsTest, HandPlaceItemParentlessGroupRetainsWorldPoseAsPCRequires)
    {
        auto* item = MakeHandPlacementItem();
        item->BaseGeom()->ParentGroup()->BaseGeom()->SetParent(nullptr);
        item->ApplyPlacement = false;
        ZIKHAND hand(32);
        hand.m_vItemOffset = ZVector3(7.0f, 11.0f, 13.0f);
        hand.PlaceItem(Player, item);
        EXPECT_EQ(item->Placements, 1);
        EXPECT_EQ(item->RequestedMatrix, ZMat3x3(1, 0, 0, 0, 0, 1, 0, 1, 0));
        EXPECT_EQ(item->RequestedPosition, ZVector3(1020.0f, 2029.0f, 3046.0f));
    }

    TEST_F(RH4SuitcaseActionsTest, HandPlaceItemWithMainCommitsCorrectParentLocalTransform)
    {
        auto* item = MakeHandPlacementItem();
        auto* main = Geom<ZGROUP>("HandPlacementMain");
        main->BaseGeom()->m_mMat = ZMat3x3(0, 0, 1, -1, 0, 0, 0, 1, 0);
        main->BaseGeom()->m_vPos = ZVector3(2.0f, 3.0f, 5.0f);
        item->SetMain(main->GetRef());
        ZIKHAND hand(31);
        hand.m_vItemOffset = ZVector3(7.0f, 11.0f, 13.0f);
        hand.PlaceItem(Player, item);
        EXPECT_EQ(Player->PhysicsBoneId, 31);
        EXPECT_EQ(Player->PhysicsBoneNr, 7);
        EXPECT_EQ(item->Placements, 1);
        EXPECT_EQ(item->Sets, 1);
        EXPECT_EQ(item->RootReads, 0);
        ZMat3x3 identity; identity.Reset();
        EXPECT_EQ(item->BaseGeom()->m_mMat, identity);
        EXPECT_EQ(item->BaseGeom()->m_vPos, ZVector3(-2988.0f, 1976.0f, 1055.0f));
    }

    TEST_F(RH4SuitcaseActionsTest, RigidBodyFactoryExposesBothNativeAliasesAndCommandCases)
    {
        for (const char* name : {"ZGEOM_QRigidBody", "QRigidBody"})
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            ASSERT_NE(event, nullptr);
            EXPECT_NE(dynamic_cast<CRigidBody*>(event), nullptr);
            EXPECT_STREQ(event->EventName(), "QRigidBody");
            EXPECT_EQ(event->m_lRoutCases, 0x30u);
            EXPECT_EQ(event->GetRoutClassInfo()->m_lSize, sizeof(CRigidBody));
            event->Delete();
        }
    }

    TEST_F(RH4SuitcaseActionsTest, RigidBodyPostInitBuildsRealParticlesFromChildBounds)
    {
        auto* item = MakePhysicsItem();
        RH4Saved<ZEventBase::EStatus> status(ZEventBase::m_DefaultStatus);
        ZEventBase::m_DefaultStatus = ZEventBase::STATUS_OK;
        auto* body = dynamic_cast<CRigidBody*>(item->AddEvent("ZGEOM_QRigidBody"));
        ASSERT_NE(body, nullptr);
        EXPECT_EQ(body->m_nNumVertices, 8u);
        EXPECT_NE(body->m_pVertexReps, nullptr);
        EXPECT_EQ(body->m_Particles.m_iNumConstraints, 6);
        EXPECT_TRUE(body->Activated());
        EXPECT_EQ(body->m_Status & 2, 0);
        EXPECT_EQ(body->m_lRoutCases & 0x10, 0u); // Init suspends frames until launch.
        EXPECT_EQ(item->ZGEOM::FindEvent("QRigidBody"), body);
        EXPECT_EQ(body->ZEventBase::m_Status, ZEventBase::STATUS_OK);
    }

    TEST_F(RH4SuitcaseActionsTest, RigidBodyBoundsIgnoreExtraGroupChildrenInsteadOfTreatingThemAsStdObjs)
    {
        auto* item = MakePhysicsItem();
        auto* group = Geom<ZGROUP>("NotABodyMesh");
        group->BaseGeom()->m_vCen = ZVector3(1000.0f);
        group->BaseGeom()->m_vSize = ZVector3(500.0f);
        group->BaseGeom()->SetParent(item->BaseGeom());
        group->BaseGeom()->SetPrev(item->m_pGroupLast);
        item->m_pGroupLast->SetNext(group->BaseGeom());
        item->m_pGroupLast = group->BaseGeom();
        item->m_NrAttachGeom = 2;
        RH4Saved<ZEventBase::EStatus> status(ZEventBase::m_DefaultStatus);
        ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
        auto* body = dynamic_cast<CRigidBody*>(item->AddEvent("ZGEOM_QRigidBody"));
        ASSERT_NE(body, nullptr);
        ZVector3 vertices[CRigidBody::kMaxVertices];
        ASSERT_EQ(body->GetVertices(vertices, true), 8u);
        for (int i = 0; i < 8; ++i)
        {
            EXPECT_FLOAT_EQ(std::fabs(vertices[i].x), 2.0f);
            EXPECT_FLOAT_EQ(std::fabs(vertices[i].y), 3.0f);
            EXPECT_FLOAT_EQ(std::fabs(vertices[i].z), 4.0f);
        }
    }

    TEST_F(RH4SuitcaseActionsTest, PerformDropCreatesAndSchedulesRealRigidBody)
    {
        auto* item = MakePhysicsItem();
        Template->m_bSendImpactEvent = true;
        RH4Saved<ZEventBase::EStatus> status(ZEventBase::m_DefaultStatus);
        ZEventBase::m_DefaultStatus = ZEventBase::STATUS_OK;
        RH4Saved<ZCollisionBase*> collision(ZCollisionBase::s_pCollisionBase);
        RH4EmptyCollision empty;
        ZCollisionBase::s_pCollisionBase = &empty;
        Player->PerformDrop(item, true, false);
        auto* body = dynamic_cast<CRigidBody*>(item->ZGEOM::FindEvent("QRigidBody"));
        ASSERT_NE(body, nullptr);
        EXPECT_EQ(body->m_Status & 3, 3);
        EXPECT_NE(body->m_lRoutCases & 0x10, 0u);
        EXPECT_NE(body->m_lEventLists & 0x10, 0u);
        EXPECT_EQ(item->Moving, 1);
        EXPECT_FALSE(body->m_bDoNotAddSoundEvent);
        EXPECT_EQ(body->m_rMaterial, Template->GetMaterial());
        ZMat3x3 matrix; ZVector3 before, after;
        item->GetRootTM(matrix, before);
        SysInterface().DeltaFrameTime = 0.02f;
        body->Call(0x10, nullptr, 0);
        item->GetRootTM(matrix, after);
        EXPECT_LT(after.y, before.y); // Real FrameUpdate/Move/constraints, not a transform shim.
        EXPECT_TRUE(std::isfinite(after.x) && std::isfinite(after.y) && std::isfinite(after.z));
        // The empty-world service does not inspect or repair SetBox's arguments.
        // Check the real box retained by Move, catching center/extent reversal.
        EXPECT_NEAR(empty.m_CollisionBox.m_vBoxPosition.y, before.y, 5.0f);
        EXPECT_GT(empty.m_CollisionBox.m_vBoxDimensions.y, 0.0f);
        EXPECT_LT(empty.m_CollisionBox.m_vBoxDimensions.y, 10.0f);
    }

    TEST_F(RH4SuitcaseActionsTest, RigidBodyCollisionProjectsRealVerticesOutOfFloorGeometry)
    {
        auto* item = MakePhysicsItem();
        item->BaseGeom()->m_vPos = ZVector3(-9000.0f, -528.0f, 420.0f);
        RH4Saved<ZEventBase::EStatus> status(ZEventBase::m_DefaultStatus);
        ZEventBase::m_DefaultStatus = ZEventBase::STATUS_OK;
        auto* body = dynamic_cast<CRigidBody*>(item->AddEvent("ZGEOM_QRigidBody"));
        ASSERT_NE(body, nullptr);
        ASSERT_EQ(body->m_nNumVertices, 8u);
        RH4Saved<ZCollisionBase*> savedCollision(ZCollisionBase::s_pCollisionBase);
        ZCollisionWintel collision(false);
        ZCollisionBase::s_pCollisionBase = &collision;
        RH4Saved savedSound(SysInterface().m_pSoundDll);
        SysInterface().m_pSoundDll = nullptr;
        body->m_bDoNotAddSoundEvent = true;

        // Real serialized geometry and production box intersection/face response;
        // no callback supplies a hit or a corrected particle position.
        alignas(float) char geometry[sizeof(ZRawStrip) + 9 * sizeof(float)] {};
        ZRawStrip header {};
        header.m_lLength = 3;
        header.m_pBaseGeom = Root->BaseGeom();
        const float floor[3][3] = {
            {-100.0f, 0.0f, -100.0f}, {100.0f, 0.0f, -100.0f}, {0.0f, 0.0f, 100.0f}
        };
        std::memcpy(geometry, &header, sizeof(header));
        std::memcpy(geometry + sizeof(header), floor, sizeof(floor));
        ZCollisionBox box;
        ZMat3x3 identity; identity.Reset();
        box.SetBox(identity, ZVector3(-9000.0f, -532.0f, 420.0f), ZVector3(100.0f));
        box.SetMemBuffer(geometry, sizeof(geometry));
        box.m_lNrStrips = 1;
        for (int i = 1; i <= 4; ++i)
        {
            ZVector3 position;
            body->m_Particles.GetParticlePos(i, position);
            position.y -= 2.0f; // Bottom vertices sweep from one unit above to one below the floor.
            body->m_Particles.SetParticleValues(i, position, ZVector3(0.0f, -2.0f, 0.0f));
        }
        const auto lowestVertex = [&]()
        {
            ZVector3 particles[4];
            for (int i = 0; i < 4; ++i) body->m_Particles.GetParticlePos(i + 1, particles[i]);
            float minimum = 1.0e10f;
            for (uint32_t i = 0; i < body->m_nNumVertices; ++i)
            {
                float y = 0.0f;
                for (int j = 0; j < 4; ++j) y += particles[j].y * body->m_pVertexReps[i].c[j];
                if (y < minimum) minimum = y;
            }
            return minimum;
        };
        ASSERT_LT(lowestVertex(), -532.5f);
        for (int i = 0; i < 4; ++i)
        {
            body->m_Particles.ProjectConstraints2(4);
            body->CheckCollision4a(&box);
        }
        body->CheckCollision4b(&box);
        EXPECT_GE(lowestVertex(), -532.05f);
        EXPECT_EQ(body->m_pHitAnything, Root->BaseGeom());
        EXPECT_EQ(body->m_iColiMaterialDescId, 1u);
    }

    TEST_F(RH4SuitcaseActionsTest, RigidBodyMoveGathersPackedFloorThroughRealCompiledTrees)
    {
        struct TreeHeader { uint32_t ObjectsOffset; ZVector3 Origin; float Scale; };
        struct RoomMetadata
        {
            uint32_t AxisAligned; ZMat3x3 Matrix; ZVector3 Center, Unused, Size;
            ZREF Room, Geometry;
        };
        struct RoomTreeData
        {
            TreeHeader Header {}; ZNodeCompiled Node {}; CObjectInfo Object {}; RoomMetadata Metadata {};
        } rooms;
        struct TreeData { TreeHeader Header {}; ZNodeCompiled Node {}; CObjectInfo Object {}; } geoms, strips;
        struct PackedFloor
        {
            SPrimStripsWintel Header {}; float Vertices[3][9] {}; uint16_t Indices[5] {1, 3, 0, 1, 2};
        } packed;
        ASSERT_EQ(sizeof(TreeHeader), 0x14u);
        ASSERT_EQ(offsetof(RoomMetadata, Room), 0x4Cu);
        auto* room = Geom<ZROOM>("RigidBodyFloorRoom");
        auto* floor = Geom<ZSTDOBJ>("RigidBodyPackedFloor");
        room->BaseGeom()->SetParent(Root->BaseGeom());
        floor->BaseGeom()->SetParent(room->BaseGeom());
        floor->BaseGeom()->m_vPos = ZVector3(-9000.0f, -532.0f, 420.0f);
        floor->BaseGeom()->m_vCen = ZVector3(0.0f);
        floor->BaseGeom()->m_vSize = ZVector3(100.0f, 1.0f, 100.0f);
        // PC Setup2 0x575750 marks non-coin items with status 0x20;
        // their Move 0x575AA0 gathers mask 2, not the actor movement mask 32.
        floor->BaseGeom()->m_lControl = 2;
        RH4Saved savedPrim(floor->BaseGeom()->m_lPrim);
        floor->BaseGeom()->m_lPrim = 1;
        ZOctreeCompiled roomTree, geomTree, stripTree;
        rooms.Header.ObjectsOffset = offsetof(RoomTreeData, Object);
        rooms.Header.Scale = 1.0f;
        rooms.Node.m_iInfo = 0x8008;
        rooms.Object = {offsetof(RoomTreeData, Metadata), 23568, 32036, 32988, 23968, 32436, 33388};
        rooms.Metadata.AxisAligned = 1;
        rooms.Metadata.Matrix.Reset();
        rooms.Metadata.Center = floor->BaseGeom()->m_vPos;
        rooms.Metadata.Size = ZVector3(200.0f);
        rooms.Metadata.Room = room->GetRef();
        roomTree.Init(&rooms);
        geoms.Header.ObjectsOffset = offsetof(TreeData, Object);
        geoms.Header.Scale = 1.0f;
        geoms.Node.m_iInfo = 0x8008;
        geoms.Object = {floor->GetRef(), 23668, 32235, 33088, 23868, 32237, 33288};
        geomTree.Init(&geoms);
        strips.Header.ObjectsOffset = offsetof(TreeData, Object);
        strips.Header.Scale = 1.0f;
        strips.Node.m_iInfo = 0x8008;
        strips.Object = {sizeof(STempStripsUniqueId), 32668, 32767, 32668, 32868, 32769, 32868};
        stripTree.Init(&strips);
        RH4Saved savedRoomTree(room->m_pGlobalTrees[GT_StdObjs]);
        room->m_pGlobalTrees[GT_StdObjs] = &geomTree;
        RH4Saved savedDynamic(Root->m_bDynamicContainer);
        Root->m_bDynamicContainer = true; // Valid root container, empty dynamic tree.
        RH4Saved savedCollision(ZCollisionBase::s_pCollisionBase);
        ZCollisionWintel collision(false);
        ZCollisionBase::s_pCollisionBase = &collision;
        STempStripsUniqueId unique[2] {};
        unique[1].___u0.__s0.lIdLo = (2u << 16) | 3u;
        unique[1].___u0.__s0.lIdHi = 1;
        collision.m_pRoomColiTree = &roomTree;
        collision.m_pUniqueSubStripInfo = unique;
        collision.m_lUniqueSubStripInfoCount = 2;
        packed.Header.lType = EPrimType::PTSTRIP;
        packed.Header.lColiBits = 2;
        packed.Header.lNrStrips = 1;
        packed.Header.lNrEntries = 3;
        packed.Header.lIndicesCount = 5;
        packed.Header.lVertices = offsetof(PackedFloor, Vertices);
        packed.Header.lIndices = offsetof(PackedFloor, Indices);
        packed.Header.lColiId = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&stripTree));
        const float vertices[3][3] {{-100, 0, -100}, {100, 0, -100}, {0, 0, 100}};
        for (int i = 0; i < 3; ++i) for (int axis = 0; axis < 3; ++axis) packed.Vertices[i][axis] = vertices[i][axis];
        RH4Saved savedRender(g_pRenderDll);
        RH4Saved savedHandle(g_apPrimHandleToPointerTable[1]);
        struct RenderOwner
        {
            ZRenderBaseDll* Render = ZUniMemory::New<ZRenderBaseDll>();
            ~RenderOwner() { Render->m_pPrimBuffer = nullptr; ZUniMemory::Delete(Render); }
        } renderOwner;
        auto* render = renderOwner.Render;
        render->m_pPrimControl = ZUniMemory::New<ZPrimControlWintel>(false);
        render->m_pPrimBuffer = reinterpret_cast<char*>(&packed);
        g_pRenderDll = render;
        g_apPrimHandleToPointerTable[1] = &packed.Header;
        RH4Saved savedSound(SysInterface().m_pSoundDll);
        SysInterface().m_pSoundDll = nullptr;

        auto* item = MakePhysicsItem();
        item->BaseGeom()->m_vPos = ZVector3(-9000.0f, -528.0f, 420.0f);
        RH4Saved status(ZEventBase::m_DefaultStatus);
        ZEventBase::m_DefaultStatus = ZEventBase::STATUS_OK;
        auto* body = dynamic_cast<CRigidBody*>(item->AddEvent("ZGEOM_QRigidBody"));
        ASSERT_NE(body, nullptr);
        SRigidBodyVelocity velocity;
        velocity.m_mMat.Reset(); velocity.m_mOldMat.Reset();
        velocity.m_vPos = velocity.m_vOldPos = ZVector3(0.0f);
        body->SetVelocity(velocity);
        bool contacted = false;
        for (int step = 0; step < 60; ++step)
        {
            body->Move(0.02f);
            if (body->m_pHitAnything == floor->BaseGeom())
            {
                contacted = true;
                EXPECT_EQ(collision.m_CollisionBox.StripCount(), 1u);
                EXPECT_EQ(body->m_iColiMaterialDescId, 1u);
            }
            EXPECT_FALSE(collision.IsCollisionBoxLocked());
            EXPECT_GE(item->BaseGeom()->m_vPos.y, -529.1f);
        }
        EXPECT_TRUE(contacted);
        EXPECT_LT(item->BaseGeom()->m_vPos.y, -528.1f);
        // Native weighted face response can rotate/slide the body while settling;
        // horizontal immobility is not a contract of this floor-contact test.
        // A real query outside the room/geometry trees must not inherit the floor.
        char buffer[4096];
        auto* box = collision.LockCollisionBox(buffer, sizeof(buffer));
        ZMat3x3 identity; identity.Reset();
        box->SetBox(identity, ZVector3(0.0f), ZVector3(5.0f));
        box->GetStrips(2);
        EXPECT_EQ(box->StripCount(), 0u);
        collision.UnlockCollisionBox(box);
    }

    TEST_F(RH4SuitcaseActionsTest, PerformDropWithoutPhysicsOnlyPlacesItem)
    {
        auto* item = MakePhysicsItem();
        RH4Saved<ZCollisionBase*> collision(ZCollisionBase::s_pCollisionBase);
        RH4EmptyCollision empty;
        ZCollisionBase::s_pCollisionBase = &empty;
        Player->PerformDrop(item, false, true);
        EXPECT_EQ(item->ZGEOM::FindEvent("QRigidBody"), nullptr);
        EXPECT_EQ(item->Moving, 0);
        EXPECT_EQ(item->OwnerChanges, 1);
    }

    TEST_F(RH4SuitcaseActionsTest, PerformDropKeepsSilentAndImpactFlagsIndependent)
    {
        auto* item = MakePhysicsItem();
        Template->m_bSendImpactEvent = false;
        RH4Saved<ZEventBase::EStatus> status(ZEventBase::m_DefaultStatus);
        ZEventBase::m_DefaultStatus = ZEventBase::STATUS_OK;
        RH4Saved<ZCollisionBase*> collision(ZCollisionBase::s_pCollisionBase);
        RH4EmptyCollision empty;
        ZCollisionBase::s_pCollisionBase = &empty;
        Player->PerformDrop(item, true, true);
        auto* body = dynamic_cast<CRigidBody*>(item->ZGEOM::FindEvent("QRigidBody"));
        ASSERT_NE(body, nullptr);
        EXPECT_TRUE(body->m_bDoNotAddSoundEvent);
        EXPECT_EQ(body->m_Status & 0x10, 0);
        EXPECT_EQ(body->m_Status & 3, 3);
    }

    TEST_F(RH4SuitcaseActionsTest, ThrowCreatesRigidBodyInsteadOfLookingUpNonexistentEvent)
    {
        auto* item = MakePhysicsItem();
        // Container templates bypass unrelated inventory UI services in ActionDropItem.
        auto* containerTemplate = Geom<ZHM3ItemTemplateContainer>("ThrowTemplate");
        containerTemplate->m_eItemSize = eITEMSIZE_SMALL;
        containerTemplate->m_bSendImpactEvent = true;
        item->Template = containerTemplate;
        auto* osd = Geom<ZOSD>("ThrowOSD");
        auto* cameraGeom = Geom<ZGROUP>("ThrowCamera");
        Camera->m_pBaseGeom = cameraGeom;
        RH4Saved<ZEventBase::EStatus> status(ZEventBase::m_DefaultStatus);
        ZEventBase::m_DefaultStatus = ZEventBase::STATUS_OK;
        EXPECT_EQ(item->ZGEOM::FindEvent("QRigidBody"), nullptr);
        Player->Right = item;
        ZHitmanActionThrowItem action(Player);
        action.m_pItem = item;
        // This test enters at Throw, bypassing Execute (PC 0x60E990), which
        // initializes the in/out hand matrix before GetRootMat composes into it.
        action.m_mHand.Reset();
        action.Throw(2.0f);
        auto* body = dynamic_cast<CRigidBody*>(item->ZGEOM::FindEvent("QRigidBody"));
        ASSERT_NE(body, nullptr);
        EXPECT_EQ(Player->Right, nullptr);
        EXPECT_EQ(body->m_Status & 3, 3);
        EXPECT_NE(body->m_lEventLists & 0x10, 0u);
        EXPECT_FALSE(osd->m_bCrosshairVisible);
        ZVector3 current, old;
        body->m_Particles.GetParticlePos(1, current);
        body->m_Particles.GetParticleOldPos(1, old);
        EXPECT_NEAR(current.z - old.z, 20.0f, 0.001f);
        EXPECT_NEAR(current.y - old.y, 0.0f, 0.001f);
    }

    TEST_F(RH4SuitcaseActionsTest, RigidBodyIntegratorUsesPCDampingAndYGravity)
    {
        ConstrainedParticleSystem particles(3, 1);
        particles.InitParticle(0, ZVector3(10.0f, 100.0f, 30.0f), ZVector3(0.0f), 1.0f);
        particles.SetParticleOldPos(0, ZVector3(9.0f, 100.0f, 28.0f));
        particles.MoveRigidBody(0.05f);
        ZVector3 position;
        particles.GetParticlePos(0, position);
        EXPECT_NEAR(position.x, 10.96f, 0.0001f);
        EXPECT_NEAR(position.z, 31.92f, 0.0001f);
        EXPECT_LT(position.y, 100.0f);
        particles.GetParticleOldPos(0, position);
        EXPECT_FLOAT_EQ(position.y, 100.0f);
    }

    TEST_F(RH4SuitcaseActionsTest, FactoryConstructsAllSevenConcreteActionsWithNativeIdsAndNames)
    {
        const uint32_t ids[] = {0x1000001Au, 0x10000044u, 0x10000038u, 0x1000003Au, 0x1000003Bu, 0x1000003Cu, 0x10000041u};
        const char* names[] = {"ZHitmanActionPackUnpackSuitcase", "ZHitmanActionPackUnpackRifle", "ZHitmanPickupSuitcase",
            "ZHitmanPickupBox", "ZHitmanPutDownBox", "ZHitmanBoxFromElevator", "UNKNOWN(ZHitmanAction)"};
        for (int i = 0; i < 7; ++i)
        {
            auto* action = Player->CreateLnkAction(ids[i]); ASSERT_NE(action, nullptr);
            EXPECT_EQ(action->GetActionId(), ids[i]); EXPECT_STREQ(action->Name(), names[i]);
            EXPECT_EQ(static_cast<ZHitmanAction*>(action)->m_pHitman, Player);
            EXPECT_TRUE(action->DeleteOnExit()); EXPECT_FALSE(action->SupportsLoadSave());
            ZUniMemory::Delete(action);
        }
    }
    TEST_F(RH4SuitcaseActionsTest, FactoryConstructsEveryPreviouslyMissingHighIdPolicy)
    {
        const auto check = [this]<typename T>(uint32_t id)
        {
            auto* action = Player->CreateLnkAction(id);
            ASSERT_NE(action, nullptr);
            EXPECT_EQ(typeid(*action), typeid(T));
            EXPECT_EQ(action->GetActionId(), id);
            EXPECT_EQ(static_cast<ZHitmanAction*>(action)->m_pHitman, Player);
            ZUniMemory::Delete(action);
        };
        check.template operator()<ZHitmanActionPlaceBomb>(0x1000001Cu);
        check.template operator()<ZHitmanSedateCIAAgent>(0x1000001Du);
        check.template operator()<ZHitmanReviveCIAAgent>(0x10000023u);
        check.template operator()<ZHitmanDropWeight>(0x10000025u);
        check.template operator()<ZHitmanActionPourFluidOverDevice>(0x1000002Eu);
        check.template operator()<ZHitmanUsePhone>(0x10000034u);
        check.template operator()<ZHitmanOpenGas>(0x10000035u);
        check.template operator()<ZHitmanPhoning>(0x10000039u);
        check.template operator()<ZHitmanPutDownBurgers>(0x10000042u);
        check.template operator()<ZHitmanActionKnockOnDoor>(0x10000043u);
        check.template operator()<ZHitmanActionPoisonBottle>(0x10000046u);
        Player->m_pAnimDieSequence = &Headers[0];
        auto* death = Player->CreateLnkAction(0x1000003Eu);
        ASSERT_NE(death, nullptr);
        EXPECT_NE(typeid(*death), typeid(ZHitmanAction));
        EXPECT_EQ(death->GetActionId(), 0x1000003Eu);
        ZUniMemory::Delete(death);
        for (uint32_t id : {0x10000007u, 0x1000000Cu, 0x1000000Eu})
            EXPECT_EQ(Player->CreateLnkAction(id), nullptr);
    }

    TEST_F(RH4SuitcaseActionsTest, LowItemFactoriesKeepHitmanPoliciesInsteadOfGenericAncestors)
    {
        RH4Saved<Animation::Manager*> savedManager(Animation::instance);
        Animation::Manager manager;
        manager.m_Headers = Headers;
        manager.m_Animcount = 7;
        struct VariationData { int List[2]{1, 8}; SFlagOffsetPair Pair; } variation;
        variation.Pair.iFlags = 0;
        variation.Pair.iOffset = 0;
        RH4Saved<ZAnimVariationBuffer> savedVariation(Player->m_AnimVariations);
        RH4Saved<ZAnimVariationHandle> leftPickup(Player->m_pPickupItemLeft);
        RH4Saved<ZAnimVariationHandle> rightPickup(Player->m_pPickupItemRight);
        RH4Saved<ZAnimVariationHandle> leftDrop(ZLNKWHANDS::m_pDropItemLeft);
        RH4Saved<ZAnimVariationHandle> rightDrop(ZLNKWHANDS::m_pDropItemRight);
        Player->m_AnimVariations.m_pBuffer = reinterpret_cast<const char*>(&variation);
        Player->m_AnimVariations.m_AnimList = variation.List;
        Player->m_pPickupItemLeft.iIndex = Player->m_pPickupItemRight.iIndex = 0;
        ZLNKWHANDS::m_pDropItemLeft.iIndex = ZLNKWHANDS::m_pDropItemRight.iIndex = 0;
        Player->m_iAnimVariationFlags = 0;
        Player->m_pPullItemRight = nullptr;
        for (uint32_t id : {3u, 4u, 7u, 8u, 9u, 10u, 11u})
        {
            SCOPED_TRACE(id);
            auto* action = Player->CreateLnkAction(id);
            ASSERT_NE(action, nullptr);
            EXPECT_EQ(action->GetActionId(), id);
            if (id <= 4) EXPECT_EQ(typeid(*action), typeid(ZHitmanActionPickupItem));
            else if (id <= 8) EXPECT_EQ(typeid(*action), typeid(ZHitmanActionGetItem));
            else if (id <= 10) EXPECT_EQ(typeid(*action), typeid(ZHitmanActionDropItem));
            else EXPECT_EQ(typeid(*action), typeid(ZHitmanActionSwapItems));
            EXPECT_TRUE(action->SupportsLoadSave());
            ZUniMemory::Delete(action);
        }
    }

    TEST_F(RH4SuitcaseActionsTest, ConstructorWritesMatchNativePickupAndPackState)
    {
        ZHitmanPickupSuitcase suitcase; EXPECT_EQ(suitcase.m_pLeftAnimation, nullptr); EXPECT_EQ(suitcase.m_pRightAnimation, nullptr); EXPECT_EQ(suitcase.m_iStep, 0);
        ZHitmanActionPackUnpackSuitcase sniper; EXPECT_EQ(sniper.m_iStep, 0); EXPECT_FALSE(sniper.m_bRunning); EXPECT_EQ(sniper.m_pPackHitman, Player);
        ZHitmanActionPackUnpackRifle rifle; EXPECT_EQ(rifle.m_pSuitcase, nullptr); EXPECT_EQ(rifle.m_pRifle, nullptr);
        EXPECT_EQ(rifle.m_pActionAnim, nullptr); EXPECT_EQ(rifle.m_iStep, 0); EXPECT_EQ(rifle.m_lReserved, 0u); EXPECT_FALSE(rifle.m_bPack);
    }
    TEST_F(RH4SuitcaseActionsTest, PickupActionsRejectAbsentItemsAndRestoreControlsOnTermination)
    {
        ZHitmanPickupSuitcase suitcase; suitcase.m_pItem = nullptr; EXPECT_FALSE(suitcase.Execute()); suitcase.Terminate();
        ZHitmanPickupBox box; box.m_pItem = nullptr; EXPECT_FALSE(box.Execute()); box.Terminate(); EXPECT_TRUE(Player->m_bUseItemUBAnim);
        ZHitmanPutDownBox down; EXPECT_FALSE(down.Execute()); down.Terminate(); EXPECT_TRUE(Player->m_bCameraToggleAllowed);
        ZHitmanBoxFromElevator elevator; elevator.m_pItem = nullptr; EXPECT_FALSE(elevator.Execute()); elevator.Terminate();
        ZHitmanPickupBurgers burgers; burgers.m_pItem = nullptr; EXPECT_FALSE(burgers.Execute()); burgers.Terminate();
        EXPECT_EQ(Player->Disables, 5); EXPECT_EQ(Player->Enables, 5);
    }
    TEST_F(RH4SuitcaseActionsTest, AllPickupAnimEndOverridesCompareTheBaseAnimation)
    {
        Animation::ActiveAnimation first, second;
        ZHitmanPickupSuitcase suitcase; ZHitmanPickupBox box; ZHitmanPutDownBox down; ZHitmanBoxFromElevator elevator; ZHitmanPickupBurgers burgers;
        ZHitmanAction* actions[] = {&suitcase, &box, &down, &elevator, &burgers};
        for (auto* action : actions) { action->m_pBoneAnim = &first; EXPECT_TRUE(action->AnimEnd(&first)); EXPECT_FALSE(action->AnimEnd(&second)); }
    }
    TEST_F(RH4SuitcaseActionsTest, OwnedPickupCallbacksDoNotTouchHandsAndSuitcaseStillAdvancesOnce)
    {
        Item->Owner = Player;
        ZHitmanPickupSuitcase suitcase; suitcase.m_pItem = Item;
        EXPECT_TRUE(suitcase.CallBack()); EXPECT_EQ(suitcase.m_iStep, 1); EXPECT_FALSE(suitcase.CallBack());
        ZHitmanPickupBox box; box.m_pItem = Item; EXPECT_FALSE(box.CallBack());
        ZHitmanBoxFromElevator elevator; elevator.m_pItem = Item; EXPECT_FALSE(elevator.CallBack());
        ZHitmanPickupBurgers burgers; burgers.m_pItem = Item; EXPECT_FALSE(burgers.CallBack());
        EXPECT_EQ(Item->FreedEvents, 0); EXPECT_EQ(Player->LeftAttachments + Player->RightAttachments, 0);
    }
    TEST_F(RH4SuitcaseActionsTest, BoxCallbackUsesRightHandAndNativeNormalState)
    {
        ZHitmanPickupBox action; action.m_pItem = Item; EXPECT_TRUE(action.CallBack());
        EXPECT_EQ(Player->Right, Item); EXPECT_EQ(Item->FreedEvents, 1); EXPECT_EQ(Item->Moving, 1); EXPECT_EQ(Item->State, eIS_NORMAL);
    }
    TEST_F(RH4SuitcaseActionsTest, BurgersCallbackUsesLeftHandAndRequestsZoneValidation)
    {
        Player->m_bRequestZoneValidate = false;
        ZHitmanPickupBurgers action; action.m_pItem = Item; EXPECT_TRUE(action.CallBack());
        EXPECT_EQ(Player->Left, Item); EXPECT_EQ(Item->Moving, 1); EXPECT_EQ(Item->State, eIS_NORMAL); EXPECT_TRUE(Player->m_bRequestZoneValidate);
    }
    TEST_F(RH4SuitcaseActionsTest, PutDownCallbackDetachesRightHand)
    {
        Player->Right = Item; ZHitmanPutDownBox action; action.m_pItem = Item; EXPECT_TRUE(action.CallBack());
        EXPECT_EQ(Player->Right, nullptr); EXPECT_EQ(Item->Owner, nullptr); EXPECT_EQ(Item->State, eIS_NORMAL);
    }
    TEST_F(RH4SuitcaseActionsTest, BoxDestinationChoosesNearSideAndPreservesPlayerHeight)
    {
        Item->BaseGeom()->m_vPos = ZVector3(100.0f, 75.0f, 0.0f);
        ZHitmanPickupBox action; action.m_pItem = Item; ZMat3x3 matrix; ZVector3 position;
        action.CalculateDestination(matrix, position); EXPECT_FLOAT_EQ(position.x, 41.0f); EXPECT_FLOAT_EQ(position.y, 0.0f);
    }
    TEST_F(RH4SuitcaseActionsTest, ElevatorMissingMarkerLeavesDestinationUntouched)
    {
        ZHitmanBoxFromElevator action; action.m_pItem = Item; action.m_pElevator = Scene;
        ZMat3x3 matrix; matrix.Reset(); matrix.data[0] = 7.0f; ZVector3 position(2.0f, 3.0f, 4.0f);
        action.CalculateDestination(matrix, position); EXPECT_FLOAT_EQ(matrix.data[0], 7.0f); EXPECT_EQ(position, ZVector3(2.0f, 3.0f, 4.0f));
    }
    TEST_F(RH4SuitcaseActionsTest, BurgersDestinationIsThirtyFiveUnitsFromThePlate)
    {
        Item->BaseGeom()->m_vPos = ZVector3(0.0f, 75.0f, 100.0f);
        ZHitmanPickupBurgers action; action.m_pItem = Item; ZMat3x3 matrix; ZVector3 position;
        action.CalculateDestination(matrix, position); EXPECT_FLOAT_EQ(position.z, 65.0f); EXPECT_FLOAT_EQ(position.y, 0.0f);
    }
    TEST_F(RH4SuitcaseActionsTest, SniperPackCallbackStagesInsertHideAndAttachTheCase)
    {
        ZHitmanActionPackUnpackSuitcase action; action.m_pSuitcase = Case; action.m_pRifle = Right; action.m_bPack = true;
        action.m_iStep = 1; EXPECT_TRUE(action.CallBack()); EXPECT_EQ(Case->Inserted, Right->GetRef()); EXPECT_TRUE(Case->Immediate); EXPECT_EQ(Right->State, IS_HIDE);
        EXPECT_TRUE(action.CallBack()); EXPECT_EQ(action.m_iStep, 3); EXPECT_EQ(Player->Left, Case); EXPECT_EQ(Case->State, eIS_NORMAL);
        action.m_pScene = Scene; action.m_bRunning = true; action.Terminate();
        EXPECT_EQ(Scene->Deactivations, 1); EXPECT_EQ(Player->Enables, 1); EXPECT_NE(Player->m_CurrentStatusExtended & 0x800u, 0u);
    }
    TEST_F(RH4SuitcaseActionsTest, RiflePackCounterAdvancesOnlyOnTheFirstCallback)
    {
        ZHitmanActionPackUnpackRifle action; action.m_pSuitcase = Case; action.m_pRifle = Right; action.m_bPack = true;
        Player->Right = Right; EXPECT_TRUE(action.CallBack()); EXPECT_EQ(action.m_iStep, 1); EXPECT_FALSE(Case->Immediate);
        EXPECT_TRUE(action.CallBack()); EXPECT_EQ(action.m_iStep, 1); EXPECT_EQ(Player->Left, Case);
        Animation::ActiveAnimation first, second; action.m_pActionAnim = &first; action.m_pBoneAnim = &second;
        EXPECT_TRUE(action.AnimEnd(&first)); EXPECT_FALSE(action.AnimEnd(&second));
        action.m_pScene = Scene; action.Terminate(); EXPECT_EQ(Scene->Deactivations, 1);
    }
    TEST_F(RH4SuitcaseActionsTest, PackUpdatesAcceptMissingItemsAndSniperCallbackEndsAtFour)
    {
        ZHitmanActionPackUnpackSuitcase sniper; sniper.m_pSuitcase = nullptr; sniper.m_pRifle = nullptr; sniper.m_bPack = true; sniper.m_iStep = 4;
        EXPECT_TRUE(sniper.Update()); EXPECT_FALSE(sniper.CallBack()); EXPECT_EQ(sniper.m_iStep, 5);
        Animation::ActiveAnimation sample; EXPECT_FALSE(sniper.AnimEnd(&sample));
        ZHitmanActionPackUnpackRifle rifle; EXPECT_TRUE(rifle.Update());
    }
    TEST_F(RH4SuitcaseActionsTest, BusyStartersPreserveTheFullNativeActionId)
    {
        Player->Busy = 0x10000044u;
        EXPECT_EQ(Player->StartActionPickupSuitcase(nullptr), Player->Busy); EXPECT_EQ(Player->StartActionPickupBox(nullptr), Player->Busy);
        EXPECT_EQ(Player->StartActionPutDownBox(), Player->Busy); EXPECT_EQ(Player->StartActionPickupBurgers(nullptr), Player->Busy);
        EXPECT_EQ(Player->StartActionBoxFromElevator(nullptr, nullptr), Player->Busy); EXPECT_EQ(Player->Captured, nullptr);
    }
    TEST_F(RH4SuitcaseActionsTest, EmptyDualHandsAndBusyEquipUseNativeEarlyExits)
    {
        EXPECT_TRUE(Player->DualWeaponsFreeHands()); EXPECT_EQ(Player->ActionsAdded, 0);
        EXPECT_FALSE(Player->DualWeaponsEquip(0, false, false));
        Player->Busy = 8; EXPECT_FALSE(Player->DualWeaponsEquip(Pickup->GetRef(), false, false));
    }
    TEST_F(RH4SuitcaseActionsTest, AmmoBalancingCapsAnOddReserveWithTheExtraRoundOnTheRight)
    {
        auto* pair = Player->m_DualWeaponsTemplateList.Get(0); pair->m_nRightAmmo = 5; pair->m_nLeftAmmo = 2;
        Pickup->Ammo = 3; Ammo->SetNrProjectiles(2); int right = -1, left = -1;
        EXPECT_EQ(Player->DualWeaponsUnfillMasterUpdateAmmo(Pickup, Right, right, Left, left), 0);
        EXPECT_EQ(right, 3); EXPECT_EQ(left, 2); EXPECT_EQ(Pickup->Ammo, 0); EXPECT_EQ(Ammo->GetNrProjectiles(), 0);
    }
    TEST_F(RH4SuitcaseActionsTest, AmmoSurplusReturnsToInventoryAndSingleHandClearsLeftResult)
    {
        auto* pair = Player->m_DualWeaponsTemplateList.Get(0); pair->m_nRightAmmo = 2; pair->m_nLeftAmmo = 2;
        Pickup->Ammo = 9; Ammo->SetNrProjectiles(3); int right = -1, left = -1;
        Player->DualWeaponsUnfillMasterUpdateAmmo(Pickup, Right, right, Left, left);
        EXPECT_EQ(right, 2); EXPECT_EQ(left, 2); EXPECT_EQ(Ammo->GetNrProjectiles(), 8);
        pair->m_nRightAmmo = 6; Pickup->Ammo = 2; Ammo->SetNrProjectiles(7); left = -99;
        Player->DualWeaponsUnfillMasterUpdateAmmo(Pickup, Right, right, nullptr, left);
        EXPECT_EQ(right, 6); EXPECT_EQ(left, 0); EXPECT_EQ(Ammo->GetNrProjectiles(), 3);
    }
    TEST_F(RH4SuitcaseActionsTest, SuitcaseDropRestoresTheMasterAndCachesCloneAmmo)
    {
        Player->Right = Right; Right->Ammo = 3; Pickup->Ammo = 6; Player->m_pDualWeaponsPickupItem = Pickup;
        EXPECT_TRUE(Player->DualWeaponsDropCarryingSuitcase()); EXPECT_EQ(Pickup->Ammo, 9);
        EXPECT_EQ(Player->m_DualWeaponsTemplateList.Get(0)->m_nRightAmmo, 3); EXPECT_EQ(Player->Right, Pickup);
        EXPECT_EQ(Player->RightForces, 2); EXPECT_EQ(Player->LastId, 10); EXPECT_EQ(Player->m_pDualWeaponsPickupItem, nullptr);
        EXPECT_EQ(Player->RightWeaponQueries, 0);
        EXPECT_TRUE(Player->m_bRightDualWeaponUnequipInProgress); EXPECT_EQ(Right->State, IS_HIDE); EXPECT_EQ(Left->State, IS_HIDE);
    }
    TEST_F(RH4SuitcaseActionsTest, SuitcaseThrowRestoresMasterThenUsesConcreteThrowStarter)
    {
        SetThrowHeaders(); Player->Right = Right; Right->Ammo = 4; Pickup->Ammo = 5; Player->m_pDualWeaponsPickupItem = Pickup;
        EXPECT_TRUE(Player->DualWeaponsThrowCarryingSuitcase()); EXPECT_EQ(Pickup->Ammo, 9); EXPECT_EQ(Player->Right, Pickup);
        EXPECT_EQ(Player->m_pDualWeaponsPickupItem, nullptr); EXPECT_TRUE(Player->m_bRightDualWeaponUnequipInProgress);
        ASSERT_NE(Player->Captured, nullptr); EXPECT_EQ(Player->Captured->GetActionId(), ZHitmanActionThrowItem::ActionId);
        EXPECT_EQ(static_cast<ZHitmanActionThrowItem*>(Player->Captured)->m_pThrow, &Headers[0]);
    }
    TEST_F(RH4SuitcaseActionsTest, PlacementGuardsAndGroundMissRestoreCollisionControl)
    {
        Player->Cutscene = true; EXPECT_FALSE(Player->CanPackUnpackSuitcase(false, false)); EXPECT_EQ(Root->Probes, 0);
        Player->Cutscene = false; Player->BaseGeom()->m_lControl |= 0x21u; const auto control = Player->BaseGeom()->m_lControl;
        EXPECT_FALSE(Player->CanPackUnpackSuitcase(true, false)); EXPECT_EQ(Root->Probes, 1); EXPECT_EQ(Player->BaseGeom()->m_lControl, control);
    }
    TEST_F(RH4SuitcaseActionsTest, ThrowStarterHonorsNullBusyAndQueuedItemGates)
    {
        SetThrowHeaders(); Player->StartActionThrowItem(nullptr); EXPECT_EQ(Player->Captured, nullptr);
        Player->Busy = 7; Player->StartActionThrowItem(Item); EXPECT_EQ(Player->Captured, nullptr);
        Player->Busy = 0; Queue->Blocked = 3; Player->StartActionThrowItem(Item); EXPECT_EQ(Player->Captured, nullptr);
    }
    TEST_F(RH4SuitcaseActionsTest, ThrowStarterSelectsLargeLeftAndOccupiedRightHandVariants)
    {
        SetThrowHeaders(); Template->m_eItemSize = ITEMSIZE_LARGE; Player->Left = Item;
        Player->StartActionThrowItem(Item); ASSERT_NE(Player->Captured, nullptr);
        auto* action = static_cast<ZHitmanActionThrowItem*>(Player->Captured); EXPECT_TRUE(action->m_bLeft);
        EXPECT_EQ(action->m_pThrow, &Headers[4]); EXPECT_EQ(action->m_pThrowLow, &Headers[4]); EXPECT_EQ(action->m_pTighten, &Headers[5]);
        ClearCaptured(); Player->Right = Item; Player->Left = Case;
        Player->StartActionThrowItem(Item); ASSERT_NE(Player->Captured, nullptr);
        action = static_cast<ZHitmanActionThrowItem*>(Player->Captured); EXPECT_FALSE(action->m_bLeft);
        EXPECT_EQ(action->m_pThrow, &Headers[0]); EXPECT_EQ(action->m_pThrowLow, &Headers[1]); EXPECT_EQ(action->m_pTighten, &Headers[2]);
    }
    TEST_F(RH4SuitcaseActionsTest, ThrowFactoryAndFutureClockPreserveNativeInitialState)
    {
        auto* action = static_cast<ZHitmanActionThrowItem*>(Player->CreateLnkAction(ZHitmanActionThrowItem::ActionId));
        ASSERT_NE(action, nullptr); EXPECT_STREQ(action->Name(), "ZHitmanActionThrowItem");
        EXPECT_EQ(action->m_pThrowHitman, Player); EXPECT_EQ(action->m_pThrow, nullptr);
        EXPECT_EQ(action->m_pThrowLow, nullptr); EXPECT_EQ(action->m_pTighten, nullptr); EXPECT_FALSE(action->m_bLeft);
        action->m_fStartTime = 2.0f; SysInterface().FrameTime.secs = 1024;
        EXPECT_TRUE(action->Update()); ZUniMemory::Delete(action);
    }
    TEST_F(RH4SuitcaseActionsTest, ThrowElevatorMissRunsAllThreeNativeHeightProbes)
    {
        ZHitmanActionThrowItem action(Player); action.m_pItem = Item;
        EXPECT_FALSE(action.CheckElevatorCollision()); EXPECT_EQ(Root->Probes, 3);
        action.m_bLeft = true; EXPECT_FALSE(action.CheckElevatorCollision()); EXPECT_EQ(Root->Probes, 6);
    }
    TEST_F(RH4SuitcaseActionsTest, ThrowKnifeTighteningUsesTheNativeSixTypeSelector)
    {
        SetThrowHeaders(); Player->Right = Right; Master->Type = EHM3ItemType::eHM3CC_Knife_Bowie_01;
        Player->StartActionThrowItem(Right); ASSERT_NE(Player->Captured, nullptr);
        EXPECT_EQ(static_cast<ZHitmanActionThrowItem*>(Player->Captured)->m_pTighten, &Headers[6]);
        ClearCaptured(); Master->Type = EHM3ItemType::eHM3CC_Knife_Throwing_01;
        Player->StartActionThrowItem(Right); ASSERT_NE(Player->Captured, nullptr);
        EXPECT_EQ(static_cast<ZHitmanActionThrowItem*>(Player->Captured)->m_pTighten, &Headers[2]);
    }
}
