#include <Tests/EngineFixture.h>

#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZMessageResolver.h>

#include <Glacier/Action/ActionInterface.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZInputDevice.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/ZUniMemory.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <cstring>

using namespace Glacier;

namespace
{
    class TestInputDevice : public ZInputDevice
    {
    public:
        TestInputDevice(SysInput::EDeviceType type, int digitalCount, int analogCount)
            : ZInputDevice(type, digitalCount, analogCount)
        {
            name[0] = '\0';
        }

        void SetName(const char* value)
        {
            std::strncpy(name, value, sizeof(name));
            name[sizeof(name) - 1] = '\0';
        }

        void SetDigitalInfo(CtrlInfo* info)
        {
            m_diginf = info;
        }

        void SetAnalogInfo(CtrlInfo* info)
        {
            m_anainf = info;
        }

        bool Connected() override
        {
            return true;
        }
    };

    class TestSysInput : public ZSysInput
    {
    public:
        void SetActiveController(int) override
        {
        }

        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override
        {
            return 0;
        }

        void UnSetTimeoutCallback() override
        {
        }

        bool IsControllerConnected() override
        {
            return false;
        }
    };

    class ActionBindingTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            Tests::EngineFixture::SetUp();

            m_PreviousSysInput = SysInput::instance;
            m_PreviousAction = Action::instance;

            auto* input = ZUniMemory::New<TestSysInput>();
            auto* keyboard = ZUniMemory::New<TestInputDevice>(SysInput::eKEYBOARD_TYPE, 4, 2);

            keyboard->SetName("Keyboard Device");
            keyboard->SetDigitalInfo(m_DigitalInfo);
            keyboard->SetAnalogInfo(m_AnalogInfo);

            ASSERT_EQ(input->AddDevice(keyboard), 1);

            m_Keyboard = keyboard;
            SysInput::instance = input;
            Action::instance = nullptr;
        }

        void TearDown() override
        {
            if (Action::instance)
            {
                ZUniMemory::Delete(Action::instance);
                Action::instance = nullptr;
            }

            if (SysInput::instance && SysInput::instance != m_PreviousSysInput)
            {
                ZUniMemory::Delete(SysInput::instance);
            }

            SysInput::instance = m_PreviousSysInput;
            Action::instance = m_PreviousAction;

            Tests::EngineFixture::TearDown();
        }

        TestInputDevice& Keyboard()
        {
            return *m_Keyboard;
        }

        ZInputDevice::CtrlInfo m_DigitalInfo[5]
        {
            { "k", 0 },
            { "p", 1 },
            { "z", 2 },
            { "x", 3 },
            {}
        };

        ZInputDevice::CtrlInfo m_AnalogInfo[3]
        {
            { "axis", 0 },
            { "wheel", 1 },
            {}
        };

    private:
        SysInput::ZInterface* m_PreviousSysInput{};
        ZActionManager* m_PreviousAction{};
        TestInputDevice* m_Keyboard{};
    };
}

