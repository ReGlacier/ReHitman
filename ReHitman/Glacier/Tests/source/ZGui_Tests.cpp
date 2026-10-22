// Define the serializer before TIMETYPE's conflicting class forward declaration (MSVC ABI).
#include <Glacier/Serializer/ISerializerStream.h>
#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Engine/ZHM3CameraEventCameraClass.h>
#include <BloodMoney/Game/UI/ZInfoDisplay.h>
#include <BloodMoney/Game/UI/ZOSD.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZHM3InventoryMenu.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/PC/ZHM3SaveBase.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/GUI/XMLInterface/Windows/IWindowInterface.h>
#include <Glacier/GUI/ZWINDOW.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>
#include <initializer_list>
#include <type_traits>

namespace
{
    static_assert(sizeof(Hitman::ZGui) == 0x7C);
    static_assert(std::is_polymorphic_v<Hitman::ZGui>);
    static_assert(std::is_base_of_v<Glacier::ZSTDOBJ, Hitman::ZGui>);
    static_assert(std::is_base_of_v<Hitman::ZGuiInputControl, Hitman::ZGui>);
    static_assert(!std::is_polymorphic_v<Hitman::ZGuiInputControl>);

    template <typename T>
    class ScopedGuiValue
    {
    public:
        ScopedGuiValue(T& value, T replacement) : Value(value), Previous(value) { Value = replacement; }
        ~ScopedGuiValue() { Value = Previous; }
        ScopedGuiValue(const ScopedGuiValue&) = delete;
        ScopedGuiValue& operator=(const ScopedGuiValue&) = delete;

    private:
        T& Value;
        T Previous;
    };

    // Construct the real game only after its backing scene state is zeroed:
    // ZSavePC borrows the profile during construction, before the game ctor returns.
    class GuiGameData
    {
    public:
        GuiGameData() : Storage{} { znew_placement(&Data); }
        ~GuiGameData()
        {
            auto* menu = static_cast<Hitman::ZHM3MenuElements*>(Data.m_pMenuElements);
            if (menu)
            {
                // These two factory allocations are not owned by the current destructors.
                if (menu->m_pHM3MenuFactory)
                {
                    auto*& stats = menu->m_pHM3MenuFactory->m_pOnlineLevelStats;
                    ZUniMemory::Delete(static_cast<Hitman::ZOnlineLevelStats*>(stats));
                    stats = nullptr;
                }
                for (int index = 0; index < menu->m_iNumOfMenuFactories; ++index)
                {
                    auto*& factory = menu->m_apMenuFactory[index];
                    if (factory != menu->m_pStandardFactory && factory != menu->m_pHM3MenuFactory)
                    {
                        ZUniMemory::Delete(static_cast<Hitman::ZOnlineElements*>(factory));
                        factory = nullptr;
                    }
                }
            }
            Data.~ZHM3GameData();
        }
        union
        {
            uint8_t Storage[sizeof(Hitman::ZHM3GameData)];
            Hitman::ZHM3GameData Data;
        };
    };

    class GuiPostFilterSet : public Glacier::ZPostFilterSetEvent
    {
    public:
        GuiPostFilterSet() { InitBaseConRout(&ZPostFilterSetEvent_Producer.m_Data); }
    };

    class GuiInputSystem : public Glacier::ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(Glacier::SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };

    class GuiInitProbe : public Hitman::ZGui
    {
    public:
        using ZGui::ZGui;
        void EnableClassCall(uint32_t cases) override { EnabledCases = cases; }
        uint32_t EnabledCases = 0;
    };

