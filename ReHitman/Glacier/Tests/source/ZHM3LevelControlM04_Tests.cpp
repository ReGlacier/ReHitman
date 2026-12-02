#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM04.h>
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
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <cstddef>
#include <cstring>
#include <algorithm>
#include <vector>
#include <Glacier/ZMessageResolver.h>

namespace
{
    using namespace Glacier;
    using Hitman::ZHM3LevelControl;
    using Hitman::ZHM3LevelControlM04;
    struct M04Game
    {
        M04Game() : Bytes{} { znew_placement(&Game); }
        ~M04Game()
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
    class M04CompletionProbe : public ZHM3LevelControlM04
    {
    public:
        void MissionCompleted() override { ++Completions; }
        unsigned Completions = 0;
    };
    class ZHM3LevelControlM04Test : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            PreviousGame = g_pGameData;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDirectRef = ZEventBase::m_DirectRef;
            PreviousLock = ZEventBase::m_LockCreation;
            PreviousGeoms = ZGeomBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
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
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            Owner = ZUniMemory::New<M04Game>();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(4096, 4096, 4096, 4096);
            Level = ZUniMemory::New<ZHM3LevelControlM04>();
            Level->InitBaseConRout(&ZHM3LevelControlM04::ZHM3LevelControlM04_Producer.m_Data);
        }
        void TearDown() override
        {
            Level->End();
            ZUniMemory::Delete(Level);
            Owner->Game.m_LevelControl = nullptr;
            auto* geometry = EngineData().m_pGeomBuffer;
            EngineData().m_pGeomBuffer = nullptr;
            ZUniMemory::Delete(geometry);
            ZEventBuffer::m_Instance = Events;
            ZUniMemory::Delete(Owner);
            g_pGameData = PreviousGame;
            ZUniMemory::Delete(Events);
            ZEventBuffer::m_Instance = PreviousEvents;
            ZEventBase::m_DirectRef = PreviousDirectRef;
            ZEventBase::m_LockCreation = PreviousLock;
            SysInterface().m_pConfiguration = nullptr;
            ZUniMemory::Delete(Configuration);
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers) saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousGeoms;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            if (g_hFrameReady) CloseHandle(g_hFrameReady);
            if (g_hSoundEngineReady) CloseHandle(g_hSoundEngineReady);
            if (g_hCmdFrameProcessed) CloseHandle(g_hCmdFrameProcessed);
            g_hFrameReady = FrameReady; g_hSoundEngineReady = SoundReady; g_hCmdFrameProcessed = Processed;
        }
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> Resolvers;
        ZHM3LevelControlM04* Level = nullptr;
        M04Game* Owner = nullptr;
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

