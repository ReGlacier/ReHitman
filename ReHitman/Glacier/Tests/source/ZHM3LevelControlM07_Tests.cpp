#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM07.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM01.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM08.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM09.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM12.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <Glacier/Audio/GlobalsWintel.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace
{
    using namespace Glacier;
    using Hitman::ZHM3LevelControl;
    using Hitman::ZHM3LevelControlM07;

    struct M07Game
    {
        M07Game() : Bytes{} { znew_placement(&Game); }
        ~M07Game()
        {
            auto* menus = static_cast<Hitman::ZHM3MenuElements*>(Game.m_pMenuElements);
            auto*& stats = menus->m_pHM3MenuFactory->m_pOnlineLevelStats;
            ZUniMemory::Delete(static_cast<Hitman::ZOnlineLevelStats*>(stats));
            stats = nullptr;
            for (int i = 0; i < menus->m_iNumOfMenuFactories; ++i)
            {
                auto*& factory = menus->m_apMenuFactory[i];
                if (factory != menus->m_pStandardFactory && factory != menus->m_pHM3MenuFactory)
                {
                    ZUniMemory::Delete(static_cast<Hitman::ZOnlineElements*>(factory));
                    factory = nullptr;
                }
            }
            Game.~ZHM3GameData();
        }
        union { unsigned char Bytes[sizeof(Hitman::ZHM3GameData)]; Hitman::ZHM3GameData Game; };
    };

    class M07Probe : public ZHM3LevelControlM07
    {
    public:
        void MusicInit() override { ++MusicCalls; }
        void MissionCompleted() override { ++CompletionCalls; }
        unsigned MusicCalls = 0;
        unsigned CompletionCalls = 0;
    };

    template <typename T>
    struct M07Storage
    {
        explicit M07Storage(unsigned char poison) : Bytes{}
        {
            std::memset(Bytes + 0x5D8, poison, 6);
            znew_placement(&Level);
            Level.InitBaseConRout(&ZHM3LevelControlM07::ZHM3LevelControlM07_Producer.m_Data);
        }
        ~M07Storage() { Level.End(); Level.~T(); }
        union { unsigned char Bytes[sizeof(T)]; T Level; };
    };

    class ZHM3LevelControlM07Test : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousGame = g_pGameData;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDirectRef = ZEventBase::m_DirectRef;
            PreviousLock = ZEventBase::m_LockCreation;
            FrameReady = g_hFrameReady;
            SoundReady = g_hSoundEngineReady;
            Processed = g_hCmdFrameProcessed;
            g_hFrameReady = g_hSoundEngineReady = g_hCmdFrameProcessed = nullptr;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().m_pSoundDll = nullptr;
            const bool init = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = init;
            SysInterface().m_pConfiguration = Configuration;
            Events = ZUniMemory::New<ZEventBuffer>(4096);
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            Owner = ZUniMemory::New<M07Game>();
        }
        void TearDown() override
        {
            ZUniMemory::Delete(Control);
            ZUniMemory::Delete(Probe);
            Owner->Game.m_LevelControl = nullptr;
            ZUniMemory::Delete(Owner);
            g_pGameData = PreviousGame;
            ZUniMemory::Delete(Events);
            ZEventBuffer::m_Instance = PreviousEvents;
            ZEventBase::m_DirectRef = PreviousDirectRef;
            ZEventBase::m_LockCreation = PreviousLock;
            SysInterface().m_pConfiguration = nullptr;
            ZUniMemory::Delete(Configuration);
            EngineFixture::TearDown();
            if (g_hFrameReady) CloseHandle(g_hFrameReady);
            if (g_hSoundEngineReady) CloseHandle(g_hSoundEngineReady);
            if (g_hCmdFrameProcessed) CloseHandle(g_hCmdFrameProcessed);
            g_hFrameReady = FrameReady;
            g_hSoundEngineReady = SoundReady;
            g_hCmdFrameProcessed = Processed;
        }
        M07Storage<ZHM3LevelControlM07>* Control = nullptr;
        M07Storage<M07Probe>* Probe = nullptr;
        M07Game* Owner = nullptr;
        ZEventBuffer* Events = nullptr;
        CConfiguration* Configuration = nullptr;
        ZGameData* PreviousGame = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDirectRef = 0;
        bool PreviousLock = false;
        HANDLE FrameReady = nullptr, SoundReady = nullptr, Processed = nullptr;
    };

    class MissionControllerTest : public ZHM3LevelControlM07Test
    {
    protected:
        void SetUp() override
        {
            PreviousGeoms = ZGeomBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            ZHM3LevelControlM07Test::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(4096, 4096, 4096, 4096);
        }
        void TearDown() override
        {
            auto* geometry = EngineData().m_pGeomBuffer;
            EngineData().m_pGeomBuffer = nullptr;
            ZUniMemory::Delete(geometry);
            ZEventBuffer::m_Instance = Events;
            ZHM3LevelControlM07Test::TearDown();
            ZGeomBuffer::m_Instance = PreviousGeoms;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
        }
        ZGeomBuffer* PreviousGeoms = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
    };
    template <typename T>
    struct ControllerOwner
    {
        explicit ControllerOwner(const ZROUTCLASSINFO& info)
        {
            Level = ZUniMemory::New<T>();
            Level->InitBaseConRout(&info);
        }
        ~ControllerOwner() { Level->End(); ZUniMemory::Delete(Level); }
        T* Level;
    };
    template <typename T>
    struct SilentMusicController : T
    {
        void MusicInit() override { ++Calls; }
        unsigned Calls = 0;
    };
    struct M08MissingRiverProbe : SilentMusicController<Hitman::ZHM3LevelControlM08>
    {
        void Remove() override { ++Removals; }
        unsigned Removals = 0;
    };
    struct PcProperty { uintptr_t Offset; unsigned Filter; const void* Type; };
    template <typename T>
    void ExpectPcChain(std::initializer_list<PcProperty> expected)
    {
        const auto& info = T::Properties();
        EXPECT_EQ(info.Super, &ZHM3LevelControl::Info);
        auto* node = info.First;
        for (const auto& property : expected)
        {
            SCOPED_TRACE(property.Offset);
            ASSERT_NE(node, nullptr);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, property.Filter);
            const auto* bytes = reinterpret_cast<const unsigned char*>(node);
            const void* type = nullptr;
            uintptr_t offset = 0;
            std::memcpy(&type, bytes + offsetof(RTP::ZDataProperty<int>, m_VirtualTable), sizeof(type));
            std::memcpy(&offset, bytes + offsetof(RTP::ZDataProperty<int>, m_Offset), sizeof(offset));
            EXPECT_EQ(type, property.Type);
            EXPECT_EQ(offset, property.Offset - RTP::SerializableSubobjectDelta<T>());
            node = node->m_Next;
        }
        EXPECT_EQ(node, nullptr);
    }
}