TEST_F(ActionBindingTest, ParsesGameStyleDebugBlock)
{
    ZActionManager manager;

    ASSERT_TRUE(manager.AddBindings(R"(
Debug={
    ToggleFreeCam=tap(kb,k);
    Pause=tap(kb,p);
    EndDeathSequence=tap(kb,z);
    CycleInventory=tap(kb,x);
};
)"));

    auto* debug = manager.GetMapping("Debug");
    ASSERT_NE(debug, nullptr);
    EXPECT_STREQ(debug->GetName(), "Debug");

    auto* toggleFreeCam = manager.GetMapping("ToggleFreeCam");
    ASSERT_NE(toggleFreeCam, nullptr);
    EXPECT_EQ(toggleFreeCam->m_eType, ZActionMapTree::eTAP);
    EXPECT_EQ(static_cast<int16_t>(toggleFreeCam->m_iDeviceId), 0);
    EXPECT_EQ(static_cast<int16_t>(toggleFreeCam->m_iControlId), 0);
    EXPECT_STREQ(toggleFreeCam->GetKeyName(), "k");

    auto* pause = manager.GetMapping("Pause");
    ASSERT_NE(pause, nullptr);
    EXPECT_EQ(pause->m_eType, ZActionMapTree::eTAP);
    EXPECT_EQ(static_cast<int16_t>(pause->m_iDeviceId), 0);
    EXPECT_EQ(static_cast<int16_t>(pause->m_iControlId), 1);
    EXPECT_STREQ(pause->GetKeyName(), "p");

    auto* endDeathSequence = manager.GetMapping("EndDeathSequence");
    ASSERT_NE(endDeathSequence, nullptr);
    EXPECT_EQ(static_cast<int16_t>(endDeathSequence->m_iControlId), 2);

    auto* cycleInventory = manager.GetMapping(debug, "CycleInventory");
    ASSERT_NE(cycleInventory, nullptr);
    EXPECT_EQ(static_cast<int16_t>(cycleInventory->m_iControlId), 3);

    ASSERT_EQ(debug->FirstChild(), toggleFreeCam);
    EXPECT_EQ(toggleFreeCam->Next(), pause);
    EXPECT_EQ(pause->Next(), endDeathSequence);
    EXPECT_EQ(endDeathSequence->Next(), cycleInventory);
    EXPECT_EQ(cycleInventory->Next(), nullptr);
}

TEST_F(ActionBindingTest, ParsesGetReference)
{
    ZActionManager manager;

    ASSERT_TRUE(manager.AddBindings("Pause=tap(kb,p);PauseAlias=get(Pause);"));

    auto* pause = manager.GetMapping("Pause");
    auto* pauseAlias = manager.GetMapping("PauseAlias");

    ASSERT_NE(pause, nullptr);
    ASSERT_NE(pauseAlias, nullptr);
    EXPECT_EQ(pauseAlias->m_eType, ZActionMapTree::eGET);
    EXPECT_EQ(pauseAlias->m_pkGetTree, pause);
}

TEST_F(ActionBindingTest, HandleRefreshesAfterBindingsChange)
{
    auto* manager = ZUniMemory::New<ZActionManager>();
    Action::instance = manager;

    Action::ZHandle handle("Pause");
    EXPECT_FALSE(handle.CheckMap());

    ASSERT_TRUE(manager->AddBindings("Pause=tap(kb,p);"));

    EXPECT_TRUE(handle.CheckMap());
    ASSERT_NE(handle.m_pkMap, nullptr);
    EXPECT_STREQ(handle.m_pkMap->GetKeyName(), "p");
}

TEST_F(ActionBindingTest, HandleActivatedByForwardsToMappedTree)
{
    auto* manager = ZUniMemory::New<ZActionManager>();
    Action::instance = manager;

    ASSERT_TRUE(manager->AddBindings("Pause=tap(kb,p);"));

    Action::ZHandle handle("Pause");
    ASSERT_TRUE(handle.CheckMap());

    handle.m_pkMap->m_iLastDevice = 7;

    EXPECT_EQ(handle.ActivatedBy(), 7);
}

TEST_F(ActionBindingTest, DigitalEvaluatesHoldAndTap)
{
    auto* manager = ZUniMemory::New<ZActionManager>();
    Action::instance = manager;

    ASSERT_TRUE(manager->AddBindings("HoldK=hold(kb,k);TapP=tap(kb,p);"));

    auto* holdK = manager->GetMapping("HoldK");
    auto* tapP = manager->GetMapping("TapP");
    ASSERT_NE(holdK, nullptr);
    ASSERT_NE(tapP, nullptr);

    SysInterface().m_fRealTime = TIMETYPE(1.0f);

    EXPECT_FALSE(holdK->Digital());

    Keyboard().buttonSample(0, true, TIMETYPE(1.0f));
    EXPECT_TRUE(holdK->Digital());
    EXPECT_EQ(holdK->ActivatedBy(), 0);

    SysInterface().m_fRealTime = TIMETYPE(1.1f);
    Keyboard().buttonSample(1, true, TIMETYPE(1.1f));
    EXPECT_TRUE(tapP->Digital());

    EXPECT_FALSE(tapP->Digital());
}

TEST_F(ActionBindingTest, FastTapUsesDurationAndReleaseHorizonInNativeTicks)
{
    auto* manager = ZUniMemory::New<ZActionManager>();
    Action::instance = manager;
    ASSERT_TRUE(manager->AddBindings("Quick=fasttap(kb,k);"));
    auto* quick = manager->GetMapping("Quick");
    ASSERT_NE(quick, nullptr);
    struct Sample { int Duration; int PollDelay; bool Expected; };
    const Sample samples[] {
        {180, 30, true}, // Press predates the recent horizon; release does not.
        {203, 0, true}, {204, 0, false}, {205, 0, false},
        {20, 203, true}, {20, 204, false}
    };
    for (const auto& sample : samples)
    {
        SCOPED_TRACE(::testing::Message() << sample.Duration << ", " << sample.PollDelay);
        Keyboard().ClearKey(0);
        quick->m_fLastFired = 0.0f;
        TIMETYPE pressed, released;
        pressed.secs = 1024;
        released.secs = pressed.secs + sample.Duration;
        Keyboard().buttonSample(0, true, pressed);
        SysInterface().m_fRealTime = pressed;
        EXPECT_FALSE(quick->Digital());
        Keyboard().buttonSample(0, false, released);
        SysInterface().m_fRealTime.secs = released.secs + sample.PollDelay;
        EXPECT_EQ(quick->Digital(), sample.Expected);
        EXPECT_FALSE(quick->Digital()); // A single release is never replayed.
    }
}

TEST_F(ActionBindingTest, FastTapRejectsReleaseAtDisableHorizonButAllowsEarlierPress)
{
    auto* manager = ZUniMemory::New<ZActionManager>();
    Action::instance = manager;
    ASSERT_TRUE(manager->AddBindings("Quick=fasttap(kb,k);"));
    auto* quick = manager->GetMapping("Quick");
    ASSERT_NE(quick, nullptr);
    TIMETYPE pressed, released;
    pressed.secs = 1024;
    released.secs = 1204;
    Keyboard().buttonSample(0, true, pressed);
    Keyboard().buttonSample(0, false, released);
    SysInterface().m_fRealTime = released;
    manager->DisableInputTimer(0.0f);
    SysInterface().m_fRealTime.secs = 1230;
    EXPECT_FALSE(quick->Digital());
    // Move only the test's horizon, leaving the original key history intact.
    SysInterface().m_fRealTime.secs = 1203;
    manager->DisableInputTimer(0.0f);
    SysInterface().m_fRealTime.secs = 1230;
    EXPECT_TRUE(quick->Digital());
}

TEST_F(ActionBindingTest, AnalogEvaluatesAbsoluteRelativeAndArithmetic)
{
    auto* manager = ZUniMemory::New<ZActionManager>();
    Action::instance = manager;

    ASSERT_TRUE(manager->AddBindings("Axis=ana(kb,axis);Wheel=rel(kb,wheel);AxisPlus=+ ana(kb,axis) 2.0;"));

    auto* axis = manager->GetMapping("Axis");
    auto* wheel = manager->GetMapping("Wheel");
    auto* axisPlus = manager->GetMapping("AxisPlus");
    ASSERT_NE(axis, nullptr);
    ASSERT_NE(wheel, nullptr);
    ASSERT_NE(axisPlus, nullptr);

    Keyboard().AnalogSample(0, 0.25f);
    EXPECT_FLOAT_EQ(axis->Analog(), 0.25f);

    Keyboard().AnalogMotionSample(1, 1.5f);
    EXPECT_FLOAT_EQ(wheel->Analog(), 1.5f);

    EXPECT_FLOAT_EQ(axisPlus->Analog(), 2.25f);
}

TEST_F(ActionBindingTest, ClearInputKeysClearsDigitalStateAndHistory)
{
    ZActionManager manager;
    ASSERT_TRUE(manager.AddBindings("HoldK=hold(kb,k);"));

    auto* holdK = manager.GetMapping("HoldK");
    ASSERT_NE(holdK, nullptr);

    Keyboard().buttonSample(0, true, TIMETYPE(1.0f));
    ASSERT_EQ(Keyboard().DigitalState(0), 1);
    ASSERT_NE(Keyboard().DigitalHist(0, 0).secs, 0);

    holdK->ClearInputKeys();

    EXPECT_EQ(Keyboard().DigitalState(0), 0);
    EXPECT_EQ(Keyboard().DigitalHist(0, 0).secs, 0);
    EXPECT_EQ(Keyboard().DigitalHist(0, 1).secs, 0);
}

namespace
{
    class PcDefaultBindingTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            Tests::EngineFixture::SetUp();
            PreviousInput = SysInput::instance;
            PreviousAction = Action::instance;
            Input = ZUniMemory::New<TestSysInput>();
            SysInput::instance = Input;
            Action::instance = nullptr;

            Keyboard = ZUniMemory::New<TestInputDevice>(SysInput::eKEYBOARD_TYPE, 36, 0);
            Keyboard->SetDigitalInfo(KeyboardControls);
            ASSERT_EQ(Input->AddDevice(Keyboard), 1);
            auto* mouse = ZUniMemory::New<TestInputDevice>(SysInput::eMOUSE_TYPE, 5, 2);
            mouse->SetDigitalInfo(MouseControls);
            mouse->SetAnalogInfo(MouseAxes);
            ASSERT_EQ(Input->AddDevice(mouse), 1);
            auto* controller = ZUniMemory::New<TestInputDevice>(SysInput::eGAMECONTROL_TYPE, 6, 4);
            controller->SetDigitalInfo(ControllerControls);
            controller->SetAnalogInfo(ControllerAxes);
            ASSERT_EQ(Input->AddDevice(controller), 1);
            ASSERT_EQ(Input->GetPrimaryDevice(SysInput::eKEYBOARD_TYPE), 0);
            ASSERT_EQ(Input->GetPrimaryDevice(SysInput::eMOUSE_TYPE), 1);
            ASSERT_EQ(Input->GetPrimaryDevice(SysInput::eGAMECONTROL_TYPE), 2);

            // Keep the real process registry, including both Blood Money blocks.
            // No copied binding script or manual AddBindings may satisfy these tests.
            ASSERT_TRUE(Action::Initialize());
        }

        void TearDown() override
        {
            Action::Free();
            Action::instance = PreviousAction;
            ZUniMemory::Delete(Input);
            SysInput::instance = PreviousInput;
            Tests::EngineFixture::TearDown();
        }

        void ExpectInput(ZActionMapTree* map, ZActionMapTree::EType type, int device, const char* control)
        {
            ASSERT_NE(map, nullptr);
            EXPECT_EQ(map->m_eType, type);
            EXPECT_EQ(static_cast<int16_t>(map->m_iDeviceId), device);
            auto* inputDevice = Input->GetDevice(device);
            const int controlId = type == ZActionMapTree::eANALOG || type == ZActionMapTree::eRELATIVE
                ? inputDevice->AnalogId(control) : inputDevice->DigitalId(control);
            ASSERT_GE(controlId, 0);
            EXPECT_EQ(static_cast<int16_t>(map->m_iControlId), controlId);
            EXPECT_EQ(map->m_iOrgDeviceId, map->m_iDeviceId);
            EXPECT_EQ(map->m_iOrgControlId, map->m_iControlId);
            EXPECT_EQ(map->FirstChild(), nullptr);
        }

        TestSysInput* Input{};
        TestInputDevice* Keyboard{};
        SysInput::ZInterface* PreviousInput{};
        ZActionManager* PreviousAction{};
        ZInputDevice::CtrlInfo KeyboardControls[38] {
            { "esc", 0 }, { "i", 1 }, { "right", 2 }, { "left", 3 },
            { "up", 4 }, { "down", 5 }, { "space", 6 }, { "spc", 6 },
            { "e", 7 }, { "8", 8 }, { "c", 9 }, { "b", 10 },
            { "m", 11 }, { "return", 12 }, { "1", 13 }, { "2", 14 },
            { "3", 15 }, { "4", 16 }, { "5", 17 }, { "6", 18 }, { "7", 19 },
            { "r", 20 }, { "x", 21 }, { "lctrl", 22 }, { "a", 23 },
            { "d", 24 }, { "w", 25 }, { "s", 26 }, { "z", 27 },
            { "g", 28 }, { "lshift", 29 }, { "f1", 30 }, { "t", 31 },
            { "q", 32 }, { "v", 33 }, { "f2", 34 }, { "f3", 35 }, {}
        };
        ZInputDevice::CtrlInfo MouseControls[6] {
            { "left", 0 }, { "right", 1 }, { "mb4", 2 },
            { "wheelup", 3 }, { "wheeldown", 4 }, {}
        };
        ZInputDevice::CtrlInfo MouseAxes[3] { { "x", 0 }, { "y", 1 }, {} };
        ZInputDevice::CtrlInfo ControllerControls[7] {
            { "left1", 0 }, { "right1", 1 }, { "right2", 2 },
            { "cross", 3 }, { "start", 4 }, { "square", 5 }, {}
        };
        ZInputDevice::CtrlInfo ControllerAxes[5] {
            { "leftx", 0 }, { "lefty", 1 }, { "rightx", 2 }, { "righty", 3 }, {}
        };
    };
}