TEST(ZHM3LevelControlM04Metadata, NativeFactoryAliasesAndCompleteFortyTwoNodeChain)
{
    for (const char* name : {"ZBoxPrimitive_LevelControlM04", "LevelControlM04"})
    {
        const auto* producer = ZBaseConRout::GetFactory().Find(name);
        ASSERT_NE(producer, nullptr);
        EXPECT_EQ(producer->Size(), 0x77Cu);
        EXPECT_EQ(producer->RoutCases(), 0x130u);
        EXPECT_EQ(producer->m_lPrio, 1);
        EXPECT_STREQ(producer->RoutName(), "LevelControlM04");
    }
    const auto& info = ZHM3LevelControlM04::Properties();
    EXPECT_EQ(info.Super, &ZHM3LevelControl::Info);
    EXPECT_STREQ(info.Name, "LevelControlM04");
    using namespace RTP::VirtualTables;
    struct Property { uintptr_t Offset; unsigned Filter; const void* Type; };
    const Property expected[]{
        {0x5D8,1,&Data_REFTAB},{0x5F4,1,&Data_ZGEOMREF},{0x5F8,1,&Data_ZGEOMREF},{0x5FC,1,&Data_ZGEOMREF},
        {0x600,1,&Data_REFTAB},{0x61C,1,&Data_ZGEOMREF},{0x620,1,&Data_ZGEOMREF},{0x624,1,&Data_ZGEOMREF},
        {0x628,1,&Data_ZGEOMREF},{0x62C,1,&Data_ZGEOMREF},{0x630,1,&Data_ZGEOMREF},{0x634,1,&Data_ZAUDIOREF},
        {0x638,1,&Data_ZAUDIOREF},{0x63C,1,&Data_ZGEOMREF},{0x640,1,&Data_ZGEOMREF},{0x644,1,&Data_ZGEOMREF},
        {0x648,1,&Data_ZGEOMREF},{0x64C,1,&Data_ZGEOMREF},{0x650,1,&Data_ZGEOMREF},{0x654,1,&Data_ZGEOMREF},
        {0x660,1,&Data_REFTAB},{0x67C,1,&Data_REFTAB},{0x698,1,&Data_REFTAB},{0x6B4,1,&Data_REFTAB},
        {0x6D0,1,&Data_REFTAB},{0x6EC,2,&Data_ZGEOMREF},{0x6F0,2,&Data_ZGEOMREF},{0x6F4,2,&Data_ZGEOMREF},
        {0x6F8,2,&Data_ZGEOMREF},{0x6FC,2,&Enum},{0x708,2,&Data_ZGEOMREF},{0x710,2,&Enum},
        {0x714,2,&Data_float},{0x718,2,&Data_ZGEOMREF},{0x71C,2,&Data_ZGEOMREF},{0x720,2,&Data_ZGEOMREF},
        {0x31C,1,&Data_REFTAB32},{0x3C8,1,&Data_REFTAB32},{0x38,1,&Data_ZSDOwner},
        {0x520,1,&Data_ZGEOMREF},{0x524,1,&Data_REFTAB32},{0x5D4,1,&Data_ZGEOMREF}};
    auto* node = info.First;
    for (const auto& property : expected)
    {
        SCOPED_TRACE(property.Offset);
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, property.Filter);
        const auto* data = reinterpret_cast<const RTP::ZDataProperty<int>*>(node);
        EXPECT_EQ(data->m_VirtualTable, property.Type);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(data->m_Offset), property.Offset - RTP::SerializableSubobjectDelta<ZHM3LevelControlM04>());
        if (property.Type == &Enum)
        {
            const auto* enumeration = reinterpret_cast<const RTP::ZEnumProperty*>(node);
            EXPECT_EQ(enumeration->m_Info->m_Size, 4u);
            EXPECT_STREQ(enumeration->m_Info->FindItem(0u), property.Offset == 0x6FC ? "eANormal" : "eClosed");
        }
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr);
}