TEST(ZHM3LevelControlM07Metadata, RegistersBothAliasesAndPcPropertyChain)
{
    for (const char* name : {"ZBoxPrimitive_LevelControlM07", "LevelControlM07"})
    {
        const auto* producer = ZBaseConRout::GetFactory().Find(name);
        ASSERT_NE(producer, nullptr);
        EXPECT_EQ(producer->Size(), 0x5E0u);
        EXPECT_EQ(producer->RoutCases(), 0x130u);
        EXPECT_EQ(producer->m_lPrio, 1);
        EXPECT_STREQ(producer->RoutName(), "LevelControlM07");
    }
    const auto& info = ZHM3LevelControlM07::Properties();
    EXPECT_EQ(&info, &ZHM3LevelControlM07::Info);
    EXPECT_EQ(info.Super, &ZHM3LevelControl::Info);
    EXPECT_STREQ(info.Name, "LevelControlM07");
    using namespace RTP::VirtualTables;
    struct Property { uintptr_t Offset; const void* Type; };
    const Property expected[]{
        {0x31C, &Data_REFTAB32}, {0x3C8, &Data_REFTAB32}, {0x38, &Data_ZSDOwner},
        {0x520, &Data_ZGEOMREF}, {0x524, &Data_REFTAB32}, {0x5D4, &Data_ZGEOMREF}
    };
    auto* node = info.First;
    const auto delta = RTP::SerializableSubobjectDelta<ZHM3LevelControlM07>();
    for (const auto& property : expected)
    {
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, 1u);
        const auto* bytes = reinterpret_cast<const unsigned char*>(node);
        const void* type = nullptr;
        uintptr_t offset = 0;
        std::memcpy(&type, bytes + offsetof(RTP::ZDataProperty<int>, m_VirtualTable), sizeof(type));
        std::memcpy(&offset, bytes + offsetof(RTP::ZDataProperty<int>, m_Offset), sizeof(offset));
        EXPECT_EQ(type, property.Type);
        EXPECT_EQ(offset, property.Offset - delta);
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr);
}

