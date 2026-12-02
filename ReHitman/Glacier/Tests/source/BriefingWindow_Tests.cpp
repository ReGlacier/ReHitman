#include <Tests/EngineFixture.h>
#include <BloodMoney/Game/UI/ZBriefingStandalone.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/Game/UI/Elements/ZHM3BriefingDetail.h>
#include <BloodMoney/Game/UI/Elements/ZHM3BriefingDetailButton.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <BloodMoney/Game/UI/Elements/ZReplayBriefing.h>
#include <BloodMoney/Game/UI/Elements/ZTextSlider.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Audio/GlobalsWintel.h>
#include <Glacier/Audio/ZDllSoundWintel.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/GUI/ZWINGROUP.h>
#include <Glacier/GUI/XMLInterface/ZResourceManager.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/ResourceCollection.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZUniMemory.h>
#include <cstring>
#include <initializer_list>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZBriefingStandalone) == 0x160);
    static_assert(std::is_base_of_v<ZStandardWindow, ZBriefingStandalone>);
    static_assert(sizeof(ZReplayBriefing) == 0x98);
    static_assert(std::is_base_of_v<ZNavigator, ZReplayBriefing>);
    static_assert(!std::has_virtual_destructor_v<ZBriefingStandalone>);
    static_assert(!std::has_virtual_destructor_v<ZReplayBriefing>);

    using Bytes = std::vector<uint8_t>;
    struct Entry { const char* Name; uint8_t Flags; Bytes Data; };

    void AppendString(Bytes& bytes, const char* text)
    {
        bytes.insert(bytes.end(), text, text + std::strlen(text) + 1);
    }

    Bytes Text(const char* text, uint32_t sound = 0)
    {
        Bytes bytes;
        AppendString(bytes, text);
        if (sound)
            for (int shift = 0; shift < 32; shift += 8)
                bytes.push_back(static_cast<uint8_t>(sound >> shift));
        return bytes;
    }

    Bytes Table(std::initializer_list<Entry> entries)
    {
        const size_t header = entries.size() ? entries.size() * 4 - 3 : 1;
        Bytes bytes(header, 0);
        bytes[0] = static_cast<uint8_t>(entries.size());
        size_t index = 0;
        for (const auto& entry : entries)
        {
            if (index)
            {
                const auto offset = static_cast<uint32_t>(bytes.size() - header);
                for (int byte = 0; byte < 4; ++byte)
                    bytes[index * 4 - 3 + byte] = static_cast<uint8_t>(offset >> (byte * 8));
            }
            AppendString(bytes, entry.Name);
            bytes.push_back(entry.Flags);
            bytes.insert(bytes.end(), entry.Data.begin(), entry.Data.end());
            ++index;
        }
        return bytes;
    }

    Bytes Locale()
    {
        const auto objective = Table({{"Type", 1, Text("Target")}});
        return Table({{"M04", 0, Table({
            {"MissionBriefing", 0, Table({{"M04_MB_01D", 0x21, Text("Briefing", 0x1111)}})},
            {"MissionObjectives", 0, Table({{"5", 0, objective}, {"6", 0, objective}})}
        })}});
    }

    // ZSavePC reads the profile before the game constructor has completed.
    class WindowGame
    {
    public:
        WindowGame() : Storage{} { znew_placement(&Game); }
        ~WindowGame()
        {
            auto* menus = static_cast<ZHM3MenuElements*>(Game.m_pMenuElements);
            if (menus->m_pHM3MenuFactory)
            {
                auto*& stats = menus->m_pHM3MenuFactory->m_pOnlineLevelStats;
                ZUniMemory::Delete(static_cast<ZOnlineLevelStats*>(stats));
                stats = nullptr;
            }
            for (int i = 0; i < menus->m_iNumOfMenuFactories; ++i)
            {
                auto*& factory = menus->m_apMenuFactory[i];
                if (factory != menus->m_pStandardFactory && factory != menus->m_pHM3MenuFactory)
                {
                    ZUniMemory::Delete(static_cast<ZOnlineElements*>(factory));
                    factory = nullptr;
                }
            }
            Game.~ZHM3GameData();
        }
        union { uint8_t Storage[sizeof(ZHM3GameData)]; ZHM3GameData Game; };
    };

    enum class Step { ResetInput, UnpauseSound, SetupElement, ReleaseElement, PauseSound };

    class WindowInput final : public ZSysInput
    {
    public:
        void ResetTables(bool clearKeys) override
        {
            EXPECT_TRUE(clearKeys);
            ++Resets;
            if (Steps) Steps->push_back(Step::ResetInput);
            ZSysInput::ResetTables(clearKeys);
        }
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
        std::vector<Step>* Steps = nullptr;
        int Resets = 0;
    };

    class EmptyGraphics final : public ZWINGROUP
    {
    public:
        EmptyGraphics() : ZWINGROUP("BriefingWindowGraphics", znew_placement(ZGeomBuffer::Instance().AllocBaseGeom()))
        {
            m_pGroupFirst = m_pGroupLast = nullptr;
            m_NrAttachGeom = 0;
        }
        ~EmptyGraphics() override { BaseGeom()->m_pExtraGeom = nullptr; }
        ZGEOM* FindGeom(const char*, ZBaseGeom*) override { return nullptr; }
    };

    struct PauseCall
    {
        bool Pause;
        bool Mute;
        bool Open;
        bool Started;
        int Speaking;
        int Hidden;
        uint32_t Elements;
    };

    class WindowSound final : public ZDllSoundWintel
    {
    public:
        void Pause(bool pause, bool mute) override
        {
            EXPECT_NE(Window, nullptr);
            EXPECT_NE(Control, nullptr);
            EXPECT_GT(Input->Resets, 0);
            EXPECT_EQ(Action::instance->GetDisableInputTimes().secs, 4403);
            Calls.push_back({pause, mute, Window->m_bOpen, Window->m_bBriefingStarted,
                Control->m_iSpeaking, Control->m_lObjectiveHiddenFlags,
                Window->m_vecCurrentElements.size()});
            Steps->push_back(pause ? Step::PauseSound : Step::UnpauseSound);
        }
        ZSoundObject* SRefToPtr(ZREF) override { return nullptr; }
        ZBriefingStandalone* Window = nullptr;
        ZHM3BriefingControl* Control = nullptr;
        WindowInput* Input = nullptr;
        std::vector<Step>* Steps = nullptr;
        std::vector<PauseCall> Calls;
    };

    class WindowElement final : public IGUIElement
    {
    public:
        ZGUIElementLink Setup(float*, ZResourceManager* resources, ZWINGROUP* parent) override
        {
            EXPECT_EQ(resources, Resources);
            EXPECT_EQ(parent, Parent);
            EXPECT_TRUE(Window->m_bOpen);
            EXPECT_EQ(Control->m_lObjectiveHiddenFlags, 0x30);
            EXPECT_EQ(Control->m_iSpeaking, 0);
            EXPECT_FALSE(Window->m_bBriefingStarted);
            Steps->push_back(Step::SetupElement);
            return {};
        }
        void ReleaseResources(ZResourceManager* resources) override
        {
            EXPECT_EQ(resources, Resources);
            EXPECT_FALSE(Window->m_bOpen);
            SpeakingOnRelease = Control->m_iSpeaking;
            Steps->push_back(Step::ReleaseElement);
        }
        ZBriefingStandalone* Window = nullptr;
        ZHM3BriefingControl* Control = nullptr;
        ZResourceManager* Resources = nullptr;
        ZWINGROUP* Parent = nullptr;
        std::vector<Step>* Steps = nullptr;
        int SpeakingOnRelease = -1;
    };

    class FocusElement final : public IGUIElement
    {
    public:
        bool SetFocus(bool) override { ++FocusCalls; return true; }
        int FocusCalls = 0;
    };

    class BriefingWindowTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousGame = g_pGameData;
            PreviousInput = SysInput::instance;
            PreviousAction = Action::instance;
            PreviousSequence = ZActionManager::m_iSeq;
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            FrameReady = g_hFrameReady;
            EngineReady = g_hSoundEngineReady;
            Processed = g_hCmdFrameProcessed;
            g_hFrameReady = g_hSoundEngineReady = g_hCmdFrameProcessed = nullptr;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().m_pSoundDll = nullptr;
            SysInterface().m_fRealTime.secs = 4096;
            const bool init = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = init;
            SysInterface().m_pConfiguration = Configuration;
            Input = ZUniMemory::New<WindowInput>();
            Input->Steps = &Steps;
            SysInput::instance = Input;
            auto* binds = Action::ZStaticBinds::pFirst;
            Action::ZStaticBinds::pFirst = nullptr;
            Actions = ZUniMemory::New<ZActionManager>();
            Action::ZStaticBinds::pFirst = binds;
            Action::instance = Actions;
            Owner = ZUniMemory::New<WindowGame>();
            auto& linking = Owner->Game.m_LevelLinking;
            linking.m_sProfile = {};
            for (int i = 0; i < 13; ++i)
                if (std::strcmp(ZLevelLinking::LevelNumToName(i), "M04") == 0)
                    linking.m_sProfile.m_aDifficulties[0].m_iCurrentLevel = i;
            Data = Locale();
            Resources.m_pBuffer = Data.data();
            PreviousResources = EngineData().m_pLocaleResources;
            EngineData().m_pLocaleResources = &Resources;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 8, 16384, 1024, 4096);
            Graphics = ZUniMemory::New<EmptyGraphics>();
            Manager.m_pWinGroupGraphic = Graphics;
        }

        void TearDown() override
        {
            SysInterface().m_pSoundDll = nullptr;
            ZUniMemory::Delete(Sound);
            ZUniMemory::Delete(Graphics);
            ZUniMemory::Delete(Owner);
            g_pGameData = PreviousGame;
            ZUniMemory::Delete(Actions);
            Action::instance = PreviousAction;
            ZActionManager::m_iSeq = PreviousSequence;
            ZUniMemory::Delete(Input);
            SysInput::instance = PreviousInput;
            EngineData().m_pLocaleResources = PreviousResources;
            Resources.m_pBuffer = nullptr;
            SysInterface().m_pConfiguration = nullptr;
            ZUniMemory::Delete(Configuration);
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            if (g_hFrameReady) CloseHandle(g_hFrameReady);
            if (g_hSoundEngineReady) CloseHandle(g_hSoundEngineReady);
            if (g_hCmdFrameProcessed) CloseHandle(g_hCmdFrameProcessed);
            g_hFrameReady = FrameReady;
            g_hSoundEngineReady = EngineReady;
            g_hCmdFrameProcessed = Processed;
        }

        ZHM3BriefingControl& Control() { return Owner->Game.m_BriefingControl; }
        ZHM3MenuElements& Menus() { return *static_cast<ZHM3MenuElements*>(Owner->Game.m_pMenuElements); }
        void BindSound(ZBriefingStandalone& window)
        {
            Sound = ZUniMemory::New<WindowSound>();
            Sound->Window = &window;
            Sound->Control = &Control();
            Sound->Input = Input;
            Sound->Steps = &Steps;
            SysInterface().m_pSoundDll = Sound;
        }
        void BindElement(WindowElement& element, ZBriefingStandalone& window)
        {
            element.Window = &window;
            element.Control = &Control();
            element.Resources = &Manager;
            element.Parent = Graphics;
            element.Steps = &Steps;
            window.addElement("GuiElement", &element);
        }
        template <typename T> void CheckElementFactory(const char* name)
        {
            auto* element = Menus().m_pHM3MenuFactory->GUIElementFactory(name);
            auto* typed = dynamic_cast<T*>(element);
            EXPECT_NE(typed, nullptr) << name;
            if (typed) ZUniMemory::Delete(typed);
            else ZUniMemory::Delete(element);
        }

        WindowGame* Owner = nullptr;
        WindowInput* Input = nullptr;
        ZActionManager* Actions = nullptr;
        WindowSound* Sound = nullptr;
        EmptyGraphics* Graphics = nullptr;
        CConfiguration* Configuration = nullptr;
        ZResourceManager Manager{};
        ResourceCollection Resources;
        Bytes Data;
        std::vector<Step> Steps;
        ZGameData* PreviousGame = nullptr;
        SysInput::ZInterface* PreviousInput = nullptr;
        ZActionManager* PreviousAction = nullptr;
        int32_t PreviousSequence = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ResourceCollection* PreviousResources = nullptr;
        HANDLE FrameReady = nullptr, EngineReady = nullptr, Processed = nullptr;
    };

    TEST_F(BriefingWindowTest, ConstructorsPreserveWindowLatchAndNavigatorDefaults)
    {
        ZBriefingStandalone window(&Menus());
        EXPECT_FALSE(window.m_bBriefingStarted);
        EXPECT_FALSE(window.m_bOpen);
        EXPECT_TRUE(window.m_vecCurrentElements.empty());
        EXPECT_FALSE(window.IsDialog());
        ZReplayBriefing replay;
        EXPECT_EQ(replay.m_pButton, nullptr);
        EXPECT_EQ(replay.m_iActivateButton, 127);
        EXPECT_EQ(replay.m_iMoveButton, -1);
        EXPECT_FALSE(replay.m_bReceiveAllInput);
    }

    TEST_F(BriefingWindowTest, PopSubWindowAlwaysReturnsFalseWithoutChangingLatch)
    {
        ZBriefingStandalone window(&Menus());
        EXPECT_FALSE(window.PopSubWindow());
        EXPECT_FALSE(window.m_bBriefingStarted);
        window.m_bBriefingStarted = true;
        window.m_bOpen = true;
        EXPECT_FALSE(window.PopSubWindow());
        EXPECT_TRUE(window.m_bBriefingStarted);
        EXPECT_TRUE(window.m_bOpen);
    }

    TEST_F(BriefingWindowTest, FactoryCreatesTheExactBriefingWindowType)
    {
        auto* window = Menus().m_pHM3MenuFactory->WindowFactory("BriefingStandalone", &Menus());
        auto* briefing = dynamic_cast<ZBriefingStandalone*>(window);
        EXPECT_NE(briefing, nullptr);
        if (briefing)
        {
            EXPECT_FALSE(briefing->m_bBriefingStarted);
            ZUniMemory::Delete(briefing);
        }
        else ZUniMemory::Delete(window);
    }

    TEST_F(BriefingWindowTest, FactoryCreatesAllFourExactBriefingElementTypes)
    {
        CheckElementFactory<ZReplayBriefing>("ReplayBriefing");
        CheckElementFactory<ZHM3BriefingDetailButton>("BriefingDetailButton");
        CheckElementFactory<ZHM3BriefingDetail>("BriefingDetail");
        CheckElementFactory<ZTextSlider>("TextSlider");
    }

    TEST_F(BriefingWindowTest, FactoryRejectsLowercaseNamesAndWrongCategories)
    {
        auto& factory = *Menus().m_pHM3MenuFactory;
        EXPECT_EQ(factory.WindowFactory("briefingstandalone", &Menus()), nullptr);
        for (const char* name : {"replaybriefing", "briefingdetailbutton", "briefingdetail", "textslider", "BriefingStandalone"})
            EXPECT_EQ(factory.GUIElementFactory(name), nullptr) << name;
        for (const char* name : {"ReplayBriefing", "BriefingDetailButton", "BriefingDetail", "TextSlider", "UnknownBriefingWindow"})
            EXPECT_EQ(factory.WindowFactory(name, &Menus()), nullptr) << name;
    }

    TEST_F(BriefingWindowTest, OpenAndCloseWorkWithoutASoundDll)
    {
        ZBriefingStandalone window(&Menus());
        window.OpenWindow(&Manager, true, Graphics, false);
        EXPECT_EQ(Input->Resets, 1);
        EXPECT_EQ(Actions->GetDisableInputTimes().secs, 4403);
        EXPECT_EQ(Control().m_lObjectiveHiddenFlags, 0x30);
        EXPECT_TRUE(window.m_bOpen);
        EXPECT_TRUE(window.m_bBriefingStarted);
        EXPECT_TRUE(Control().m_bSpoken);
        EXPECT_EQ(Control().m_iSpeaking, 0);
        window.CloseWindow(&Manager, true);
        EXPECT_FALSE(window.m_bOpen);
        EXPECT_TRUE(window.m_bBriefingStarted);
    }

    TEST_F(BriefingWindowTest, ReopeningResetsInputAndObjectivesButDoesNotReplaySpeech)
    {
        ZBriefingStandalone window(&Menus());
        window.OpenWindow(&Manager, true, Graphics, false);
        window.CloseWindow(&Manager, true);
        Control().m_bSpoken = false;
        Control().m_iCurrentSpeechIdx = 7;
        Control().m_lObjectiveHiddenFlags = 0;
        SysInterface().m_fRealTime.secs = 8192;
        window.OpenWindow(&Manager, true, Graphics, false);
        EXPECT_EQ(Input->Resets, 2);
        EXPECT_EQ(Actions->GetDisableInputTimes().secs, 8499);
        EXPECT_EQ(Control().m_lObjectiveHiddenFlags, 0x30);
        EXPECT_FALSE(Control().m_bSpoken);
        EXPECT_EQ(Control().m_iCurrentSpeechIdx, 7);
        EXPECT_TRUE(window.m_bBriefingStarted);
        window.CloseWindow(&Manager, false);
    }

    TEST_F(BriefingWindowTest, FirstOpenDoesNotForceAlreadySpokenSpeechToReplay)
    {
        ZBriefingStandalone window(&Menus());
        BindSound(window);
        Control().m_bSpoken = true;
        Control().m_iCurrentSpeechIdx = 7;
        window.OpenWindow(&Manager, false, Graphics, false);
        EXPECT_TRUE(window.m_bBriefingStarted);
        EXPECT_EQ(Control().m_iSpeaking, 0);
        EXPECT_EQ(Control().m_iCurrentSpeechIdx, 7);
        window.CloseWindow(&Manager, false);
    }

    TEST_F(BriefingWindowTest, OpenOrdersInputSoundObjectivesBaseSetupAndSpeech)
    {
        ZBriefingStandalone window(&Menus());
        WindowElement element;
        BindElement(element, window);
        BindSound(window);
        window.OpenWindow(&Manager, true, Graphics, false);
        EXPECT_EQ(Steps, (std::vector<Step>{Step::ResetInput, Step::UnpauseSound, Step::SetupElement}));
        ASSERT_EQ(Sound->Calls.size(), 1u);
        const auto& call = Sound->Calls[0];
        EXPECT_FALSE(call.Pause);
        EXPECT_TRUE(call.Mute);
        EXPECT_FALSE(call.Open);
        EXPECT_FALSE(call.Started);
        EXPECT_EQ(call.Hidden, 0);
        EXPECT_EQ(call.Speaking, 0);
        EXPECT_TRUE(window.m_bOpen);
        EXPECT_TRUE(window.m_bBriefingStarted);
        EXPECT_EQ(window.m_vecCurrentElements.size(), 1u);
        EXPECT_EQ(Control().m_iSpeaking, 3);
        EXPECT_EQ(Control().m_aiSoundRefs[0], 0x1111u);
        window.CloseWindow(&Manager, true);
    }

    TEST_F(BriefingWindowTest, CloseWithoutResetKeepsSpeechAndPausesAfterBaseRelease)
    {
        ZBriefingStandalone window(&Menus());
        WindowElement element;
        BindElement(element, window);
        BindSound(window);
        window.OpenWindow(&Manager, true, Graphics, false);
        Steps.clear();
        window.CloseWindow(&Manager, false);
        EXPECT_EQ(element.SpeakingOnRelease, 3);
        EXPECT_EQ(Control().m_iSpeaking, 3);
        EXPECT_EQ(Control().m_aiSoundRefs[0], 0x1111u);
        EXPECT_EQ(Steps, (std::vector<Step>{Step::ReleaseElement, Step::PauseSound}));
        ASSERT_EQ(Sound->Calls.size(), 2u);
        const auto& call = Sound->Calls[1];
        EXPECT_TRUE(call.Pause);
        EXPECT_FALSE(call.Mute);
        EXPECT_FALSE(call.Open);
        EXPECT_TRUE(call.Started);
        EXPECT_EQ(call.Elements, 0u);
        EXPECT_EQ(call.Speaking, 3);
    }

    TEST_F(BriefingWindowTest, CloseWithResetStopsSpeechBeforeBaseReleaseAndKeepsLatch)
    {
        ZBriefingStandalone window(&Menus());
        WindowElement element;
        BindElement(element, window);
        BindSound(window);
        window.OpenWindow(&Manager, true, Graphics, false);
        Steps.clear();
        window.CloseWindow(&Manager, true);
        EXPECT_EQ(element.SpeakingOnRelease, 0);
        EXPECT_EQ(Control().m_iSpeaking, 0);
        EXPECT_EQ(Control().m_aiSoundRefs[0], 0u);
        EXPECT_TRUE(Control().m_bSpoken);
        EXPECT_TRUE(window.m_bBriefingStarted);
        EXPECT_EQ(Steps, (std::vector<Step>{Step::ReleaseElement, Step::PauseSound}));
        ASSERT_EQ(Sound->Calls.size(), 2u);
        const auto& call = Sound->Calls[1];
        EXPECT_TRUE(call.Pause);
        EXPECT_FALSE(call.Mute);
        EXPECT_FALSE(call.Open);
        EXPECT_TRUE(call.Started);
        EXPECT_EQ(call.Elements, 0u);
        EXPECT_EQ(call.Speaking, 0);
    }

    TEST_F(BriefingWindowTest, ReplayIgnoresNonActivationEvenWhenItMatchesNavigatorMove)
    {
        FocusElement target;
        target.SetName("BriefingReplayFocusTarget");
        const int previousCount = Menus().m_iNumOfGUIBaseType;
        Menus().AddGUIBase(&target, ZMenuElements::EGUI_ELEMENT);
        ZReplayBriefing replay;
        replay.m_iActivateButton = eZW_SELECT2;
        replay.m_iMoveButton = eZW_DOWN;
        replay.m_sMoveFocus = zstring("BriefingReplayFocusTarget");
        Control().m_bSpoken = false;
        Control().m_iCurrentSpeechIdx = 7;
        replay.Click(eZW_DOWN, 42, nullptr);
        replay.Click(eZW_SELECT, 0, nullptr);
        EXPECT_FALSE(Control().m_bSpoken);
        EXPECT_EQ(Control().m_iCurrentSpeechIdx, 7);
        EXPECT_EQ(target.FocusCalls, 0);
        Menus().m_iNumOfGUIBaseType = previousCount;
    }

    TEST_F(BriefingWindowTest, ReplayActivationForcesSpokenSpeechWithoutNavigatorFocusSideEffects)
    {
        FocusElement target;
        target.SetName("BriefingReplayFocusTarget");
        const int previousCount = Menus().m_iNumOfGUIBaseType;
        Menus().AddGUIBase(&target, ZMenuElements::EGUI_ELEMENT);
        ZReplayBriefing replay;
        replay.m_iActivateButton = eZW_SELECT2;
        replay.m_iMoveButton = eZW_SELECT2;
        replay.m_sMoveFocus = zstring("BriefingReplayFocusTarget");
        replay.m_bDisable = true;
        Control().m_bSpoken = true;
        Control().m_iCurrentSpeechIdx = 7;
        replay.Click(eZW_SELECT2, 42, nullptr);
        EXPECT_TRUE(Control().m_bSpoken);
        EXPECT_EQ(Control().m_iCurrentSpeechIdx, 0);
        EXPECT_EQ(target.FocusCalls, 0);
        EXPECT_EQ(Input->Resets, 0);
        EXPECT_TRUE(Steps.empty());
        Menus().m_iNumOfGUIBaseType = previousCount;
    }
}