    class GuiPostFilterTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousGeomBuffer = Glacier::ZGeomBuffer::m_Instance;
            PreviousEventBuffer = Glacier::ZEventBuffer::m_Instance;
            PreviousGeomEventListBuffers = Glacier::ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = Glacier::ZGeomBuffer::m_lDeleteGeomType;
            PreviousInput = Glacier::SysInput::instance;
            PreviousAction = Glacier::Action::instance;
            PreviousGame = Glacier::g_pGameData;
            PreviousKeepSave = Hitman::ZHM3SaveBase::s_bKeepSave;
            PreviousLoadingSaveGame = Hitman::ZHM3SaveBase::s_bLoadingSaveGame;
            PreviousNumOfSaves = Hitman::ZHM3SaveBase::s_iNumOfSaves;
            for (int index = 0; index < 3; ++index)
                PreviousSaveInfo[index] = Hitman::ZHM3SaveBase::s_aGameInfo[index];
            EngineFixture::SetUp();
            EngineReady = true;
            Glacier::g_pSysInterface = &SysInterface();
            // RefToPtr needs the geom buffer even for the set event's null target.
            // The engine owns this buffer, which owns its event buffer and list buffers.
            EngineData().m_pGeomBuffer = ZUniMemory::New<Glacier::ZGeomBuffer>(
                sizeof(Glacier::ZBaseGeom) * 8, 16384, 4096, 0x10000);
            PreviousConfiguration = SysInterface().m_pConfiguration;
            {
                ScopedGuiValue<bool> defaults(Glacier::CConfiguration::m_bInitConfig, false);
                Configuration = ZUniMemory::New<Glacier::CConfiguration>();
            }
            SysInterface().m_pConfiguration = Configuration;
            SysInterface().m_pSoundDll = nullptr;
            Input = ZUniMemory::New<GuiInputSystem>();
            Glacier::SysInput::instance = Input;
            {
                // Camera defaults use legacy single |/& tokens rejected by this parser.
                // GUI tests install their own real bindings; retain the process registry.
                ScopedGuiValue<Glacier::Action::ZStaticBinds*> bindings(
                    Glacier::Action::ZStaticBinds::pFirst, nullptr);
                Action = ZUniMemory::New<Glacier::ZActionManager>();
            }
            Glacier::Action::instance = Action;
            GameOwner = ZUniMemory::New<GuiGameData>();
            Game = &GameOwner->Data;
            ASSERT_NE(Game->m_pMenuElements, nullptr);
            Xml = ZUniMemory::New<Glacier::ZXMLGUISystem>();
            Xml->InitBaseConRout(&Glacier::ZXMLGUISystem::ZXMLGUISystem_Producer.m_Data);
            Game->m_pMenuElements->m_pXMLGUISystem = Xml;
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            SysInterface().m_fRealTime.secs = 0;
            Gui = ZUniMemory::New<GuiInitProbe>("gui", base);
            Gui->m_pPostFilterCollection = nullptr;
            Gui->m_pCameraPostFilter = nullptr;
            Gui->m_pMenuPostFilter = nullptr;
            Gui->m_iSavedPostFilterPrim = 0;
            Gui->m_pInventoryMenu = nullptr;
        }

        void TearDown() override
        {
            if (Gui)
            {
                auto* base = Gui->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Gui);
                Gui = nullptr;
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            if (Game && Game->m_pMenuElements)
                Game->m_pMenuElements->m_pXMLGUISystem = nullptr;
            ZUniMemory::Delete(Xml);
            Xml = nullptr;
            ZUniMemory::Delete(GameOwner);
            GameOwner = nullptr;
            Game = nullptr;
            Glacier::g_pGameData = PreviousGame;
            Hitman::ZHM3SaveBase::s_bKeepSave = PreviousKeepSave;
            Hitman::ZHM3SaveBase::s_bLoadingSaveGame = PreviousLoadingSaveGame;
            Hitman::ZHM3SaveBase::s_iNumOfSaves = PreviousNumOfSaves;
            for (int index = 0; index < 3; ++index)
                Hitman::ZHM3SaveBase::s_aGameInfo[index] = PreviousSaveInfo[index];
            if (Action)
            {
                ZUniMemory::Delete(Action);
                Action = nullptr;
                // Static GUI handles must not retain mappings owned by the deleted manager.
                ++Glacier::ZActionManager::m_iSeq;
            }
            Glacier::Action::instance = PreviousAction;
            ZUniMemory::Delete(Input);
            Input = nullptr;
            Glacier::SysInput::instance = PreviousInput;
            if (EngineReady) SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            Configuration = nullptr;
            EngineFixture::TearDown();
            EngineReady = false;
            Glacier::ZGeomBuffer::m_Instance = PreviousGeomBuffer;
            Glacier::ZEventBuffer::m_Instance = PreviousEventBuffer;
            Glacier::ZGeomEventList::m_pGeomEventListBuffers = PreviousGeomEventListBuffers;
            Glacier::ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
        }

        bool EngineReady = false;
        GuiInitProbe* Gui = nullptr;
        GuiGameData* GameOwner = nullptr;
        Glacier::CConfiguration* Configuration = nullptr;
        Glacier::CConfiguration* PreviousConfiguration = nullptr;
        bool PreviousKeepSave = false;
        bool PreviousLoadingSaveGame = false;
        int PreviousNumOfSaves = 0;
        Hitman::SGameInfo PreviousSaveInfo[3]{};
        Glacier::ZXMLGUISystem* Xml = nullptr;
        GuiInputSystem* Input = nullptr;
        Glacier::SysInput::ZInterface* PreviousInput = nullptr;
        Hitman::ZHM3GameData* Game = nullptr;
        Glacier::ZGameData* PreviousGame = nullptr;
        Glacier::ZActionManager* Action = nullptr;
        Glacier::ZActionManager* PreviousAction = nullptr;
        Glacier::ZGeomBuffer* PreviousGeomBuffer = nullptr;
        Glacier::ZEventBuffer* PreviousEventBuffer = nullptr;
        Glacier::ZGeomEventListBuffers* PreviousGeomEventListBuffers = nullptr;
        uint32_t PreviousDeleteType = 0;

        class CountingPostFilter : public Glacier::ZPostFilterEvent
        {
        public:
            CountingPostFilter() { InitBaseConRout(&ZPostFilterEvent_Producer.m_Data); }
            void FrameUpdate() override { ++Updates; }
            int Updates{};
        };
    };
}