TEST_F(ZHM3LevelControlM07Test, ConstructionDoesNotResetMissionFlags)
{
    for (unsigned char poison : {0xA5, 0x5A})
    {
        Control = ZUniMemory::New<M07Storage<ZHM3LevelControlM07>>(poison);
        const auto* bytes = reinterpret_cast<const unsigned char*>(&Control->Level);
        for (unsigned offset = 0x5D8; offset != 0x5DE; ++offset)
            EXPECT_EQ(bytes[offset], poison) << offset;
        ZHM3LevelControl& base = Control->Level;
        EXPECT_EQ(&base.GetProperties(), &ZHM3LevelControlM07::Info);
        ZUniMemory::Delete(Control);
        Control = nullptr;
        Owner->Game.m_LevelControl = nullptr;
    }
}

TEST_F(ZHM3LevelControlM07Test, InitClearsEveryMissionFlagAndCallsBaseMusic)
{
    Probe = ZUniMemory::New<M07Storage<M07Probe>>(0xA5);
    auto& level = Probe->Level;
    auto& linking = Owner->Game.m_LevelLinking;
    linking.Init(0, "BeforeM07", false);
    linking.m_sProfile.m_aDifficulties[0].m_iCurrentLevel = -1;
    ASSERT_FALSE(linking.IsGameInProgress());
    level.Init();
    EXPECT_EQ(level.MusicCalls, 1u);
    EXPECT_FALSE(level.m_bNegotiatorKilled);
    EXPECT_FALSE(level.m_bCrabBossKilled);
    EXPECT_FALSE(level.m_bPilotKilled);
    EXPECT_FALSE(level.m_bMessengerKilled);
    EXPECT_FALSE(level.m_bGamblerKilled);
    EXPECT_FALSE(level.m_bMissionCompleted);
    EXPECT_FALSE(Owner->Game.m_LevelLinking.IsGameInProgress());
    EXPECT_STREQ(Owner->Game.m_LevelLinking.m_sProfile.m_szName, "SingleSceneRun");
}

TEST_F(ZHM3LevelControlM07Test, InitPreservesAnExistingCampaignProfile)
{
    Probe = ZUniMemory::New<M07Storage<M07Probe>>(0x5A);
    auto& linking = Owner->Game.m_LevelLinking;
    linking.Init(0, "M07Campaign", false);
    linking.SetCurrentLevel("M01");
    ASSERT_TRUE(linking.IsGameInProgress());
    Probe->Level.Init();
    EXPECT_STREQ(linking.m_sProfile.m_szName, "M07Campaign");
    EXPECT_EQ(Probe->Level.MusicCalls, 1u);
    EXPECT_FALSE(Probe->Level.m_bMissionCompleted);
}

TEST_F(ZHM3LevelControlM07Test, FrameUpdateOnlyDispatchesVirtualCompletionAndDoesNotClearFlag)
{
    Probe = ZUniMemory::New<M07Storage<M07Probe>>(0);
    auto& level = Probe->Level;
    level.FrameUpdate();
    EXPECT_EQ(level.CompletionCalls, 0u);
    level.m_bMissionCompleted = true;
    level.FrameUpdate();
    level.FrameUpdate();
    EXPECT_EQ(level.CompletionCalls, 2u);
    EXPECT_TRUE(level.m_bMissionCompleted);
    EXPECT_EQ(level.MusicCalls, 0u);
}

