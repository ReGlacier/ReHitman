#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM05.h>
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
#include <Glacier/Runtime/ZEnum.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <algorithm>
#include <vector>

namespace
{
    using namespace Glacier;
    using Hitman::ZHM3LevelControl;
    using Hitman::ZHM3LevelControlM05;
    struct M05Game
    {
        M05Game() : Bytes{} { znew_placement(&Game); }
        ~M05Game()
        {
            auto* menus = static_cast<Hitman::ZHM3MenuElements*>(Game.m_pMenuElements);
            auto*& stats = menus->m_pHM3MenuFactory->m_pOnlineLevelStats;
            ZUniMemory::Delete(static_cast<Hitman::ZOnlineLevelStats*>(stats));
            stats = nullptr;
            for (int i = 0; i < menus->m_iNumOfMenuFactories; ++i)
            {
                auto*& factory = menus->m_apMenuFactory[i];
                if (factory != menus->m_pStandardFactory && factory != menus->m_pHM3MenuFactory)
                { ZUniMemory::Delete(static_cast<Hitman::ZOnlineElements*>(factory)); factory = nullptr; }
            }
            Game.~ZHM3GameData();
        }
        union { unsigned char Bytes[sizeof(Hitman::ZHM3GameData)]; Hitman::ZHM3GameData Game; };
    };
    class M05FailureProbe : public ZHM3LevelControlM05
    {
    public:
        void MissionFailed(const char* message) override { Failure = message; }
        void MusicInit() override { ++MusicCalls; }
        unsigned MusicCalls = 0;
        const char* Failure = nullptr;
    };
    class ZHM3LevelControlM05Test : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers()) Resolvers.push_back({&resolver, resolver.m_MessageID});
            PreviousGame = g_pGameData; PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDirectRef = ZEventBase::m_DirectRef; PreviousLock = ZEventBase::m_LockCreation;
            PreviousGeoms = ZGeomBuffer::m_Instance; PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            FrameReady = g_hFrameReady; SoundReady = g_hSoundEngineReady; Processed = g_hCmdFrameProcessed;
            g_hFrameReady = g_hSoundEngineReady = g_hCmdFrameProcessed = nullptr;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            ZMessageResolver::ResolveAll();
            SysInterface().m_pSoundDll = nullptr;
            const bool init = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = init;
            SysInterface().m_pConfiguration = Configuration;
            Events = ZUniMemory::New<ZEventBuffer>(4096);
            ZEventBase::m_DirectRef = 0; ZEventBase::m_LockCreation = false;
            Owner = ZUniMemory::New<M05Game>();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(4096, 4096, 4096, 4096);
            Level = ZUniMemory::New<M05FailureProbe>();
            Level->InitBaseConRout(&ZHM3LevelControlM05::ZHM3LevelControlM05_Producer.m_Data);
        }
        void TearDown() override
        {
            Level->End(); ZUniMemory::Delete(Level); Owner->Game.m_LevelControl = nullptr;
            auto* geometry = EngineData().m_pGeomBuffer; EngineData().m_pGeomBuffer = nullptr; ZUniMemory::Delete(geometry);
            ZEventBuffer::m_Instance = Events;
            ZUniMemory::Delete(Owner); g_pGameData = PreviousGame;
            ZUniMemory::Delete(Events); ZEventBuffer::m_Instance = PreviousEvents;
            ZEventBase::m_DirectRef = PreviousDirectRef; ZEventBase::m_LockCreation = PreviousLock;
            SysInterface().m_pConfiguration = nullptr; ZUniMemory::Delete(Configuration);
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers) saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousGeoms; ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            if (g_hFrameReady) CloseHandle(g_hFrameReady);
            if (g_hSoundEngineReady) CloseHandle(g_hSoundEngineReady);
            if (g_hCmdFrameProcessed) CloseHandle(g_hCmdFrameProcessed);
            g_hFrameReady = FrameReady; g_hSoundEngineReady = SoundReady; g_hCmdFrameProcessed = Processed;
        }
        void PrepareMessages()
        {
            Level->m_msgAddDeadBodyFound = EngineData().RegisterZMsg("M05_AddDeadBodyFound", 0, __FILE__, __LINE__);
            Level->m_msgAddSuspiciousGuard = EngineData().RegisterZMsg("M05_AddSuspiciousGuard", 0, __FILE__, __LINE__);
            Level->m_msgAddThreateningGuard = EngineData().RegisterZMsg("M05_AddThreateningGuard", 0, __FILE__, __LINE__);
            Level->m_msgSubSuspiciousGuard = EngineData().RegisterZMsg("M05_DecSuspiciousGuard", 0, __FILE__, __LINE__);
            Level->m_msgSubThreateningGuard = EngineData().RegisterZMsg("M05_DecThreateningGuard", 0, __FILE__, __LINE__);
            Level->m_msgImmediateBackup = EngineData().RegisterZMsg("M05_ImmediateBackup", 0, __FILE__, __LINE__);
        }
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> Resolvers;
        M05FailureProbe* Level = nullptr;
        M05Game* Owner = nullptr;
        ZEventBuffer* Events = nullptr;
        CConfiguration* Configuration = nullptr;
        ZGameData* PreviousGame = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomBuffer* PreviousGeoms = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDirectRef = 0;
        bool PreviousLock = false;
        HANDLE FrameReady = nullptr, SoundReady = nullptr, Processed = nullptr;
    };
}