TEST_F(GuiPostFilterTest, BlockingFlagsShortCircuitBeforeAccessingGameData)
{
    Hitman::ZGui& gui = *Gui;
    for (unsigned flags = 1; flags <= 0xFF; ++flags)
    {
        if (flags == 0x20)
            continue;
        gui.m_MenuOpenFlags = static_cast<uint8_t>(flags);
        EXPECT_FALSE(gui.CanProcessGameplayInput()) << flags;
    }
    for (unsigned flags = 1; flags <= 0xFF; flags += 2)
    {
        gui.m_MenuOpenFlags = 0x20;
        gui.m_TutorialMenuFlags = static_cast<uint8_t>(flags);
        EXPECT_FALSE(gui.CanProcessGameplayInput()) << flags;
    }
}

TEST_F(GuiPostFilterTest, MissingSetStillChoosesFadeDirectionFromSavedPrim)
{
    Hitman::ZGui& gui = *Gui;
    gui.BeginMenuPostFilter(false);
    EXPECT_FLOAT_EQ(gui.m_fPostFilterFadeDirection, 1.0f);
    gui.RestoreMenuPostFilter();
    EXPECT_FLOAT_EQ(gui.m_fPostFilterFadeDirection, -1.0f);

    gui.m_iSavedPostFilterPrim = 17;
    gui.BeginMenuPostFilter(true);
    EXPECT_EQ(gui.m_iSavedPostFilterPrim, 17);
    EXPECT_FLOAT_EQ(gui.m_fPostFilterFadeDirection, 0.0f);
    gui.RestoreMenuPostFilter();
    EXPECT_FLOAT_EQ(gui.m_fPostFilterFadeDirection, 0.0f);
}

TEST_F(GuiPostFilterTest, ResetWithoutSetLeavesFadeUntouched)
{
    Hitman::ZGui& gui = *Gui;
    gui.m_fPostFilterFadeDirection = -1.0f;
    gui.ResetMenuPostFilter();
    EXPECT_FLOAT_EQ(gui.m_fPostFilterFadeDirection, -1.0f);
}

TEST_F(GuiPostFilterTest, ResetClearsPrimAndFadeButPreservesBlendAndSavedPrim)
{
    GuiPostFilterSet set;
    Hitman::ZGui& gui = *Gui;
    gui.m_pMenuPostFilter = &set;
    gui.m_fPostFilterFadeDirection = 1.0f;
    gui.m_fPostFilterBlend = 0.75f;
    gui.m_iSavedPostFilterPrim = 17;
    set.m_iPrim = 23;
    gui.ResetMenuPostFilter();
    EXPECT_EQ(set.m_iPrim, 0);
    EXPECT_EQ(gui.m_iSavedPostFilterPrim, 17);
    EXPECT_FLOAT_EQ(gui.m_fPostFilterBlend, 0.75f);
    EXPECT_FLOAT_EQ(gui.m_fPostFilterFadeDirection, 0.0f);
}

TEST_F(GuiPostFilterTest, FadeUsesActualDeltaAndUpdatesCameraOnlyDuringPause)
{
    GuiPostFilterSet set;
    CountingPostFilter camera;
    Hitman::ZGui& gui = *Gui;
    gui.m_pMenuPostFilter = &set;
    gui.m_pCameraPostFilter = &camera;
    gui.m_fPostFilterFadeDirection = 1.0f;
    SysInterface().m_fActualTimeDelta = 0.0625f;
    SysInterface().DeltaFrameTime = 10.0f;
    EngineData().m_bPause = false;

    gui.UpdateMenuPostFilter();
    EXPECT_FLOAT_EQ(gui.m_fPostFilterBlend, 0.3125f);
    EXPECT_FLOAT_EQ(set.m_PostFilterInfo.m_fValue, 0.3125f);
    EXPECT_FLOAT_EQ(set.m_PostFilterInfo.m_fBuf1Blend, 1.0f);
    EXPECT_FLOAT_EQ(gui.m_fPostFilterFadeDirection, 1.0f);
    EXPECT_EQ(camera.Updates, 0);

    EngineData().m_bPause = true;
    gui.UpdateMenuPostFilter();
    EXPECT_FLOAT_EQ(gui.m_fPostFilterBlend, 0.625f);
    EXPECT_EQ(camera.Updates, 1);
}

TEST_F(GuiPostFilterTest, FadeClampsBothEndpointsAndStopsAfterFinalCameraUpdate)
{
    GuiPostFilterSet set;
    CountingPostFilter camera;
    Hitman::ZGui& gui = *Gui;
    gui.m_pMenuPostFilter = &set;
    gui.m_pCameraPostFilter = &camera;
    gui.m_fPostFilterBlend = 0.75f;
    gui.m_fPostFilterFadeDirection = 1.0f;
    SysInterface().m_fActualTimeDelta = 0.125f;
    EngineData().m_bPause = true;

    gui.UpdateMenuPostFilter();
    EXPECT_FLOAT_EQ(gui.m_fPostFilterBlend, 1.0f);
    EXPECT_FLOAT_EQ(gui.m_fPostFilterFadeDirection, 0.0f);
    EXPECT_FLOAT_EQ(set.m_PostFilterInfo.m_fValue, 1.0f);
    EXPECT_FLOAT_EQ(set.m_PostFilterInfo.m_fBuf1Blend, 1.0f);
    EXPECT_EQ(camera.Updates, 1);
    gui.UpdateMenuPostFilter();
    EXPECT_EQ(camera.Updates, 1);

    gui.m_fPostFilterBlend = 0.25f;
    gui.m_fPostFilterFadeDirection = -1.0f;
    gui.UpdateMenuPostFilter();
    EXPECT_FLOAT_EQ(gui.m_fPostFilterBlend, 0.0f);
    EXPECT_FLOAT_EQ(gui.m_fPostFilterFadeDirection, 0.0f);
    EXPECT_FLOAT_EQ(set.m_PostFilterInfo.m_fValue, 0.0f);
    EXPECT_FLOAT_EQ(set.m_PostFilterInfo.m_fBuf1Blend, 1.0f);
    EXPECT_EQ(camera.Updates, 2);
}