TEST(MissionControllerMetadata, M01PcPropertiesAndBothFactoryAliases)
{
    using namespace RTP::VirtualTables;
    ExpectPcChain<Hitman::ZHM3LevelControlM01>({
        {0x31C,1,&Data_REFTAB32}, {0x3C8,1,&Data_REFTAB32}, {0x38,1,&Data_ZSDOwner},
        {0x520,1,&Data_ZGEOMREF}, {0x524,1,&Data_REFTAB32},
        {0x5D8,2,&Data_bool}, {0x5D9,2,&Data_bool}, {0x5DC,1,&Data_ZGEOMREF}, {0x5D4,1,&Data_ZGEOMREF}
    });
    for (const char* name : {"LevelControlM01", "ZBoxPrimitive_LevelControlM01"})
    {
        const auto* info = ZBaseConRout::GetFactory().Find(name);
        ASSERT_NE(info, nullptr);
        EXPECT_EQ(info->Size(), 0x5ECu);
        EXPECT_EQ(info->RoutCases(), 0x130u);
    }
}

TEST(MissionControllerMetadata, M08PcPropertiesAndBothFactoryAliases)
{
    using namespace RTP::VirtualTables;
    ExpectPcChain<Hitman::ZHM3LevelControlM08>({
        {0x5DC,1,&Data_ZGEOMREF}, {0x5E0,1,&Data_ZGEOMREF}, {0x5E4,1,&Data_ZGEOMREF},
        {0x5E8,1,&Data_ZGEOMREF}, {0x5EC,1,&Data_REFTAB}, {0x608,1,&Data_ZGEOMREF},
        {0x60C,1,&Data_ZGEOMREF}, {0x610,1,&Data_ZGEOMREF}, {0x614,1,&Data_ZGEOMREF},
        {0x618,1,&Data_ZGEOMREF}, {0x61C,1,&Data_REFTAB}, {0x638,1,&Data_ZGEOMREF},
        {0x63C,1,&Data_ZGEOMREF}, {0x640,1,&Data_ZGEOMREF}, {0x644,1,&Data_ZGEOMREF},
        {0x648,1,&Data_ZGEOMREF}, {0x64C,1,&Data_ZGEOMREF}, {0x650,1,&Data_ZGEOMREF},
        {0x654,1,&Data_ZGEOMREF}, {0x658,1,&Data_ZGEOMREF},
        {0x31C,1,&Data_REFTAB32}, {0x3C8,1,&Data_REFTAB32}, {0x38,1,&Data_ZSDOwner},
        {0x520,1,&Data_ZGEOMREF}, {0x524,1,&Data_REFTAB32}, {0x5D4,1,&Data_ZGEOMREF}
    });
    for (const char* name : {"LevelControlM08", "ZBoxPrimitive_LevelControlM08"})
    {
        const auto* info = ZBaseConRout::GetFactory().Find(name);
        ASSERT_NE(info, nullptr);
        EXPECT_EQ(info->Size(), 0x664u);
        EXPECT_EQ(info->RoutCases(), 0x130u);
    }
}

TEST(MissionControllerMetadata, M09PcPropertiesAndBothFactoryAliases)
{
    using namespace RTP::VirtualTables;
    ExpectPcChain<Hitman::ZHM3LevelControlM09>({
        {0x31C,1,&Data_REFTAB32}, {0x3C8,1,&Data_REFTAB32}, {0x38,1,&Data_ZSDOwner},
        {0x520,1,&Data_ZGEOMREF}, {0x524,1,&Data_REFTAB32}, {0x5D4,1,&Data_ZGEOMREF},
        {0x5DC,1,&Data_ZGEOMREF}, {0x5E0,1,&Data_ZGEOMREF}, {0x5E4,1,&Data_REFTAB},
        {0x600,1,&Data_ZGEOMREF}, {0x604,2,&Data_bool}, {0x608,2,&Data_float},
        {0x60C,1,&Data_REFTAB}, {0x628,2,&Data_bool}, {0x62C,1,&Data_uint},
        {0x630,2,&Data_bool}, {0x634,1,&Data_REFTAB}, {0x650,2,&Data_bool},
        {0x651,2,&Data_bool}, {0x654,2,&Data_float}, {0x658,2,&Data_ZGEOMREF}
    });
    for (const char* name : {"LevelControlM09", "ZBoxPrimitive_LevelControlM09"})
    {
        const auto* info = ZBaseConRout::GetFactory().Find(name);
        ASSERT_NE(info, nullptr);
        EXPECT_EQ(info->Size(), 0x65Cu);
        EXPECT_EQ(info->RoutCases(), 0x130u);
    }
}

