#include <Glacier/Audio/ZAudio_Set3DMusic.h>
#include <Glacier/Audio/GlobalsWintel.h>
#include <Glacier/Audio/ZDllSoundWintel.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM13.h>
#include <BloodMoney/Game/Music/ZMusicController.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <initializer_list>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;

    static_assert(sizeof(ZAudio_Set3DMusic) == 0x30);
    static_assert(sizeof(ZAudio_Set3DMusic) == sizeof(CBaseEvent<ZSNDOBJ>));
    static_assert(std::is_convertible_v<ZAudio_Set3DMusic*, CBaseEvent<ZSNDOBJ>*>);
    static_assert(std::is_same_v<decltype(&ZAudio_Set3DMusic::Init), void (ZAudio_Set3DMusic::*)()>);
    static_assert(std::is_same_v<decltype(&ZAudio_Set3DMusic::GetProperties),
        const RTP::ZPropertyInfo& (ZAudio_Set3DMusic::*)() const>);

#define CHECK_INHERITED_MUSIC_SLOT(Member) \
    static_assert(std::is_same_v<decltype(&ZAudio_Set3DMusic::Member), decltype(&ZBaseConRout::Member)>);
    CHECK_INHERITED_MUSIC_SLOT(GetEventPriority)
    CHECK_INHERITED_MUSIC_SLOT(Init2)
    CHECK_INHERITED_MUSIC_SLOT(PostInit)
    CHECK_INHERITED_MUSIC_SLOT(PostInit2)
    CHECK_INHERITED_MUSIC_SLOT(CopyData)
    CHECK_INHERITED_MUSIC_SLOT(EventName)
    CHECK_INHERITED_MUSIC_SLOT(ExpandBounds)
    CHECK_INHERITED_MUSIC_SLOT(PreSaveGame)
    CHECK_INHERITED_MUSIC_SLOT(RegisterInstance)
    CHECK_INHERITED_MUSIC_SLOT(CheckPointSave)
    CHECK_INHERITED_MUSIC_SLOT(CheckPointLoad)
    CHECK_INHERITED_MUSIC_SLOT(Reset)
    CHECK_INHERITED_MUSIC_SLOT(TimeUpdate)
    CHECK_INHERITED_MUSIC_SLOT(FrameUpdate)
    CHECK_INHERITED_MUSIC_SLOT(Command)
    CHECK_INHERITED_MUSIC_SLOT(DoEvent)
    CHECK_INHERITED_MUSIC_SLOT(End)
    CHECK_INHERITED_MUSIC_SLOT(EditorCommand)
    CHECK_INHERITED_MUSIC_SLOT(Remove)
    CHECK_INHERITED_MUSIC_SLOT(SchedUpdate)
    CHECK_INHERITED_MUSIC_SLOT(InitBaseConRout)
    CHECK_INHERITED_MUSIC_SLOT(UnknownCommand)
    CHECK_INHERITED_MUSIC_SLOT(LoadObject)
    CHECK_INHERITED_MUSIC_SLOT(SaveObject)