TEST_F(PcDefaultBindingTest, DebugMenuUsesF2WithoutSharingFirstPersonCameraKey)
{
    ExpectInput(Action::instance->GetMapping("DDTEnableMenu"), ZActionMapTree::eTAP, 0, "f2");
    ExpectInput(Action::instance->GetMapping("DDTConsoleCommandMenu"), ZActionMapTree::eTAP, 0, "f3");
    ExpectInput(Action::instance->GetMapping("ToggleCamera"), ZActionMapTree::eTAP, 0, "f1");
}

TEST_F(PcDefaultBindingTest, QuickGameplayActionsSurvivePressBeforeReleaseHorizon)
{
    SysInterface().m_bUseGameController = false;
    Action::instance->SetJoinControllers(false, -1);
    Hitman::ZHM3InputControl gameplay;
    Action::ZHandle quickAction("ActionMenuFast");
    Action::ZHandle quickPickup("PickupFast");
    TIMETYPE pressed, released;
    pressed.secs = 1024;
    released.secs = 1204;
    SysInterface().m_fRealTime = pressed;
    Keyboard->buttonSample(7, true, pressed); // Native E binding.
    Keyboard->buttonSample(6, true, pressed); // Native Space/spc binding.
    gameplay.Update();
    EXPECT_FALSE(gameplay.m_bUseAction);
    EXPECT_FALSE(gameplay.m_bPickupItem);
    Keyboard->buttonSample(7, false, released);
    Keyboard->buttonSample(6, false, released);
    SysInterface().m_fRealTime.secs = 1230;
    gameplay.Update();
    EXPECT_TRUE(gameplay.m_bUseAction);
    EXPECT_TRUE(gameplay.m_bPickupItem);
    EXPECT_TRUE(quickAction.Digital()); // GUI/game have separate native mappings.
    EXPECT_TRUE(quickPickup.Digital());
    gameplay.Update();
    EXPECT_FALSE(gameplay.m_bUseAction);
    EXPECT_FALSE(gameplay.m_bPickupItem);
    EXPECT_FALSE(quickAction.Digital());
    EXPECT_FALSE(quickPickup.Digital());
}