TEST_F(GuiPostFilterTest, MissingCameraSkipsFadeAndSetUpdate)
{
    GuiPostFilterSet set;
    Hitman::ZGui& gui = *Gui;
    gui.m_pMenuPostFilter = &set;
    gui.m_fPostFilterBlend = 0.25f;
    gui.m_fPostFilterFadeDirection = 1.0f;
    set.m_PostFilterInfo.m_fBuf1Blend = 0.75f;
    gui.UpdateMenuPostFilter();
    EXPECT_FLOAT_EQ(gui.m_fPostFilterBlend, 0.25f);
    EXPECT_FLOAT_EQ(set.m_PostFilterInfo.m_fBuf1Blend, 0.75f);
    EXPECT_FLOAT_EQ(gui.m_fPostFilterFadeDirection, 1.0f);
}

TEST_F(GuiPostFilterTest, NativeConstructionPublishesGuiAndInitializesLifecycleState)
{
    EXPECT_EQ(Game->m_Gui, Gui);
    EXPECT_EQ(Gui->BaseGeom()->m_pExtraGeom, static_cast<Glacier::ZGEOM*>(Gui));
    EXPECT_FALSE(Gui->m_bInputBlocked);
    EXPECT_FALSE(Gui->m_bDisabled);
    EXPECT_FALSE(Gui->m_bBlockedLinkAction);
    EXPECT_FALSE(Gui->m_bPostMenuInputSuppressed);
    EXPECT_FALSE(Gui->m_bSkipNextIngameMenu);
    EXPECT_FALSE(Gui->m_bHolsterScopeRequested);
    EXPECT_FLOAT_EQ(Gui->m_fEnableTime, 0.0f);
    EXPECT_FLOAT_EQ(Gui->m_fContainerOpenTime, 0.0f);
    EXPECT_FLOAT_EQ(Gui->m_fContainerCloseTime, 0.0f);
    EXPECT_FLOAT_EQ(Gui->m_fDisabledInputTime, 0.0f);
    EXPECT_EQ(Action->GetDisableInputTimes().secs, 307);
    EXPECT_STREQ(EngineData().GetZMsgName(Gui->m_msgGetInventoryListPtr), "msg_getinventorylistptr");
}

TEST_F(GuiPostFilterTest, NativePropertiesAndClassInitUseInheritedLifecycle)
{
    EXPECT_EQ(&Gui->GetProperties(), &Hitman::ZGui::Info);
    EXPECT_EQ(Hitman::ZGui::Info.First, nullptr);
    EXPECT_EQ(Hitman::ZGui::Info.Super, &Glacier::ZSTDOBJ::Info);
    EXPECT_EQ(Hitman::ZGui::Info.Name, nullptr);
    EXPECT_EQ(Gui->GetOldClassInfo(), Hitman::ZGui::m_OldClassInfo);
    uint32_t id = 0, mask = 0;
    Gui->GetObjectIdAndMask(id, mask);
    EXPECT_EQ(id, Hitman::ZGui::m_Id);
    EXPECT_EQ(mask, Hitman::ZGui::m_Mask);
    EXPECT_EQ(Gui->GetObjectId(), id);
    Gui->ClassInit();
    EXPECT_EQ(Gui->EnabledCases, 0x110u);
    EXPECT_EQ(Gui->m_pInventoryMenu, nullptr);
}

TEST_F(GuiPostFilterTest, ClassInitBindsInventoryCreatedByNativeXmlType)
{
    auto* menus = Game->m_pMenuElements;
    auto* element = menus->Create("GuiElement", "Inventory");
    auto* inventory = dynamic_cast<Hitman::ZHM3InventoryMenu*>(element);
    ASSERT_NE(inventory, nullptr);
    inventory->SetName("InventoryMenu");

    Gui->ClassInit();

    EXPECT_EQ(menus->GetGUIElement("InventoryMenu"), inventory);
    EXPECT_EQ(Gui->m_pInventoryMenu, inventory);
    Glacier::REFTAB emptyInventory(4, 0);
    EXPECT_EQ(inventory->GetNextItemInCategory(0, &emptyInventory), Hitman::EHM3ItemType::eHM3NoType);
    EXPECT_EQ(menus->Create("GuiElement", "inventory"), nullptr);
    EXPECT_EQ(menus->Create("GuiElement", "InventoryMenu"), nullptr);
}