TEST(MissionControllerMetadata, M12PcPropertiesAndBothFactoryAliases)
{
    using namespace RTP::VirtualTables;
    ExpectPcChain<Hitman::ZHM3LevelControlM12>({
        {0x5D8,1,&Data_ZGEOMREF}, {0x5DC,1,&Data_ZGEOMREF}, {0x5E0,1,&Data_ZGEOMREF},
        {0x5E4,1,&Data_ZGEOMREF}, {0x5E8,1,&Data_ZGEOMREF}, {0x5EC,1,&Data_ZGEOMREF},
        {0x5F0,1,&Data_ZGEOMREF}, {0x5F4,1,&Data_ZGEOMREF}, {0x5F8,2,&Data_ZGEOMREF},
        {0x5FC,2,&Data_float_3}, {0x608,2,&Data_float_3}, {0x614,2,&Data_float},
        {0x618,2,&Data_float}, {0x61C,2,&Data_float}, {0x620,2,&Data_bool}, {0x621,2,&Data_bool},
        {0x624,2,&Data_ZGEOM_ptr}, {0x628,2,&Data_ZGEOM_ptr},
        {0x31C,1,&Data_REFTAB32}, {0x3C8,1,&Data_REFTAB32}, {0x38,1,&Data_ZSDOwner},
        {0x520,1,&Data_ZGEOMREF}, {0x524,1,&Data_REFTAB32}, {0x5D4,1,&Data_ZGEOMREF}
    });
    for (const char* name : {"LevelControlM12", "ZBoxPrimitive_LevelControlM12"})
    {
        const auto* info = ZBaseConRout::GetFactory().Find(name);
        ASSERT_NE(info, nullptr);
        EXPECT_EQ(info->Size(), 0x62Cu);
        EXPECT_EQ(info->RoutCases(), 0x130u);
    }
}

TEST_F(MissionControllerTest, ConstructorsRetainPcPoolSizesAndExplicitResets)
{
    using namespace Hitman;
    ControllerOwner<ZHM3LevelControlM01> m01(ZHM3LevelControlM01::ZHM3LevelControlM01_Producer.m_Data);
    EXPECT_FALSE(m01.Level->m_bDonKilled);
    EXPECT_FALSE(ZHM3LevelControlM01::IsDonSonKilled());
    ControllerOwner<ZHM3LevelControlM08> m08(ZHM3LevelControlM08::ZHM3LevelControlM08_Producer.m_Data);
    EXPECT_EQ(m08.Level->m_pRightSidePropellarObject.PoolSize(), 4u);
    EXPECT_EQ(m08.Level->m_pLeftSidePropellarObjects.PoolSize(), 4u);
    ControllerOwner<ZHM3LevelControlM09> m09(ZHM3LevelControlM09::ZHM3LevelControlM09_Producer.m_Data);
    EXPECT_EQ(m09.Level->m_rtAlligators.PoolSize(), 3u);
    EXPECT_EQ(m09.Level->m_rtNoobs.PoolSize(), 1u);
    EXPECT_EQ(m09.Level->m_rtFemaleDancers.PoolSize(), 1u);
    EXPECT_FLOAT_EQ(m09.Level->m_fWaterBoxSendTime, 0.0f);
    EXPECT_FALSE(m09.Level->m_bBoatArriveDone);
}

TEST_F(MissionControllerTest, M01BombMusicIsSuppressedOnlyInActionMode)
{
    using Hitman::ZHM3LevelControlM01;
    ControllerOwner<ZHM3LevelControlM01> owner(ZHM3LevelControlM01::ZHM3LevelControlM01_Producer.m_Data);
    auto* music = owner.Level->m_pMusicController;
    music->m_lMode = 0;
    owner.Level->OnBombPlaced(nullptr);
    EXPECT_EQ(static_cast<int>(music->m_EventQueue.m_eMusic), 48);
    EXPECT_FLOAT_EQ(music->m_EventQueue.m_fDelay, 8.0f);
    music->m_bQueuedEvent = false;
    music->m_lMode = 1;
    owner.Level->OnBombPlaced(nullptr);
    EXPECT_FALSE(music->m_bQueuedEvent);
}

