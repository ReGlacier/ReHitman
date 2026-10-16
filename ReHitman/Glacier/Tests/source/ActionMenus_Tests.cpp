#include <BloodMoney/Game/UI/ZActionMenu.h>
#include <BloodMoney/Game/UI/ZContainerMenu.h>
#include <BloodMoney/Game/UI/ZDropDisplay.h>
#include <BloodMoney/Game/UI/ZPickupMenu.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/GUI/ZLINEOBJ.h>
#include <Glacier/GUI/ZWINPIC.h>
#include <Glacier/Items/ZItem.h>
#include <Glacier/RTP/PropertyTypes.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Tests/EngineFixture.h>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZActionMenuFade) == 0x60);
    static_assert(sizeof(ZActionMenuBase) == 0x808);
    static_assert(sizeof(ZActionMenu) == 0x810);
    static_assert(sizeof(ZPickupMenu) == 0x808);
    static_assert(std::is_base_of_v<ZActionMenuBase, ZPickupMenu>);
    static_assert(!std::is_abstract_v<ZPickupMenu>);
    static_assert(sizeof(ZContainerMenu) == 0x658);
    static_assert(sizeof(ZDropDisplay) == 0xD0);
    static_assert(sizeof(ZActionMenuBase::sActionEntry) == 0x28);
    static_assert(sizeof(ZContainerMenu::sEntry) == 0x20);
    static_assert(std::is_abstract_v<ZActionMenuFade>);
    static_assert(std::is_abstract_v<ZActionMenuBase>);
    static_assert(!std::is_abstract_v<ZActionMenu>);
    static_assert(!std::is_abstract_v<ZDropDisplay>);

    const ZROUTCLASSINFO FadeProbeInfo("FadeProbe", sizeof(ZActionMenuFade), nullptr,
        "FadeProbe", "ZWINDOW", 1, 16, nullptr);

    class FadeProbe final : public ZActionMenuFade
    {
    public:
        FadeProbe() { InitBaseConRout(&FadeProbeInfo); }
        void SetVisibility(float visibility) override { LastVisibility = visibility; ++VisibilityCalls; }
        float LastVisibility = -1.0f;
        int VisibilityCalls = 0;
    };

    class MenuPictureProbe final : public ZWINPIC
    {
    public:
        using ZWINPIC::ZWINPIC;
        void SetAlpha(uint8_t alpha) override { Alpha = alpha; }
        void Draw(ZDrawBuffer*, ZCameraSpace*, const ZMat3x3&, const ZVector3& position) override
        {
            ++DrawCalls;
            Position = position;
        }
        uint8_t Alpha = 0;
        int DrawCalls = 0;
        ZVector3 Position{};
    };

    class MenuTextProbe final : public ZLINEOBJ
    {
    public:
        using ZLINEOBJ::ZLINEOBJ;
        void SetAlpha(uint8_t alpha) override { Alpha = alpha; }
        bool SetText(const char* text) override { Text = text; return true; }
        void Clear() override { Text.clear(); ++ClearCalls; }
        void Draw(ZDrawBuffer*, ZCameraSpace*, const ZMat3x3&, const ZVector3& position) override
        {
            ++DrawCalls;
            Position = position;
        }
        uint8_t Alpha = 0;
        int ClearCalls = 0;
        int DrawCalls = 0;
        ZVector3 Position{};
        zstring Text;
    };

    class ForceUpdateProbe final : public ZActionMenu
    {
    public:
        ForceUpdateProbe() { InitBaseConRout(&FadeProbeInfo); }
        void ForceUpdateEntryList() override { ++Calls; }
        int Calls = 0;
    };

    class MenuInputSystem final : public ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };

    struct MenuConfigurationState
    {
        void Capture()
        {
            MouseSpeed = CConfiguration::m_fMouseSpeed;
            InitConfig = CConfiguration::m_bInitConfig;
            WideScreen = CConfiguration::m_bWideScreen;
            CheatsEnabled = CConfiguration::m_bCheatsEnabled;
            for (int player = 0; player < CConfiguration::NUMBER_OF_PLAYERS; ++player)
            {
                InvertVertical[player] = CConfiguration::m_bInvertVertical[player];
                InvertHorizontal[player] = CConfiguration::m_bInvertHorizontal[player];
                ControlMode[player] = CConfiguration::m_iControlMode[player];
                AutoSave[player] = CConfiguration::m_bAutoSaveEnabled[player];
            }
        }

        void Restore() const
        {
            CConfiguration::m_fMouseSpeed = MouseSpeed;
            CConfiguration::m_bInitConfig = InitConfig;
            CConfiguration::m_bWideScreen = WideScreen;
            CConfiguration::m_bCheatsEnabled = CheatsEnabled;
            for (int player = 0; player < CConfiguration::NUMBER_OF_PLAYERS; ++player)
            {
                CConfiguration::m_bInvertVertical[player] = InvertVertical[player];
                CConfiguration::m_bInvertHorizontal[player] = InvertHorizontal[player];
                CConfiguration::m_iControlMode[player] = ControlMode[player];
                CConfiguration::m_bAutoSaveEnabled[player] = AutoSave[player];
            }
        }

        float MouseSpeed{};
        bool InitConfig{};
        bool WideScreen{};
        bool CheatsEnabled{};
        bool InvertVertical[CConfiguration::NUMBER_OF_PLAYERS]{};
        bool InvertHorizontal[CConfiguration::NUMBER_OF_PLAYERS]{};
        uint32_t ControlMode[CConfiguration::NUMBER_OF_PLAYERS]{};
        bool AutoSave[CConfiguration::NUMBER_OF_PLAYERS]{};
    };

    class BindingNameProbe final : public ZActionManager
    {
    public:
        BindingNameProbe() : Previous(Action::instance) { Action::instance = this; }
        ~BindingNameProbe() override { Action::instance = Previous; }
        const char* GetSystemKeyName(const char* action, bool firstKey) override
        {
            LastAction = action;
            FirstKey = firstKey;
            ++SystemCalls;
            return SystemName;
        }
        const char* GetKeyName(const char* action) override
        {
            LastAction = action;
            ++FallbackCalls;
            return "fallback";
        }
        ZActionManager* Previous;
        const char* SystemName = "e";
        const char* LastAction = nullptr;
        bool FirstKey = false;
        int SystemCalls = 0;
        int FallbackCalls = 0;
    };

    class ScopedMenuGame
    {
    public:
        ScopedMenuGame() : Previous(g_pGameData), Game(ZUniMemory::New<ZHM3GameData>())
        {
            Game->m_pTotalWeaponPrims = nullptr;
            Game->m_pUsedWeaponPrims = nullptr;
            Game->m_pBigWeaponPrims = nullptr;
        }
        ~ScopedMenuGame()
        {
            ZUniMemory::Delete(Game);
            g_pGameData = Previous;
        }
        ZGameData* Previous;
        ZHM3GameData* Game;
    };

    class PickupBindingResources final : public ResourceCollection
    {
    public:
        const char* GetResourceText(const char* base, const char* key) override
        {
            LastBase = base;
            LastKey = key;
            return "space";
        }
        const char* LastBase = nullptr;
        const char* LastKey = nullptr;
    };

    class MenuTestGameData final : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return 0; }
    };

    class ActionMenusTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousGeomEventLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousGame = g_pGameData;
            PreviousInput = SysInput::instance;
            PreviousActionSequence = ZActionManager::m_iSeq;
            ConfigurationState.Capture();
            PreviousFade = ZActionMenuFade::m_lFadeAllInstances;
            PreviousFadingCount = ZActionMenuFade::m_lNumFadingInstances;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            // ZActionManager parses static analog binds during construction; game menu
            // construction also creates ZDefaultOptions, which requires configuration.
            Input = ZUniMemory::New<MenuInputSystem>();
            SysInput::instance = Input;
            PreviousConfiguration = SysInterface().m_pConfiguration;
            Configuration = ZUniMemory::New<CConfiguration>();
            SysInterface().m_pConfiguration = Configuration;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 32, 0x10000, 4096, 0x10000);
            SysInterface().m_fActualTimeDelta = 0.1f;
            Game = ZUniMemory::New<MenuTestGameData>();
            g_pGameData = Game;
        }

        void TearDown() override
        {
            for (int index = EventCount - 1; index >= 0; --index)
            {
                Events[index]->m_pBaseGeom = nullptr;
                Events[index]->Delete();
            }
            for (int index = GeomCount - 1; index >= 0; --index)
            {
                auto* base = Geoms[index]->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Geoms[index]);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            ConfigurationState.Restore();
            ZUniMemory::Delete(Input);
            SysInput::instance = PreviousInput;
            ZActionManager::m_iSeq = PreviousActionSequence;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousGeomEventLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            ZActionMenuFade::m_lFadeAllInstances = PreviousFade;
            ZActionMenuFade::m_lNumFadingInstances = PreviousFadingCount;
        }

        template <typename T> T* MakeGeom()
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>("MenuTest", base);
            Geoms[GeomCount++] = geom;
            return geom;
        }

        template <typename T> T* MakeEvent(const char* name)
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            if (!event) return nullptr;
            Events[EventCount++] = event;
            return dynamic_cast<T*>(event);
        }

        MenuInputSystem* Input = nullptr;
        SysInput::ZInterface* PreviousInput = nullptr;
        CConfiguration* Configuration = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        MenuConfigurationState ConfigurationState;
        int32_t PreviousActionSequence = 0;
        MenuTestGameData* Game = nullptr;
        ZGameData* PreviousGame = nullptr;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousGeomEventLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        int PreviousFade = 0;
        int PreviousFadingCount = 0;
        ZBaseConRout* Events[8]{};
        int EventCount = 0;
        ZGEOM* Geoms[24]{};
        int GeomCount = 0;
    };

    TEST_F(ActionMenusTest, FactoryAliasesAndAnonymousPcMetadata)
    {
        struct Expectation { const char* Name; uint32_t Size; uint32_t Cases; uint32_t Priority; uint32_t Properties; };
        const Expectation expectations[] = {
            {"ActionMenu", 0x810, 48, 2, 9}, {"ZWINDOW_ActionMenu", 0x810, 48, 2, 9},
            {"ContainerMenu", 0x658, 48, 1, 4}, {"ZWINDOW_ContainerMenu", 0x658, 48, 1, 4},
            {"DropDisplay", 0xD0, 16, 1, 9}, {"ZWINGROUP_DropDisplay", 0xD0, 16, 1, 9},
            {"PickupMenu", 0x808, 48, 2, 9}, {"ZWINDOW_PickupMenu", 0x808, 48, 2, 9}};
        for (const auto& expected : expectations)
        {
            auto* producer = ZBaseConRout::GetFactory().Find(expected.Name);
            ASSERT_NE(producer, nullptr);
            EXPECT_EQ(producer->Size(), expected.Size);
            EXPECT_EQ(producer->m_lPrio, expected.Priority);
            auto* event = MakeEvent<ZBaseConRout>(expected.Name);
            ASSERT_NE(event, nullptr);
            EXPECT_EQ(event->m_lRoutCases, expected.Cases);
            const auto& info = event->GetProperties();
            EXPECT_EQ(info.Name, nullptr);
            EXPECT_EQ(info.Super, &ZEventBase::Info);
            uint32_t count = 0;
            for (auto* node = info.First; node; node = node->m_Next)
            {
                EXPECT_EQ(node->m_Name, nullptr);
                EXPECT_EQ(node->m_Filter, 1u);
                ++count;
            }
            EXPECT_EQ(count, expected.Properties);
            if (auto* container = dynamic_cast<ZContainerMenu*>(event)) container->End();
        }
    }

    TEST_F(ActionMenusTest, FadeInitSetsNativeStateAndWindowControl)
    {
        FadeProbe fade;
        auto* window = MakeGeom<ZWINDOW>();
        fade.m_pBaseGeom = window;
        ZActionMenuFade::m_lFadeAllInstances = -1;
        ZActionMenuFade::m_lNumFadingInstances = 7;
        fade.Init();
        EXPECT_FLOAT_EQ(fade.m_fVisibility, 1.0f);
        EXPECT_FLOAT_EQ(fade.m_fCurrentAlpha, 254.0f);
        EXPECT_EQ(ZActionMenuFade::m_lNumFadingInstances, 2);
        EXPECT_EQ(ZActionMenuFade::m_lFadeAllInstances, 0);
        EXPECT_FALSE(fade.m_bMenuOpen);
        EXPECT_FALSE(fade.m_bInitsDone);
        EXPECT_FALSE(fade.m_bDisabled);
        EXPECT_FALSE(fade.m_bUseBigButtonSymbol_PcOnly);
        EXPECT_NE(window->m_lGroupCon & 0x400u, 0u);
        fade.m_pBaseGeom = nullptr;
    }

    TEST_F(ActionMenusTest, FadeInUsesActualDeltaSquaredVisibilityAndSharedCompletion)
    {
        FadeProbe first;
        FadeProbe second;
        first.m_fVisibility = second.m_fVisibility = 0.9f;
        first.m_bMenuOpen = second.m_bMenuOpen = false;
        ZActionMenuFade::m_lFadeAllInstances = 1;
        ZActionMenuFade::m_lNumFadingInstances = 2;
        first.FrameUpdate();
        EXPECT_FLOAT_EQ(first.m_fVisibility, 1.0f);
        EXPECT_FLOAT_EQ(first.LastVisibility, 1.0f);
        EXPECT_EQ(ZActionMenuFade::m_lNumFadingInstances, 1);
        EXPECT_EQ(ZActionMenuFade::m_lFadeAllInstances, 1);
        second.FrameUpdate();
        EXPECT_EQ(ZActionMenuFade::m_lNumFadingInstances, 2);
        EXPECT_EQ(ZActionMenuFade::m_lFadeAllInstances, 0);
        first.FrameUpdate();
        EXPECT_EQ(first.VisibilityCalls, 1);
    }

    TEST_F(ActionMenusTest, FadeOutProtectsOpenMenuAndStopsAtPointTwo)
    {
        FadeProbe fade;
        fade.m_fVisibility = 0.3f;
        fade.m_bMenuOpen = true;
        ZActionMenuFade::m_lFadeAllInstances = -1;
        ZActionMenuFade::m_lNumFadingInstances = 2;
        fade.FrameUpdate();
        EXPECT_EQ(fade.VisibilityCalls, 0);
        fade.m_bMenuOpen = false;
        fade.FrameUpdate();
        EXPECT_FLOAT_EQ(fade.m_fVisibility, 0.2f);
        EXPECT_FLOAT_EQ(fade.LastVisibility, 0.04f);
        EXPECT_EQ(ZActionMenuFade::m_lNumFadingInstances, 1);
    }

    TEST_F(ActionMenusTest, UppercasePreservesUtf8AndPcSpecialCases)
    {
        zstring text("PREFIX:");
        ZActionMenuFade::AppendUppercaseText(text, "drop \xC3\xA4\xC3\xB6\xC3\xBC\xC3\x9F \xE2\x82\xAC \xF0\x9F\x98\x80");
        EXPECT_STREQ(text.c_str(), "PREFIX:DROP \xC3\x84\xC3\x96\xC3\x9C\xC3\x9F \xE2\x82\xAC \xF0\x9F\x98\x80");
    }

    TEST_F(ActionMenusTest, ActionInitAndEndKeepNativeLayoutState)
    {
        auto* menu = MakeEvent<ZActionMenu>("ActionMenu");
        ASSERT_NE(menu, nullptr);
        menu->m_pBaseGeom = MakeGeom<ZWINDOW>();
        menu->Init();
        EXPECT_EQ(menu->m_pSelectedAction, nullptr);
        EXPECT_FALSE(menu->m_bSelectionCancelled);
        EXPECT_TRUE(menu->m_bActionMenuThis);
        EXPECT_TRUE(menu->m_bChanged);
        EXPECT_FALSE(menu->m_bSkipFrame);
        EXPECT_EQ(menu->m_LastRetrievedEntry.m_eActionType, eNone);
        EXPECT_NE(menu->m_pGreyishColorset, nullptr);
        menu->End();
        EXPECT_EQ(menu->m_pGreyishColorset, nullptr);
        EXPECT_TRUE(menu->m_ActionEntrys.IsEmpty());
    }

    TEST_F(ActionMenusTest, NativeNoOpUpdateDoesNotRebuildActionList)
    {
        auto* menu = MakeEvent<ZActionMenu>("ActionMenu");
        ASSERT_NE(menu, nullptr);
        ZActionMenuBase::sActionEntry entry{};
        entry.m_eActionType = eCancel;
        menu->m_ActionEntrys.Add(&entry, 0.0f);
        menu->UpdateEntryList();
        EXPECT_EQ(menu->m_ActionEntrys.Count(), 1u);
        EXPECT_EQ(menu->GetFastFocused().m_eActionType, eCancel);
    }

    TEST_F(ActionMenusTest, CancelSelectionDoesNotRemoveEntryAndSkipsOneFrame)
    {
        auto* menu = MakeEvent<ZActionMenu>("ActionMenu");
        ASSERT_NE(menu, nullptr);
        ZActionMenuBase::sActionEntry cancel{};
        cancel.m_eActionType = eCancel;
        menu->m_ActionEntrys.Add(&cancel, 0.0f);
        menu->m_lCurrentFocused = 0;
        menu->m_bMenuOpen = true;
        menu->m_bSkipFrame = false;
        EXPECT_EQ(menu->GetFocused(false).m_eActionType, eCancel);
        EXPECT_EQ(menu->m_ActionEntrys.Count(), 1u);
        EXPECT_TRUE(menu->m_bSkipFrame);
        menu->FrameUpdate();
        EXPECT_FALSE(menu->m_bSkipFrame);
    }

    TEST_F(ActionMenusTest, ClosedSelectionAndBoundaryNavigationHaveNoSideEffects)
    {
        auto* menu = MakeEvent<ZActionMenu>("ActionMenu");
        ASSERT_NE(menu, nullptr);
        menu->m_bMenuOpen = false;
        menu->m_lCurrentFocused = 0;
        EXPECT_EQ(menu->GetFocused(false).pAction, nullptr);
        EXPECT_FALSE(menu->Open());
        EXPECT_FALSE(menu->FocusUp());
        EXPECT_FALSE(menu->FocusDown());
        ZActionMenuFade::m_lFadeAllInstances = -1;
        menu->Close();
        EXPECT_EQ(ZActionMenuFade::m_lFadeAllInstances, 1);
    }

    TEST_F(ActionMenusTest, ContainerRecordSortingIsIndependentFromActionRecord)
    {
        auto* menu = MakeEvent<ZContainerMenu>("ContainerMenu");
        ASSERT_NE(menu, nullptr);
        ZContainerMenu::sEntry cancel{};
        cancel.m_eActionType = eCancel;
        ZContainerMenu::sEntry item{};
        item.m_eActionType = ePlaceItem;
        menu->m_Entries.Add(&cancel, 0.0f);
        menu->m_Entries.Add(&item, 10.0f);
        EXPECT_EQ(menu->m_Entries.Get(0)->m_eActionType, ePlaceItem);
        EXPECT_EQ(menu->m_Entries.Get(1)->m_eActionType, eCancel);
        menu->m_bMenuOpen = true;
        menu->m_lCurrentFocused = 1;
        EXPECT_EQ(menu->GetFocused().m_eActionType, eCancel);
        EXPECT_EQ(menu->m_lCurrentFocused, 0u);
        EXPECT_EQ(menu->m_Entries.Count(), 2u);
        menu->Close();
        EXPECT_EQ(menu->GetFocused().m_pItem, nullptr);
        menu->End();
    }

    TEST_F(ActionMenusTest, DropAlphaAndModifiedSelectExactlyOneButton)
    {
        auto* drop = MakeEvent<ZDropDisplay>("DropDisplay");
        ASSERT_NE(drop, nullptr);
        auto* focus = MakeGeom<MenuPictureProbe>();
        auto* normal = MakeGeom<MenuPictureProbe>();
        auto* large = MakeGeom<MenuPictureProbe>();
        auto* label = MakeGeom<MenuTextProbe>();
        auto* labelOutline = MakeGeom<MenuTextProbe>();
        auto* character = MakeGeom<MenuTextProbe>();
        auto* characterOutline = MakeGeom<MenuTextProbe>();
        drop->m_pFocusBar = focus;
        drop->m_pButtonSymbol = normal;
        drop->m_pBigButtonSymbol_PcOnly = large;
        drop->m_pText = label;
        drop->m_pTextOutline = labelOutline;
        drop->m_pButtonSymbolChar_PcOnly = character;
        drop->m_pButtonSymbolChar_PcOnlyOutline = characterOutline;
        drop->m_bHasLabel = false;
        drop->m_bUseBigButtonSymbol_PcOnly = false;
        drop->SetVisibility(0.5f);
        EXPECT_EQ(normal->Alpha, 70);
        EXPECT_EQ(large->Alpha, 0);
        EXPECT_EQ(label->Alpha, 70);
        drop->m_bHasLabel = true;
        drop->m_bUseBigButtonSymbol_PcOnly = true;
        drop->SetVisibility(0.5f);
        EXPECT_EQ(large->Alpha, 127);
        EXPECT_EQ(normal->Alpha, 70);
        EXPECT_EQ(focus->Alpha, 127);
        EXPECT_EQ(characterOutline->Alpha, 127);
        drop->m_bInitsDone = true;
        normal->m_bModified = true;
        drop->SetModified(false);
        EXPECT_TRUE(normal->m_bModified);
        EXPECT_FALSE(large->m_bModified);
        EXPECT_FALSE(label->m_bModified);
        EXPECT_FALSE(character->m_bModified);
    }

    TEST_F(ActionMenusTest, DropDrawIncludesLabelOnlyWhenAvailableAndOffsetsOutlines)
    {
        auto* drop = MakeEvent<ZDropDisplay>("DropDisplay");
        ASSERT_NE(drop, nullptr);
        auto* focus = MakeGeom<MenuPictureProbe>();
        auto* normal = MakeGeom<MenuPictureProbe>();
        auto* label = MakeGeom<MenuTextProbe>();
        auto* labelOutline = MakeGeom<MenuTextProbe>();
        auto* character = MakeGeom<MenuTextProbe>();
        auto* characterOutline = MakeGeom<MenuTextProbe>();
        drop->m_pFocusBar = focus;
        drop->m_pButtonSymbol = normal;
        drop->m_pText = label;
        drop->m_pTextOutline = labelOutline;
        drop->m_pButtonSymbolChar_PcOnly = character;
        drop->m_pButtonSymbolChar_PcOnlyOutline = characterOutline;
        drop->m_bDisabled = false;
        drop->m_bUseBigButtonSymbol_PcOnly = false;
        drop->m_bHasLabel = false;
        drop->m_vButtonPosition = {10.0f, 20.0f, 0.0f};
        drop->m_vButtonCharacterPosition = {14.0f, 34.0f, 0.0f};
        drop->m_vLabelPosition = {62.0f, 33.0f, 0.0f};
        drop->m_vFocusBarPosition = {62.0f, 20.0f, 0.0f};
        ZMat3x3 transform{};
        ZVector3 position{};
        drop->Draw(nullptr, nullptr, transform, position);
        EXPECT_EQ(label->DrawCalls, 0);
        EXPECT_EQ(normal->DrawCalls, 1);
        EXPECT_EQ(focus->DrawCalls, 0);
        EXPECT_FLOAT_EQ(characterOutline->Position.x, 15.0f);
        EXPECT_FLOAT_EQ(characterOutline->Position.y, 35.0f);
        drop->m_bHasLabel = true;
        drop->Draw(nullptr, nullptr, transform, position);
        EXPECT_EQ(label->DrawCalls, 1);
        EXPECT_EQ(focus->DrawCalls, 1);
        EXPECT_FLOAT_EQ(labelOutline->Position.x, 63.0f);
        EXPECT_FLOAT_EQ(labelOutline->Position.y, 34.0f);
        drop->m_bDisabled = true;
        drop->Draw(nullptr, nullptr, transform, position);
        EXPECT_EQ(normal->DrawCalls, 2);
    }

    TEST_F(ActionMenusTest, ClearLastRetrievedPreservesPresentationAndExtraItem)
    {
        auto* menu = MakeEvent<ZActionMenu>("ActionMenu");
        ASSERT_NE(menu, nullptr);
        auto* text = MakeGeom<MenuTextProbe>();
        auto* extra = MakeGeom<ZItem>();
        ZAction action;
        action.InitBaseConRout(&FadeProbeInfo);
        auto& last = menu->m_LastRetrievedEntry;
        last.m_pText = text;
        last.m_pTextOutline = text;
        last.m_fPrio = 37.0f;
        last.m_v3Position = {1.0f, 2.0f, 3.0f};
        last.pAction = &action;
        last.pActionObject = extra;
        last.m_eActionType = ePlace;
        last.pExtra = extra;
        menu->ClearLastRetrieved();
        EXPECT_EQ(last.m_pText, text);
        EXPECT_EQ(last.m_pTextOutline, text);
        EXPECT_FLOAT_EQ(last.m_fPrio, 37.0f);
        EXPECT_FLOAT_EQ(last.m_v3Position.z, 3.0f);
        EXPECT_EQ(last.pAction, nullptr);
        EXPECT_EQ(last.pActionObject, nullptr);
        EXPECT_EQ(last.m_eActionType, eNone);
        EXPECT_EQ(last.pExtra, extra);
    }

    TEST_F(ActionMenusTest, ContainerInvalidOpenAndBoundaryFocusDoNotTouchSound)
    {
        auto* menu = MakeEvent<ZContainerMenu>("ContainerMenu");
        ASSERT_NE(menu, nullptr);
        menu->m_lCurrentFocused = 0;
        menu->m_bMenuOpen = true;
        menu->Open(true, nullptr);
        EXPECT_FALSE(menu->m_bMenuOpen);
        EXPECT_FALSE(menu->FocusUp());
        EXPECT_FALSE(menu->FocusDown());
        menu->End();
    }

    TEST_F(ActionMenusTest, ActionDrawDistinguishesClosedSummaryAndOpenList)
    {
        auto* menu = MakeEvent<ZActionMenu>("ActionMenu");
        ASSERT_NE(menu, nullptr);
        auto* normal = MakeGeom<MenuPictureProbe>();
        auto* focus = MakeGeom<MenuPictureProbe>();
        auto* more = MakeGeom<MenuPictureProbe>();
        auto* character = MakeGeom<MenuTextProbe>();
        auto* characterOutline = MakeGeom<MenuTextProbe>();
        menu->m_pButtonSymbol = normal;
        menu->m_pFocusBar = focus;
        menu->m_pMoreSymbol = more;
        menu->m_pButtonSymbolChar_PcOnly = character;
        menu->m_pButtonSymbolChar_PcOnlyOutline = characterOutline;
        menu->m_bDisabled = false;
        menu->m_bUseBigButtonSymbol_PcOnly = false;
        menu->m_bMenuOpen = false;
        menu->m_lCurrentFocused = 1;
        menu->m_fXPos = 10.0f;
        menu->m_fYPos = 20.0f;
        menu->m_fAddActionMenuOffsetFromSymbol = 20.0f;
        MenuTextProbe* foreground[3];
        for (uint32_t index = 0; index < 3; ++index)
        {
            ZActionMenuBase::sActionEntry entry{};
            foreground[index] = MakeGeom<MenuTextProbe>();
            entry.m_pText = foreground[index];
            entry.m_pTextOutline = MakeGeom<MenuTextProbe>();
            entry.m_v3Position = {62.0f, 32.0f + index * 16.0f, 0.0f};
            menu->m_ActionEntrys.Add(&entry, 10.0f - index);
        }
        ZMat3x3 transform{};
        ZVector3 position{};
        menu->Draw(nullptr, nullptr, transform, position);
        EXPECT_EQ(foreground[0]->DrawCalls, 1);
        EXPECT_EQ(foreground[1]->DrawCalls, 0);
        EXPECT_EQ(more->DrawCalls, 1);
        EXPECT_EQ(focus->DrawCalls, 0);
        EXPECT_FLOAT_EQ(more->Position.y, 35.0f);
        menu->m_bMenuOpen = true;
        menu->Draw(nullptr, nullptr, transform, position);
        EXPECT_EQ(foreground[0]->DrawCalls, 2);
        EXPECT_EQ(foreground[1]->DrawCalls, 1);
        EXPECT_EQ(foreground[2]->DrawCalls, 1);
        EXPECT_EQ(focus->DrawCalls, 1);
        EXPECT_FALSE(menu->m_bInitDraw);
    }

    TEST_F(ActionMenusTest, ConcreteActionForceUpdateDispatchesVirtually)
    {
        ForceUpdateProbe probe;
        ZActionMenu& menu = probe;
        menu.ForceUpdateEntryList();
        EXPECT_EQ(probe.Calls, 1);
    }

    TEST_F(ActionMenusTest, PickupUsesNativeBaseExtentAndInitMode)
    {
        auto* pickup = MakeEvent<ZPickupMenu>("PickupMenu");
        ASSERT_NE(pickup, nullptr);
        pickup->m_pBaseGeom = MakeGeom<ZWINDOW>();
        pickup->Init();
        EXPECT_FALSE(pickup->m_bActionMenuThis);
        EXPECT_EQ(pickup->GetEventPriority(), ZEventBase::PRIORITY_AboveNormal);
        EXPECT_EQ(&pickup->GetProperties(), &ZPickupMenu::Info);
        EXPECT_TRUE(pickup->m_ActionEntrys.IsEmpty());
        pickup->End();
    }

    TEST_F(ActionMenusTest, FastPickupEmptyOrCancelOnlyPreservesPreviousRetrieval)
    {
        auto* pickup = MakeEvent<ZPickupMenu>("PickupMenu");
        ASSERT_NE(pickup, nullptr);
        ZAction previous;
        previous.InitBaseConRout(&FadeProbeInfo);
        pickup->m_LastRetrievedEntry.pAction = &previous;
        pickup->m_LastRetrievedEntry.m_eActionType = ePickup;
        pickup->m_lCurrentFocused = 7;
        EXPECT_EQ(pickup->GetFastPickup(), nullptr);
        EXPECT_EQ(pickup->m_LastRetrievedEntry.pAction, &previous);
        ZActionMenuBase::sActionEntry cancel{};
        cancel.m_eActionType = eCancel;
        pickup->m_ActionEntrys.Add(&cancel, 0.0f);
        EXPECT_EQ(pickup->GetFastPickup(), nullptr);
        EXPECT_EQ(pickup->m_lCurrentFocused, 7u);
        EXPECT_EQ(pickup->m_LastRetrievedEntry.pAction, &previous);
    }

    TEST_F(ActionMenusTest, FastPickupReturnsActionAndRecyclesBothTextObjects)
    {
        ScopedMenuGame scopedGame;
        auto* pool = MakeGeom<ZWINGROUP>();
        auto* xml = ZUniMemory::New<ZXMLGUISystem>();
        xml->InitBaseConRout(&FadeProbeInfo);
        xml->m_ResourceManager.m_pWinGroupLineObjs = pool;
        scopedGame.Game->m_pMenuElements->m_pXMLGUISystem = xml;
        auto* pickup = MakeEvent<ZPickupMenu>("PickupMenu");
        ASSERT_NE(pickup, nullptr);
        ZAction action;
        action.InitBaseConRout(&FadeProbeInfo);
        auto* text = MakeGeom<MenuTextProbe>();
        auto* outline = MakeGeom<MenuTextProbe>();
        ZActionMenuBase::sActionEntry entry{};
        entry.m_pText = text;
        entry.m_pTextOutline = outline;
        entry.pAction = &action;
        entry.m_eActionType = ePickup;
        ZActionMenuBase::sActionEntry cancel{};
        cancel.m_eActionType = eCancel;
        pickup->m_ActionEntrys.Add(&cancel, 0.0f);
        pickup->m_ActionEntrys.Add(&entry, 100.0f);
        pickup->m_bMenuOpen = false;
        pickup->m_lCurrentFocused = 1;
        ZActionMenuBase& base = *pickup;
        EXPECT_EQ(base.GetFastPickup(), &action);
        EXPECT_EQ(pickup->m_ActionEntrys.Count(), 1u);
        EXPECT_EQ(pickup->m_lCurrentFocused, 0u);
        EXPECT_TRUE(pickup->m_bSkipFrame);
        EXPECT_EQ(pickup->m_LastRetrievedEntry.pAction, nullptr);
        EXPECT_EQ(pickup->m_LastRetrievedEntry.m_eActionType, eNone);
        EXPECT_EQ(text->ClearCalls, 1);
        EXPECT_EQ(outline->ClearCalls, 1);
        EXPECT_EQ(pool->ChildCount(), 2u);
        pool->DetachGeom(text->BaseGeom(), false);
        pool->DetachGeom(outline->BaseGeom(), false);
        scopedGame.Game->m_pMenuElements->m_pXMLGUISystem = nullptr;
        ZUniMemory::Delete(xml);
    }

    TEST_F(ActionMenusTest, PickupFiltersPreviouslyRetrievedDoorsAndDisabledActions)
    {
        auto* pickup = MakeEvent<ZPickupMenu>("PickupMenu");
        ASSERT_NE(pickup, nullptr);
        pickup->ClearLastRetrieved();
        EXPECT_TRUE(pickup->IgnoreAction(nullptr));
        ZAction action;
        action.InitBaseConRout(&FadeProbeInfo);
        pickup->m_LastRetrievedEntry.pAction = &action;
        EXPECT_TRUE(pickup->IgnoreAction(&action));
        pickup->ClearLastRetrieved();
        for (auto type : {AT_OPENDOOR, AT_CLOSEDOOR, AT_PEEKHOLE, AT_PICKDOOR})
        {
            action.m_eType = type;
            EXPECT_TRUE(pickup->IgnoreAction(&action));
        }
        action.m_eType = AT_PICKUP;
        for (uint32_t flag : {1u, 2u, 4u})
        {
            action.m_lActionControl = flag;
            EXPECT_TRUE(pickup->IgnoreAction(&action));
        }
    }

    TEST_F(ActionMenusTest, PickupClothesLabelUsesNativeActionNameAndHandlesEmptyName)
    {
        auto* pickup = MakeEvent<ZPickupMenu>("PickupMenu");
        ASSERT_NE(pickup, nullptr);
        ZAction action;
        action.InitBaseConRout(&FadeProbeInfo);
        action.m_eType = AT_CLOTHES;
        EXPECT_TRUE(pickup->GetPickupName(&action, nullptr).empty());
        action.m_szActionName = "change clothes";
        const auto label = pickup->GetPickupName(&action, nullptr);
        EXPECT_STREQ(label.c_str(), "CHANGE CLOTHES");
    }

    TEST_F(ActionMenusTest, BindingLabelsSelectNativeActionAndSingleOrThreeByteSymbol)
    {
        BindingNameProbe bindings;
        auto* menu = MakeEvent<ZPickupMenu>("PickupMenu");
        ASSERT_NE(menu, nullptr);
        auto* owner = MakeGeom<ZWINDOW>();
        auto* text = MakeGeom<MenuTextProbe>();
        auto* outline = MakeGeom<MenuTextProbe>();
        menu->m_pBaseGeom = owner;
        menu->m_pButtonSymbolChar_PcOnly = text;
        menu->m_pButtonSymbolChar_PcOnlyOutline = outline;
        owner->BaseGeom()->SetName("PickupAction");
        bindings.SystemName = "e";
        menu->UpdateButtonSymbols();
        EXPECT_STREQ(bindings.LastAction, "PickupFast");
        EXPECT_TRUE(bindings.FirstKey);
        EXPECT_FALSE(menu->m_bUseBigButtonSymbol_PcOnly);
        EXPECT_STREQ(text->Text.c_str(), "E");
        EXPECT_STREQ(outline->Text.c_str(), "E");
        owner->BaseGeom()->SetName("ActionMenu");
        bindings.SystemName = "return";
        menu->UpdateButtonSymbols();
        EXPECT_STREQ(bindings.LastAction, "ActionMenuFast");
        EXPECT_TRUE(menu->m_bUseBigButtonSymbol_PcOnly);
        EXPECT_STREQ(text->Text.c_str(), "RET");
        bindings.SystemName = "\xE4";
        menu->UpdateButtonSymbols();
        EXPECT_FALSE(menu->m_bUseBigButtonSymbol_PcOnly);
        EXPECT_STREQ(text->Text.c_str(), "\xC3\x84");
        owner->BaseGeom()->SetName("DropDisplay");
        bindings.SystemName = "q";
        menu->UpdateButtonSymbols();
        EXPECT_STREQ(bindings.LastAction, "DropItem");
        EXPECT_FALSE(menu->m_bUseBigButtonSymbol_PcOnly);
        EXPECT_STREQ(text->Text.c_str(), "Q");
    }

    TEST_F(ActionMenusTest, EmptySystemBindingQueriesButDoesNotDisplayFallback)
    {
        BindingNameProbe bindings;
        auto* menu = MakeEvent<ZPickupMenu>("PickupMenu");
        ASSERT_NE(menu, nullptr);
        menu->m_pBaseGeom = MakeGeom<ZWINDOW>();
        auto* text = MakeGeom<MenuTextProbe>();
        auto* outline = MakeGeom<MenuTextProbe>();
        text->Text = "PREVIOUS";
        outline->Text = "PREVIOUS";
        menu->m_pButtonSymbolChar_PcOnly = text;
        menu->m_pButtonSymbolChar_PcOnlyOutline = outline;
        menu->m_bUseBigButtonSymbol_PcOnly = true;
        bindings.SystemName = "";
        menu->UpdateButtonSymbols();
        EXPECT_EQ(bindings.FallbackCalls, 1);
        EXPECT_TRUE(menu->m_bUseBigButtonSymbol_PcOnly);
        EXPECT_STREQ(text->Text.c_str(), "PREVIOUS");
        EXPECT_STREQ(outline->Text.c_str(), "PREVIOUS");
    }

    TEST_F(ActionMenusTest, PickupUnconfiguredControlUsesFullLocalizedSpaceLabel)
    {
        BindingNameProbe bindings;
        ScopedMenuGame scopedGame;
        PickupBindingResources resources;
        auto* previousResources = EngineData().m_pLocaleResources;
        EngineData().m_pLocaleResources = &resources;
        auto& binding = scopedGame.Game->m_LevelLinking.m_sProfile.m_aBindings[21];
        binding.iDevice = -1;
        binding.iControl = -1;
        auto* menu = MakeEvent<ZPickupMenu>("PickupMenu");
        auto* owner = MakeGeom<ZWINDOW>();
        owner->BaseGeom()->SetName("PickupMenu");
        auto* text = MakeGeom<MenuTextProbe>();
        auto* outline = MakeGeom<MenuTextProbe>();
        menu->m_pBaseGeom = owner;
        menu->m_pButtonSymbolChar_PcOnly = text;
        menu->m_pButtonSymbolChar_PcOnlyOutline = outline;
        bindings.SystemName = "space";
        menu->UpdateButtonSymbols();
        EXPECT_TRUE(menu->m_bUseBigButtonSymbol_PcOnly);
        EXPECT_STREQ(resources.LastBase, "AllLevels/Interface/KeyConfiguration");
        EXPECT_STREQ(resources.LastKey, "PickupSPC");
        EXPECT_STREQ(text->Text.c_str(), "SPACE");
        EXPECT_STREQ(outline->Text.c_str(), "SPACE");
        binding.iControl = 0;
        menu->UpdateButtonSymbols();
        EXPECT_STREQ(text->Text.c_str(), "SPA");
        EngineData().m_pLocaleResources = previousResources;
    }
}