TEST_F(PcDefaultBindingTest, InitializeLoadsEveryPcDefaultInputMapping)
{
    using Map = ZActionMapTree;
    struct ExpectedInput
    {
        const char* Name;
        Map::EType Type;
        int Device;
        const char* Control;
    };
    const ExpectedInput expected[] {
        // GUI string at PC 0x79EAD0 (composite expressions checked below).
        { "CycleInventory", Map::eTAP, 0, "i" },
        { "Holster", Map::eFASTTAP, 1, "right" },
        { "IMOSanitycheck", Map::eTAP, 1, "right" },
        { "InventoryMenuOpen", Map::eHOLDDOWN, 1, "right" },
        { "InventoryMenuClose", Map::eRELEASE, 1, "right" },
        { "MenuRight", Map::eTAP, 0, "right" },
        { "MenuLeft", Map::eTAP, 0, "left" },
        { "PickupFast", Map::eFASTTAP, 0, "spc" },
        { "PickupMenuOpen", Map::eHOLDDOWN, 0, "spc" },
        { "PickupMenuClose", Map::eRELEASE, 0, "spc" },
        { "ActionMenuFast", Map::eFASTTAP, 0, "e" },
        { "ActionMenuOpen", Map::eHOLDDOWN, 0, "e" },
        { "ActionMenuClose", Map::eRELEASE, 0, "e" },
        { "IngameMenu", Map::eFASTTAP, 0, "esc" },
        { "PauseNoOSD", Map::eFASTTAP, 0, "8" },
        { "CheatsMenu", Map::eFASTTAP, 0, "c" },
        { "Briefing", Map::eTAP, 0, "b" },
        { "Map", Map::eTAP, 0, "m" },
        { "Back", Map::eTAP, 0, "esc" },
        { "Accept", Map::eTAP, 0, "e" },
        { "Enter", Map::eTAP, 0, "return" },
        { "MouseClick", Map::eTAP, 1, "left" },
        { "ContainerMenuClose", Map::eRELEASE, 0, "e" },
        { "CycleCCs", Map::eTAP, 0, "1" },
        { "CyclePistols", Map::eTAP, 0, "2" },
        { "CycleSmgs", Map::eTAP, 0, "3" },
        { "CycleAssaultRifles", Map::eTAP, 0, "4" },
        { "CycleSnipers", Map::eTAP, 0, "5" },
        { "CycleBinoculars", Map::eTAP, 0, "6" },
        { "CycleCoins", Map::eTAP, 0, "7" },
        { "ScopeHolster", Map::eRELEASE, 1, "right" },
        // Gameplay string at PC 0x793BD0; shared defaults must merge.
        { "ReloadWeapon", Map::eTAP, 0, "r" },
        { "FireWeapon", Map::eHOLD, 1, "left" },
        { "FireWeapon2", Map::eHOLD, 1, "mb4" },
        { "FireWeapon2b", Map::eHOLD, 0, "x" },
        { "CrouchSneak", Map::eHOLD, 0, "lctrl" },
        { "MoveLeft", Map::eHOLD, 0, "a" },
        { "MoveRight", Map::eHOLD, 0, "d" },
        { "MoveUp", Map::eHOLD, 0, "w" },
        { "MoveDown", Map::eHOLD, 0, "s" },
        { "TurnHor", Map::eRELATIVE, 1, "x" },
        { "TurnVer", Map::eRELATIVE, 1, "y" },
        { "Stick1h", Map::eANALOG, 2, "leftx" },
        { "Stick1v", Map::eANALOG, 2, "lefty" },
        { "Stick2h", Map::eANALOG, 2, "rightx" },
        { "Stick2v", Map::eANALOG, 2, "righty" },
        { "UseAction", Map::eFASTTAP, 0, "e" },
        { "LeanOutLeftShoot", Map::eCLICKHOLD, 0, "z" },
        { "LeanOutRightShoot", Map::eCLICKHOLD, 0, "c" },
        { "CancelExit", Map::eTAP, 1, "right" },
        { "MovementIncrease", Map::eTAP, 1, "wheelup" },
        { "MovementDecrease", Map::eTAP, 1, "wheeldown" },
        { "DropItem", Map::eFASTTAP, 0, "g" },
        { "ThrowItem", Map::eHOLDDOWN, 0, "g" },
        { "PickupItem", Map::eFASTTAP, 0, "space" },
        { "Run", Map::eHOLD, 0, "lshift" },
        { "ToggleCamera", Map::eTAP, 0, "f1" },
        { "ToggleBinoculars", Map::eTAP, 0, "5" },
        { "CameraZoomIn", Map::eTAP, 1, "wheelup" },
        { "CameraZoomOut", Map::eTAP, 1, "wheeldown" },
        { "CameraZoom", Map::eTAP, 0, "v" },
        { "BocTest", Map::eTAP, 0, "t" },
        { "Swap", Map::eTAP, 0, "q" },
        { "WeaponStatus", Map::eTAP, 0, "b" }
    };

    auto* block = Action::instance->GetMapping("HMControl");
    ASSERT_NE(block, nullptr);
    for (const auto& entry : expected)
    {
        SCOPED_TRACE(entry.Name);
        auto* map = Action::instance->GetMapping(entry.Name);
        ASSERT_NE(map, nullptr);
        EXPECT_EQ(map->Parent(), block);
        ExpectInput(map, entry.Type, entry.Device, entry.Control);
    }

    int count = 0;
    for (auto* map = block->FirstChild(); map; map = map->Next())
        ++count;
    EXPECT_EQ(count, 71); // 36 GUI + 38 gameplay - 3 shared defaults.
}