TEST_F(ZHM3LevelControlM04Test, ConstructorRestoresNativePoolsMessagesAndState)
{
    EXPECT_EQ(sizeof(*Level), 0x77Cu);
    EXPECT_EQ(Level->m_rTargets.PoolSize(), 3u);
    EXPECT_EQ(Level->m_rTargetPhotos.PoolSize(), 3u);
    EXPECT_EQ(Level->m_eAgentState, Hitman::eANormal);
    EXPECT_EQ(Level->m_eGlobeLidState, Hitman::eClosed);
    EXPECT_EQ(Level->m_pObstacle, nullptr);
    EXPECT_EQ(Level->m_rAgentAction, 0u);
    EXPECT_EQ(Level->m_pGlobeLid, nullptr);
    EXPECT_EQ(*reinterpret_cast<uint8_t*>(&Level->m_Vars), 0u);
    EXPECT_EQ(*reinterpret_cast<uint8_t*>(&Level->m_HMas) & 0x3Fu, 1u);
    EXPECT_EQ(Level->m_msgEnterBoxEnter, EngineData().RegisterZMsg("EnterBoxEnter", 0, __FILE__, __LINE__));
    EXPECT_EQ(Level->m_msgExitBoxEnter, EngineData().RegisterZMsg("ExitBoxEnter", 0, __FILE__, __LINE__));
    EXPECT_EQ(Level->m_msgStartSplineMoving, EngineData().RegisterZMsg("StartSplineMoving", 0, __FILE__, __LINE__));
}
TEST_F(ZHM3LevelControlM04Test, ConstructorResetsAllProcessWideMusicLatches)
{
    Level->s_Music_M04_PickedGateLock = Level->s_Music_M04_BrokeInGuardRoom = Level->s_Music_M04_DruggedAgent = true;
    Level->s_Music_M04_TargetsKilled = 3;
    auto* second = ZUniMemory::New<ZHM3LevelControlM04>();
    second->InitBaseConRout(&ZHM3LevelControlM04::ZHM3LevelControlM04_Producer.m_Data);
    EXPECT_FALSE(second->s_Music_M04_PickedGateLock);
    EXPECT_FALSE(second->s_Music_M04_BrokeInGuardRoom);
    EXPECT_FALSE(second->s_Music_M04_DruggedAgent);
    EXPECT_EQ(second->s_Music_M04_TargetsKilled, 0);
    second->End();
    ZUniMemory::Delete(second);
    Owner->Game.m_LevelControl = Level;
}
TEST_F(ZHM3LevelControlM04Test, OwnVirtualSlotsDoNotChangeTheInheritedInterface)
{
    auto* base = ZUniMemory::New<ZHM3LevelControl>();
    base->InitBaseConRout(&ZHM3LevelControlM04::ZHM3LevelControlM04_Producer.m_Data);
    auto** baseTable = *reinterpret_cast<void***>(base);
    auto** derivedTable = *reinterpret_cast<void***>(Level);
    const int overrides[]{0,6,7,8,12,14,15,17,27,28,36,37,42,43,61,73,74,77,80,81,85,87,88,90,91};
    for (int slot = 0; slot < 101; ++slot)
    {
        SCOPED_TRACE(slot);
        const bool own = std::find(std::begin(overrides), std::end(overrides), slot) != std::end(overrides);
        if (own) EXPECT_NE(derivedTable[slot], baseTable[slot]);
        else EXPECT_EQ(derivedTable[slot], baseTable[slot]);
    }
    base->End();
    ZUniMemory::Delete(base);
    Owner->Game.m_LevelControl = Level;
}
TEST_F(ZHM3LevelControlM04Test, CopyDataRetainsPcBaseDeathTimeCopyDespiteIosNoop)
{
    auto* source = ZUniMemory::New<ZHM3LevelControlM04>();
    source->InitBaseConRout(&ZHM3LevelControlM04::ZHM3LevelControlM04_Producer.m_Data);
    source->m_fHitmanDiedAt = 23;
    Level->m_fHitmanDiedAt = 17;
    ZHM3LevelControl& base = *Level;
    base.CopyData(source);
    EXPECT_FLOAT_EQ(Level->m_fHitmanDiedAt, 23);
    source->End(); ZUniMemory::Delete(source);
    Owner->Game.m_LevelControl = Level;
}
TEST_F(ZHM3LevelControlM04Test, GlobeOpenQueryIncludesOpeningButNotClosing)
{
    const bool expected[]{false, true, true, false};
    for (int state = 0; state < 4; ++state)
    { Level->m_eGlobeLidState = static_cast<Hitman::eGlobeLidState>(state); EXPECT_EQ(Level->IsGlobeOpen(), expected[state]); }
}
TEST_F(ZHM3LevelControlM04Test, MedicalWingMessagesAreSignedCountersAndUseCommandSlot)
{
    auto** table = *reinterpret_cast<void***>(Level);
    auto command = reinterpret_cast<int (__thiscall*)(ZHM3LevelControlM04*, ZMSGID, ZDATA)>(table[28]);
    EXPECT_EQ(command(Level, Level->m_msgExitBoxEnter, nullptr), 0);
    EXPECT_EQ(Level->m_iHitmanInMedWing, -1);
    command(Level, Level->m_msgEnterBoxEnter, nullptr);
    command(Level, Level->m_msgEnterBoxEnter, nullptr);
    EXPECT_EQ(Level->m_iHitmanInMedWing, 1);
    EXPECT_EQ(*reinterpret_cast<uint8_t*>(&Level->m_Vars), 0);
}
TEST_F(ZHM3LevelControlM04Test, MissionCompleteMessageUsesVirtualCompletion)
{
    auto* probe = ZUniMemory::New<M04CompletionProbe>();
    probe->InitBaseConRout(&ZHM3LevelControlM04::ZHM3LevelControlM04_Producer.m_Data);
    probe->m_M04_MissionComplete = EngineData().RegisterZMsg("M04_MissionComplete", 0, __FILE__, __LINE__);
    ZHM3LevelControl& base = *probe;
    EXPECT_EQ(base.Command(probe->m_M04_MissionComplete, nullptr), 0);
    EXPECT_EQ(probe->Completions, 1u);
    probe->End(); ZUniMemory::Delete(probe);
    Owner->Game.m_LevelControl = Level;
}
TEST_F(ZHM3LevelControlM04Test, TargetStatisticsUseOneBasedRandomizedTargetIndex)
{
    const auto previous = Level->m_stats.m_lStatisticC0;
    for (ZREF ref : {111u,222u,333u}) Level->m_rTargets.Add(ref);
    for (int i = 0; i < 3; ++i)
    {
        Level->m_rFinalTargetRef = Level->m_rTargets.GetRefNr(i);
        EXPECT_EQ(Level->GetTargetIndex(), i);
        Level->CalculateExtraStats();
        EXPECT_EQ(Level->m_stats.m_lStatisticC0, i + 1u);
    }
    Level->m_stats.m_lStatisticC0 = previous;
}
TEST_F(ZHM3LevelControlM04Test, ThreeKillMusicUsesTracksSixteenSeventeenEighteenAndPriorityTwo)
{
    auto* music = Level->m_pMusicController;
    for (int i = 0; i < 3; ++i)
    {
        music->m_bQueuedEvent = false;
        Level->TargetKilledMusic();
        EXPECT_EQ(static_cast<int>(music->m_EventQueue.m_eMusic), 16 + i);
        EXPECT_EQ(music->m_EventQueue.m_lPriority, 2);
        EXPECT_EQ(Level->s_Music_M04_TargetsKilled, i + 1);
    }
}
TEST_F(ZHM3LevelControlM04Test, StoppedCallbackOnlyReleasesTracksNineAndEleven)
{
    auto* music = Level->m_pMusicController;
    for (int track : {8,9,10,11,12})
    {
        music->m_bLocationPreventsAction = true;
        EXPECT_EQ(Level->MusicStopped(music, track), 0);
        EXPECT_EQ(music->m_bLocationPreventsAction, track != 9 && track != 11);
    }
}
TEST_F(ZHM3LevelControlM04Test, DruggedAgentIdleSelectsFiveAndReturnsFour)
{
    auto* music = Level->m_pMusicController;
    music->m_bPlaying = false;
    music->m_lCurrentLocationId = 3;
    Level->s_Music_M04_DruggedAgent = true;
    EXPECT_EQ(Level->MusicAmbient(music), 4);
    EXPECT_EQ(music->m_lLocationEntries, 1);
    EXPECT_EQ(static_cast<int>(music->m_LocationList[0].m_eMusic), 5);
    EXPECT_FLOAT_EQ(music->m_LocationList[0].m_fFadeOut, 4);
}
TEST_F(ZHM3LevelControlM04Test, OtherIdleStatesDisableIdleListAndRetainNativeTimeout)
{
    auto* music = Level->m_pMusicController;
    for (int location : {0,1,2,4,7,8,99})
    {
        music->m_lCurrentLocationId = location;
        music->m_bIdleListEnabled = true;
        EXPECT_EQ(Level->MusicAmbient(music), 2);
        EXPECT_FALSE(music->m_bIdleListEnabled);
        EXPECT_FLOAT_EQ(music->m_fMaxIdleTime, 120);
    }
    music->m_lCurrentLocationId = 3;
    music->m_bPlaying = true;
    EXPECT_EQ(Level->MusicAmbient(music), 2);
}
TEST_F(ZHM3LevelControlM04Test, NativeContainerPlacementAndBombCallbacksRemainBaseDefaults)
{
    EXPECT_FALSE(Level->PlaceItemToContainer(nullptr, nullptr));
    Level->m_pMusicController->m_bQueuedEvent = false;
    Level->OnBombPlaced(nullptr);
    Level->BombExploded(nullptr);
    EXPECT_FALSE(Level->m_pMusicController->m_bQueuedEvent);
}