TEST_F(MissionControllerTest, M08LockpickMusicRequiresLocationSeven)
{
    using Hitman::ZHM3LevelControlM08;
    ControllerOwner<ZHM3LevelControlM08> owner(ZHM3LevelControlM08::ZHM3LevelControlM08_Producer.m_Data);
    auto* music = owner.Level->m_pMusicController;
    music->m_bQueuedEvent = false;
    music->m_lCurrentLocationId = 6;
    owner.Level->OnPickLockOpenDoor(nullptr);
    EXPECT_FALSE(music->m_bQueuedEvent);
    music->m_lCurrentLocationId = 7;
    owner.Level->OnPickLockOpenDoor(nullptr);
    EXPECT_EQ(static_cast<int>(music->m_EventQueue.m_eMusic), 11);
}

TEST_F(MissionControllerTest, M09BombMusicDoesNotUseM01ActionModeGate)
{
    using Hitman::ZHM3LevelControlM09;
    ControllerOwner<ZHM3LevelControlM09> owner(ZHM3LevelControlM09::ZHM3LevelControlM09_Producer.m_Data);
    owner.Level->m_pMusicController->m_lMode = 1;
    owner.Level->OnBombPlaced(nullptr);
    EXPECT_EQ(static_cast<int>(owner.Level->m_pMusicController->m_EventQueue.m_eMusic), 18);
}

TEST_F(MissionControllerTest, M12InitClearsRuntimeStateBeforeVirtualMusicAndMissingCameraBindings)
{
    using Hitman::ZHM3LevelControlM12;
    ControllerOwner<SilentMusicController<ZHM3LevelControlM12>> owner(ZHM3LevelControlM12::ZHM3LevelControlM12_Producer.m_Data);
    owner.Level->m_rMoveObject = 123;
    owner.Level->m_bHighNoonActive = owner.Level->m_bHighNoonSilenced = true;
    owner.Level->Init();
    EXPECT_EQ(owner.Level->Calls, 1u);
    EXPECT_TRUE(owner.Level->MoveObjectReady());
    EXPECT_FALSE(owner.Level->m_bHighNoonActive);
    EXPECT_FALSE(owner.Level->m_bHighNoonSilenced);
    EXPECT_EQ(owner.Level->m_pCamera, nullptr);
    EXPECT_EQ(owner.Level->m_pCameraFlash, nullptr);
}

TEST_F(MissionControllerTest, M01InitDoesNotResetDonKilledButClearsCompletionLatch)
{
    using Hitman::ZHM3LevelControlM01;
    ControllerOwner<SilentMusicController<ZHM3LevelControlM01>> owner(ZHM3LevelControlM01::ZHM3LevelControlM01_Producer.m_Data);
    owner.Level->m_bDonKilled = true;
    owner.Level->m_bAllTargetsDead = true;
    owner.Level->Init();
    EXPECT_TRUE(owner.Level->m_bDonKilled);
    EXPECT_FALSE(owner.Level->m_bAllTargetsDead);
    EXPECT_EQ(owner.Level->Calls, 1u);
    EXPECT_EQ(owner.Level->m_pCamera, nullptr);
    EXPECT_EQ(owner.Level->m_pCameraFlash, nullptr);
    EXPECT_NE(owner.Level->m_M01_MissionComplete, 0);
}

TEST_F(MissionControllerTest, M08MissingRiverListRemovesThroughVirtualSlotAfterBaseInit)
{
    using Hitman::ZHM3LevelControlM08;
    ControllerOwner<M08MissingRiverProbe> owner(ZHM3LevelControlM08::ZHM3LevelControlM08_Producer.m_Data);
    owner.Level->Init();
    EXPECT_EQ(owner.Level->Calls, 1u);
    EXPECT_EQ(owner.Level->Removals, 1u);
}