TEST_F(PcDefaultBindingTest, InitializeLoadsOriginalCompositeExpressions)
{
    using Map = ZActionMapTree;
    for (const char* name : { "MenuUp", "MenuDown" })
    {
        SCOPED_TRACE(name);
        const bool up = std::strcmp(name, "MenuUp") == 0;
        auto* map = Action::instance->GetMapping(name);
        ASSERT_NE(map, nullptr);
        EXPECT_EQ(map->m_eType, Map::eOR);
        auto* mouse = map->FirstChild();
        ASSERT_NE(mouse, nullptr);
        auto* keyboard = mouse->Next();
        ASSERT_NE(keyboard, nullptr);
        ExpectInput(mouse, Map::eTAP, 1, up ? "wheelup" : "wheeldown");
        ExpectInput(keyboard, Map::eTAP, 0, up ? "up" : "down");
        EXPECT_EQ(keyboard->Next(), nullptr);
    }

    auto* sequence = Action::instance->GetMapping("CheatsMenuGC");
    ASSERT_NE(sequence, nullptr);
    EXPECT_EQ(sequence->m_eType, Map::eSEQUENCE);
    auto* step = sequence->FirstChild();
    for (const char* control : { "left1", "right1", "right2" })
    {
        ASSERT_NE(step, nullptr);
        ExpectInput(step, Map::eTAP, 2, control);
        step = step->Next();
    }
    EXPECT_EQ(step, nullptr);

    for (const char* name : { "MoveHor", "MoveVer", "LeanOutLeft", "LeanOutRight" })
    {
        SCOPED_TRACE(name);
        const bool horizontal = std::strcmp(name, "MoveHor") == 0;
        const bool vertical = std::strcmp(name, "MoveVer") == 0;
        const bool left = std::strcmp(name, "LeanOutLeft") == 0;
        auto* map = Action::instance->GetMapping(name);
        ASSERT_NE(map, nullptr);
        EXPECT_EQ(map->m_eType, horizontal || vertical ? Map::eMINUS : Map::eAND);
        auto* first = map->FirstChild();
        ASSERT_NE(first, nullptr);
        auto* second = first->Next();
        ASSERT_NE(second, nullptr);
        EXPECT_EQ(second->Next(), nullptr);
        EXPECT_EQ(second->m_eType, Map::eGET);
        if (horizontal || vertical)
        {
            EXPECT_EQ(first->m_eType, Map::eGET);
            EXPECT_EQ(first->m_pkGetTree, Action::instance->GetMapping(horizontal ? "MoveRight" : "MoveUp"));
            EXPECT_EQ(second->m_pkGetTree, Action::instance->GetMapping(horizontal ? "MoveLeft" : "MoveDown"));
            EXPECT_EQ(second->m_eMods & Map::eNEG, 0);
        }
        else
        {
            ExpectInput(first, Map::eHOLD, 0, left ? "z" : "c");
            EXPECT_EQ(second->m_pkGetTree, Action::instance->GetMapping(left ? "LeanOutLeftShoot" : "LeanOutRightShoot"));
            EXPECT_NE(second->m_eMods & Map::eNEG, 0);
        }
        ASSERT_NE(second->m_pkGetTree, nullptr);
    }
}

TEST_F(PcDefaultBindingTest, InitializedHandlesEvaluateWasdAndEscape)
{
    Action::ZHandle horizontal("MoveHor");
    Action::ZHandle vertical("MoveVer");
    Action::ZHandle menu("IngameMenu");
    ASSERT_TRUE(horizontal.CheckMap());
    ASSERT_TRUE(vertical.CheckMap());
    ASSERT_TRUE(menu.CheckMap());
    SysInterface().m_fRealTime = TIMETYPE(1.0f);

    EXPECT_FLOAT_EQ(horizontal.Analog(), 0.0f);
    EXPECT_FLOAT_EQ(vertical.Analog(), 0.0f);
    Keyboard->buttonSample(Keyboard->DigitalId("d"), true, TIMETYPE(1.0f));
    Keyboard->buttonSample(Keyboard->DigitalId("w"), true, TIMETYPE(1.0f));
    EXPECT_FLOAT_EQ(horizontal.Analog(), 1.0f);
    EXPECT_FLOAT_EQ(vertical.Analog(), 1.0f);
    Keyboard->buttonSample(Keyboard->DigitalId("a"), true, TIMETYPE(1.0f));
    Keyboard->buttonSample(Keyboard->DigitalId("s"), true, TIMETYPE(1.0f));
    EXPECT_FLOAT_EQ(horizontal.Analog(), 0.0f);
    EXPECT_FLOAT_EQ(vertical.Analog(), 0.0f);
    Keyboard->buttonSample(Keyboard->DigitalId("d"), false, TIMETYPE(1.1f));
    Keyboard->buttonSample(Keyboard->DigitalId("w"), false, TIMETYPE(1.1f));
    EXPECT_FLOAT_EQ(horizontal.Analog(), -1.0f);
    EXPECT_FLOAT_EQ(vertical.Analog(), -1.0f);

    EXPECT_FALSE(menu.Digital());
    Keyboard->buttonSample(Keyboard->DigitalId("esc"), true, TIMETYPE(1.0f));
    EXPECT_FALSE(menu.Digital());
    Keyboard->buttonSample(Keyboard->DigitalId("esc"), false, TIMETYPE(1.1f));
    SysInterface().m_fRealTime = TIMETYPE(1.1f);
    EXPECT_TRUE(menu.Digital());
    EXPECT_FALSE(menu.Digital());
}