TEST_F(GuiPostFilterTest, LevelBeginRegistersInventoryBeforeGeometryClassInit)
{
    class InventoryDefinitions final : public Glacier::ZMenuElements
    {
    public:
        void ReadXML() override
        {
            ++Reads;
            auto* inventory = Create("GuiElement", "Inventory");
            ASSERT_NE(inventory, nullptr);
            inventory->SetName("InventoryMenu");
        }
        int Reads = 0;
    } definitions;
    definitions.AddFactory(static_cast<Hitman::ZHM3MenuElements*>(Game->m_pMenuElements)->m_pHM3MenuFactory);
    ScopedGuiValue<Glacier::ZMenuElements*> menus(Game->m_pMenuElements, &definitions);
    ASSERT_EQ(definitions.GetGUIElement("InventoryMenu"), nullptr);

    Game->Glacier::ZGameData::OnLevelChangeBegin();
    Gui->ClassInit();

    EXPECT_EQ(definitions.Reads, 1);
    ASSERT_NE(Gui->m_pInventoryMenu, nullptr);
    EXPECT_EQ(Gui->m_pInventoryMenu, definitions.GetGUIElement("InventoryMenu"));
    EXPECT_EQ(definitions.m_pXMLGUISystem, nullptr);
    Gui->m_pInventoryMenu = nullptr;
}

TEST_F(GuiPostFilterTest, TutorialNotificationsOnlyChangeTheirOwnFlag)
{
    Gui->m_MenuOpenFlags = 0xA5;
    Gui->m_TutorialMenuFlags = 0xAA;
    Xml->m_bUnpauseGame = false;
    Gui->MenuOpened(true, Hitman::TutorialMenu);
    EXPECT_EQ(Gui->m_MenuOpenFlags, 0xA5);
    EXPECT_EQ(Gui->m_TutorialMenuFlags, 0xAB);
    Gui->MenuOpened(false, Hitman::TutorialMenu);
    EXPECT_EQ(Gui->m_TutorialMenuFlags, 0xAA);
}

TEST_F(GuiPostFilterTest, GameplayPredicateAllowsBriefingButNotOtherWindows)
{
    Gui->m_MenuOpenFlags = 0x20;
    Gui->m_TutorialMenuFlags = 0;
    Xml->m_iNumOfWindows = 0;
    EXPECT_TRUE(Gui->CanProcessGameplayInput());
    Xml->m_iNumOfWindows = 1;
    EXPECT_FALSE(Gui->CanProcessGameplayInput());
}

TEST_F(GuiPostFilterTest, FrameWithoutOsdReturnsBeforePollingOrFiltering)
{
    ASSERT_EQ(Game->m_OSD, nullptr);
    Gui->m_bMapClose = true;
    Gui->m_bSkipDialog = true;
    Gui->m_fPostFilterFadeDirection = 1.0f;
    Gui->ClassFrameUpdate();
    EXPECT_TRUE(Gui->m_bMapClose);
    EXPECT_TRUE(Gui->m_bSkipDialog);
    EXPECT_FLOAT_EQ(Gui->m_fPostFilterFadeDirection, 1.0f);
}

TEST_F(GuiPostFilterTest, MenuInputPriorityMatchesNativeCheatCommands)
{
    Gui->m_bMenuRight = false;
    Gui->m_bMenuLeft = false;
    Gui->m_bMenuUp = false;
    Gui->m_bMenuDown = false;
    Gui->m_bSkipDialog = false;
    Gui->m_bAccept = false;
    Gui->m_bEnter = false;
    Gui->m_bMouseClick = false;
    EXPECT_EQ(Gui->GetSingleUserInput(), 0);
    Gui->m_bMouseClick = true;
    EXPECT_EQ(Gui->GetSingleUserInput(), 8);
    Gui->m_bEnter = true;
    EXPECT_EQ(Gui->GetSingleUserInput(), 6);
    Gui->m_bSkipDialog = true;
    EXPECT_EQ(Gui->GetSingleUserInput(), 5);
    Gui->m_bMenuDown = true;
    EXPECT_EQ(Gui->GetSingleUserInput(), 2);
    Gui->m_bMenuUp = true;
    EXPECT_EQ(Gui->GetSingleUserInput(), 1);
    Gui->m_bMenuLeft = true;
    EXPECT_EQ(Gui->GetSingleUserInput(), 3);
    Gui->m_bMenuRight = true;
    EXPECT_EQ(Gui->GetSingleUserInput(), 4);
}

TEST_F(GuiPostFilterTest, OpenMenuPollingReachesSharedTailAndConsumesIngameSkip)
{
    ASSERT_TRUE(Action->AddBindings("IngameMenu=1.0;Map=1.0;Briefing=1.0;Back=1.0;"
        "InventoryMenuClose=1.0;PickupMenuClose=1.0;ActionMenuClose=1.0;ContainerMenuClose=1.0;"));
    Gui->SkipNextIngameMenu();
    Gui->UpdateMenusOpenActions();
    EXPECT_FALSE(Gui->m_bIngameMenu);
    EXPECT_FALSE(Gui->m_bSkipNextIngameMenu);
    EXPECT_TRUE(Gui->m_bMapOpen);
    EXPECT_TRUE(Gui->m_bBriefing);
    EXPECT_TRUE(Gui->m_bMapClose);
    EXPECT_TRUE(Gui->m_bInventoryMenuClose);
    EXPECT_TRUE(Gui->m_bPickupMenuClose);
    EXPECT_TRUE(Gui->m_bActionMenuClose);
    EXPECT_TRUE(Gui->m_bContainerMenuClose);
    Gui->UpdateMenusOpenActions();
    EXPECT_TRUE(Gui->m_bIngameMenu);
}

