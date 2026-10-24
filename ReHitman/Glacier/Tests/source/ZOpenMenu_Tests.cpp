#include <Glacier/GUI/XMLInterface/System/ZOpenMenu.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/GUI/XMLInterface/System/ZMenuElements.h>
#include <Glacier/GUI/XMLInterface/ZXMLGUISystem.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <climits>
#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;

    static_assert(sizeof(ZOpenMenu) == 0xCC);
    static_assert(std::is_base_of_v<CBaseEvent<ZGROUP>, ZOpenMenu>);
#define OPEN_MENU_INHERITS(Method) \
    static_assert(std::is_same_v<decltype(&ZOpenMenu::Method), decltype(&ZBaseConRout::Method)>);
    OPEN_MENU_INHERITS(GetEventPriority)
    OPEN_MENU_INHERITS(Init)
    OPEN_MENU_INHERITS(PostInit)
    OPEN_MENU_INHERITS(PostInit2)
    OPEN_MENU_INHERITS(CopyData)
    OPEN_MENU_INHERITS(TimeUpdate)
    OPEN_MENU_INHERITS(DoEvent)
    OPEN_MENU_INHERITS(End)
    OPEN_MENU_INHERITS(EditorCommand)
    OPEN_MENU_INHERITS(InitBaseConRout)
    OPEN_MENU_INHERITS(UnknownCommand)