namespace
{
    class Hm3InputControlTest : public PcDefaultBindingTest
    {
    protected:
        void SetUp() override
        {
            ASSERT_NO_FATAL_FAILURE(PcDefaultBindingTest::SetUp());
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime = TIMETYPE(1.0f);
            SysInterface().m_fRealTime = TIMETYPE(1.0f);
            SysInterface().m_bUseGameController = false;
            Action::instance->SetJoinControllers(false, -1);
            PreviousGame = g_pGameData;
            PreviousConfiguration = SysInterface().m_pConfiguration;
            const bool initConfig = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = initConfig;
            SysInterface().m_pConfiguration = Configuration;
            Game = ZUniMemory::New<Hitman::ZHM3GameData>();
            Game->m_pTotalWeaponPrims = nullptr;
            Game->m_pUsedWeaponPrims = nullptr;
            Game->m_pBigWeaponPrims = nullptr;
            Control = ZUniMemory::New<Hitman::ZHM3InputControl>();
        }

        void TearDown() override
        {
            ZUniMemory::Delete(Control);
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            PcDefaultBindingTest::TearDown();
        }

        void SetTime(int32_t ticks)
        {
            SysInterface().FrameTime.secs = ticks;
            SysInterface().m_fRealTime.secs = ticks;
        }

        void Key(const char* key, bool down, int32_t ticks)
        {
            const int id = Keyboard->DigitalId(key);
            ASSERT_GE(id, 0);
            TIMETYPE time;
            time.secs = ticks;
            Keyboard->buttonSample(id, down, time);
        }

        void Mouse(const char* key, bool down, int32_t ticks)
        {
            auto* mouse = static_cast<TestInputDevice*>(Input->GetDevice(1));
            const int id = mouse->DigitalId(key);
            ASSERT_GE(id, 0);
            TIMETYPE time;
            time.secs = ticks;
            mouse->buttonSample(id, down, time);
        }

        uint16_t MovementBits() const
        {
            uint16_t bits = 0;
            std::memcpy(&bits, &Control->m_Movements, sizeof(bits));
            return bits;
        }

        void SetMovementBits(uint16_t bits)
        {
            std::memcpy(&Control->m_Movements, &bits, sizeof(bits));
        }

        Hitman::ZHM3InputControl* Control{};
        Hitman::ZHM3GameData* Game{};
        ZGameData* PreviousGame{};
        CConfiguration* Configuration{};
        CConfiguration* PreviousConfiguration{};
    };
}

TEST_F(Hm3InputControlTest, PcDefaultsPopulatePackedFlagsAndCameraWithoutActiveGate)
{
    static_assert(sizeof(Hitman::ZHM3InputControl) == 0x1C);
    SetMovementBits(0xFE10); // Reserved bits and RunToggle must survive updates.
    uint8_t weapons = 0xF8;
    std::memcpy(&Control->m_Weapons, &weapons, sizeof(weapons));
    Control->m_bActive = false;
    Control->m_fCutSeqTime = 7.0f;
    Control->m_fThrowTime = 8.0f;
    Key("z", true, 1024);
    Key("lctrl", true, 1024);
    Key("lshift", true, 1024);
    Key("r", true, 1024);
    Key("f1", true, 1024);
    Key("v", true, 1024);
    Mouse("left", true, 1024);
    Mouse("mb4", true, 1024);
    Mouse("right", true, 1024);
    Mouse("wheelup", true, 1024);
    for (const char* key : { "g", "e", "space" })
    {
        Key(key, true, 1024);
        Key(key, false, 1088);
    }
    SetTime(1152);
    Control->Update();

    EXPECT_EQ(MovementBits(), 0xFFB1); // Lean left, crouch, run, wheel up.
    std::memcpy(&weapons, &Control->m_Weapons, sizeof(weapons));
    EXPECT_EQ(weapons, 0xFF);
    EXPECT_TRUE(Control->m_Camera.m_bToggleCamera);
    EXPECT_TRUE(Control->m_Camera.m_bCameraZoomIn);
    EXPECT_FALSE(Control->m_Camera.m_bCameraZoomOut);
    EXPECT_TRUE(Control->m_Camera.m_bCameraZoom);
    EXPECT_TRUE(Control->m_bCancelExit);
    EXPECT_TRUE(Control->m_bDropItem);
    EXPECT_FALSE(Control->m_bThrowItem);
    EXPECT_TRUE(Control->m_bPickupItem);
    EXPECT_TRUE(Control->m_bUseAction);
    EXPECT_FALSE(Control->m_bActive);
    EXPECT_FLOAT_EQ(Control->m_fCutSeqTime, 7.0f);
    EXPECT_FLOAT_EQ(Control->m_fThrowTime, 8.0f); // PC does not run controller timers.
    EXPECT_EQ(Action::instance->GetMapping("DropBody"), nullptr);
    EXPECT_FALSE(Control->m_bDropBody); // No invented default for the native handle.

    Input->ResetTables(true);
    SetTime(2048);
    Control->Update();
    EXPECT_EQ(MovementBits(), 0xFE10);
    std::memcpy(&weapons, &Control->m_Weapons, sizeof(weapons));
    EXPECT_EQ(weapons, 0xF8);
    EXPECT_FALSE(Control->m_Camera.m_bToggleCamera);
    EXPECT_FALSE(Control->m_Camera.m_bCameraZoomIn);
    EXPECT_FALSE(Control->m_Camera.m_bCameraZoomOut);
    EXPECT_FALSE(Control->m_Camera.m_bCameraZoom);
    EXPECT_FALSE(Control->m_bCancelExit);
    EXPECT_FALSE(Control->m_bDropItem);
    EXPECT_FALSE(Control->m_bPickupItem);
    EXPECT_FALSE(Control->m_bUseAction);
}