TEST_F(GuiPostFilterTest, ClosedMenuPollingUsesNativeBindingsWithoutHitman)
{
    ASSERT_EQ(Game->m_Hitman3, nullptr);
    ASSERT_TRUE(Action->AddBindings("Holster=1.0;CycleInventory=1.0;InventoryMenuOpen=1.0;"
        "PickupFast=1.0;PickupMenuOpen=1.0;ActionMenuFast=1.0;ActionMenuOpen=1.0;CheatsMenuGC=1.0;"));
    Gui->UpdateMenusClosedActions();
    EXPECT_TRUE(Gui->m_bHolster);
    EXPECT_TRUE(Gui->m_bCycleInventory);
    EXPECT_TRUE(Gui->m_bInventoryMenuOpen);
    EXPECT_TRUE(Gui->m_bPickupFast);
    EXPECT_TRUE(Gui->m_bPickupMenuOpen);
    EXPECT_TRUE(Gui->m_bActionMenuFast);
    EXPECT_TRUE(Gui->m_bActionMenuOpen);
    EXPECT_TRUE(Gui->m_bCheatsMenu);
}

TEST_F(GuiPostFilterTest, ScopeBackAndSanityPollingHaveSeparateState)
{
    ASSERT_TRUE(Action->AddBindings("ScopeHolster=1.0;Back=1.0;Map=1.0;IMOSanitycheck=1.0;"));
    Gui->UpdateHolsterScope();
    EXPECT_TRUE(Gui->HolsterScope());
    Gui->ResetHolsterScope();
    EXPECT_FALSE(Gui->HolsterScope());
    Gui->UpdateBackSkip();
    EXPECT_TRUE(Gui->m_bMapClose);
    EXPECT_TRUE(Gui->m_bSkipDialog);
    Gui->UpdateMapAndSanityCheck();
    EXPECT_TRUE(Gui->m_bMapOpen);
    EXPECT_TRUE(Gui->m_bIMOSanityCheck);
}

TEST_F(GuiPostFilterTest, CycleBindingsUseNativeCategoryOrderAndSentinel)
{
    EXPECT_EQ(Gui->GetCycleCategory(), 7);
    ASSERT_TRUE(Action->AddBindings("CycleCoins=1.0;"));
    EXPECT_EQ(Gui->GetCycleCategory(), 6);
    ASSERT_TRUE(Action->AddBindings("CycleBinoculars=1.0;"));
    EXPECT_EQ(Gui->GetCycleCategory(), 5);
    ASSERT_TRUE(Action->AddBindings("CycleSnipers=1.0;"));
    EXPECT_EQ(Gui->GetCycleCategory(), 4);
    ASSERT_TRUE(Action->AddBindings("CycleAssaultRifles=1.0;"));
    EXPECT_EQ(Gui->GetCycleCategory(), 3);
    ASSERT_TRUE(Action->AddBindings("CycleSmgs=1.0;"));
    EXPECT_EQ(Gui->GetCycleCategory(), 2);
    ASSERT_TRUE(Action->AddBindings("CyclePistols=1.0;"));
    EXPECT_EQ(Gui->GetCycleCategory(), 1);
    ASSERT_TRUE(Action->AddBindings("CycleCCs=1.0;"));
    EXPECT_EQ(Gui->GetCycleCategory(), 0);
}

namespace
{
    class GuiLifecycleWindow final : public Glacier::IWindowInterface
    {
    public:
        explicit GuiLifecycleWindow(Glacier::ZMenuElements* menus) : IWindowInterface(menus) {}
        void OpenWindow(Glacier::ZResourceManager*, bool, Glacier::ZWINGROUP*, bool) override
        {
            ++Opens;
            m_bOpen = true;
        }
        void CloseWindow(Glacier::ZResourceManager*, bool) override
        {
            ++Closes;
            m_bOpen = false;
        }
        int Opens = 0;
        int Closes = 0;
    };

