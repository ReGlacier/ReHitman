#include <BloodMoney/Game/Actions/ZHitmanActionChangeClothesFromBody.h>
#include <BloodMoney/Game/Actions/ZHitmanActionChangeClothesFromBundle.h>
#include <BloodMoney/Game/Actions/ZHitmanActionBalconyJump.h>
#include <BloodMoney/Game/Actions/ZLnkActionType.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZPlaceItemToPos.h>
#include <BloodMoney/Game/ZHM3HmAs.h>
#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/EventBase/ZAttachGeomToBone.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZAction.h>
#include <Glacier/ZActionController.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/ZSTL/StringUtils.h>

#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZMessageResolver.h>
#include <Tests/EngineFixture.h>
#include <cstddef>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;
    static_assert(sizeof(ZHitman3) == 0x1478);
    static_assert(sizeof(ZHitmanActionChangeClothesFromBody) == 0x28);
    static_assert(sizeof(ZHitmanActionChangeClothesFromBundle) == 0x28);
    static_assert(sizeof(ZHitmanActionBalconyJump) == 0x1C);
    static_assert(sizeof(ZPlaceItemToPos) == 0x64);
    static_assert(sizeof(ZAttachGeomToBone) == 0x44);
    static_assert(!std::is_abstract_v<ZHitmanActionChangeClothesFromBody>);
    static_assert(!std::is_abstract_v<ZHitmanActionChangeClothesFromBundle>);
    static_assert(!std::is_abstract_v<ZHitmanActionBalconyJump>);
    static_assert(static_cast<uint32_t>(ZLnkActionType::HitmanActionChangeClothesFromBundle) == ZHitmanActionChangeClothesFromBundle::ActionId);
    static_assert(static_cast<uint32_t>(ZLnkActionType::HitmanActionChangeClothesFromBody) == ZHitmanActionChangeClothesFromBody::ActionId);
    static_assert(static_cast<uint32_t>(ZLnkActionType::HitmanActionBalconyJump) == ZHitmanActionBalconyJump::ActionId);
    static_assert(std::is_same_v<decltype(&ZHitman3::StartActionPlaceItemToPos), bool (ZHitman3::*)(ZGEOM*, ZItem*, bool)>);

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

    struct DiscoveryMaterialStream
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};

        DiscoveryMaterialStream()
        {
            Root.m_MaterialDefinition.Offset = offsetof(DiscoveryMaterialStream, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(DiscoveryMaterialStream, Properties);
            Root.m_EnumDefinition.Offset = offsetof(DiscoveryMaterialStream, Enums);
            Root.m_StringDB.Offset = offsetof(DiscoveryMaterialStream, Strings);
            Root.m_MaterialData.Offset = offsetof(DiscoveryMaterialStream, Data);
        }
    };

    class DependencyGame final : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return 0; }
        void AddItemOnGround(ZItem*) override {}
        void RemoveItemOnGround(ZItem*) override {}
    };
    class ItemProbe final : public ZItem
    {
    public:
        using ZItem::ZItem;
        ZItemTemplate* GetItemTemplate() override { ++TemplateQueries; return Template; }
        ZItemTemplate* Template = nullptr;
        int TemplateQueries = 0;
    };
    // Exercise the real discovery/message path without requiring a level, skeleton
    // or weapon template. Only the receiver's operation-permission reply is a probe.
    class DiscoveryReceiver final : public ZLNKWHANDS
    {
    public:
        using ZLNKWHANDS::ZLNKWHANDS;
        int32_t ClassCommand(ZMSGID message, void* data) override
        {
            if (ZAction::s_msgCanOperateObject == message)
            {
                ++RangeQueries;
                *static_cast<void**>(data) = reinterpret_cast<void*>(uintptr_t{InRange ? 1u : 0u});
                return 0;
            }
            return ZLNKWHANDS::ClassCommand(message, data);
        }
        bool InRange = true;
        int RangeQueries = 0;
    };
    class AttachmentProbe final : public ZAttachGeomToBone
    {
    public:
        void Attach() override { ++Attaches; }
        void Detach() override { ++Detaches; }
        int Attaches = 0;
        int Detaches = 0;
    };
    class PlacementLocale final : public ResourceCollection
    {
    public:
        const char* GetResourceText(const char*, const char* key) override
        {
            if (Glacier::strcasecmp(key, "PutToPos") == 0) return "Put";
            if (Glacier::strcasecmp(key, "Shortname") == 0) return "Item";
            return "";
        }
    };

    class GuiDependencyTest : public Tests::EngineFixture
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
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds.push_back(SavedResolver{&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            // PC resolves static message names before scene event PostInit/Command.
            ZMessageResolver::ResolveAll();
            PreviousConfiguration = SysInterface().m_pConfiguration;
            {
                // Keep this fixture from changing process-wide input/display defaults.
                ScopedValue<bool> initializeDefaults(CConfiguration::m_bInitConfig, false);
                Configuration = ZUniMemory::New<CConfiguration>();
            }
            SysInterface().m_pConfiguration = Configuration;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 32, 0x10000, 4096, 0x10000);
            BaselineEventRefs = ZEventBuffer::Instance().m_EventRefs->Count();
            ASSERT_EQ(ZEventBase::RefToPtr(0), nullptr);
            Game = ZUniMemory::New<DependencyGame>();
            g_pGameData = Game;
        }
        void TearDown() override
        {
            // Real HM3 options borrow Configuration, which must outlive game teardown.
            ZUniMemory::Delete(ActionGame);
            ActionGame = nullptr;
            g_pGameData = Game;
            for (int index = EventCount - 1; index >= 0; --index)
            {
                Events[index]->m_pBaseGeom = nullptr;
                Events[index]->Delete();
            }
            for (int index = GeomCount - 1; index >= 0; --index)
            {
                auto* base = Geoms[index]->BaseGeom();
                base->SetParent(nullptr); base->SetPrev(nullptr); base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Geoms[index]);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Game);
            Game = nullptr;
            g_pGameData = PreviousGame;
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            Configuration = nullptr;
            EXPECT_EQ(ZEventBuffer::Instance().m_EventRefs->Count(), BaselineEventRefs);
            EngineFixture::TearDown();
            // Engine destruction clears all message IDs; restore prior bindings afterwards.
            for (const auto& saved : ResolverIds)
                saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }
        template <typename T> T* MakeGeom()
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>("GuiDependency", base);
            Geoms[GeomCount++] = geom;
            return geom;
        }
        template <typename T> T* MakeEvent(const char* name)
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            if (!event) return nullptr;
            Events[EventCount++] = event;
            EXPECT_NE(event->GetRef(), 0u);
            EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
            EXPECT_EQ(ZEventBase::RefToPtr(0), nullptr);
            return dynamic_cast<T*>(event);
        }
        ZActionController* PrepareActionController()
        {
            auto* owner = MakeGeom<ZLIST>();
            auto* controller = MakeEvent<ZActionController>("ActionController");
            if (controller)
            {
                controller->m_pBaseGeom = owner;
                controller->Init();
            }
            return controller;
        }
        DiscoveryMaterialStream MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB MaterialDatabase;
        ScopedValue<BS_Runtime::ZMaterialDescriptionDB*> Materials{
            BS_Runtime::ZMaterialDescriptionDB::m_Instance, BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        ScopedValue<TScenePropertyID> ContactDust{ZIKLNKOBJ::ContactDepris, ZIKLNKOBJ::ContactDepris};
        ScopedValue<TAudioPropertyID> ContactSound{
            ZLNKWHANDS::m_MaterialProperty_SoundContact, ZLNKWHANDS::m_MaterialProperty_SoundContact};
        ScopedValue<TAudioPropertyID> SoundMaterial{
            ZLNKWHANDS::m_MaterialProperty_SoundMaterial, ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        ScopedValue<ZMSGID> CutSequenceEnd{ZLNKWHANDS::s_msgCutSequenceEnd, ZLNKWHANDS::s_msgCutSequenceEnd};
        ScopedValue<bool> StaticAnims{
            ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS, ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS};
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        uint32_t BaselineEventRefs = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZGameData* PreviousGame = nullptr;
        DependencyGame* Game = nullptr;
        ZHM3GameData* ActionGame = nullptr;
        CConfiguration* Configuration = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        stlp::vector<SavedResolver> ResolverIds;
        ZGEOM* Geoms[24]{};
        int GeomCount = 0;
        ZBaseConRout* Events[12]{};
        int EventCount = 0;
    };

    TEST_F(GuiDependencyTest, CurrentControllerCreationInitializesOwningGeometryAndActionDependencies)
    {
        ScopedValue<ZGEOM::EStatus> geomStatus(ZGEOM::m_PreferedStatus, ZGEOM::STATUS_OK);
        ScopedValue<ZEventBase::EStatus> eventStatus(ZEventBase::m_DefaultStatus, ZEventBase::STATUS_OK);
        auto* root = MakeGeom<ZROOM>();
        ScopedValue<ZROOM*> sceneRoot(EngineData().m_pRoot, root);
        struct CreatedChildren
        {
            ZROOM* Root;
            ~CreatedChildren()
            {
                while (Root->m_pGroupFirst)
                    Root->m_pGroupFirst->GetGeom()->Delete();
            }
        } children{root};

        EXPECT_EQ(ZActionController::GetCurrentController(false), nullptr);
        auto* controller = ZActionController::GetCurrentController(true);
        ASSERT_NE(controller, nullptr);
        auto* owner = controller->GetGeom();
        ASSERT_NE(owner, nullptr);
        EXPECT_TRUE(owner->IsDerivedFrom<ZLIST>());
        EXPECT_EQ(owner->Parent(), root);
        EXPECT_TRUE(owner->IsInitialized());
        EXPECT_EQ(owner->m_eStatus, ZGEOM::STATUS_OK);
        EXPECT_EQ(EngineData().GetSceneVar("rActionController"), controller->GetRef());
        EXPECT_EQ(EngineData().GetSceneVar("rActionControllerGeom"), owner->GetRef());
        EXPECT_NE(controller->m_msgAddEvaluator, 0);
        EXPECT_NE(controller->m_msgRemoveEvaluator, 0);
        EXPECT_EQ(controller->m_lRoutCases, 0x30u);
        EXPECT_EQ(controller->m_lEventLists & 0x18u, 0x10u);
        EXPECT_EQ(ZActionController::GetCurrentController(false), controller);
        EXPECT_EQ(ZActionController::GetCurrentController(true), controller);
        EXPECT_EQ(root->m_NrAttachGeom, 1u);

        auto* action = static_cast<ZAction*>(owner->AddEvent("ZGEOM_Action"));
        ASSERT_NE(action, nullptr);
        EXPECT_TRUE(action->m_bIsInitialized);
        EXPECT_TRUE(controller->m_DistCheck.Exists(action->GetRef()));
        controller->AddEvaluator(root->GetRef());
        ASSERT_EQ(controller->m_iEvaluators, 1);
        ASSERT_NE(controller->m_apDistCheck[0], nullptr);
        EXPECT_EQ(controller->m_apDistCheck[0]->GetOtherObj(), root->GetRef());
        EXPECT_TRUE(controller->m_apDistCheck[0]->Exists(action->GetRef()));
    }

    TEST_F(GuiDependencyTest, ActionControllerAliasesRequestNativeFrameUpdatesAndCommands)
    {
        for (const char* alias : {"ActionController", "ZLIST_ActionController"})
        {
            auto* producer = ZBaseConRout::GetFactory().Find(alias);
            ASSERT_NE(producer, nullptr);
            EXPECT_EQ(producer->m_lRoutCases, 0x30u); // PC 0x73DD60.
            EXPECT_EQ(producer->m_lPrio, 0);
            EXPECT_EQ(producer->m_lSize, sizeof(ZActionController));
            auto* controller = MakeEvent<ZActionController>(alias);
            ASSERT_NE(controller, nullptr);
            EXPECT_EQ(controller->m_lRoutCases, 0x30u);
        }
    }

    TEST_F(GuiDependencyTest, ActionControllerScheduledScanRegistersPickupAndDoorCandidates)
    {
        ScopedValue<ZGEOM::EStatus> geomStatus(ZGEOM::m_PreferedStatus, ZGEOM::STATUS_OK);
        ScopedValue<ZEventBase::EStatus> eventStatus(ZEventBase::m_DefaultStatus, ZEventBase::STATUS_OK);
        ScopedValue<uint32_t> linkedId(ZLNKWHANDS::m_Id, 0x11u);
        ScopedValue<uint32_t> ikId(ZIKLNKOBJ::m_Id, 0x10u);
        ScopedValue<uint32_t> ikMask(ZIKLNKOBJ::m_Mask, 0xF0u);
        ScopedValue<uint32_t> playerId(ZPlayer::m_Id, 0x20u);
        ScopedValue<uint32_t> playerMask(ZPlayer::m_Mask, 0xF0u);
        ScopedValue<uint32_t> itemId(ZItem::m_Id, 0x30u);
        ScopedValue<uint32_t> itemMask(ZItem::m_Mask, 0xF0u);
        auto* root = MakeGeom<ZROOM>();
        ScopedValue<ZROOM*> sceneRoot(EngineData().m_pRoot, root);
        struct CreatedChildren
        {
            ZROOM* Root;
            ~CreatedChildren()
            {
                while (Root->m_pGroupFirst)
                    Root->m_pGroupFirst->GetGeom()->Delete();
            }
        } children{root};
        auto* controller = ZActionController::GetCurrentController(true);
        ASSERT_NE(controller, nullptr);
        // Linked-object constructors resolve material property IDs even though this
        // test never plays footsteps. Keep the database alive through geom teardown.
        MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
        BS_Runtime::ZMaterialDescriptionDB::m_Instance = &MaterialDatabase;
        auto* receiver = MakeGeom<DiscoveryReceiver>();
        ASSERT_TRUE(receiver->IsDerivedFrom<ZIKLNKOBJ>());
        ASSERT_FALSE(receiver->IsDerivedFrom<ZPlayer>());
        receiver->BaseGeom()->m_mMat.Reset();
        receiver->BaseGeom()->m_vPos = ZVector3(0.0f);
        controller->AddEvaluator(receiver->GetRef());
        ScopedValue<ZEventBase*> onlyController(EngineData().m_pOnlyEventUpdate, controller);
        ScopedValue<bool> unpaused(EngineData().m_bPause, false);
        ZAction* actions[2]{};
        ZGEOM* owners[2]{};
        const EActionType types[2]{AT_PICKUP, AT_OPERATEDOOR};
        for (int i = 0; i != 2; ++i)
        {
            owners[i] = MakeGeom<ZGROUP>();
            owners[i]->BaseGeom()->m_mMat.Reset();
            owners[i]->BaseGeom()->m_vPos = ZVector3(0.0f);
            actions[i] = static_cast<ZAction*>(owners[i]->AddEvent("Action"));
            ASSERT_NE(actions[i], nullptr);
            actions[i]->m_eType = types[i];
            ASSERT_TRUE(actions[i]->m_bIsMaster);
            ASSERT_TRUE(controller->m_apDistCheck[0]->Exists(actions[i]->GetRef()));
            ASSERT_NE(actions[i]->m_lActionControl & 2u, 0u);
        }
        ASSERT_EQ(receiver->GetNearItems(), nullptr);
        // Dispatch normally: do not call controller FrameUpdate, action range
        // updates, AddNearItem or menu-entry insertion directly.
        EngineData().m_EventList.FrameUpdate();
        EngineData().m_EventList.FrameUpdate();
        ASSERT_NE(receiver->GetNearItems(), nullptr);
        EXPECT_EQ(receiver->GetNearItems()->Count(), 2);
        EXPECT_EQ(receiver->RangeQueries, 2);
        for (int i = 0; i != 2; ++i)
        {
            EXPECT_TRUE(receiver->GetNearItems()->Exists(owners[i]->GetRef()));
            EXPECT_EQ(actions[i]->m_lActionControl & 2u, 0u);
            EXPECT_EQ(actions[i]->m_NearObjects.Count(), 1u);
            ActionArray* list = nullptr;
            owners[i]->SendCommand(static_cast<ZMSGID>(EngineData().RegisterZMsg(
                "Action_GetActionList", 0, __FILE__, __LINE__)), &list, receiver);
            ASSERT_NE(list, nullptr);
            ASSERT_EQ(list->Count(), 1u);
            EXPECT_EQ(*list->Get(0), actions[i]);
        }
        receiver->InRange = false;
        {
            ScopedValue<bool> paused(EngineData().m_bPause, true);
            EngineData().m_EventList.FrameUpdate();
            EXPECT_EQ(receiver->RangeQueries, 2);
            EXPECT_EQ(receiver->GetNearItems()->Count(), 2);
        }
        EngineData().m_EventList.FrameUpdate();
        EngineData().m_EventList.FrameUpdate();
        EXPECT_EQ(receiver->GetNearItems()->Count(), 0);
        for (auto* action : actions)
        {
            EXPECT_NE(action->m_lActionControl & 2u, 0u);
            EXPECT_EQ(action->m_NearObjects.Count(), 0u);
        }
        receiver->InRange = true;
        EngineData().m_EventList.FrameUpdate();
        EngineData().m_EventList.FrameUpdate();
        EXPECT_EQ(receiver->GetNearItems()->Count(), 2);
    }

    TEST_F(GuiDependencyTest, BothEventFactoryAliasesRetainNativeExtentAndMetadata)
    {
        for (const char* alias : {"PlaceItemToPos", "ZGEOM_PlaceItemToPos", "AttachGeomToBone", "ZGEOM_AttachGeomToBone"})
        {
            auto* producer = ZBaseConRout::GetFactory().Find(alias);
            ASSERT_NE(producer, nullptr);
            const bool placement = Glacier::strcasecmp(alias, "PlaceItemToPos") == 0
                || Glacier::strcasecmp(alias, "ZGEOM_PlaceItemToPos") == 0;
            EXPECT_EQ(producer->Size(), placement ? 0x64u : 0x44u);
            auto* event = MakeEvent<ZBaseConRout>(alias);
            ASSERT_NE(event, nullptr);
            EXPECT_EQ(event->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_EQ(event->GetProperties().Super, &ZEventBase::Info);
            EXPECT_EQ(event->GetProperties().Name, nullptr);
        }
    }

    TEST_F(GuiDependencyTest, PlacementPropertyChainMatchesAllFivePcNodes)
    {
        const uint32_t offsets[] = {0x2C, 0x48, 0x4C, 0x50, 0x5C};
        const uint32_t filters[] = {1, 1, 1, 2, 1};
        auto* node = ZPlaceItemToPos::Info.First;
        for (int index = 0; index < 5; ++index)
        {
            ASSERT_NE(node, nullptr);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, filters[index]);
            // All five descriptor families begin with node, callbacks, then the encoded offset.
            const auto* property = reinterpret_cast<const RTP::ZDataProperty<uint8_t>*>(node);
            EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset), offsets[index]);
            node = node->m_Next;
        }
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(GuiDependencyTest, DisabledPlacementDoesNotQueryEitherHand)
    {
        ZPlaceItemToPos event;
        auto* item = MakeGeom<ItemProbe>();
        event.m_bEnablePickup = false;
        event.m_pItemTemplate = nullptr;
        EXPECT_FALSE(event.CanPlace(item, item, nullptr));
        EXPECT_EQ(item->TemplateQueries, 0);
    }

    TEST_F(GuiDependencyTest, PlacementChecksExplicitItemBothHandsAndInventoryWithoutSelection)
    {
        auto* item = MakeGeom<ItemProbe>();
        ZPlaceItemToPos event;
        event.m_bEnablePickup = true;
        event.m_pItem = item;
        event.m_pItemTemplate = nullptr;
        EXPECT_TRUE(event.CanPlace(item, nullptr, nullptr));
        EXPECT_TRUE(event.CanPlace(nullptr, item, nullptr));
        EXPECT_FALSE(event.CanPlace(nullptr, nullptr, nullptr));
        REFTAB inventory(1, 0);
        inventory.Add(item->GetRef());
        EXPECT_TRUE(event.CanPlace(nullptr, nullptr, &inventory));
        EXPECT_EQ(event.m_pItem, item);
    }

    TEST_F(GuiDependencyTest, TemplateInventoryAvailabilityDoesNotChooseAnItem)
    {
        auto* itemTemplate = MakeGeom<ZItemTemplate>();
        auto* item = MakeGeom<ItemProbe>();
        item->Template = itemTemplate;
        ZPlaceItemToPos event;
        event.m_bEnablePickup = true;
        event.m_pItemTemplate = itemTemplate;
        REFTAB inventory(1, 0);
        inventory.Add(item->GetRef());
        EXPECT_TRUE(event.CanPlace(nullptr, nullptr, &inventory));
        EXPECT_EQ(event.m_pItem, nullptr);
        event.SelectItemFromHands(nullptr, nullptr);
        EXPECT_EQ(event.m_pItem, nullptr);
    }

    TEST_F(GuiDependencyTest, TemplateSelectionUsesLeftHandLastAndPreservesCachedItem)
    {
        auto* itemTemplate = MakeGeom<ZItemTemplate>();
        auto* right = MakeGeom<ItemProbe>();
        auto* left = MakeGeom<ItemProbe>();
        right->Template = left->Template = itemTemplate;
        ZPlaceItemToPos event;
        event.m_bEnablePickup = true;
        event.m_pItemTemplate = itemTemplate;
        EXPECT_TRUE(event.CanPlace(right, left, nullptr));
        EXPECT_EQ(event.m_pItem, nullptr);
        event.SelectItemFromHands(right, left);
        EXPECT_EQ(event.m_pItem, left);
        event.SelectItemFromHands(right, nullptr);
        EXPECT_EQ(event.m_pItem, left);
    }

    TEST_F(GuiDependencyTest, PlacementInitResolvesBothTypedReferences)
    {
        auto* itemTemplate = MakeGeom<ZItemTemplate>();
        auto* item = MakeGeom<ItemProbe>();
        ZPlaceItemToPos event;
        event.m_rItem = item->GetRef();
        event.m_rItemTemplate = itemTemplate->GetRef();
        event.Init2();
        EXPECT_EQ(event.m_pItem, item);
        EXPECT_EQ(event.m_pItemTemplate, itemTemplate);
    }

    TEST_F(GuiDependencyTest, PlacementPostInitCreatesExactActionAndReusesIt)
    {
        ASSERT_TRUE(static_cast<bool>(ZPlaceItemToPos::m_msgPlaceItemToPos));
        auto* controller = PrepareActionController();
        ASSERT_NE(controller, nullptr);
        ASSERT_EQ(ZActionController::GetCurrentController(false), controller);
        ASSERT_NE(ZBaseConRout::GetFactory().Find("ZGEOM_Action"), nullptr);
        ScopedValue<ZEventBase::EStatus> sceneStatus(ZEventBase::m_DefaultStatus, ZEventBase::STATUS_OK);
        auto* owner = MakeGeom<ZGROUP>();
        auto* itemTemplate = MakeGeom<ZItemTemplate>();
        auto* event = MakeEvent<ZPlaceItemToPos>("PlaceItemToPos");
        ASSERT_NE(event, nullptr);
        event->m_pBaseGeom = owner;
        event->m_pItemTemplate = itemTemplate;
        event->m_bEnablePickup = true;
        PlacementLocale locale;
        struct RestoreLocale
        {
            ResourceCollection*& Slot;
            ResourceCollection* Previous;
            ~RestoreLocale() { Slot = Previous; }
        } restoreLocale{EngineData().m_pLocaleResources, EngineData().m_pLocaleResources};
        EngineData().m_pLocaleResources = &locale;
        event->PostInit();
        auto* action = event->m_pAction;
        ASSERT_NE(action, nullptr);
        EXPECT_EQ(action->m_eType, AT_PLACEITEMTOPOS);
        EXPECT_EQ(action->m_msgMessage, static_cast<ZMSGID>(ZPlaceItemToPos::m_msgPlaceItemToPos));
        EXPECT_EQ(action->m_rReceiver, owner->GetRef());
        EXPECT_EQ(action->m_lPriority, 100);
        EXPECT_EQ(action->m_lRange, 50);
        EXPECT_STREQ(action->m_szActionName.c_str(), "Put Item");
        EXPECT_STREQ(action->m_szOriginalString.c_str(), "Put Item");
        EXPECT_TRUE(action->m_bIsInitialized);
        EXPECT_TRUE(action->m_bIsMaster);
        ASSERT_EQ(action->m_pActiveActionArray, &action->m_ActionArray);
        ASSERT_EQ(action->m_ActionArray.Count(), 1u);
        EXPECT_EQ(*action->m_ActionArray.Get(0), action);
        EXPECT_TRUE(controller->m_DistCheck.Exists(action->GetRef()));
        event->PostInit();
        EXPECT_EQ(event->m_pAction, action);
    }

    TEST_F(GuiDependencyTest, ActionAliasesAndAllFourteenPcPropertyNodesAreRegistered)
    {
        for (const char* alias : {"Action", "ZGEOM_Action"})
        {
            auto* producer = ZBaseConRout::GetFactory().Find(alias);
            ASSERT_NE(producer, nullptr);
            EXPECT_EQ(producer->Size(), 0xFCu);
            auto* action = MakeEvent<ZAction>(alias);
            ASSERT_NE(action, nullptr);
            EXPECT_STREQ(action->EventName(), "Action");
            EXPECT_EQ(action->m_lRoutCases, 32u);
            EXPECT_EQ(action->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_EQ(action->GetProperties().Super, &ZEventBase::Info);
            EXPECT_EQ(action->GetProperties().Name, nullptr);
        }
        const uintptr_t offsets[] = {0x2C, 0x30, 0x34, 0x38, 0x3C, 0x40, 0x44, 0x4A, 0x4C, 0x64, 0x68, 0xF4};
        const uint32_t filters[] = {3, 3, 3, 3, 3, 1, 2, 3, 3, 2, 2, 3};
        auto* node = ZAction::Info.First;
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, 1u);
        const auto* name = reinterpret_cast<const RTP::ZVirtualProperty<ZRTString>*>(node);
        EXPECT_EQ(name->m_VirtualTable, &RTP::VirtualTables::Virtual_ZRTString);
        EXPECT_NE(name->m_Get.__pfn, nullptr);
        EXPECT_NE(name->m_Set.__pfn, nullptr);
        node = node->m_Next;
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, 1u);
        const auto* visible = reinterpret_cast<const RTP::ZVirtualProperty<bool>*>(node);
        EXPECT_EQ(visible->m_VirtualTable, &RTP::VirtualTables::Virtual_bool);
        EXPECT_NE(visible->m_Get.__pfn, nullptr);
        EXPECT_NE(visible->m_Set.__pfn, nullptr);
        node = node->m_Next;
        for (int index = 0; index < 12; ++index)
        {
            ASSERT_NE(node, nullptr);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, filters[index]);
            const auto* property = reinterpret_cast<const RTP::ZDataProperty<uint8_t>*>(node);
            EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset), offsets[index]);
            node = node->m_Next;
        }
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(GuiDependencyTest, ActionFindBeforeInitStopsAtTheOwnerEventListEnd)
    {
        ScopedValue<ZEventBase::EStatus> sceneStatus(ZEventBase::m_DefaultStatus, ZEventBase::STATUS_New);
        auto* owner = MakeGeom<ZGROUP>();
        auto* action = static_cast<ZAction*>(owner->AddEvent("Action"));
        ASSERT_NE(action, nullptr);
        action->SetNames("Display", "Original");
        action->m_eType = AT_GENERIC;
        action->UserData = 0x1234u;
        EXPECT_FALSE(action->m_bIsInitialized);
        EXPECT_EQ(action->FindAction("Original", nullptr, AT_GENERIC, 0x1234u), action);
        EXPECT_EQ(action->FindAction("Missing", nullptr, AT_GENERIC, 0), nullptr);
        EXPECT_FALSE(action->m_bIsInitialized);
    }

    TEST_F(GuiDependencyTest, ActionMasterRemovalTransfersLiveArrayAndControllerRegistration)
    {
        auto* controller = PrepareActionController();
        ASSERT_NE(controller, nullptr);
        ScopedValue<ZEventBase::EStatus> sceneStatus(ZEventBase::m_DefaultStatus, ZEventBase::STATUS_OK);
        auto* owner = MakeGeom<ZGROUP>();
        auto* first = static_cast<ZAction*>(owner->AddEvent("ZGEOM_Action"));
        auto* second = static_cast<ZAction*>(owner->AddEvent("Action"));
        ASSERT_NE(first, nullptr);
        ASSERT_NE(second, nullptr);
        ASSERT_EQ(second->m_pActiveActionArray, &first->m_ActionArray);
        EXPECT_TRUE(first->m_bIsMaster);
        EXPECT_FALSE(second->m_bIsMaster);
        EXPECT_TRUE(first->m_bIsInitialized);
        EXPECT_TRUE(second->m_bIsInitialized);
        const auto removed = first->GetRef();
        first->Delete();
        EXPECT_EQ(ZEventBase::RefToPtr(removed), nullptr);
        EXPECT_TRUE(second->m_bIsMaster);
        ASSERT_EQ(second->m_pActiveActionArray, &second->m_ActionArray);
        ASSERT_EQ(second->m_ActionArray.Count(), 1u);
        EXPECT_EQ(*second->m_ActionArray.Get(0), second);
        EXPECT_EQ(second->m_lChanged, 3);
        EXPECT_FALSE(controller->m_DistCheck.Exists(removed));
        EXPECT_TRUE(controller->m_DistCheck.Exists(second->GetRef()));
        auto* third = static_cast<ZAction*>(owner->AddEvent("Action"));
        ASSERT_NE(third, nullptr);
        EXPECT_EQ(third->m_pActiveActionArray, &second->m_ActionArray);
        EXPECT_EQ(second->m_ActionArray.Count(), 2u);
    }

    TEST_F(GuiDependencyTest, ActionCommandsAndFindUseNativeOriginalNameAndTemplateRef)
    {
        ASSERT_NE(PrepareActionController(), nullptr);
        ScopedValue<ZEventBase::EStatus> sceneStatus(ZEventBase::m_DefaultStatus, ZEventBase::STATUS_OK);
        auto* owner = MakeGeom<ZGROUP>();
        auto* action = static_cast<ZAction*>(owner->AddEvent("Action"));
        ASSERT_NE(action, nullptr);
        action->Initialize("Display", "Original", AT_GENERIC, 55, 0x5678u, 100, 50, 0x1234u);
        EXPECT_EQ(action->FindAction("original", nullptr, AT_GENERIC, 0x1234u), action);
        EXPECT_EQ(action->FindAction("Display", nullptr, AT_GENERIC, 0), nullptr);
        EXPECT_EQ(action->FindAction("Original", nullptr, AT_GENERIC, 0x5678u), nullptr);
        const auto disable = EngineData().RegisterZMsg("DisableAction", 0, __FILE__, __LINE__);
        const auto enable = EngineData().RegisterZMsg("EnableAction", 0, __FILE__, __LINE__);
        action->Command(disable, const_cast<char*>("ORIGINAL"));
        EXPECT_NE(action->m_lActionControl & 4u, 0u);
        action->Command(enable, const_cast<char*>("original"));
        EXPECT_EQ(action->m_lActionControl & 4u, 0u);
        action->Command(action->m_msgActionHide, nullptr);
        EXPECT_NE(action->m_lActionControl & 1u, 0u);
        action->Command(action->m_msgActionShow, nullptr);
        EXPECT_EQ(action->m_lActionControl & 1u, 0u);
        ActionArray* array = nullptr;
        const auto getList = EngineData().RegisterZMsg("Action_GetActionList", 0, __FILE__, __LINE__);
        action->Command(getList, &array);
        EXPECT_EQ(array, &action->m_ActionArray);
    }

    TEST_F(GuiDependencyTest, ChangeMeshAcceptsHmAsDerivedGroupWithoutHitmanOrSkeleton)
    {
        auto* linked = MakeGeom<ZLNKOBJ>();
        auto* suit = MakeGeom<ZHM3HmAs>();
        // A test-only hierarchy makes exact identity observably different from derivation,
        // independently of whether the scene loader has assigned its runtime IDs yet.
        ScopedValue<uint32_t> groupId(ZGROUP::m_Id, 0x10u);
        ScopedValue<uint32_t> groupMask(ZGROUP::m_Mask, 0xF0u);
        ScopedValue<uint32_t> suitId(ZHM3HmAs::m_Id, 0x11u);
        ScopedValue<uint32_t> suitMask(ZHM3HmAs::m_Mask, 0xFFu);
        ASSERT_FALSE(suit->Is<ZGROUP>());
        ASSERT_TRUE(suit->IsDerivedFrom<ZGROUP>());
        ASSERT_EQ(suit->m_pGroupLast, nullptr);
        EXPECT_TRUE(linked->ChangeMesh(suit));
        EXPECT_FALSE(linked->ChangeMesh(nullptr));
    }

    TEST_F(GuiDependencyTest, AttachmentMessagesUseBothExistingVirtualSlots)
    {
        AttachmentProbe attachment;
        attachment.m_msgAttach = 101;
        attachment.m_msgDetach = 102;
        EXPECT_EQ(attachment.Command(101, nullptr), 0);
        EXPECT_EQ(attachment.Attaches, 1);
        EXPECT_EQ(attachment.Detaches, 0);
        attachment.Command(102, nullptr);
        EXPECT_EQ(attachment.Detaches, 1);
        attachment.m_msgDetach = 101;
        attachment.Command(101, nullptr);
        EXPECT_EQ(attachment.Attaches, 2);
        EXPECT_EQ(attachment.Detaches, 2);
    }

    TEST_F(GuiDependencyTest, ConcreteActionConstructorsIdsNamesAndAnimationEnd)
    {
        auto* previous = g_pGameData;
        ASSERT_NE(SysInterface().GetConfiguration(), nullptr);
        ASSERT_EQ(SysInterface().GetConfiguration(), Configuration);
        ActionGame = ZUniMemory::New<ZHM3GameData>();
        auto* game = ActionGame;
        game->m_pTotalWeaponPrims = game->m_pUsedWeaponPrims = game->m_pBigWeaponPrims = nullptr;
        game->m_Hitman3 = nullptr;
        g_pGameData = game;
        {
            ZHitmanActionChangeClothesFromBody body(nullptr);
            ZHitmanActionChangeClothesFromBundle bundle(nullptr);
            ZHitmanActionBalconyJump balcony(ZHitmanActionBalconyJump::ActionId);
            EXPECT_EQ(body.GetActionId(), 0x10000002u);
            EXPECT_EQ(bundle.GetActionId(), 0x10000001u);
            EXPECT_EQ(balcony.GetActionId(), 0x1000001Bu);
            EXPECT_STREQ(body.Name(), "ZHitmanActionChangeClothesFromBody");
            EXPECT_STREQ(bundle.Name(), "ZHitmanActionChangeClothesFromBundle");
            EXPECT_STREQ(balcony.Name(), "ZHitmanActionBalconyJump");
            EXPECT_EQ(body.m_pActor, nullptr);
            EXPECT_EQ(body.m_pAnimation, nullptr);
            EXPECT_EQ(body.m_pSuit, nullptr);
            EXPECT_EQ(body.m_iCallbackStage, 0);
            EXPECT_EQ(bundle.m_iCallbackStage, 0);
            Animation::ActiveAnimation animation;
            body.m_pChangeAnimation = bundle.m_pChangeAnimation = &animation;
            EXPECT_TRUE(body.AnimEnd(&animation));
            EXPECT_TRUE(bundle.AnimEnd(&animation));
            EXPECT_FALSE(body.AnimEnd(nullptr));
            EXPECT_FALSE(bundle.AnimEnd(nullptr));
            EXPECT_FALSE(balcony.CallBack());
        }
        ZUniMemory::Delete(ActionGame);
        ActionGame = nullptr;
        g_pGameData = previous;
    }
}