#undef CHECK_INHERITED_MUSIC_SLOT

    // Wintel destruction closes these handles even without a synthesizer.
    class Set3DMusicAudioEvents
    {
    public:
        Set3DMusicAudioEvents()
            : FrameReady(g_hFrameReady), EngineReady(g_hSoundEngineReady), Processed(g_hCmdFrameProcessed)
        {
            g_hFrameReady = g_hSoundEngineReady = g_hCmdFrameProcessed = nullptr;
        }
        ~Set3DMusicAudioEvents()
        {
            if (g_hFrameReady) CloseHandle(g_hFrameReady);
            if (g_hSoundEngineReady) CloseHandle(g_hSoundEngineReady);
            if (g_hCmdFrameProcessed) CloseHandle(g_hCmdFrameProcessed);
            g_hFrameReady = FrameReady;
            g_hSoundEngineReady = EngineReady;
            g_hCmdFrameProcessed = Processed;
        }
    private:
        HANDLE FrameReady;
        HANDLE EngineReady;
        HANDLE Processed;
    };

    class Set3DMusicSound final : public ZDllSoundWintel
    {
    public:
        ZSoundObject* AllocateObject() override
        {
            ++Allocations;
            return ZDllSound::AllocateObject();
        }
        ZSoundObject* SRefToPtr(ZREF reference) override
        {
            References.push_back(reference);
            if (WatchedMusic) MusicAtLookup.push_back(WatchedMusic->m_r3DMusic);
            if (SecondLookup && References.size() == 2) return SecondLookup;
            return ZDllSound::SRefToPtr(reference);
        }
        ZSoundObject* AddSound(int, ZGEOM*, float*, float*) override { ++Creates; return nullptr; }
        ZREF AddSound3d(ZGEOM*, int, float*, float*) override { ++Creates; return 0; }
        ZREF AddSound2d(int) override { ++Creates; return 0; }
        bool AddNewPlayBuffer(ZSoundObject*) override { ++Starts; return false; }
        bool AddNewPlayBuffer(ZREF) override { ++Starts; return false; }
        void RemovePlayBuffer(ZREF) override { ++Stops; }
        bool AddEvent(ZGROUP*, float*, int, uint32_t, uint32_t, uint32_t) override
        {
            ++AudioEvents;
            return true;
        }

        int Allocations = 0;
        int Creates = 0;
        int Starts = 0;
        int Stops = 0;
        int AudioEvents = 0;
        ZSoundObject* SecondLookup = nullptr;
        Hitman::ZMusicController* WatchedMusic = nullptr;
        std::vector<ZREF> References;
        std::vector<ZREF> MusicAtLookup;
    };

    class AudioSet3DMusicTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousGame = g_pGameData;
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousEventLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousDirectRef = ZEventBase::m_DirectRef;
            PreviousLock = ZEventBase::m_LockCreation;
            PreviousStatus = ZEventBase::m_DefaultStatus;
            PreviousSerializationClass = RTP::GetSerializationClassContext();
            PreviousSerializationProperty = RTP::GetSerializationPropertyContext();
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds.push_back({&resolver, resolver.m_MessageID});
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            g_pGameData = nullptr;
            PreviousSound = SysInterface().m_pSoundDll;
            PreviousConfiguration = SysInterface().m_pConfiguration;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 8, 16384, 4096, 8192);
            Sound = ZUniMemory::New<Set3DMusicSound>();
            SysInterface().m_pSoundDll = Sound;
            Sound->m_ObjectManager.Initialize();
            First = Sound->AllocateObject();
            Second = Sound->AllocateObject();
            ASSERT_NE(First, nullptr);
            ASSERT_NE(Second, nullptr);
            Sound->Allocations = 0;
            Host = MakeOwner("3D music owner");
            OtherHost = MakeOwner("other 3D music owner");
            ASSERT_NE(Host, nullptr);
            ASSERT_NE(OtherHost, nullptr);
        }

        void TearDown() override
        {
            SysInterface().m_pSoundDll = Sound;
            g_pGameData = Game;
            for (auto* event : Events)
                if (event) event->Delete();
            if (Game) Game->m_LevelControl = nullptr;
            if (Level) Level->End();
            ZUniMemory::Delete(Level);
            if (Game)
            {
                // Match the music/level fixtures: these two menu allocations are
                // not owned by the game-data/menu destructors.
                auto* menus = static_cast<Hitman::ZHM3MenuElements*>(Game->m_pMenuElements);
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
            }
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            for (auto* geom : Geoms)
                geom->m_rZSoundRef = 0;
            if (Sound)
            {
                auto* pool = Sound->m_ObjectManager.m_pObjects;
                if (pool)
                {
                    for (int i = 0; i < 511; ++i)
                    {
                        if (!pool[i].m_lKey) continue;
                        pool[i].m_rGeomRef = 0;
                        ZSoundObject::DestroyAndRelease(&pool[i]);
                    }
                }
                ZUniMemory::Delete(Sound);
            }
            SysInterface().m_pSoundDll = PreviousSound;
            for (auto it = Geoms.rbegin(); it != Geoms.rend(); ++it)
                (*it)->Delete();
            EngineFixture::TearDown();
            for (const auto& saved : ResolverIds)
                saved.Resolver->m_MessageID = saved.Id;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousEventLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            ZEventBase::m_DirectRef = PreviousDirectRef;
            ZEventBase::m_LockCreation = PreviousLock;
            ZEventBase::m_DefaultStatus = PreviousStatus;
            RTP::ZPropertyInfo context{};
            context.Name = PreviousSerializationClass;
            RTP::BeginSerializationContext(context);
            RTP::SetSerializationPropertyContext(PreviousSerializationProperty);
        }

        ZSNDOBJ* MakeOwner(const char* name)
        {
            auto* base = EngineData().m_pGeomBuffer->AllocGeom(name, ZSNDOBJ::m_TypeId, nullptr);
            if (!base) return nullptr;
            auto* geom = static_cast<ZSNDOBJ*>(base->GetGeom());
            Geoms.push_back(geom);
            base->m_mMat.Reset();
            base->m_vPos = {0.0f, 0.0f, 0.0f};
            return geom;
        }
        ZAudio_Set3DMusic* Event(bool attach = true, const char* alias = "Audio_Set3DMusic")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (!event) return nullptr;
            Events.push_back(event);
            auto* result = dynamic_cast<ZAudio_Set3DMusic*>(event);
            if (result && attach) Host->AttachEvent(*result);
            return result;
        }
        void DestroyEvent(ZAudio_Set3DMusic* event)
        {
            for (auto*& owned : Events)
                if (owned == event) owned = nullptr;
            event->Delete();
        }
        void MakeGame(bool withLevel)
        {
            const bool initConfig = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = initConfig;
            SysInterface().m_pConfiguration = Configuration;
            Game = ZUniMemory::New<Hitman::ZHM3GameData>();
            Game->m_pTotalWeaponPrims = Game->m_pUsedWeaponPrims = Game->m_pBigWeaponPrims = nullptr;
            Game->m_LevelControl = nullptr;
            if (withLevel)
            {
                Level = ZUniMemory::New<Hitman::ZHM3LevelControl>();
                // The base has no producer; use existing derived rout metadata,
                // as in the audio voice fixture, for its inherited destructor.
                Level->InitBaseConRout(&Hitman::ZHM3LevelControlM13::ZHM3LevelControlM13_Producer.m_Data);
                Sound->WatchedMusic = Level->m_pMusicController;
            }
        }
        void ExpectNoAudioActions()
        {
            EXPECT_EQ(Sound->Allocations, 0);
            EXPECT_EQ(Sound->Creates, 0);
            EXPECT_EQ(Sound->Starts, 0);
            EXPECT_EQ(Sound->Stops, 0);
            EXPECT_EQ(Sound->AudioEvents, 0);
            EXPECT_EQ(Sound->m_ObjectManager.m_lNumObjects, 2);
        }

        Set3DMusicSound* Sound = nullptr;
        ZSoundObject* First = nullptr;
        ZSoundObject* Second = nullptr;
        ZSNDOBJ* Host = nullptr;
        ZSNDOBJ* OtherHost = nullptr;
        Hitman::ZHM3GameData* Game = nullptr;
        Hitman::ZHM3LevelControl* Level = nullptr;

    private:
        Set3DMusicAudioEvents AudioEvents;
        std::vector<ZBaseConRout*> Events;
        std::vector<ZSNDOBJ*> Geoms;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> ResolverIds;
        ZGameData* PreviousGame = nullptr;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousEventLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        uint32_t PreviousDirectRef = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        bool PreviousLock = false;
        ZEventBase::EStatus PreviousStatus{};
        const char* PreviousSerializationClass = nullptr;
        const char* PreviousSerializationProperty = nullptr;
        ZDllBase* PreviousSound = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        CConfiguration* Configuration = nullptr;
    };

    TEST_F(AudioSet3DMusicTest, BothFactoryAliasesPreservePcMetadataAndArenaSizeStamp)
    {
        for (const char* alias : {"Audio_Set3DMusic", "ZSNDOBJ_Audio_Set3DMusic"})
        {
            SCOPED_TRACE(alias);
            const auto* registration = ZBaseConRout::GetFactory().Find(alias);
            ASSERT_NE(registration, nullptr);
            EXPECT_STREQ(registration->ClassInfoName(), "ZSNDOBJ_Audio_Set3DMusic");
            EXPECT_STREQ(registration->RoutName(), "Audio_Set3DMusic");
            EXPECT_STREQ(registration->m_szGeomName, "ZSNDOBJ");
            EXPECT_EQ(registration->Size(), 0x30u);
            EXPECT_EQ(registration->RoutCases(), 32u);
            EXPECT_EQ(registration->m_lPrio, 0);
            auto* event = Event(false, alias);
            ASSERT_NE(event, nullptr);
            EXPECT_EQ(event->GetRoutClassInfo(), registration);
            EXPECT_STREQ(event->EventName(), "Audio_Set3DMusic");
            EXPECT_EQ(event->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_EQ(event->m_lRoutCases, 32u);
            EXPECT_EQ(event->m_lEventAllocSize, 12u);
            EXPECT_EQ(event->m_Status, ZEventBase::STATUS_New);
            EXPECT_EQ(event->m_pBaseGeom, nullptr);
            EXPECT_EQ(event->m_pScheduleEvent, nullptr);
            EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
        }
        ExpectNoAudioActions();
    }

    TEST_F(AudioSet3DMusicTest, BothAliasesAttachDetachAndReleaseEventReferences)
    {
        for (const char* alias : {"Audio_Set3DMusic", "ZSNDOBJ_Audio_Set3DMusic"})
        {
            SCOPED_TRACE(alias);
            auto* event = Event(true, alias);
            ASSERT_NE(event, nullptr);
            const auto reference = event->GetRef();
            EXPECT_TRUE(event->IsAttached());
            EXPECT_EQ(event->m_pBaseGeom, Host);
            Host->RemoveEventFromList(event);
            event->DetachFromGeom();
            EXPECT_FALSE(event->IsAttached());
            EXPECT_EQ(event->m_pBaseGeom, nullptr);
            OtherHost->AttachEvent(*event);
            EXPECT_EQ(event->m_pBaseGeom, OtherHost);
            EXPECT_EQ(event->GetRef(), reference);
            EXPECT_EQ(event->m_lEventAllocSize, 12u);
            DestroyEvent(event);
            EXPECT_EQ(ZEventBase::RefToPtr(reference), nullptr);
        }
        ExpectNoAudioActions();
    }

    TEST_F(AudioSet3DMusicTest, SchemaIsEmptyAnonymousAndDirectlyInheritsEventBase)
    {
        auto* event = Event(false);
        ASSERT_NE(event, nullptr);
        const auto& info = event->GetProperties();
        EXPECT_EQ(&info, &ZAudio_Set3DMusic::Info);
        EXPECT_EQ(info.First, nullptr);
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        ExpectNoAudioActions();
    }

    TEST_F(AudioSet3DMusicTest, InheritedCallbacksAndCopyDataDoNotInitializeOrCopyBaseState)
    {
        auto* source = Event(false);
        auto* target = Event();
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        source->m_TimerInterval = 9.0f;
        target->m_TimerInterval = 0.75f;
        const auto reference = target->GetRef();
        const auto status = target->m_Status;
        const auto lists = target->m_lEventLists;
        ZEventBase* base = target;
        base->CopyData(source);
        base->CopyData(target);
        base->Init2();
        base->PostInit();
        base->PostInit2();
        base->Reset();
        base->PreSaveGame();
        base->TimeUpdate();
        base->FrameUpdate();
        base->SchedUpdate();
        base->End();
        EXPECT_EQ(base->Command(0, nullptr), 0);
        EXPECT_EQ(base->DoEvent(0x20, 0, nullptr), 0);
        EXPECT_EQ(base->DoEvent(0x8, 0, nullptr), 0);
        EXPECT_EQ(base->DoEvent(0x10, 0, nullptr), 0);
        EXPECT_EQ(base->DoEvent(0x1000, 0, nullptr), 0);
        EXPECT_EQ(target->UnknownCommand(0, nullptr), 0);
        EXPECT_FLOAT_EQ(target->m_TimerInterval, 0.75f);
        EXPECT_EQ(target->m_pBaseGeom, Host);
        EXPECT_EQ(target->GetRef(), reference);
        EXPECT_EQ(target->m_Status, status);
        EXPECT_EQ(target->m_lEventLists, lists);
        EXPECT_EQ(target->m_lRoutCases, 32u);
        EXPECT_TRUE(Sound->References.empty());
        ExpectNoAudioActions();
    }

    TEST_F(AudioSet3DMusicTest, NoGameDataAndNoSoundDoesNotAllocateOrPlay)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        ASSERT_EQ(g_pGameData, nullptr);
        event->Init();
        EXPECT_EQ(Sound->References, (std::vector<ZREF>{0}));
        EXPECT_EQ(Host->m_rZSoundRef, 0u);
        EXPECT_FALSE(Host->m_bActive);
        ExpectNoAudioActions();
    }

    TEST_F(AudioSet3DMusicTest, NoGameDataStillClearsExistingSoundAutoDelete)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        Host->m_rZSoundRef = First->m_lKey;
        First->m_lSoundFlags = 0xA510400Au;
        event->Init();
        EXPECT_EQ(First->m_lSoundFlags, 0xA5104008u);
        EXPECT_EQ(Sound->References, (std::vector<ZREF>{First->m_lKey, First->m_lKey}));
        ExpectNoAudioActions();
    }

    TEST_F(AudioSet3DMusicTest, NoLevelControlAndNoSoundDoesNotAllocateOrPlay)
    {
        MakeGame(false);
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        ASSERT_EQ(Game->m_LevelControl, nullptr);
        event->Init();
        EXPECT_EQ(Sound->References, (std::vector<ZREF>{0}));
        EXPECT_EQ(Host->m_rZSoundRef, 0u);
        ExpectNoAudioActions();
    }

    TEST_F(AudioSet3DMusicTest, NoLevelControlStillClearsExistingSoundAutoDelete)
    {
        MakeGame(false);
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        Host->m_rZSoundRef = First->m_lKey;
        First->m_lSoundFlags = 0x4000400Au;
        event->Init();
        EXPECT_EQ(First->m_lSoundFlags, 0x40004008u);
        EXPECT_EQ(Sound->References.size(), 2u);
        ExpectNoAudioActions();
    }

    TEST_F(AudioSet3DMusicTest, ControllerReceivesOwnerGeomReferenceEvenWithoutSound)
    {
        MakeGame(true);
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        auto* music = Level->m_pMusicController;
        ASSERT_NE(music, nullptr);
        music->m_r3DMusic = OtherHost->GetRef();
        event->Init();
        EXPECT_EQ(music->m_r3DMusic, Host->GetRef());
        EXPECT_EQ(Sound->References, (std::vector<ZREF>{0}));
        EXPECT_EQ(Sound->MusicAtLookup, (std::vector<ZREF>{Host->GetRef()}));
        EXPECT_EQ(Host->m_rZSoundRef, 0u);
        EXPECT_EQ(music->m_bPlaying, 0);
        EXPECT_EQ(music->m_rMusic, 0u);
        ExpectNoAudioActions();
    }

    TEST_F(AudioSet3DMusicTest, ControllerAssignmentPrecedesBothSoundLookupsWithoutChangingPlayback)
    {
        MakeGame(true);
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        Host->m_rZSoundRef = First->m_lKey;
        First->m_lSoundFlags = 0x4010400Au;
        First->m_eState = STATE_LOOPING;
        First->m_fFadeStartTime = 3.0f;
        First->m_fFadeInterval = 7.0f;
        First->m_fFadeDestination = 0.25f;
        First->m_fDelay = 1.5f;
        const auto status = event->m_Status;
        const auto lists = event->m_lEventLists;
        event->Init();
        EXPECT_EQ(Level->m_pMusicController->m_r3DMusic, Host->GetRef());
        EXPECT_EQ(Sound->References, (std::vector<ZREF>{First->m_lKey, First->m_lKey}));
        EXPECT_EQ(Sound->MusicAtLookup, (std::vector<ZREF>{Host->GetRef(), Host->GetRef()}));
        EXPECT_EQ(First->m_lSoundFlags, 0x40104008u);
        EXPECT_EQ(First->m_eState, STATE_LOOPING);
        EXPECT_FLOAT_EQ(First->m_fFadeStartTime, 3.0f);
        EXPECT_FLOAT_EQ(First->m_fFadeInterval, 7.0f);
        EXPECT_FLOAT_EQ(First->m_fFadeDestination, 0.25f);
        EXPECT_FLOAT_EQ(First->m_fDelay, 1.5f);
        EXPECT_EQ(Host->m_rZSoundRef, First->m_lKey);
        EXPECT_FALSE(Host->m_bActive);
        EXPECT_TRUE(Host->m_bPlayable);
        EXPECT_EQ(event->m_Status, status);
        EXPECT_EQ(event->m_lEventLists, lists);
        ExpectNoAudioActions();
    }

    TEST_F(AudioSet3DMusicTest, OnlyAutoDeleteBitIsClearedForEveryOtherFlagBit)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        Host->m_rZSoundRef = First->m_lKey;
        for (unsigned bit = 0; bit < 32; ++bit)
        {
            SCOPED_TRACE(bit);
            const uint32_t flags = (uint32_t{1} << bit) | 2u;
            First->m_lSoundFlags = flags;
            event->Init();
            EXPECT_EQ(First->m_lSoundFlags, flags & ~2u);
        }
        First->m_lSoundFlags = 0xFFFFFFFFu;
        event->Init();
        EXPECT_EQ(First->m_lSoundFlags, 0xFFFFFFFDu);
        First->m_lSoundFlags = 0;
        event->Init();
        EXPECT_EQ(First->m_lSoundFlags, 0u);
        EXPECT_EQ(Sound->References.size(), 68u);
        ExpectNoAudioActions();
    }

    TEST_F(AudioSet3DMusicTest, RepeatedInitReassignsControllerAndUsesCurrentOwnerSound)
    {
        MakeGame(true);
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        Host->m_rZSoundRef = First->m_lKey;
        First->m_lSoundFlags = 0x42u;
        Second->m_lSoundFlags = 0x102u;
        event->Init();
        EXPECT_EQ(First->m_lSoundFlags, 0x40u);
        Level->m_pMusicController->m_r3DMusic = OtherHost->GetRef();
        Host->m_rZSoundRef = Second->m_lKey;
        event->Init();
        EXPECT_EQ(Level->m_pMusicController->m_r3DMusic, Host->GetRef());
        EXPECT_EQ(First->m_lSoundFlags, 0x40u);
        EXPECT_EQ(Second->m_lSoundFlags, 0x100u);
        event->Init();
        EXPECT_EQ(Second->m_lSoundFlags, 0x100u);
        EXPECT_EQ(Sound->References, (std::vector<ZREF>{First->m_lKey, First->m_lKey,
            Second->m_lKey, Second->m_lKey, Second->m_lKey, Second->m_lKey}));
        ExpectNoAudioActions();
    }

    TEST_F(AudioSet3DMusicTest, SecondSoundLookupSuppliesTheObjectWhoseFlagsAreModified)
    {
        MakeGame(true);
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        Host->m_rZSoundRef = First->m_lKey;
        First->m_lSoundFlags = 0x42u;
        Second->m_lSoundFlags = 0x102u;
        Sound->SecondLookup = Second;
        event->Init();
        EXPECT_EQ(Sound->References, (std::vector<ZREF>{First->m_lKey, First->m_lKey}));
        EXPECT_EQ(First->m_lSoundFlags, 0x42u);
        EXPECT_EQ(Second->m_lSoundFlags, 0x100u);
        EXPECT_EQ(Level->m_pMusicController->m_r3DMusic, Host->GetRef());
        ExpectNoAudioActions();
    }

    TEST_F(AudioSet3DMusicTest, StaleSoundReferenceStopsAfterFirstLookupButStillAssignsController)
    {
        MakeGame(true);
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        const auto stale = First->m_lKey;
        ZSoundObject::DestroyAndRelease(First);
        First = nullptr;
        Sound->Stops = 0;
        Host->m_rZSoundRef = stale;
        event->Init();
        EXPECT_EQ(Level->m_pMusicController->m_r3DMusic, Host->GetRef());
        EXPECT_EQ(Sound->References, (std::vector<ZREF>{stale}));
        EXPECT_EQ(Host->m_rZSoundRef, stale);
        EXPECT_EQ(Sound->Allocations, 0);
        EXPECT_EQ(Sound->Creates, 0);
        EXPECT_EQ(Sound->Starts, 0);
        EXPECT_EQ(Sound->Stops, 0);
        EXPECT_EQ(Sound->AudioEvents, 0);
        EXPECT_EQ(Sound->m_ObjectManager.m_lNumObjects, 1);
    }

    TEST_F(AudioSet3DMusicTest, MissingSoundDllDoesNotPreventControllerReferenceAssignment)
    {
        MakeGame(true);
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        Host->m_rZSoundRef = First->m_lKey;
        First->m_lSoundFlags = 2u;
        SysInterface().m_pSoundDll = nullptr;
        event->Init();
        EXPECT_EQ(Level->m_pMusicController->m_r3DMusic, Host->GetRef());
        EXPECT_TRUE(Sound->References.empty());
        EXPECT_EQ(First->m_lSoundFlags, 2u);
        ExpectNoAudioActions();
    }
}