    class GuiWindowClosedTest : public GuiPostFilterTest
    {
    protected:
        void SetUp() override
        {
            GuiPostFilterTest::SetUp();
            OSD = MakeGeom<Hitman::ZOSD>("CloseNotificationOSD");
            EventCamera = MakeGeom<Hitman::ZHM3CameraEventCameraClass>("HM3EventCamera");
            Info = ZUniMemory::New<Hitman::ZInfoDisplay>();
            Info->InitBaseConRout(&Hitman::ZInfoDisplay::ZInfoDisplay_Producer.m_Data);
            OSD->m_pInfoDisplay = Info;
            // A real non-placeholder weapon sprite avoids requiring an equipped-weapon display.
            OSD->m_iWeaponSprite = 0;
            for (auto& sound : Game->m_BriefingControl.m_aiSoundRefs)
                sound = 0;
            Xml->m_bUnpauseGame = false;
            Xml->m_bCloseSystem = false;
            System = MakeGeom<Glacier::ZWINDOWS>("CloseNotificationWindows");
            System->m_pControlInFocus = nullptr;
            System->m_pMainCamera = nullptr;
            System->m_bClearScreen = true;
            XmlOwner = MakeGeom<Glacier::ZWINDOW>("CloseNotificationOwner");
            XmlOwner->m_rWindows = System->GetRef();
            XmlOwner->AttachEvent(*Xml);
            for (auto& layer : Xml->m_aMenuLayer)
            {
                layer.pParent = nullptr;
                layer.pOverlayFrame = nullptr;
            }
            Xml->m_aMenuLayer[Glacier::ZXMLGUISystem::EMENU].pParent = XmlOwner;
            for (auto& index : Xml->m_aLastIndex)
                index = -1;
            Menu = ZUniMemory::New<GuiLifecycleWindow>(Game->m_pMenuElements);
            Menu->SetName("IngameMenu");
            ASSERT_EQ(Game->m_pMenuElements->m_iNumOfGUIBaseType, 0);
            Game->m_pMenuElements->AddGUIBase(Menu, Glacier::ZMenuElements::EWINDOW);
            ASSERT_EQ(Game->m_OSD, OSD);
            ASSERT_EQ(Game->m_pEventCamera, EventCamera);
        }

        void TearDown() override
        {
            Game->m_pMenuElements->m_iNumOfGUIBaseType = 0;
            ZUniMemory::Delete(Menu);
            Xml->m_iNumOfWindows = 0;
            if (XmlOwner)
                XmlOwner->RemoveEventFromList(Xml);
            Xml->m_pBaseGeom = nullptr;
            ZUniMemory::Delete(Info);
            Game->m_OSD = nullptr;
            Game->m_pEventCamera = nullptr;
            Game->SetAudioOSDInterface(nullptr);
            for (int i = GeomCount - 1; i >= 0; --i)
            {
                auto* base = Geoms[i]->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Geoms[i]);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            GuiPostFilterTest::TearDown();
        }

        template <typename T>
        T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            geom->m_eStatus = Glacier::ZGEOM::STATUS_New;
            if constexpr (std::is_base_of_v<Glacier::ZGROUP, T>)
            {
                geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
                geom->m_NrAttachGeom = 0;
                geom->m_LightList = 0;
            }
            Geoms[GeomCount++] = geom;
            return geom;
        }

        void HideHudAndCamera()
        {
            OSD->DrawOSD(false, false, false);
            EventCamera->HideEventCamera();
        }

        Hitman::ZOSD* OSD = nullptr;
        Hitman::ZHM3CameraEventCameraClass* EventCamera = nullptr;
        Hitman::ZInfoDisplay* Info = nullptr;
        Glacier::ZWINDOWS* System = nullptr;
        Glacier::ZWINDOW* XmlOwner = nullptr;
        GuiLifecycleWindow* Menu = nullptr;
        Glacier::ZGEOM* Geoms[4]{};
        int GeomCount = 0;
    };
}

TEST_F(GuiWindowClosedTest, XmlIngameCloseRestoresHudAndFlagsAcrossReopen)
{
    for (int cycle = 0; cycle < 2; ++cycle)
    {
        SCOPED_TRACE(cycle);
        Gui->MenuOpened(true, Hitman::InGameMenu);
        ASSERT_NO_THROW(Xml->OpenWindow("IngameMenu", true, false));
        EXPECT_EQ(Xml->GetOpenWindowsCount(), 1);
        EXPECT_EQ(Gui->m_MenuOpenFlags, 0x04);
        EXPECT_FALSE(OSD->m_bDrawOSD);
        EXPECT_TRUE(EventCamera->m_bHidden);
        EXPECT_EQ(EventCamera->m_lHiddenCounter, -1);

        ASSERT_NO_THROW(Xml->CloseWindow(false));

        EXPECT_EQ(Xml->GetOpenWindowsCount(), 0);
        EXPECT_EQ(Gui->m_MenuOpenFlags, 0);
        EXPECT_TRUE(OSD->m_bDrawOSD);
        EXPECT_FALSE(EventCamera->m_bHidden);
        EXPECT_EQ(EventCamera->m_lHiddenCounter, 0);
        EXPECT_TRUE(Gui->CanProcessGameplayInput());
    }
    EXPECT_EQ(Menu->Opens, 2);
    EXPECT_EQ(Menu->Closes, 2);
}

TEST_F(GuiWindowClosedTest, XmlCloseAllOverlayRestoresUnderlyingIngameHudAndFlags)
{
    Gui->MenuOpened(true, Hitman::InGameMenu);
    ASSERT_NO_THROW(Xml->OpenWindow("IngameMenu", true, false));
    GuiLifecycleWindow overlay(Game->m_pMenuElements);
    overlay.SetName("UnmappedOverlay");
    overlay.m_bOpen = true;
    overlay.m_bPopOnBack = false;
    Xml->m_apWindowStack[1] = &overlay;
    Xml->m_iNumOfWindows = 2;

    ASSERT_NO_THROW(Xml->CloseWindow(true));

    EXPECT_EQ(overlay.Closes, 1);
    EXPECT_EQ(Xml->GetOpenWindowsCount(), 0);
    EXPECT_EQ(Gui->m_MenuOpenFlags, 0);
    EXPECT_TRUE(OSD->m_bDrawOSD);
    EXPECT_FALSE(EventCamera->m_bHidden);
    EXPECT_EQ(EventCamera->m_lHiddenCounter, 0);
}