TEST_F(MissionControllerTest, M09InitDoesNotResetBoatOrPollDeadline)
{
    using Hitman::ZHM3LevelControlM09;
    ControllerOwner<SilentMusicController<ZHM3LevelControlM09>> owner(ZHM3LevelControlM09::ZHM3LevelControlM09_Producer.m_Data);
    owner.Level->m_bBoatArriveDone = true;
    owner.Level->m_fWaterBoxSendTime = 17.0f;
    owner.Level->m_bNoobsDone = owner.Level->m_bIsGroomOnBandstan = true;
    owner.Level->m_bCanHitmanDance = owner.Level->m_bDancing = true;
    owner.Level->m_fDanceWaitTimer = 999.0f;
    owner.Level->m_rDancePartner = 13;
    owner.Level->Init();
    EXPECT_TRUE(owner.Level->m_bBoatArriveDone);
    EXPECT_FLOAT_EQ(owner.Level->m_fWaterBoxSendTime, 17.0f);
    EXPECT_FALSE(owner.Level->m_bNoobsDone);
    EXPECT_FALSE(owner.Level->m_bIsGroomOnBandstan);
    EXPECT_FALSE(owner.Level->m_bCanHitmanDance);
    EXPECT_FALSE(owner.Level->m_bDancing);
    EXPECT_FLOAT_EQ(owner.Level->m_fDanceWaitTimer, 0.0f);
    EXPECT_EQ(owner.Level->m_rDancePartner, 0u);
    EXPECT_EQ(owner.Level->Calls, 1u);
}

TEST_F(MissionControllerTest, M12BusyMoveAndFutureStartDoNotResolveGeometry)
{
    using Hitman::ZHM3LevelControlM12;
    ControllerOwner<ZHM3LevelControlM12> owner(ZHM3LevelControlM12::ZHM3LevelControlM12_Producer.m_Data);
    owner.Level->m_rMoveObject = 123;
    owner.Level->m_fMoveTime = 2.0f;
    owner.Level->m_fMoveStartTime = 10.0f;
    owner.Level->MoveObject(999, 777, 888, 100.0f, 0.0f);
    EXPECT_EQ(owner.Level->m_rMoveObject, 123u);
    EXPECT_FLOAT_EQ(owner.Level->m_fMoveTime, 2.0f);
    EXPECT_FLOAT_EQ(owner.Level->m_fMoveStartTime, 10.0f);
    SysInterface().FrameTime.secs = 9 * 1024;
    owner.Level->MoveObject_frameupdate();
    EXPECT_FALSE(owner.Level->MoveObjectReady());
    EXPECT_EQ(owner.Level->m_rMoveObject, 123u);
}

TEST_F(MissionControllerTest, M12BombPlacementRetainsTheBaseNoopRatherThanExplosionHandler)
{
    using Hitman::ZHM3LevelControlM12;
    ControllerOwner<ZHM3LevelControlM12> owner(ZHM3LevelControlM12::ZHM3LevelControlM12_Producer.m_Data);
    owner.Level->m_pMusicController->m_bQueuedEvent = false;
    ZHM3LevelControl& base = *owner.Level;
    base.OnBombPlaced(nullptr);
    EXPECT_FALSE(owner.Level->m_pMusicController->m_bQueuedEvent);
}

TEST_F(MissionControllerTest, M09PollAdvancesFiveSecondDeadlineEvenWithoutWaterBox)
{
    using Hitman::ZHM3LevelControlM09;
    ControllerOwner<ZHM3LevelControlM09> owner(ZHM3LevelControlM09::ZHM3LevelControlM09_Producer.m_Data);
    owner.Level->m_rWaterBox = 0;
    SysInterface().FrameTime.secs = 2048;
    owner.Level->PollWaterBox();
    EXPECT_FLOAT_EQ(owner.Level->m_fWaterBoxSendTime, 7.0f);
    SysInterface().FrameTime.secs = 4096;
    owner.Level->PollWaterBox();
    EXPECT_FLOAT_EQ(owner.Level->m_fWaterBoxSendTime, 7.0f);
    SysInterface().FrameTime.secs = 7168;
    owner.Level->PollWaterBox();
    EXPECT_FLOAT_EQ(owner.Level->m_fWaterBoxSendTime, 12.0f);
}