#undef OPEN_MENU_INHERITS

    class OpenMenuGameData final : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return 0; }
    };

    class OpenMenuElements final : public ZMenuElements
    {
    public:
        void ReadXML() override {}
    };

    class OpenMenuReceiver final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;
        int32_t ClassCommand(ZMSGID message, void* data) override
        {
            ++Commands;
            Message = message;
            CreateViews = data && *static_cast<bool*>(data);
            return 0;
        }
        int32_t CallEvents(int type, void* data, int16_t message, ZGEOM* caller) override
        {
            Caller = caller;
            return ZSTDOBJ::CallEvents(type, data, message, caller);
        }
        unsigned Commands = 0;
        ZMSGID Message = 0;
        bool CreateViews = false;
        ZGEOM* Caller = nullptr;
    };

    class ZOpenMenuTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousGame = g_pGameData;
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousDirectRef = ZEventBase::m_DirectRef;
            PreviousLock = ZEventBase::m_LockCreation;
            PreviousStatus = ZEventBase::m_DefaultStatus;
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 8, 16384, 4096, 8192);
            Game = ZUniMemory::New<OpenMenuGameData>();
            g_pGameData = Game;
            Menus = ZUniMemory::New<OpenMenuElements>();
            Game->m_pMenuElements = Menus;
            Gui = dynamic_cast<ZXMLGUISystem*>(ZBaseConRout::GetFactory().Create("ZXMLGUISystem"));
            ASSERT_NE(Gui, nullptr);
            Menus->m_pXMLGUISystem = Gui;
            // Exercise real ActivateMenu/OpenWindow without a renderer or fabricated window objects.
            Gui->m_iNumOfWindows = 1;
            Gui->m_bInsideUpdate = true;
            Gui->m_OpenWindowParams.bOpenWindow = false;
            Menu = CreateMenu("ZOpenMenu");
            ASSERT_NE(Menu, nullptr);
        }

        void TearDown() override
        {
            for (auto* event : Events)
                event->Delete();
            if (Gui)
            {
                Gui->m_iNumOfWindows = 0;
                Gui->Delete();
            }
            if (Game)
            {
                Game->m_pMenuElements = nullptr;
                Game->m_pSoundDef_OSD = nullptr;
            }
            ZUniMemory::Delete(Menus);
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            for (auto it = Geoms.rbegin(); it != Geoms.rend(); ++it)
            {
                auto* geom = *it;
                auto* base = geom->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers)
                saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            ZEventBase::m_DirectRef = PreviousDirectRef;
            ZEventBase::m_LockCreation = PreviousLock;
            ZEventBase::m_DefaultStatus = PreviousStatus;
        }

        ZOpenMenu* CreateMenu(const char* alias)
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (event)
                Events.push_back(event);
            return dynamic_cast<ZOpenMenu*>(event);
        }

        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            base->m_mMat.Reset();
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms.push_back(geom);
            return geom;
        }

        OpenMenuReceiver* SetReceiver()
        {
            auto* owner = MakeGeom<ZGROUP>("open menu owner");
            owner->AttachEvent(*Menu);
            auto* receiver = MakeGeom<OpenMenuReceiver>("open menu receiver");
            EngineData().GetSceneCom()->SetVal("rMenu", static_cast<int>(receiver->GetRef()));
            return receiver;
        }

        void SetName(const char* name) { Menu->SetMenuName(ZRTString(name)); }

        ZOpenMenu* Menu = nullptr;
        ZXMLGUISystem* Gui = nullptr;
        OpenMenuGameData* Game = nullptr;
        OpenMenuElements* Menus = nullptr;

    private:
        std::vector<ZBaseConRout*> Events;
        std::vector<ZGEOM*> Geoms;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> Resolvers;
        ZGameData* PreviousGame = nullptr;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        uint32_t PreviousDirectRef = 0;
        bool PreviousLock = false;
        ZEventBase::EStatus PreviousStatus{};
    };

    TEST_F(ZOpenMenuTest, BothFactoryAliasesMatchPcRegistration)
    {
        for (const char* alias : {"ZOpenMenu", "ZGROUP_ZOpenMenu"})
        {
            auto* event = CreateMenu(alias);
            ASSERT_NE(event, nullptr);
            const auto* info = event->GetRoutClassInfo();
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZGROUP_ZOpenMenu");
            EXPECT_STREQ(info->m_szGeomName, "ZGROUP");
            EXPECT_STREQ(event->EventName(), "ZOpenMenu");
            EXPECT_EQ(info->m_lSize, 0xCCu);
            EXPECT_EQ(info->m_lPrio, 1);
            EXPECT_EQ(info->RoutCases(), 48u);
            EXPECT_EQ(event->m_lRoutCases, 48u);
            EXPECT_EQ(&event->GetProperties(), &ZOpenMenu::Info);
            EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
        }
    }

    TEST_F(ZOpenMenuTest, ConstructorPreservesLegacyBoolAndUnusedMenuBytes)
    {
        union Storage
        {
            unsigned char Bytes[sizeof(ZOpenMenu)];
            ZOpenMenu Value;
            Storage()
            {
                std::memset(Bytes, 0x5A, sizeof(Bytes));
                znew_placement(&Value);
                Value.InitBaseConRout(&ZOpenMenu::ZOpenMenu_Producer.m_Data);
            }
            ~Storage() { Value.~ZOpenMenu(); }
        } storage;
        EXPECT_EQ(storage.Bytes[offsetof(ZOpenMenu, m_bOpenMessageReceived)], 0x5A);
        EXPECT_EQ(storage.Value.m_szMenuName[0], '\0');
        EXPECT_EQ(storage.Value.m_szMenuName[1], 'Z');
        EXPECT_EQ(storage.Value.m_szMenuName[127], 'Z');
        EXPECT_EQ(storage.Value.m_msgOpen.m_Value, 0);
        EXPECT_EQ(storage.Value.m_OpenTime.secs, 0);
        EXPECT_FALSE(storage.Value.m_SoundDef.IsEnsuringOneChannel());
    }

    TEST_F(ZOpenMenuTest, PropertiesMatchAnonymousPcChainAndSerializableOffsets)
    {
        EXPECT_EQ(ZOpenMenu::Info.Name, nullptr);
        EXPECT_EQ(ZOpenMenu::Info.Super, &ZEventBase::Info);
        const auto* node = ZOpenMenu::Info.First;
        ASSERT_NE(node, nullptr);
        const auto* name = reinterpret_cast<const RTP::ZVirtualProperty<ZRTString>*>(node);
        EXPECT_EQ(name->m_VirtualTable, &RTP::VirtualTables::Virtual_ZRTString);
        const RTP::ZVirtualProperty<ZRTString>::GetPMF get = &ZOpenMenu::GetMenuName;
        const RTP::ZVirtualProperty<ZRTString>::SetPMF set = &ZOpenMenu::SetMenuName;
        EXPECT_EQ(name->m_Get.__pfn, get.__pfn);
        EXPECT_EQ(name->m_Get.__delta, get.__delta);
        EXPECT_EQ(name->m_Set.__pfn, set.__pfn);
        EXPECT_EQ(name->m_Set.__delta, set.__delta);
        const auto* received = reinterpret_cast<const RTP::ZDataProperty<bool>*>(node->m_Next);
        ASSERT_NE(received, nullptr);
        EXPECT_EQ(received->m_VirtualTable, &RTP::VirtualTables::Data_bool);
        EXPECT_EQ(received->m_Offset, CLASS_PROPERTY(ZOpenMenu, m_bOpenMessageReceived));
        EXPECT_EQ(reinterpret_cast<uintptr_t>(received->m_Offset), 0xACu);
        const auto* sound = reinterpret_cast<const RTP::ZDataProperty<ZSDOwner>*>(received->m_Node.m_Next);
        ASSERT_NE(sound, nullptr);
        EXPECT_EQ(sound->m_VirtualTable, &RTP::VirtualTables::Data_ZSDOwner);
        EXPECT_EQ(sound->m_Offset, CLASS_PROPERTY(ZOpenMenu, m_SoundDef));
        EXPECT_EQ(reinterpret_cast<uintptr_t>(sound->m_Offset), 0xB0u);
        const auto* message = reinterpret_cast<const RTP::ZDataProperty<ZMsg>*>(sound->m_Node.m_Next);
        ASSERT_NE(message, nullptr);
        EXPECT_EQ(message->m_VirtualTable, &RTP::VirtualTables::Data_ZMsg);
        EXPECT_EQ(message->m_Offset, CLASS_PROPERTY(ZOpenMenu, m_msgOpen));
        EXPECT_EQ(reinterpret_cast<uintptr_t>(message->m_Offset), 0xC0u);
        EXPECT_EQ(message->m_Node.m_Next, nullptr);
        unsigned count = 0;
        for (; node; node = node->m_Next)
        {
            ++count;
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, 1u);
        }
        EXPECT_EQ(count, 4u);
    }

    TEST_F(ZOpenMenuTest, MenuSetterAccepts127ButRejects128AndNull)
    {
        char name[129];
        std::memset(name, 'M', sizeof(name));
        name[127] = '\0';
        Menu->SetMenuName(ZRTString(name));
        EXPECT_STREQ(Menu->m_szMenuName, name);
        name[127] = 'M';
        name[128] = '\0';
        Menu->SetMenuName(ZRTString(name));
        EXPECT_EQ(std::strlen(Menu->m_szMenuName), 127u);
        Menu->SetMenuName(ZRTString());
        EXPECT_EQ(std::strlen(Menu->m_szMenuName), 127u);
        SetName("");
        EXPECT_STREQ(Menu->m_szMenuName, "");
    }

    TEST_F(ZOpenMenuTest, MenuGetterAssertsWithoutChangingOutput)
    {
        ZRTString output("unchanged");
        EXPECT_THROW(Menu->GetMenuName(output), std::runtime_error);
        EXPECT_STREQ(static_cast<const char*>(output), "unchanged");
    }

    TEST_F(ZOpenMenuTest, Init2WithMessageDisablesFramesWithoutCreatingViews)
    {
        Menu->m_msgOpen.m_Value = 123;
        Menu->ActivateFrameUpdate(true);
        Menu->Init2();
        EXPECT_EQ(Menu->m_lRoutCases & 0x10u, 0u);
        EXPECT_EQ(Game->m_pSoundDef_OSD, nullptr);
        EXPECT_EQ(Menu->m_OpenTime.secs, 0);
    }

    TEST_F(ZOpenMenuTest, Init2WithoutMessageCreatesViewsAndPublishesOwnSoundDefinition)
    {
        auto* receiver = SetReceiver();
        Menu->Init2();
        EXPECT_EQ(receiver->Commands, 1u);
        EXPECT_TRUE(receiver->CreateViews);
        EXPECT_EQ(receiver->Caller, Menu->m_pBaseGeom);
        EXPECT_EQ(receiver->Message, EngineData().RegisterZMsg("CreateViews", 0, __FILE__, __LINE__));
        EXPECT_EQ(Game->m_pSoundDef_OSD, &Menu->m_SoundDef);
        EXPECT_TRUE(Menu->m_SoundDef.IsEnsuringOneChannel());
        EXPECT_NE(Menu->m_lRoutCases & 0x10u, 0u);
    }

    TEST_F(ZOpenMenuTest, MissingMenuReferenceStillPublishesSoundDefinition)
    {
        EngineData().GetSceneCom()->SetVal("rMenu", 0);
        Menu->Init2();
        EXPECT_EQ(Game->m_pSoundDef_OSD, &Menu->m_SoundDef);
        EXPECT_TRUE(Menu->m_SoundDef.IsEnsuringOneChannel());
    }

    TEST_F(ZOpenMenuTest, MatchingCommandRecordsTimeCreatesViewsAndEnablesUnpausedFrames)
    {
        auto* receiver = SetReceiver();
        Menu->m_msgOpen.m_Value = 123;
        Menu->m_bOpenMessageReceived = false;
        Menu->Init2();
        SysInterface().FrameTime.secs = 4096;
        EXPECT_EQ(Menu->Command(123, nullptr), 0);
        EXPECT_EQ(Menu->m_OpenTime.secs, 4096);
        EXPECT_EQ(receiver->Commands, 1u);
        EXPECT_EQ(Game->m_pSoundDef_OSD, &Menu->m_SoundDef);
        EXPECT_NE(Menu->m_lRoutCases & 0x10u, 0u);
        EXPECT_EQ(Menu->m_lRoutCases & 0x100u, 0u);
        EXPECT_FALSE(Menu->m_bOpenMessageReceived);
    }

    TEST_F(ZOpenMenuTest, UnrelatedCommandHasNoSideEffects)
    {
        Menu->m_msgOpen.m_Value = 123;
        Menu->m_OpenTime.secs = 42;
        Menu->Init2();
        const auto cases = Menu->m_lRoutCases;
        EXPECT_EQ(Menu->Command(124, nullptr), 0);
        EXPECT_EQ(Menu->m_OpenTime.secs, 42);
        EXPECT_EQ(Menu->m_lRoutCases, cases);
        EXPECT_EQ(Game->m_pSoundDef_OSD, nullptr);
    }

    TEST_F(ZOpenMenuTest, FrameUpdateWaitsThroughTick307ThenOpensAndStops)
    {
        SetName("MainMenu");
        Menu->m_bOpenMessageReceived = true;
        Menu->m_msgOpen.m_Value = 123;
        SysInterface().FrameTime.secs = 1000;
        Menu->Command(123, nullptr);
        for (int tick : {1000, 1306, 1307})
        {
            SysInterface().FrameTime.secs = tick;
            Menu->FrameUpdate();
            EXPECT_FALSE(Gui->m_OpenWindowParams.bOpenWindow);
            EXPECT_EQ(Menu->m_OpenTime.secs, 1000);
            EXPECT_NE(Menu->m_lRoutCases & 0x10u, 0u);
        }
        SysInterface().FrameTime.secs = 1308;
        Menu->FrameUpdate();
        EXPECT_TRUE(Gui->m_OpenWindowParams.bOpenWindow);
        EXPECT_STREQ(Gui->m_OpenWindowParams.sWindow.c_str(), "MainMenu");
        EXPECT_TRUE(Gui->m_OpenWindowParams.bPushOnStack);
        EXPECT_FALSE(Gui->m_OpenWindowParams.bResetStack);
        EXPECT_EQ(Menu->m_OpenTime.secs, 0);
        EXPECT_EQ(Menu->m_lRoutCases & 0x10u, 0u);
        EXPECT_TRUE(Menu->m_bOpenMessageReceived);
    }

    TEST_F(ZOpenMenuTest, RepeatedCommandRestartsDelay)
    {
        SetName("MainMenu");
        Menu->m_msgOpen.m_Value = 123;
        SysInterface().FrameTime.secs = 1000;
        Menu->Command(123, nullptr);
        SysInterface().FrameTime.secs = 1200;
        Menu->Command(123, nullptr);
        SysInterface().FrameTime.secs = 1507;
        Menu->FrameUpdate();
        EXPECT_FALSE(Gui->m_OpenWindowParams.bOpenWindow);
        EXPECT_EQ(Menu->m_OpenTime.secs, 1200);
        SysInterface().FrameTime.secs = 1508;
        Menu->FrameUpdate();
        EXPECT_TRUE(Gui->m_OpenWindowParams.bOpenWindow);
    }

    TEST_F(ZOpenMenuTest, TrcDefersActivationWithoutConsumingTimeOrStoppingFrames)
    {
        SetName("MainMenu");
        Menu->m_OpenTime.secs = 1000;
        Gui->m_eCurrentLayer = ZXMLGUISystem::ETRC;
        SysInterface().FrameTime.secs = 2000;
        Menu->FrameUpdate();
        EXPECT_FALSE(Gui->m_OpenWindowParams.bOpenWindow);
        EXPECT_EQ(Menu->m_OpenTime.secs, 1000);
        EXPECT_NE(Menu->m_lRoutCases & 0x10u, 0u);
        Gui->m_eCurrentLayer = ZXMLGUISystem::EMENU;
        Menu->FrameUpdate();
        EXPECT_TRUE(Gui->m_OpenWindowParams.bOpenWindow);
        EXPECT_EQ(Menu->m_OpenTime.secs, 0);
    }

    TEST_F(ZOpenMenuTest, EmptyNameLeavesFramesAndDelayUntouched)
    {
        Menu->m_OpenTime.secs = 1000;
        SysInterface().FrameTime.secs = 2000;
        Menu->FrameUpdate();
        EXPECT_FALSE(Gui->m_OpenWindowParams.bOpenWindow);
        EXPECT_EQ(Menu->m_OpenTime.secs, 1000);
        EXPECT_NE(Menu->m_lRoutCases & 0x10u, 0u);
    }

    TEST_F(ZOpenMenuTest, ZeroTimestampBypassesDelayEvenForZeroOpenMessage)
    {
        SetName("MainMenu");
        SysInterface().FrameTime.secs = 0;
        EXPECT_EQ(Menu->Command(0, nullptr), 0);
        Menu->FrameUpdate();
        EXPECT_TRUE(Gui->m_OpenWindowParams.bOpenWindow);
        EXPECT_EQ(Menu->m_lRoutCases & 0x10u, 0u);
    }

    TEST_F(ZOpenMenuTest, DelayAdditionWrapsBeforeSignedPcComparison)
    {
        SetName("MainMenu");
        Menu->m_OpenTime.secs = INT_MAX - 100;
        SysInterface().FrameTime.secs = INT_MAX;
        Menu->FrameUpdate();
        EXPECT_TRUE(Gui->m_OpenWindowParams.bOpenWindow);
        EXPECT_EQ(Menu->m_OpenTime.secs, 0);
    }
}
