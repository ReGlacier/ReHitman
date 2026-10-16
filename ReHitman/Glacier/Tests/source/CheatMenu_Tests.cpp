#include <BloodMoney/Engine/ZGui.h>
#include <BloodMoney/Game/CCheat.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <BloodMoney/Game/CInventory.h>
#include <BloodMoney/Game/ZCheatMenu.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Action/ZActionManager.h>
#include <Glacier/Input/SysInput.h>
#include <Glacier/Input/ZSysInput.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/Debug/ZDebugInt.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/GUI/ZCHAROBJ.h>
#include <Glacier/GUI/ZWINDOWS.h>
#include <Glacier/Items/ZItemTemplate.h>
#include <Glacier/Items/ZItemWeapon.h>
#include <Glacier/Runtime/ZROUTCLASSINFO.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>
#include <cstring>
#include <cstdio>
#include <stdexcept>
#include <type_traits>
#include <vector>

namespace Glacier
{
    extern CCOMTypeCast CCOMTypeTable[18];
}

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(CMenuWindow) == 0x44);
    static_assert(sizeof(ZCheatMenu) == 0x78);
    static_assert(sizeof(ZCheatMenu::SCheat) == 0xC);
    static_assert(std::is_same_v<decltype(&ZCheatMenu::Draw),
        void (ZCheatMenu::*)(ZDrawBuffer*, ZCameraSpace*, const ZMat3x3&, const ZVector3&)>);
    static_assert(std::is_same_v<decltype(&CCheat::GiveAll), void (*)()>);
    static_assert(std::is_same_v<decltype(&CCheat::GiveSome), void (*)()>);
    static_assert(std::is_same_v<decltype(&CCheat::CompleteLevel), void (*)()>);
    static_assert(std::is_same_v<decltype(&CCheat::Teleport), void (*)()>);
    static_assert(std::is_same_v<decltype(&CCheat::BeamHere), void (*)()>);
    static_assert(std::is_same_v<decltype(&CCheat::TestCloth), void (*)()>);

    struct CheatRecord
    {
        uint32_t Reference;
        ZCheatMenu::SCheat Cheat;
    };

    ZCheatMenu::SCheat& Entry(ZCheatMenu& menu, int index)
    {
        RefRun run;
        menu.m_rtCommands.RunInitNxtRef(&run);
        while (auto* record = menu.m_rtCommands.RunNxtRefPtr(&run))
        {
            if (index-- == 0)
                return reinterpret_cast<CheatRecord*>(record)->Cheat;
        }
        throw std::runtime_error("Missing cheat entry");
    }

    class TextProbe : public ZCHAROBJ
    {
    public:
        using ZCHAROBJ::ZCHAROBJ;
        bool SetText(const char* text) override
        {
            ++TextWrites;
            EXPECT_LT(std::strlen(text), sizeof(Text));
            std::snprintf(Text, sizeof(Text), "%s", text);
            return true;
        }
        void SetAlpha(uint8_t alpha) override { Alpha = alpha; }
        void Draw(ZDrawBuffer* buffer, ZCameraSpace* camera,
            const ZMat3x3& matrix, const ZVector3& position) override
        {
            ++DrawCalls;
            DrawBuffer = buffer;
            Camera = camera;
            Matrix = &matrix;
            Position = &position;
        }
        char Text[1024]{};
        int TextWrites = 0;
        int DrawCalls = 0;
        uint8_t Alpha = 255;
        ZDrawBuffer* DrawBuffer = nullptr;
        ZCameraSpace* Camera = nullptr;
        const ZMat3x3* Matrix = nullptr;
        const ZVector3* Position = nullptr;
    };

    class WindowsProbe : public ZWINDOWS
    {
    public:
        using ZWINDOWS::ZWINDOWS;
        void PushWindow(ZWINDOW* window) override
        {
            ++Pushes;
            LastWindow = window;
            m_WindowStack.Add(window->GetRef());
        }
        void PopWindow() override
        {
            ++Pops;
            RefRun run;
            m_WindowStack.RunInitNxtRef(&run);
            if (auto* record = m_WindowStack.RunNxtRefPtr(&run))
                m_WindowStack.DelRefPtr(record);
        }
        void SetShowMouse(bool show) override { MouseShown = show; }
        void AddSubscriber(uint32_t messages, int key, ZWINGROUP* group, float priority, bool compare) override
        {
            ++Subscriptions;
            Messages = messages;
            Key = key;
            Subscriber = group;
            Priority = priority;
            Compare = compare;
        }
        void RemoveSubscriber(uint32_t messages, int key, ZWINGROUP* group) override
        {
            ++Unsubscriptions;
            EXPECT_EQ(messages, Messages);
            EXPECT_EQ(key, Key);
            EXPECT_EQ(group, Subscriber);
        }
        int Subscriptions = 0;
        int Unsubscriptions = 0;
        uint32_t Messages = 0;
        int Key = 0;
        ZWINGROUP* Subscriber = nullptr;
        float Priority = 0.0f;
        bool Compare = false;
        bool MouseShown = false;
        int Pushes = 0;
        int Pops = 0;
        ZWINDOW* LastWindow = nullptr;
    };

    class MenuProbe : public ZCheatMenu
    {
    public:
        ZWINDOWS* GetSystem() override { return Windows; }
        WindowsProbe* Windows = nullptr;
    };

    class BaseMenuProbe : public CMenuWindow
    {
    public:
        ZWINDOWS* GetSystem() override { return Windows; }
        WindowsProbe* Windows = nullptr;
    };

    class InventoryProbe : public Hitman::CInventory
    {
    public:
        void GiveItem(const char* name) override
        {
            ++Gives;
            std::snprintf(Name, sizeof(Name), "%s", name);
        }
        int Gives = 0;
        char Name[64]{};
    };

    class CommandProbe : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        void SendCommand(ZMSGID message, void* data, ZGEOM* target) override
        {
            ++Commands;
            Message = message;
            Data = data;
            Target = target;
        }
        int Commands = 0;
        ZMSGID Message = 0;
        void* Data = nullptr;
        ZGEOM* Target = nullptr;
    };

    class RenderProbe : public ZRender
    {
    public:
        RenderProbe() : ZRender(0, nullptr) {}
        void Flip() override {}
        void DrawMouse(int) override {}
        unsigned int GetCamera(int index) override
        {
            EXPECT_EQ(index, 0);
            return Camera;
        }
        ZREF Camera = 0;
    };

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

    class CheatInputSystem : public ZSysInput
    {
    public:
        void SetActiveController(int) override {}
        uint8_t SetTimeoutCallback(SysInput::TimeoutCallback, int) override { return 0; }
        void UnSetTimeoutCallback() override {}
        bool IsControllerConnected() override { return false; }
    };

    class GameStorage
    {
    public:
        GameStorage() : Bytes{} { znew_placement(&Data); }
        ~GameStorage()
        {
            // Match MenuLists_Tests ownership for constructor-created extra factories.
            auto* menu = static_cast<ZHM3MenuElements*>(Data.m_pMenuElements);
            if (menu)
            {
                if (menu->m_pHM3MenuFactory)
                {
                    auto*& online = menu->m_pHM3MenuFactory->m_pOnlineLevelStats;
                    ZUniMemory::Delete(static_cast<ZOnlineLevelStats*>(online));
                    online = nullptr;
                }
                for (int i = 0; i < menu->m_iNumOfMenuFactories; ++i)
                {
                    auto*& factory = menu->m_apMenuFactory[i];
                    if (factory != menu->m_pStandardFactory && factory != menu->m_pHM3MenuFactory)
                    {
                        ZUniMemory::Delete(static_cast<ZOnlineElements*>(factory));
                        factory = nullptr;
                    }
                }
            }
            Data.~ZHM3GameData();
        }
        union
        {
            uint8_t Bytes[sizeof(ZHM3GameData)];
            ZHM3GameData Data;
        };
    };

    int CallbackCalls = 0;
    void CountCallback() { ++CallbackCalls; }

    class CheatMenuTest : public Tests::EngineFixture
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
            Tests::EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 0;
            SysInterface().m_fRealTime.secs = 0;
            // Scene loading resolves these before command/lifecycle dispatch.
            ZMessageResolver::ResolveAll();
            SysInterface().m_fActualTime.secs = 0;
            SysInterface().m_fActualTimeDelta = 0.0f;
            SysInterface().m_fTimeMultiplier_override = 1.0f;
            SysInterface().m_fTimeMultiplier = 1.0f;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 32, 32768, 8192, 32768);
            // Keep a missing scene event REF from resolving to the first test event.
            ReservedNullRef = ZEventBuffer::Instance().AllocRef(nullptr);
            OwnsNullRef = true;
            ASSERT_EQ(ReservedNullRef, 0u);
            ASSERT_EQ(ZEventBase::RefToPtr(0), nullptr);
            Windows = Make<WindowsProbe>("cheat test windows");
            Owner = Make<ZWINDOW>("cheat test owner");
            Text = Make<TextProbe>("cheat test text");
            Append(Owner, Text);
            Menu = ZUniMemory::New<MenuProbe>();
            Menu->Windows = Windows;
            Menu->InitBaseConRout(&ZCheatMenu::ZCheatMenu_Producer.m_Data);
            ASSERT_NE(Menu->GetRef(), 0u);
            Owner->AttachEvent(*Menu);
            Menu->Init();
            BaseMenu = ZUniMemory::New<BaseMenuProbe>();
            BaseMenu->Windows = Windows;
            BaseMenu->InitBaseConRout(&BaseClassInfo);
            Owner->AttachEvent(*BaseMenu);
            BaseMenu->Init();
        }

        void TearDown() override
        {
            ZUniMemory::Delete(BaseMenu);
            ZUniMemory::Delete(Menu);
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
            if (Game)
                Game->Data.m_pMenuElements->m_pXMLGUISystem = nullptr;
            if (Xml)
                EXPECT_EQ(Xml->GetRoutClassInfo(), &ZXMLGUISystem::ZXMLGUISystem_Producer.m_Data);
            ZUniMemory::Delete(Xml);
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            if (ActionManager)
            {
                ZUniMemory::Delete(ActionManager);
                Action::instance = PreviousAction;
            }
            if (Input)
            {
                ZUniMemory::Delete(Input);
                SysInput::instance = PreviousInput;
            }
            if (OwnsNullRef)
            {
                EXPECT_EQ(ZEventBuffer::Instance().ConvEventRefToPtr(ReservedNullRef), nullptr);
                EXPECT_EQ(ZEventBuffer::Instance().m_EventRefs->Count(), 1u);
                ZEventBuffer::Instance().FreeRef(ReservedNullRef);
            }
            if (Configuration)
            {
                SysInterface().m_pConfiguration = PreviousConfiguration;
                ZUniMemory::Delete(Configuration);
            }
            Tests::EngineFixture::TearDown();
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

        static void Append(ZGROUP* parent, ZGEOM* child)
        {
            auto* base = child->BaseGeom();
            base->SetParent(parent->BaseGeom());
            base->SetPrev(parent->m_pGroupLast);
            if (parent->m_pGroupLast)
                parent->m_pGroupLast->SetNext(base);
            else
                parent->m_pGroupFirst = base;
            parent->m_pGroupLast = base;
            ++parent->m_NrAttachGeom;
        }

        void Replace(const ZCheatMenu::SCheat& cheat)
        {
            Menu->m_rtCommands.Clear();
            *reinterpret_cast<ZCheatMenu::SCheat*>(Menu->m_rtCommands.Add(0)) = cheat;
            Menu->m_iSelected = 0;
        }

        ZHM3GameData& CreateGame()
        {
            PreviousConfiguration = SysInterface().m_pConfiguration;
            {
                ScopedValue<bool> defaults(CConfiguration::m_bInitConfig, false);
                Configuration = ZUniMemory::New<CConfiguration>();
            }
            SysInterface().m_pConfiguration = Configuration;
            PreviousInput = SysInput::instance;
            Input = ZUniMemory::New<CheatInputSystem>();
            SysInput::instance = Input;
            PreviousAction = Action::instance;
            ActionManager = ZUniMemory::New<ZActionManager>();
            Action::instance = ActionManager;
            Game = ZUniMemory::New<GameStorage>();
            Xml = ZUniMemory::New<ZXMLGUISystem>();
            // Direct heap construction bypasses the event factory's rout metadata initialization.
            Xml->InitBaseConRout(&ZXMLGUISystem::ZXMLGUISystem_Producer.m_Data);
            EXPECT_EQ(Xml->GetRoutClassInfo(), &ZXMLGUISystem::ZXMLGUISystem_Producer.m_Data);
            EXPECT_NE(Xml->GetRef(), 0u);
            Game->Data.m_pMenuElements->m_pXMLGUISystem = Xml;
            return Game->Data;
        }

        const ZROUTCLASSINFO BaseClassInfo{"CheatBaseTest", sizeof(BaseMenuProbe), nullptr,
            "CheatBaseTest", "ZWINDOW", 0, 0, nullptr};
        struct ResolverState
        {
            ZMessageResolver* Resolver;
            uint32_t MessageID;
        };
        std::vector<ResolverState> ResolverIds;
        ZREF ReservedNullRef = 0;
        bool OwnsNullRef = false;
        CheatInputSystem* Input = nullptr;
        SysInput::ZInterface* PreviousInput = nullptr;
        ZActionManager* ActionManager = nullptr;
        ZActionManager* PreviousAction = nullptr;
        ScopedValue<int32_t> ActionSequence{ZActionManager::m_iSeq, ZActionManager::m_iSeq};
        ZXMLGUISystem* Xml = nullptr;
        // Other COM tests replace the native reference cast; borrow and restore it.
        ScopedValue<CCOMTypeCast> ReferenceTypeCast{
            CCOMTypeTable[4], {('r' << 24) | (' ' << 16) | (' ' << 8) | ' ', 1,
                CCOM_TYPE_REF, 4, CCOM_FORMAT_int32}};
        ZGameData* PreviousGame = nullptr;
        GameStorage* Game = nullptr;
        CConfiguration* Configuration = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZGEOM* Geoms[32]{};
        int GeomCount = 0;
        WindowsProbe* Windows = nullptr;
        ZWINDOW* Owner = nullptr;
        TextProbe* Text = nullptr;
        MenuProbe* Menu = nullptr;
        BaseMenuProbe* BaseMenu = nullptr;
    };

    TEST_F(CheatMenuTest, PcRegistrationPropertiesAndLifecycleState)
    {
        const auto* shortName = ZBaseConRout::GetFactory().Find("CheatMenu");
        const auto* fullName = ZBaseConRout::GetFactory().Find("ZWINDOW_CheatMenu");
        ASSERT_NE(shortName, nullptr);
        ASSERT_NE(fullName, nullptr);
        EXPECT_EQ(shortName->m_lSize, 0x78u);
        EXPECT_EQ(shortName->m_lPrio, 1);
        EXPECT_EQ(shortName->m_lRoutCases, 256u);
        EXPECT_EQ(Menu->GetEventPriority(), ZEventBase::PRIORITY_AboveNormal);
        EXPECT_EQ(&Menu->GetProperties(), &ZCheatMenu::Info);
        EXPECT_EQ(ZCheatMenu::Info.First, nullptr);
        EXPECT_EQ(ZCheatMenu::Info.Super, &ZEventBase::Info);
        EXPECT_EQ(ZCheatMenu::Info.Name, nullptr);
        EXPECT_EQ(Menu->m_pText, Text);
        EXPECT_EQ(Menu->m_pFrame1, nullptr);
        EXPECT_EQ(Menu->m_pFrame2, nullptr);
        EXPECT_EQ(Menu->m_iSelected, 0);
        EXPECT_EQ(Menu->m_iExitCountdown, 0);
        EXPECT_EQ(Menu->m_rtCommands.Count(), 13);
        EXPECT_EQ(Menu->m_rtCommands.GetEleSize(), 4u);
        EXPECT_EQ(Menu->m_rtCommands.PoolSize(), 8u);
        EXPECT_EQ(Text->m_iLineSpacing, -10);
        EXPECT_EQ(Text->m_iTabSize, 82);
        EXPECT_EQ(EngineData().GetSceneVar("rCheatMenu"), Owner->GetRef());
        EXPECT_STREQ(EngineData().GetZMsgName(Menu->m_msgOpen), "msg_showcheatmenu");
        EXPECT_EQ(Menu->m_msgOpen, EngineData().RegisterZMsg("MSG_SHOWCHEATMENU", 0, __FILE__, __LINE__));
        EXPECT_EQ(Menu->m_msgOpen, EngineData().RegisterZMsg("msg_showcheatmenu", 0, __FILE__, __LINE__));
        Menu->Initialize();
        EXPECT_EQ(Menu->m_rtCommands.Count(), 13);
    }

    TEST_F(CheatMenuTest, AllThirteenEntriesHaveNativeOrderTypesAndBindings)
    {
        const char* names[] = {"GiveAll", "Give some", "InfAmmo", "InfClip", "Complete level",
            "God mode", "Invisible mode", "Show enemy vision", "Show OSD", "Timemultiplier",
            "Teleport", "Beam here", "Test Cloth"};
        const ECheatType types[] = {ct_oneshot, ct_oneshot, ct_btoggle, ct_uvartoggle,
            ct_oneshot, ct_uvartoggle, ct_uvartoggle, ct_uvartoggle, ct_uvartoggle,
            ct_timemult, ct_oneshot, ct_oneshot, ct_oneshot};
        for (int i = 0; i < 13; ++i)
        {
            EXPECT_STREQ(Entry(*Menu, i).szDisplayName, names[i]);
            EXPECT_EQ(Entry(*Menu, i).eCheatType, types[i]);
        }
        EXPECT_EQ(Entry(*Menu, 0).pFn, &CCheat::GiveAll);
        EXPECT_EQ(Entry(*Menu, 1).pFn, &CCheat::GiveSome);
        EXPECT_EQ(Entry(*Menu, 2).pBool, &EngineData().m_bInfAmmo);
        EXPECT_EQ(Entry(*Menu, 3).pInt, &g_bIsInfClip.m_iValue);
        EXPECT_EQ(Entry(*Menu, 4).pFn, &CCheat::CompleteLevel);
        EXPECT_EQ(Entry(*Menu, 5).pInt, &g_iPlayerGodMode);
        EXPECT_EQ(Entry(*Menu, 6).pInt, &g_lInvisible.m_iValue);
        EXPECT_EQ(Entry(*Menu, 7).pInt, &g_lShowEnemyVision);
        EXPECT_EQ(Entry(*Menu, 8).pInt, &g_lShowOsd);
        EXPECT_EQ(Entry(*Menu, 9).pFloat, &SysInterface().m_fTimeMultiplier_override);
        EXPECT_EQ(Entry(*Menu, 10).pFn, &CCheat::Teleport);
        EXPECT_EQ(Entry(*Menu, 11).pFn, &CCheat::BeamHere);
        EXPECT_EQ(Entry(*Menu, 12).pFn, &CCheat::TestCloth);
    }

    TEST_F(CheatMenuTest, ExecuteCoversEveryNativeAdjustmentType)
    {
        bool flag = false;
        Replace({ct_btoggle, "bool", {.pBool = &flag}});
        Menu->Execute(0, -1);
        EXPECT_TRUE(flag);
        Menu->Execute(0, 1);
        EXPECT_FALSE(flag);
        float value = 3.0f;
        Replace({ct_ftoggle, "float bool", {.pFloat = &value}});
        Menu->Execute(0, 1);
        EXPECT_FLOAT_EQ(value, 0.0f);
        Menu->Execute(0, -1);
        EXPECT_FLOAT_EQ(value, 1.0f);
        Replace({ct_fvalue, "float", {.pFloat = &value}});
        Menu->Execute(0, -2);
        EXPECT_FLOAT_EQ(value, 0.8f);
        int32_t integer = 10;
        for (const auto type : {ct_fivalue, ct_ivalue})
        {
            Replace({type, "integer", {.pInt = &integer}});
            Menu->Execute(0, 3);
        }
        EXPECT_EQ(integer, 16);
        Replace({ct_uvartoggle, "uvar", {.pInt = &integer}});
        Menu->Execute(0, 1);
        EXPECT_EQ(integer, -15);
        Replace({ct_console, "console", {.pInt = &integer}});
        Menu->Execute(0, 1);
        EXPECT_EQ(integer, -15);
        Replace({static_cast<ECheatType>(99), "unknown", {.pInt = &integer}});
        Menu->Execute(0, 1);
        EXPECT_EQ(integer, -15);
        CallbackCalls = 0;
        Replace({ct_oneshot, "callback", {.pFn = CountCallback}});
        Menu->Execute(0, -1);
        EXPECT_EQ(CallbackCalls, 1);
        Menu->Execute(5, 1);
        EXPECT_EQ(CallbackCalls, 1);
        Replace({ct_oneshot, "null callback", {.pFn = nullptr}});
        EXPECT_NO_THROW(Menu->Execute(0, 1));
    }

    TEST_F(CheatMenuTest, TimeMultiplierUsesSystemValueAndClampsBothEnds)
    {
        Replace({ct_timemult, "time", {.pFloat = &SysInterface().m_fTimeMultiplier_override}});
        Menu->Execute(0, 1);
        EXPECT_FLOAT_EQ(SysInterface().m_fTimeMultiplier_override, 1.2f);
        Menu->Execute(0, -100);
        EXPECT_FLOAT_EQ(SysInterface().m_fTimeMultiplier_override, 0.2f);
        Menu->Execute(0, 100);
        EXPECT_FLOAT_EQ(SysInterface().m_fTimeMultiplier_override, 10.0f);
    }

    TEST_F(CheatMenuTest, NavigationWrapsAcrossReftabBlocksAndActivationReturnsHandled)
    {
        CallbackCalls = 0;
        Entry(*Menu, 12).pFn = CountCallback;
        Menu->m_iSelected = 12;
        EXPECT_TRUE(Menu->OnKeyPress(13));
        EXPECT_EQ(CallbackCalls, 1);
        EXPECT_FALSE(Menu->OnKeyPress(123));
        EXPECT_EQ(Menu->m_iSelected, 0);
        EXPECT_FALSE(Menu->OnKeyPress(124));
        EXPECT_EQ(Menu->m_iSelected, 12);
        int32_t value = 0;
        Replace({ct_ivalue, "value", {.pInt = &value}});
        EXPECT_FALSE(Menu->OnKeyPress(125));
        EXPECT_EQ(value, -1);
        EXPECT_FALSE(Menu->OnKeyPress(126));
        EXPECT_EQ(value, 0);
        EXPECT_TRUE(Menu->OnKeyPress(13));
        EXPECT_TRUE(Menu->OnKeyPress(127));
        EXPECT_EQ(value, 2);
        EXPECT_FALSE(Menu->OnKeyPress(999));
    }

    TEST_F(CheatMenuTest, EscapeHonorsOpeningDelayAndClosesOnlyAfterTwoFrames)
    {
        Menu->m_iExitCountdown = -2;
        EXPECT_FALSE(Menu->OnKeyDown(134));
        EXPECT_TRUE(Menu->OnKeyPress(134));
        EXPECT_EQ(Menu->m_iExitCountdown, -2);
        Menu->FrameUpdate();
        EXPECT_EQ(Menu->m_iExitCountdown, -1);
        Menu->FrameUpdate();
        EXPECT_EQ(Menu->m_iExitCountdown, 0);
        EXPECT_EQ(Windows->Pops, 0);
        EXPECT_TRUE(Menu->OnKeyPress(134));
        EXPECT_EQ(Menu->m_iExitCountdown, 2);
        Menu->FrameUpdate();
        EXPECT_EQ(Menu->m_iExitCountdown, 1);
        const int textWrites = Text->TextWrites;
        EXPECT_TRUE(Menu->OnKeyPress(134));
        EXPECT_EQ(Menu->m_iExitCountdown, 1);
        Menu->FrameUpdate();
        EXPECT_EQ(Windows->Pops, 1);
        EXPECT_EQ(Text->TextWrites, textWrites);
    }

    TEST_F(CheatMenuTest, FormattingPreservesEveryBranchAndFloatIntegerAsymmetry)
    {
        Menu->m_rtCommands.Clear();
        bool flag = true;
        float value = 2.5f;
        int32_t integer = -7;
        const ZCheatMenu::SCheat cheats[] = {
            {ct_btoggle, "bool", {.pBool = &flag}},
            {ct_ftoggle, "float bool", {.pFloat = &value}},
            {ct_fvalue, "float", {.pFloat = &value}},
            {ct_fivalue, "float integer", {.pFloat = &value}},
            {ct_ivalue, "integer", {.pInt = &integer}},
            {ct_uvartoggle, "uvar", {.pInt = &integer}},
            {ct_oneshot, "callback", {.pFn = CountCallback}},
            {ct_console, "console", {.szCommand = "unused"}},
            {ct_timemult, "time", {.pFloat = &value}},
            {ct_btoggle, "skip null", {.pBool = nullptr}},
            {static_cast<ECheatType>(99), "skip unknown", {.pInt = &integer}},
        };
        for (const auto& cheat : cheats)
            *reinterpret_cast<ZCheatMenu::SCheat*>(Menu->m_rtCommands.Add(0)) = cheat;
        Menu->m_iSelected = 3;
        Menu->FrameUpdate();
        EXPECT_STREQ(Text->Text,
            "1\tbool\n2.50\tfloat bool\n2.50\tfloat\n2.50 -->\tfloat integer\n"
            "-7\tinteger\n-7\tuvar\n\tcallback\n\tconsole\n1.00\ttime\n");
    }

    TEST_F(CheatMenuTest, DrawForwardsAllFourArgumentsWithoutAddingAVirtualSlot)
    {
        ZMat3x3 matrix;
        mreset(matrix);
        ZVector3 position(1.0f, 2.0f, 3.0f);
        Menu->Draw(nullptr, nullptr, matrix, position);
        EXPECT_EQ(Text->DrawCalls, 1);
        EXPECT_EQ(Text->DrawBuffer, nullptr);
        EXPECT_EQ(Text->Camera, nullptr);
        EXPECT_EQ(Text->Matrix, &matrix);
        EXPECT_EQ(Text->Position, &position);
    }

    TEST_F(CheatMenuTest, CommandsPushPopWholeStackAndPreserveEventReturnWhenUnhandled)
    {
        EXPECT_EQ(Menu->Command(Menu->m_msgOpen, Menu), 0);
        EXPECT_EQ(Windows->Pushes, 1);
        EXPECT_EQ(Windows->LastWindow, Owner);
        Windows->m_WindowStack.Add(Owner->GetRef());
        Windows->m_WindowStack.Add(Owner->GetRef());
        EXPECT_EQ(Menu->Command(Menu->m_msgOpen, nullptr), 0);
        EXPECT_EQ(Windows->Pops, 3);
        EXPECT_EQ(Windows->m_WindowStack.Count(), 0);
        int32_t value = 0;
        Replace({ct_ivalue, "value", {.pInt = &value}});
        ZWMEVENT event{Owner->GetRef(), ZWM_KEYDOWN, 127, 0, false};
        EXPECT_EQ(Menu->Command(0x8000, &event), 0);
        EXPECT_TRUE(event.Return);
        EXPECT_EQ(value, 1);
        event = {Owner->GetRef(), ZWM_KEYREPEAT, 127, 0, false};
        Menu->Command(0x8000, &event);
        EXPECT_TRUE(event.Return);
        EXPECT_EQ(value, 2);
        event = {Owner->GetRef(), ZWM_KEYUP, 999, 0, false};
        Menu->Command(0x8000, &event);
        EXPECT_FALSE(event.Return);
        event.Return = true;
        Menu->Command(0x8000, &event);
        EXPECT_TRUE(event.Return);
    }

    TEST_F(CheatMenuTest, BaseInitOpenCloseAndEscapeDebounceMatchPc)
    {
        EXPECT_EQ(BaseMenu->m_rFadeDown, 0u);
        EXPECT_FLOAT_EQ(BaseMenu->m_fOtherVis, 1.0f);
        EXPECT_FLOAT_EQ(BaseMenu->m_fVisibility, 1.0f);
        EXPECT_FLOAT_EQ(BaseMenu->m_fPushTime, 0.0f);
        EXPECT_TRUE(BaseMenu->m_bDeactivateFrmupdWhenFaded);
        SysInterface().m_fActualTime.secs = 1024;
        EXPECT_FALSE(BaseMenu->OnWindowOpen(0, true));
        EXPECT_FLOAT_EQ(BaseMenu->m_fOtherVis, -1.0f);
        EXPECT_FLOAT_EQ(BaseMenu->m_fVisibility, 0.0f);
        EXPECT_FLOAT_EQ(BaseMenu->m_fPushTime, 1.0f);
        EXPECT_TRUE(BaseMenu->OnKeyDown(134));
        EXPECT_EQ(Windows->Pops, 0);
        SysInterface().m_fActualTime.secs += 204;
        BaseMenu->OnKeyDown(134);
        EXPECT_EQ(Windows->Pops, 0);
        ++SysInterface().m_fActualTime.secs;
        BaseMenu->OnKeyDown(134);
        EXPECT_EQ(Windows->Pops, 1);
        EXPECT_FALSE(BaseMenu->OnKeyDown(13));
        EXPECT_FALSE(BaseMenu->OnWindowClose(0, true));
        EXPECT_FLOAT_EQ(BaseMenu->m_fOtherVis, 1.0f);
        EXPECT_EQ(BaseMenu->m_lRoutCases & 0x10u, 0u);
    }

    TEST_F(CheatMenuTest, BaseFadeUsesSquaredAlphaAndCanKeepFrameUpdatesActive)
    {
        BaseMenu->m_fVisibility = 0.0f;
        BaseMenu->ActivateFrameUpdate(true);
        SysInterface().m_fActualTimeDelta = 1.0f / 30.0f;
        BaseMenu->FrameUpdate();
        EXPECT_NEAR(BaseMenu->m_fVisibility, 0.5f, 0.00001f);
        EXPECT_EQ(Text->Alpha, 63);
        BaseMenu->FrameUpdate();
        EXPECT_FLOAT_EQ(BaseMenu->m_fVisibility, 1.0f);
        EXPECT_EQ(Text->Alpha, 255);
        EXPECT_EQ(BaseMenu->m_lRoutCases & 0x10u, 0u);
        BaseMenu->m_bDeactivateFrmupdWhenFaded = false;
        BaseMenu->m_fVisibility = 0.0f;
        BaseMenu->ActivateFrameUpdate(true);
        SysInterface().m_fActualTimeDelta = 1.0f;
        BaseMenu->FrameUpdate();
        EXPECT_NE(BaseMenu->m_lRoutCases & 0x10u, 0u);
    }

    TEST_F(CheatMenuTest, BaseFadesReferencedGroupDownToFortyPercentAndBackUp)
    {
        BaseMenu->m_rFadeDown = Owner->GetRef();
        BaseMenu->m_fOtherVis = -1.0f;
        SysInterface().m_fActualTimeDelta = 0.2f;
        BaseMenu->FrameUpdate();
        EXPECT_FLOAT_EQ(BaseMenu->m_fOtherVis, -0.6f);
        EXPECT_EQ(Text->Alpha, 153);
        BaseMenu->FrameUpdate();
        EXPECT_FLOAT_EQ(BaseMenu->m_fOtherVis, -0.4f);
        EXPECT_EQ(Text->Alpha, 102);
        BaseMenu->FrameUpdate();
        EXPECT_FLOAT_EQ(BaseMenu->m_fOtherVis, -0.4f);
        BaseMenu->OnWindowClose(0, true);
        EXPECT_FLOAT_EQ(BaseMenu->m_fOtherVis, 0.4f);
        BaseMenu->FrameUpdate();
        EXPECT_FLOAT_EQ(BaseMenu->m_fOtherVis, 0.8f);
        BaseMenu->FrameUpdate();
        EXPECT_FLOAT_EQ(BaseMenu->m_fOtherVis, 1.0f);
        EXPECT_EQ(Text->Alpha, 255);
        BaseMenu->m_rFadeDown = Text->GetRef();
        EXPECT_NO_THROW(BaseMenu->FrameUpdate());
    }

    TEST_F(CheatMenuTest, CheatFrameUpdateReactivatesAfterBaseFadeCompletes)
    {
        Menu->m_fVisibility = 0.0f;
        SysInterface().m_fActualTimeDelta = 1.0f;
        Menu->FrameUpdate();
        EXPECT_FLOAT_EQ(Menu->m_fVisibility, 1.0f);
        EXPECT_NE(Menu->m_lRoutCases & 0x10u, 0u);
        EXPECT_NE(Menu->m_lRoutCases & 0x100u, 0u);
        EXPECT_EQ(Text->TextWrites, 1);
    }

    TEST_F(CheatMenuTest, GiveSomeAndTeleportTolerateMissingSceneBindings)
    {
        EXPECT_EQ(EngineData().GetSceneCom()->GetpVal("WeaponsGroup", 0), nullptr);
        EXPECT_EQ(EngineData().GetSceneCom()->GetpVal("rTeleportList", 0), nullptr);
        EXPECT_EQ(ZEventBase::RefToPtr(0), nullptr);
        EXPECT_NO_THROW(CCheat::GiveSome());
        EXPECT_NO_THROW(CCheat::Teleport());
    }

    TEST_F(CheatMenuTest, TemplateSearchSkipsNonmatchingTemplates)
    {
        auto* weapons = Make<ZGROUP>("weapons");
        Append(weapons, Make<ZItemTemplate>("W2000"));
        // No matching template means this path never asks for a game/player.
        EXPECT_EQ(CCheat::AddItemToPlayerInventoryByName(weapons, "spas"), 0);
        EXPECT_EQ(CCheat::AddItemToPlayerInventoryByName(weapons, "unavailable"), 0);
    }

    TEST_F(CheatMenuTest, OneShotCallbacksHandleMissingPlayerAndLevelAndGiveAllNotifiesOsd)
    {
        auto& game = CreateGame();
        EXPECT_EQ(game.m_Hitman3, nullptr);
        EXPECT_EQ(game.m_LevelControl, nullptr);
        auto* osd = Make<CommandProbe>("OSD message receiver");
        EngineData().GetSceneCom()->SetVal("rOSD", osd->GetRef(), CCOM_TYPE_GEOMREF);
        CCheat::GiveAll();
        EXPECT_EQ(osd->Commands, 1);
        EXPECT_STREQ(EngineData().GetZMsgName(osd->Message), "msg_giveallitems");
        EXPECT_EQ(osd->Message, EngineData().RegisterZMsg("MSG_GIVEALLITEMS", 0, __FILE__, __LINE__));
        EXPECT_EQ(osd->Message, EngineData().RegisterZMsg("msg_giveallitems", 0, __FILE__, __LINE__));
        EXPECT_EQ(osd->Data, nullptr);
        EXPECT_EQ(osd->Target, nullptr);
        CCheat::CompleteLevel();
        EXPECT_EQ(Windows->Pops, 1);
        EXPECT_NO_THROW(CCheat::TestCloth());
        EXPECT_NO_THROW(CCheat::AddGeomToInventory(nullptr));
        RenderProbe render;
        EXPECT_NO_THROW(CCheat::BeamHere());
        auto* camera = Make<ZCAMERA>("beam camera");
        render.Camera = camera->GetRef();
        EXPECT_NO_THROW(CCheat::BeamHere());
    }

    TEST_F(CheatMenuTest, GiveSomeUsesCaseInsensitiveSubstringTemplateSearch)
    {
        CreateGame();
        auto* weapons = Make<ZGROUP>("weapons");
        Append(weapons, Make<ZItemTemplate>("WEAPON_SPAS_UPGRADED"));
        Append(weapons, Make<ZItemTemplate>("spas"));
        Append(weapons, Make<ZItemTemplate>("MP9"));
        Append(weapons, Make<ZGROUP>("spas non-template"));
        EXPECT_EQ(CCheat::AddItemToPlayerInventoryByName(weapons, "spas"), 2);
        EXPECT_EQ(CCheat::AddItemToPlayerInventoryByName(weapons, "MP9"), 1);
        EngineData().GetSceneCom()->SetVal("WeaponsGroup", weapons->GetRef(), CCOM_TYPE_GEOMREF);
        EXPECT_NO_THROW(CCheat::GiveSome());
        EXPECT_NO_THROW(CCheat::GiveItem(weapons->GetRef()));
        EXPECT_NO_THROW(CCheat::GiveItem(weapons, std::string_view("spas-extra", 4)));
    }

    TEST_F(CheatMenuTest, OpenCloseNotifiesGuiSubscribesAndReversesPauseAndMouse)
    {
        auto& game = CreateGame();
        auto* osd = Make<ZOSD>("test osd");
        auto* gui = Make<ZGui>("test gui");
        game.m_OSD = osd;
        game.m_Gui = gui;
        EXPECT_GT(ActionManager->GetDisableInputTimes().secs, SysInterface().m_fRealTime.secs);
        ASSERT_NE(game.m_pMenuElements->m_pXMLGUISystem, nullptr);
        game.m_pMenuElements->m_pXMLGUISystem->m_bUnpauseGame = false;
        ScopedValue<bool> cheats(CConfiguration::m_bCheatsEnabled, false);
        SysInterface().m_pSoundDll = nullptr;
        EngineData().m_bPause = false;
        EXPECT_FALSE(Menu->OnWindowOpen(7, true));
        EXPECT_EQ(Menu->m_iExitCountdown, -1); // Base opening calls virtual FrameUpdate immediately.
        EXPECT_EQ(Windows->Subscriptions, 1);
        EXPECT_EQ(Windows->Messages, static_cast<uint32_t>(ZWM_KEYDOWN));
        EXPECT_EQ(Windows->Key, 127);
        EXPECT_EQ(Windows->Subscriber, Owner);
        EXPECT_FLOAT_EQ(Windows->Priority, 10.0f);
        EXPECT_TRUE(Windows->Compare);
        EXPECT_TRUE(Windows->MouseShown);
        EXPECT_TRUE(EngineData().m_bPause);
        EXPECT_NE(gui->m_MenuOpenFlags & 0x10u, 0u);
        EXPECT_NE(Menu->m_lRoutCases & 0x110u, 0u);
        EXPECT_FALSE(Menu->OnWindowClose(7, true));
        EXPECT_EQ(Windows->Unsubscriptions, 1);
        EXPECT_FALSE(Windows->MouseShown);
        EXPECT_FALSE(EngineData().m_bPause);
        EXPECT_EQ(gui->m_MenuOpenFlags & 0x10u, 0u);
        EXPECT_EQ(Menu->m_lRoutCases & 0x10u, 0u);
        EngineData().m_bPause = true;
        EXPECT_FALSE(Menu->OnWindowOpen(7, false));
        EXPECT_FALSE(Menu->OnWindowClose(7, false));
        EXPECT_TRUE(EngineData().m_bPause);
    }

    TEST_F(CheatMenuTest, InventoryCompatibilityOverloadTerminatesStringViewAndHonorsCount)
    {
        InventoryProbe inventory;
        const char name[] = "spas-extra";
        CCheat::GiveItem(&inventory, std::string_view(name, 4), 3);
        EXPECT_EQ(inventory.Gives, 3);
        EXPECT_STREQ(inventory.Name, "spas");
        CCheat::GiveItem(&inventory, "mp9", 0);
        EXPECT_EQ(inventory.Gives, 3);
    }
}