TEST_F(Hm3InputControlTest, PcSecondaryFireFallsBackToKeyboardAndThenClears)
{
    Key("x", true, 1024);
    Control->Update();
    EXPECT_FALSE(Control->m_Weapons.m_bFire);
    EXPECT_TRUE(Control->m_Weapons.m_bFire2);
    Key("x", false, 1088);
    SetTime(1152);
    Control->Update();
    EXPECT_FALSE(Control->m_Weapons.m_bFire2);
}

TEST_F(Hm3InputControlTest, MovementHelpersPreserveRunToggleAndConsoleRun)
{
    SetMovementBits(0xFFFF);
    Key("c", true, 1024);
    Control->UpdateBaseMovementsConsole();
    EXPECT_EQ(MovementBits(), 0xFF12); // Right lean; console retains Run/RunToggle.
    Control->UpdateBaseMovementsPC();
    EXPECT_EQ(MovementBits(), 0xFE12); // PC samples Run even when it was set.
    Input->ResetTables(true);
    for (const char* key : { "z", "c" })
    {
        Key(key, true, 960);
        Key(key, false, 992);
        Key(key, true, 1024);
    }
    SetTime(1152);
    Control->UpdateBaseMovementsPC();
    EXPECT_EQ(MovementBits(), 0xFE1C); // Click-holds suppress ordinary lean via !get.
}

TEST_F(Hm3InputControlTest, ControllerThrowUsesFrameTimeStrictDeadlineAndResetsOnRelease)
{
    SysInterface().m_bUseGameController = true;
    Control->m_bActive = false;
    SetMovementBits(0x0170);
    Key("g", true, 1024);
    SetTime(2048);
    SysInterface().m_fRealTime = TIMETYPE(100.0f); // Not the controller timer clock.
    Control->Update();
    EXPECT_FALSE(Control->m_bThrowItem);
    EXPECT_FLOAT_EQ(Control->m_fThrowTime, 2.0f);
    EXPECT_EQ(MovementBits(), 0x0110); // Update selected the console helper.
    EXPECT_FALSE(Control->m_bActive);
    SetTime(2560);
    Control->Update();
    EXPECT_FALSE(Control->m_bThrowItem); // Equality is still blocked.
    EXPECT_FLOAT_EQ(Control->m_fThrowTime, 2.0f);
    SetTime(2561);
    Control->Update();
    EXPECT_TRUE(Control->m_bThrowItem);
    SetTime(3072);
    Control->Update();
    EXPECT_TRUE(Control->m_bThrowItem);
    Key("g", false, 3072);
    Control->Update();
    EXPECT_FALSE(Control->m_bThrowItem);
    EXPECT_FLOAT_EQ(Control->m_fThrowTime, 0.0f);

    Key("g", true, 4096);
    SetTime(5120);
    Control->Update();
    EXPECT_FALSE(Control->m_bThrowItem);
    EXPECT_FLOAT_EQ(Control->m_fThrowTime, 5.0f);
}

TEST_F(Hm3InputControlTest, ControllerDoesNotStartTimerForPreviouslyTrueThrowWithoutTimestamp)
{
    SysInterface().m_bUseGameController = true;
    Key("g", true, 1024);
    Control->m_bThrowItem = true;
    Control->m_fThrowTime = 0.0f;
    Control->m_fCutSeqTime = 9.0f;
    SetTime(2048);
    Control->Update();
    EXPECT_FALSE(Control->m_bThrowItem);
    EXPECT_FLOAT_EQ(Control->m_fThrowTime, 0.0f);
    EXPECT_FLOAT_EQ(Control->m_fCutSeqTime, 9.0f); // A null player skips cutsequence gating.
    SetTime(2049);
    Control->Update();
    EXPECT_FLOAT_EQ(Control->m_fThrowTime, 2049.0f / 1024.0f);
    EXPECT_FALSE(Control->m_bThrowItem);
}

TEST_F(Hm3InputControlTest, ControllerDeadlineRetainsNativeLowSigned32BitComparison)
{
    SysInterface().m_bUseGameController = true;
    Key("g", true, 1024);
    SysInterface().m_fRealTime = TIMETYPE(2.0f);
    SysInterface().FrameTime.secs = 0x7FFFFFFF;
    Control->m_fThrowTime = 2097152.0f;
    Control->Update();
    EXPECT_TRUE(Control->m_bThrowItem); // Native deadline wraps, rather than saturating.
}

TEST_F(Hm3InputControlTest, ControllerZeroTimestampRetriesThrowStartOnTheNextFrame)
{
    SysInterface().m_bUseGameController = true;
    Key("g", true, 1024);
    SysInterface().m_fRealTime = TIMETYPE(2.0f);
    SysInterface().FrameTime.secs = 0;
    Control->Update();
    EXPECT_FALSE(Control->m_bThrowItem);
    EXPECT_FLOAT_EQ(Control->m_fThrowTime, 0.0f);
    SysInterface().FrameTime.secs = 1;
    Control->Update();
    EXPECT_FALSE(Control->m_bThrowItem);
    EXPECT_FLOAT_EQ(Control->m_fThrowTime, 1.0f / 1024.0f);
}

namespace
{
    template <typename T>
    struct InputScopedValue
    {
        T& Value;
        T Previous;
        explicit InputScopedValue(T& value) : Value(value), Previous(value) {}
        ~InputScopedValue() { Value = Previous; }
    };