TEST(ZHM3LevelControlM05Metadata, FactoryAliasesAndThirtyNineNativeProperties)
{
    for (const char* name : {"ZBoxPrimitive_LevelControlM05", "LevelControlM05"})
    {
        const auto* producer = ZBaseConRout::GetFactory().Find(name);
        ASSERT_NE(producer, nullptr);
        EXPECT_EQ(producer->Size(), 0x734u); EXPECT_EQ(producer->RoutCases(), 0x130u); EXPECT_EQ(producer->m_lPrio, 1);
    }
    const auto& info = ZHM3LevelControlM05::Properties();
    EXPECT_EQ(info.Super, &ZHM3LevelControl::Info);
    EXPECT_STREQ(info.Name, "LevelControlM05");
    using namespace RTP::VirtualTables;
    struct Property { uintptr_t Offset; unsigned Filter; const void* Type; };
    const Property expected[]{
        {0x31C,1,&Data_REFTAB32},{0x3C8,1,&Data_REFTAB32},{0x38,1,&Data_ZSDOwner},
        {0x520,1,&Data_ZGEOMREF},{0x524,1,&Data_REFTAB32},{0x5D4,1,&Data_ZGEOMREF},
        {0x5DC,1,&Data_REFTAB},{0x5F8,1,&Data_REFTAB},{0x614,1,&Data_REFTAB},
        {0x630,1,&Data_ZGEOMREF},{0x634,1,&Data_ZGEOMREF},{0x638,1,&Data_ZGEOMREF},
        {0x63C,1,&Data_ZGEOMREF},{0x640,1,&Data_ZGEOMREF},{0x644,1,&Data_ZGEOMREF},
        {0x648,1,&Data_ZGEOMREF},{0x64C,1,&Data_ZGEOMREF},{0x650,1,&Data_ZGEOMREF},
        {0x654,1,&Data_ZGEOMREF},{0x658,1,&Data_ZGEOMREF},{0x65C,1,&Data_ZGEOMREF},
        {0x660,1,&Data_ZGEOMREF},{0x664,1,&Data_ZGEOMREF},{0x668,1,&Data_ZGEOMREF},{0x66C,1,&Data_ZGEOMREF},
        {0x69C,2,&Enum},{0x6F0,2,&Data_bool},{0x6F4,2,&Data_float},{0x6F8,2,&Data_float},
        {0x6FC,2,&Data_float},{0x700,2,&Data_float},{0x704,2,&Data_bool},{0x705,2,&Data_bool},
        {0x706,2,&Data_bool},{0x707,2,&Data_bool},{0x718,2,&Data_int},{0x71C,2,&Data_int},
        {0x720,2,&Data_int},{0x724,2,&Data_int}};
    auto* node = info.First;
    for (const auto& property : expected)
    {
        SCOPED_TRACE(property.Offset); ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Name, nullptr); EXPECT_EQ(node->m_Filter, property.Filter);
        const auto* data = reinterpret_cast<const RTP::ZDataProperty<int>*>(node);
        EXPECT_EQ(data->m_VirtualTable, property.Type);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(data->m_Offset), property.Offset - RTP::SerializableSubobjectDelta<ZHM3LevelControlM05>());
        if (property.Type == &Enum)
        {
            const auto* enumeration = reinterpret_cast<const RTP::ZEnumProperty*>(node);
            EXPECT_STREQ(enumeration->m_Info->m_Name, "eGarageState");
            EXPECT_STREQ(enumeration->m_Info->FindItem(3u), "eGClosing");
        }
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr);
}
TEST_F(ZHM3LevelControlM05Test, ConstructorRestoresPoolsAndBurnState)
{
    EXPECT_EQ(sizeof(ZHM3LevelControlM05), 0x734u);
    EXPECT_EQ(Level->m_lBurn.PoolSize(), 10u); EXPECT_EQ(Level->m_lBurnFireEmitters.PoolSize(), 10u);
    EXPECT_EQ(Level->m_lBurnSmokeEmitters.PoolSize(), 10u);
    EXPECT_FALSE(Level->m_bBurnWife); EXPECT_FALSE(Level->m_bNecklacePickedUp); EXPECT_FALSE(Level->m_bWifeBurned);
    EXPECT_TRUE(Level->m_bSwapWifeModel); EXPECT_FLOAT_EQ(Level->m_fNewEmitTime, 0.7f);
    EXPECT_FLOAT_EQ(Level->m_fTimeEmitBurnWife, 0); EXPECT_FLOAT_EQ(Level->m_fTimeBurnWife, 0); EXPECT_FLOAT_EQ(Level->m_fTimeSmokeWife, 0);
}
TEST_F(ZHM3LevelControlM05Test, InitSetsPcThresholdTailAndMessages)
{
    Level->Init();
    EXPECT_EQ(Level->MusicCalls, 1u);
    EXPECT_EQ(Level->m_iAllowedSuspiciousGuards, 5);
    EXPECT_EQ(Level->m_iAllowedThreateningGuards, 3 - Owner->Game.GetDifficulty());
    EXPECT_EQ(Level->m_iAllowedBodiesFound, 1);
    EXPECT_EQ(Level->m_iSuspiciousGuards, 0); EXPECT_EQ(Level->m_iThreateningGuards, 0); EXPECT_EQ(Level->m_iBodiesFound, 0);
    EXPECT_EQ(Level->m_KilledFBIGuards, 0); EXPECT_TRUE(Level->m_bGetMoreGuards);
    EXPECT_EQ(Level->m_msgImmediateBackup, EngineData().RegisterZMsg("M05_ImmediateBackup", 0, __FILE__, __LINE__));
    EXPECT_EQ(Level->m_LevelEnd, EngineData().RegisterZMsg("M05_LevelComplete", 0, __FILE__, __LINE__));
}
TEST_F(ZHM3LevelControlM05Test, NativeCounterCommandsClampOnlyDecrements)
{
    PrepareMessages();
    Level->m_bGetMoreGuards = false;
    Level->m_iSuspiciousGuards = Level->m_iThreateningGuards = Level->m_iBodiesFound = 0;
    Level->m_iAllowedSuspiciousGuards = 5; Level->m_iAllowedThreateningGuards = 2; Level->m_iAllowedBodiesFound = 1;
    for (int i = 0; i < 3; ++i)
    {
        EXPECT_EQ(Level->Command(Level->m_msgSubSuspiciousGuard, nullptr), 0);
        Level->Command(Level->m_msgSubThreateningGuard, nullptr);
    }
    EXPECT_EQ(Level->m_iSuspiciousGuards, 0); EXPECT_EQ(Level->m_iThreateningGuards, 0);
    for (int i = 0; i < 7; ++i)
    {
        Level->Command(Level->m_msgAddSuspiciousGuard, nullptr);
        Level->Command(Level->m_msgAddThreateningGuard, nullptr);
        Level->Command(Level->m_msgAddDeadBodyFound, nullptr);
    }
    EXPECT_EQ(Level->m_iSuspiciousGuards, 7); EXPECT_EQ(Level->m_iThreateningGuards, 7); EXPECT_EQ(Level->m_iBodiesFound, 7);
    Level->Command(Level->m_msgImmediateBackup, nullptr);
    EXPECT_FALSE(Level->m_bGetMoreGuards);
}
TEST_F(ZHM3LevelControlM05Test, BurnCommandUsesTwentyTwoAndThirtyThreeSecondDeadlines)
{
    PrepareMessages(); SysInterface().FrameTime = TIMETYPE(12.5f);
    EXPECT_EQ(Level->Command(2238, nullptr), 0);
    EXPECT_TRUE(Level->m_bBurnWife); EXPECT_FLOAT_EQ(Level->m_fTimeBurnWife, 34.5f); EXPECT_FLOAT_EQ(Level->m_fTimeSmokeWife, 45.5f);
    EXPECT_EQ(static_cast<int>(Level->m_pMusicController->m_EventQueue.m_eMusic), 23);
    Level->Command(2240, nullptr); EXPECT_FALSE(Level->m_bBurnWife);
    EXPECT_FLOAT_EQ(Level->m_fTimeBurnWife, 34.5f);
}
TEST_F(ZHM3LevelControlM05Test, ResetPreservesEmissionIntervalAndBurnedNecklaceState)
{
    Level->m_fNewEmitTime = 2; Level->m_bWifeBurned = Level->m_bNecklacePickedUp = Level->m_bBurnWife = true;
    Level->m_fTimeBurnWife = Level->m_fTimeSmokeWife = Level->m_fTimeEmitBurnWife = 50;
    Level->ResetGasolineAndBurnEmitters();
    EXPECT_TRUE(Level->m_bWifeBurned); EXPECT_TRUE(Level->m_bNecklacePickedUp); EXPECT_TRUE(Level->m_bSwapWifeModel);
    EXPECT_FALSE(Level->m_bBurnWife); EXPECT_FLOAT_EQ(Level->m_fNewEmitTime, 2);
    EXPECT_FLOAT_EQ(Level->m_fTimeBurnWife, 0); EXPECT_FLOAT_EQ(Level->m_fTimeSmokeWife, 0); EXPECT_FLOAT_EQ(Level->m_fTimeEmitBurnWife, 0);
}
TEST_F(ZHM3LevelControlM05Test, DroppingWifeBeforeRetrievingNecklaceUsesFailureVirtual)
{
    Level->m_rWitnessWife = 123;
    Level->HitmanDropDeadBody(124, 0); EXPECT_EQ(Level->Failure, nullptr);
    Level->HitmanDropDeadBody(123, 0);
    EXPECT_STREQ(Level->Failure, "/AllLevels/Interface/MissionFailed/m05_microfilmlost");
    Level->Failure = nullptr; Level->m_bNecklacePickedUp = true;
    Level->HitmanDropDeadBody(123, 0); EXPECT_EQ(Level->Failure, nullptr);
}
TEST(ZHM3LevelControlM05Metadata, BoneSelectionIncludesDefaultAndByteWrap)
{
    const unsigned expected[]{14,19,24,10,9,2,17,22,3,7};
    for (unsigned i = 0; i < 256; ++i) EXPECT_EQ(ZHM3LevelControlM05::GetWifeBurnBones(static_cast<uint8_t>(i)), i < 10 ? expected[i] : 14u);
}
TEST_F(ZHM3LevelControlM05Test, IdleAlternatesSevenAndEightOnlyInLocationThree)
{
    auto* music = Level->m_pMusicController;
    music->m_bPlaying = false; music->m_lCurrentLocationId = 3;
    music->m_PreviousMusicId = static_cast<Audio::Definitions::Project::Music::EType>(7);
    EXPECT_EQ(Level->MusicIdle(music), 3); EXPECT_EQ(static_cast<int>(music->m_LocationList[0].m_eMusic), 8);
    music->ClearPlayList(0); music->m_PreviousMusicId = static_cast<Audio::Definitions::Project::Music::EType>(8);
    EXPECT_EQ(Level->MusicIdle(music), 3); EXPECT_EQ(static_cast<int>(music->m_LocationList[0].m_eMusic), 7);
    music->m_bPlaying = true; EXPECT_EQ(Level->MusicIdle(music), 2);
    music->m_bPlaying = false; music->m_lCurrentLocationId = 2; EXPECT_EQ(Level->MusicIdle(music), 2);
}
TEST_F(ZHM3LevelControlM05Test, StoppedBurnMusicQueuesThirtyFourOnlyForTwentyThree)
{
    auto* music = Level->m_pMusicController;
    EXPECT_EQ(Level->MusicStopped(music, 22), 0); EXPECT_FALSE(music->m_bQueuedEvent);
    EXPECT_EQ(Level->MusicStopped(music, 23), 0); EXPECT_TRUE(music->m_bQueuedEvent);
    EXPECT_EQ(static_cast<int>(music->m_EventQueue.m_eMusic), 34); EXPECT_EQ(music->m_EventQueue.m_lPriority, 0);
}
TEST_F(ZHM3LevelControlM05Test, ZeroLocationClearsLocationAndEventQueueButNotActionList)
{
    auto* music = Level->m_pMusicController;
    music->AddToPlayList(0, 10, 0, 0, 4, 0); music->AddToPlayList(1, 54, 0, 0, 3, 0);
    music->EventMusic(23, 2); music->m_bPlaying = false;
    EXPECT_EQ(Level->MusicLocation(music, 0), 3);
    EXPECT_EQ(music->m_lLocationEntries, 0);
    EXPECT_EQ(static_cast<int>(music->m_EventQueue.m_eMusic), 0);
    EXPECT_TRUE(music->m_bQueuedEvent); // PC clears the entry, not the separate latch.
    EXPECT_EQ(static_cast<int>(music->m_ActionList[0].m_eMusic), 54);
}
TEST_F(ZHM3LevelControlM05Test, NativeGarageGatesDoNotReverseAnInFlightAnimation)
{
    for (auto state : {Hitman::eGOpening, Hitman::eGClosing})
    {
        Level->m_eState = state;
        EXPECT_FALSE(Level->OpenGarage()); EXPECT_FALSE(Level->CloseGarage()); EXPECT_EQ(Level->m_eState, state);
    }
    Level->m_eState = Hitman::eGOpened; EXPECT_FALSE(Level->OpenGarage());
    Level->m_eState = Hitman::eGClosed; EXPECT_FALSE(Level->CloseGarage());
}
TEST_F(ZHM3LevelControlM05Test, PcCopyDataAndNoopCallbacksRemainInherited)
{
    auto* base = ZUniMemory::New<ZHM3LevelControl>();
    base->InitBaseConRout(&ZHM3LevelControlM05::ZHM3LevelControlM05_Producer.m_Data);
    auto* native = ZUniMemory::New<ZHM3LevelControlM05>();
    native->InitBaseConRout(&ZHM3LevelControlM05::ZHM3LevelControlM05_Producer.m_Data);
    auto** baseTable = *reinterpret_cast<void***>(base); auto** derivedTable = *reinterpret_cast<void***>(native);
    const int overrides[]{0,12,14,15,17,27,28,36,37,41,42,47,80,87,88,89,92};
    for (int slot = 0; slot < 101; ++slot)
    {
        SCOPED_TRACE(slot);
        const bool own = std::find(std::begin(overrides), std::end(overrides), slot) != std::end(overrides);
        if (own) EXPECT_NE(baseTable[slot], derivedTable[slot]); else EXPECT_EQ(baseTable[slot], derivedTable[slot]);
    }
    base->m_fHitmanDiedAt = 19; native->CopyData(base); EXPECT_FLOAT_EQ(native->m_fHitmanDiedAt, 19);
    native->End(); ZUniMemory::Delete(native); base->End(); ZUniMemory::Delete(base); Owner->Game.m_LevelControl = Level;
}