TEST_F(GuiWindowClosedTest, WindowClosedInventoryClearsOnlyInventoryBitAndRestoresHud)
{
    Gui->m_MenuOpenFlags = 0x40;
    Gui->MenuOpened(true, Hitman::InventoryMenu);
    ASSERT_EQ(Gui->m_MenuOpenFlags, 0x41);
    ASSERT_FALSE(OSD->m_bDrawOSD);

    Game->m_pMenuElements->WindowClosed("InventoryMenu");

    EXPECT_EQ(Gui->m_MenuOpenFlags, 0x40);
    EXPECT_TRUE(OSD->m_bDrawOSD);
    EXPECT_FALSE(EventCamera->m_bHidden);
    EXPECT_EQ(EventCamera->m_lHiddenCounter, 0);
}

TEST_F(GuiWindowClosedTest, WindowClosedBothBriefingNamesRunRealBriefingTeardown)
{
    for (const char* name : {"MissionBriefing", "TrainingBriefing"})
    {
        SCOPED_TRACE(name);
        Gui->m_MenuOpenFlags = 0xA4;
        Game->m_BriefingControl.m_iCurrentHint = 9;
        OSD->m_iTutorialHighlightType = Hitman::ZOSD::COMPASS;
        HideHudAndCamera();

        Game->m_pMenuElements->WindowClosed(name);

        EXPECT_EQ(Gui->m_MenuOpenFlags, 0x84);
        EXPECT_EQ(Game->m_BriefingControl.m_iCurrentHint, 0);
        EXPECT_EQ(OSD->m_iTutorialHighlightType, Hitman::ZOSD::NONE);
        EXPECT_TRUE(OSD->m_bDrawOSD);
        EXPECT_FALSE(EventCamera->m_bHidden);
        EXPECT_EQ(EventCamera->m_lHiddenCounter, 0);
    }
}

TEST_F(GuiWindowClosedTest, WindowClosedBothLoadResultNamesRestoreHudAndForceErrorBriefing)
{
    for (const char* name : {"LoadSuccessMenu", "LoadErrorMenu"})
    {
        SCOPED_TRACE(name);
        Gui->m_MenuOpenFlags = 0xA5;
        Game->m_bLoadErrorM00 = true;
        Game->m_bForceBriefingM00 = false;
        HideHudAndCamera();

        Game->m_pMenuElements->WindowClosed(name);

        EXPECT_EQ(Gui->m_MenuOpenFlags, 0xA5);
        EXPECT_TRUE(OSD->m_bDrawOSD);
        EXPECT_FALSE(EventCamera->m_bHidden);
        EXPECT_EQ(EventCamera->m_lHiddenCounter, 0);
        EXPECT_TRUE(Game->m_bForceBriefingM00);
    }
}

TEST_F(GuiWindowClosedTest, WindowClosedTutorialOnlyClearsTutorialFlag)
{
    Gui->m_MenuOpenFlags = 0xA5;
    Gui->m_TutorialMenuFlags = 0xAB;
    HideHudAndCamera();

    Game->m_pMenuElements->WindowClosed("TutorialMenu");

    EXPECT_EQ(Gui->m_MenuOpenFlags, 0xA5);
    EXPECT_EQ(Gui->m_TutorialMenuFlags, 0xAA);
    EXPECT_FALSE(OSD->m_bDrawOSD);
    EXPECT_TRUE(EventCamera->m_bHidden);
    EXPECT_EQ(EventCamera->m_lHiddenCounter, -1);
}

TEST_F(GuiWindowClosedTest, WindowClosedNullAndUnknownNamesLeaveGuiHudAndInputUntouched)
{
    Gui->m_MenuOpenFlags = 0xA5;
    Gui->m_TutorialMenuFlags = 0xAB;
    Gui->m_fEnableTime = 17.0f;
    Gui->m_fDisabledInputTime = 23.0f;
    Xml->m_bUnpauseGame = true;
    SysInterface().m_fActualTime.secs = 4096;
    HideHudAndCamera();
    const char* names[]{nullptr, "", "UnknownMenu", "ingamemenu", "TutorialMenuSuffix"};
    for (const char* name : names)
    {
        SCOPED_TRACE(name ? name : "<null>");
        ASSERT_NO_THROW(Game->m_pMenuElements->WindowClosed(name));
        EXPECT_EQ(Gui->m_MenuOpenFlags, 0xA5);
        EXPECT_EQ(Gui->m_TutorialMenuFlags, 0xAB);
        EXPECT_FALSE(OSD->m_bDrawOSD);
        EXPECT_TRUE(EventCamera->m_bHidden);
        EXPECT_EQ(EventCamera->m_lHiddenCounter, -1);
        EXPECT_FLOAT_EQ(Gui->m_fEnableTime, 17.0f);
        EXPECT_FLOAT_EQ(Gui->m_fDisabledInputTime, 23.0f);
    }
}