    struct InputEmptyMaterials
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};

        InputEmptyMaterials()
        {
            Root.m_MaterialDefinition.Offset = offsetof(InputEmptyMaterials, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(InputEmptyMaterials, Properties);
            Root.m_EnumDefinition.Offset = offsetof(InputEmptyMaterials, Enums);
            Root.m_StringDB.Offset = offsetof(InputEmptyMaterials, Strings);
            Root.m_MaterialData.Offset = offsetof(InputEmptyMaterials, Data);
        }
    };

    class InputSceneRender final : public ZRender
    {
    public:
        InputSceneRender() : ZRender(0, nullptr) {}
        void Flip() override {}
        void DrawMouse(int) override {}
    };

    class Hm3InputCutsequenceTest : public Hm3InputControlTest
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            ASSERT_NO_FATAL_FAILURE(Hm3InputControlTest::SetUp());
            MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &MaterialDatabase;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 0x20000, 4096, 0x10000);
            Window = ZUniMemory::New<InputSceneRender>();
            ASSERT_EQ(SysInterface().WindowFirst, Window);
            Window->m_lInCutSequence = 0;
            auto* base = ZGeomBuffer::Instance().AllocGeom("input player", Hitman::ZHitman3::m_TypeId, nullptr);
            ASSERT_NE(base, nullptr);
            Player = dynamic_cast<Hitman::ZHitman3*>(base->GetGeom());
            ASSERT_NE(Player, nullptr);
            Player->ZIKLNKOBJ::CreateActionDispatcher();
            Player->m_bDialog = false;
            Player->m_bCutSequence = false;
            Game->m_Hitman3 = Player;
            SysInterface().m_bUseGameController = true;
            // DropBody has no native PC default; exercise a supplied user binding,
            // without changing or copying the production defaults.
            ASSERT_TRUE(Action::instance->AddBindings("HMControl={DropBody=hold(kb,b);};"));
            Key("b", true, 1024);
        }

        void TearDown() override
        {
            if (Player)
            {
                auto* consoleStrafe = static_cast<Hitman::ZHitman3ControlConsoleStrafe*>(Player->m_pControlConsoleStrafe);
                Player->Delete();
                ZUniMemory::Delete(consoleStrafe); // Native destructor omits this allocation.
            }
            if (Game)
                Game->m_Hitman3 = nullptr;
            ZUniMemory::Delete(Window);
            Hm3InputControlTest::TearDown();
            for (const auto& saved : Resolvers)
                saved.Resolver->m_MessageID = saved.Id;
        }

        void SampleDrop(int32_t ticks)
        {
            Key("g", true, ticks);
            Key("g", false, ticks);
            SetTime(ticks);
            Control->Update();
        }

        Hitman::ZHitman3* Player{};
        InputSceneRender* Window{};
        InputEmptyMaterials MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB MaterialDatabase;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        stlp::vector<SavedResolver> Resolvers;
        InputScopedValue<BS_Runtime::ZMaterialDescriptionDB*> Materials{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        InputScopedValue<ZGeomBuffer*> Geoms{ZGeomBuffer::m_Instance};
        InputScopedValue<ZEventBuffer*> Events{ZEventBuffer::m_Instance};
        InputScopedValue<ZGeomEventListBuffers*> Lists{ZGeomEventList::m_pGeomEventListBuffers};
        InputScopedValue<uint32_t> DeleteType{ZGeomBuffer::m_lDeleteGeomType};
        InputScopedValue<const char*> GeomName{g_pGeomName};
        InputScopedValue<ZBaseGeom*> BaseGeom{g_pBaseGeom};
        InputScopedValue<TScenePropertyID> Dust{ZIKLNKOBJ::ContactDepris};
        InputScopedValue<TAudioPropertyID> ContactSound{ZLNKWHANDS::m_MaterialProperty_SoundContact};
        InputScopedValue<TAudioPropertyID> SoundMaterial{ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        InputScopedValue<ZMSGID> CutEnd{ZLNKWHANDS::s_msgCutSequenceEnd};
        InputScopedValue<bool> StaticAnims{ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS};
        InputScopedValue<float> TurnX{Hitman::g_fHitmanControlTurnX};
        InputScopedValue<float> TurnY{Hitman::g_fHitmanControlTurnY};
        InputScopedValue<float> Zoom{Hitman::g_fHitmanControlZoomTurnFactor};
    };
}

TEST_F(Hm3InputCutsequenceTest, ControllerBlocksDropsUntilInclusiveHalfSecondAfterLastCutsequenceFrame)
{
    Window->m_lInCutSequence = 1;
    SampleDrop(2048);
    EXPECT_FLOAT_EQ(Control->m_fCutSeqTime, 2.0f);
    EXPECT_FALSE(Control->m_bDropBody);
    EXPECT_FALSE(Control->m_bDropItem);
    SampleDrop(2304);
    EXPECT_FLOAT_EQ(Control->m_fCutSeqTime, 2.25f); // Refreshed throughout the cutsequence.
    Window->m_lInCutSequence = 0;
    SampleDrop(2815);
    EXPECT_FLOAT_EQ(Control->m_fCutSeqTime, 2.25f);
    EXPECT_FALSE(Control->m_bDropBody);
    EXPECT_FALSE(Control->m_bDropItem);
    SampleDrop(2816);
    EXPECT_FLOAT_EQ(Control->m_fCutSeqTime, 0.0f);
    EXPECT_TRUE(Control->m_bDropBody);
    EXPECT_TRUE(Control->m_bDropItem); // Equality unblocks drops, unlike throws.
}

TEST_F(Hm3InputCutsequenceTest, PcBypassesCutsequenceGatingAndZeroTimeRemainsTheNativeSentinel)
{
    SysInterface().m_bUseGameController = false;
    Window->m_lInCutSequence = 1;
    Control->m_fCutSeqTime = 3.0f;
    SampleDrop(2048);
    EXPECT_TRUE(Control->m_bDropBody);
    EXPECT_TRUE(Control->m_bDropItem);
    EXPECT_FLOAT_EQ(Control->m_fCutSeqTime, 3.0f);

    SysInterface().m_bUseGameController = true;
    SetTime(0);
    Control->Update();
    EXPECT_FLOAT_EQ(Control->m_fCutSeqTime, 0.0f);
    EXPECT_TRUE(Control->m_bDropBody); // The original treats time zero as no timestamp.
}
