#include <Glacier/Audio/ZAudio_PlaySound.h>
#include <Glacier/Audio/GlobalsWintel.h>
#include <Glacier/Audio/SSoundDataInfo.h>
#include <Glacier/Audio/ZDllSoundWintel.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Audio/ZSoundGraph.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3DialogControl.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/ZHitman3.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControlM13.h>
#include <SI/SI_Audio.h>
#include <SI/SI_ZHM3Actor.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Audio/ZSoundSpline.h>
#include <Glacier/Audio/ZSoundVolumetricRandom.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/System/CConfiguration.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <limits>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;

    static_assert(sizeof(ZAudio_PlaySound) == 0x3C);
    static_assert(offsetof(ZAudio_PlaySound, m_lSoundIndex) == 0x30);
    static_assert(offsetof(ZAudio_PlaySound, m_msgActivate) == 0x34);
    static_assert(offsetof(ZAudio_PlaySound, m_msgDeactivate) == 0x36);
    static_assert(offsetof(ZAudio_PlaySound, m_rSound) == 0x38);
    static_assert(std::is_base_of_v<CBaseEvent<ZGEOM>, ZAudio_PlaySound>);
    static_assert(std::is_same_v<decltype(&ZAudio_PlaySound::PlaySound), void (ZAudio_PlaySound::*)()>);
    static_assert(std::is_same_v<decltype(&ZAudio_PlaySound::StopSound), void (ZAudio_PlaySound::*)()>);
    static_assert(std::is_same_v<decltype(&ZAudio_PlaySound::DoEvent), decltype(&ZBaseConRout::DoEvent)>);
    static_assert(std::is_same_v<decltype(&ZAudio_PlaySound::LoadObject), decltype(&ZBaseConRout::LoadObject)>);
    static_assert(std::is_same_v<decltype(&ZAudio_PlaySound::SaveObject), decltype(&ZBaseConRout::SaveObject)>);

    // Use actual packed records, including the PC byte accessors used by SetupSoundProps.
    struct PlaySoundBank
    {
        uint32_t InfoOffset{};
        SSoundDataInfo Info{};
        SSound Sounds[2]{};
        SWave Waves[2]{};
        SSoundDef VoiceDefinition{};
        uint32_t VoiceEntries[70]{};

        PlaySoundBank()
        {
            InfoOffset = Offset(&Info);
            VoiceDefinition.m_Entries.m_lEntryCount = 70;
            VoiceDefinition.m_Entries.m_lEntryOffset = Offset(VoiceEntries);
            for (int i = 0; i < 70; ++i)
                VoiceEntries[i] = Offset(&Sounds[i % 2]);
            for (int i = 0; i < 2; ++i)
            {
                Sounds[i].m_lWaveOffset = Offset(&Waves[i]);
                auto* bytes = reinterpret_cast<unsigned char*>(&Sounds[i]);
                bytes[0x26] = ZSoundObject::SOURCE_3D;
                bytes[0x27] = 100;
                bytes[0x28] = 0;
                bytes[0x29] = 0;
                bytes[0x2A] = 0;
                Sounds[i].m_fMinDist = 3.5f + i;
                Sounds[i].m_InnerConeAngle = 360;
                Sounds[i].m_OuterConeAngle = 360;
                Waves[i].m_lHeaderOffset = (0x100 + i * sizeof(SWaveHeader)) | 1u;
                Waves[i].m_fDuration = 2.0f + i;
            }
        }

        uint32_t Offset(const void* record) const
        {
            return static_cast<uint32_t>(static_cast<const char*>(record) - reinterpret_cast<const char*>(this));
        }
    };

    // Wintel destruction closes these process globals even without an installed synthesizer.
    class PlaySoundAudioEvents
    {
    public:
        PlaySoundAudioEvents()
            : FrameReady(g_hFrameReady), EngineReady(g_hSoundEngineReady), Processed(g_hCmdFrameProcessed)
        {
            g_hFrameReady = g_hSoundEngineReady = g_hCmdFrameProcessed = nullptr;
        }
        ~PlaySoundAudioEvents()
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

    class PlaySoundDll final : public ZDllSoundWintel
    {
    public:
        ZREF AddSound3d(ZGEOM* owner, int index, float* direction, float* position) override
        {
            ++Creates;
            Owner = owner;
            Index = index;
            Direction = direction;
            Position = position;
            if (auto* old = ZDllSound::SRefToPtr(PreviousSound))
            {
                OldAutoDeleteAtCreate = old->HasAutoDelete();
                OldFadingAtCreate = (old->m_lSoundFlags & 0x100000u) != 0;
                OldFadeRateAtCreate = old->m_fFadeInterval;
            }
            if (FailCreation) return 0;
            if (ReturnStale) return 0xFFFFFFFFu;
            CreatedLookups = 0;
            LastCreated = ZDllSound::AddSound3d(owner, index, direction, position);
            return LastCreated;
        }
        ZSoundObject* SRefToPtr(ZREF reference) override
        {
            ++Lookups;
            if (HideAfterGroupLookup && reference && reference == LastCreated && ++CreatedLookups > 1)
                return nullptr;
            return ZDllSound::SRefToPtr(reference);
        }
        bool AddEvent(ZGROUP*, float*, int, uint32_t, uint32_t, uint32_t) override
        {
            ++AudioEvents;
            return true;
        }

        ZGEOM* GetPlayerListener() override { return PlayerListener; }
        ZGEOM* GetCameraListener() override { return CameraListener; }
        bool IsListenerFreeCam(ZGEOM*) override { return FreeCam; }
        ZGROUP* GetCurrentRoom(ZGEOM* object) override
        {
            if (!RecordRoomLookups)
                return ZDllSound::GetCurrentRoom(object);
            RoomLookups.push_back(object);
            return RoomResults.at(RoomLookups.size() - 1);
        }
        bool RecordRoomLookups = false;
        std::vector<ZGEOM*> RoomLookups;
        std::vector<ZGROUP*> RoomResults;

        ZGEOM* PlayerListener = nullptr;
        ZGEOM* CameraListener = nullptr;
        bool FreeCam = false;
        int Creates = 0;
        int Lookups = 0;
        int AudioEvents = 0;
        ZGEOM* Owner = nullptr;
        int Index = 0;
        float* Direction = nullptr;
        float* Position = nullptr;
        ZREF PreviousSound = 0;
        ZREF LastCreated = 0;
        bool OldAutoDeleteAtCreate = false;
        bool OldFadingAtCreate = false;
        float OldFadeRateAtCreate = 0.0f;
        bool FailCreation = false;
        bool ReturnStale = false;
        bool HideAfterGroupLookup = false;
        int CreatedLookups = 0;
    };

    class PlaySoundInput : public IInputSerializerStream
    {
    public:
        bool Visit(ISerializerVisitor*) override { return true; }
    };

    // Only record transport; virtual SaveObject/LoadObject traverse the production RTP chain.
    template <bool Saving>
    class PlaySoundStream final : public std::conditional_t<Saving, IOutputSerializerStream, PlaySoundInput>
    {
    public:
        explicit PlaySoundStream(ISerializerStream::EContent content)
        {
            this->m_Type = ISerializerStream::TYPE_TagsAndDictionary;
            this->m_Content = content;
        }
        ~PlaySoundStream() override { this->End(); }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override
        {
            Names.emplace_back(name ? name : "<anonymous>");
            return ZToken::Void;
        }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, ISerializerStream::EPropertyType type) override { Types.push_back(type); }
        void ExchangeFooter(ISerializerStream::EPropertyType type) override { Footers.push_back(type); }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*& value) override
        {
            if constexpr (Saving) Strings.push_back(value);
            else
            {
                ASSERT_LT(StringCursor, Strings.size());
                value = Strings[StringCursor++];
            }
        }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float& value) override { Number(value); }
        void ExchangeData(uint8_t& value) override { Number(value); }
        void ExchangeData(int8_t& value) override { Number(value); }
        void ExchangeData(uint16_t& value) override { Number(value); }
        void ExchangeData(int16_t& value) override { Number(value); }
        void ExchangeData(uint32_t& value) override { Number(value); }
        void ExchangeData(int32_t& value) override { Number(value); }
        void ExchangeData(bool& value) override { Number(value); }
        template <typename T> void Number(T& value)
        {
            if constexpr (Saving) Numbers.push_back(static_cast<double>(value));
            else
            {
                ASSERT_LT(NumberCursor, Numbers.size());
                value = static_cast<T>(Numbers[NumberCursor++]);
            }
        }
        std::vector<double> Numbers;
        std::vector<const char*> Strings;
        std::vector<std::string> Names;
        std::vector<ISerializerStream::EPropertyType> Types;
        std::vector<ISerializerStream::EPropertyType> Footers;
        size_t NumberCursor = 0;
        size_t StringCursor = 0;
    };

    class AudioPlaySoundTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {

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
            SysInterface().m_fActualTime = TIMETYPE(7);
            SysInterface().m_fRealTime = TIMETYPE(7);
            SysInterface().m_fActualTimeDelta = 0.0f;
            SysInterface().m_fRealTimeDelta = 0.0f;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 16384, 4096, 8192);
            Grandparent = MakeGeom<ZGROUP>("play sound grandparent");
            Parent = MakeGeom<ZGROUP>("play sound parent");
            Host = MakeGeom<ZSTDOBJ>("play sound owner");
            OtherHost = MakeGeom<ZSTDOBJ>("play sound other owner");
            // Headless hierarchy: avoid AttachGeom's renderer registration and draw lists.
            Parent->BaseGeom()->SetParent(Grandparent->BaseGeom());
            Host->BaseGeom()->SetParent(Parent->BaseGeom());
            OtherHost->BaseGeom()->SetParent(Grandparent->BaseGeom());
            PreviousSoundDll = SysInterface().m_pSoundDll;
            Sound = ZUniMemory::New<PlaySoundDll>();
            SysInterface().m_pSoundDll = Sound;
            Sound->m_ObjectManager.Initialize();
            ASSERT_TRUE(Sound->InstallSounds(reinterpret_cast<char*>(&Bank), sizeof(Bank)));
        }

        void TearDown() override
        {
            // Restore binding first, including tests which deliberately remove the DLL.
            SysInterface().m_pSoundDll = Sound;
            Sound->HideAfterGroupLookup = false;
            for (auto* event : Events)
                if (event) event->Delete();
            auto* pool = Sound->m_ObjectManager.m_pObjects;
            if (pool)
            {
                for (int i = 0; i < 511; ++i)
                {
                    if (!pool[i].m_lKey) continue;
                    Sound->RemovePlayBuffer(pool[i].m_lKey);
                    pool[i].m_rGeomRef = 0;
                    ZSoundObject::DestroyAndRelease(&pool[i]);
                }
            }
            ZUniMemory::Delete(Sound);
            SysInterface().m_pSoundDll = PreviousSoundDll;
            for (auto it = Geoms.rbegin(); it != Geoms.rend(); ++it)
            {
                auto* geom = *it;
                auto* base = geom->BaseGeom();
                base->SetParent(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            BeforeEngineTearDown();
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

        virtual void BeforeEngineTearDown() {}

        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            base->m_mMat.Reset();
            base->m_vPos = {0.0f, 0.0f, 0.0f};
            auto* geom = ZUniMemory::New<T>(name, base);
            if constexpr (std::is_base_of_v<ZGROUP, T>)
            {
                geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
                geom->m_NrAttachGeom = 0;
            }
            Geoms.push_back(geom);
            return geom;
        }
        template <typename T> T* MakeEvent(const char* alias)
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (!event) return nullptr;
            Events.push_back(event);
            return dynamic_cast<T*>(event);
        }
        ZAudio_PlaySound* Event(bool attach = true, const char* alias = "Audio_PlaySound")
        {
            auto* result = MakeEvent<ZAudio_PlaySound>(alias);
            if (result && attach) Host->AttachEvent(*result);
            return result;
        }
        void DestroyEvent(ZAudio_PlaySound* event)
        {
            for (auto*& owned : Events)
                if (owned == event) owned = nullptr;
            event->Delete();
        }
        uint32_t Index(int which = 0) const { return Bank.Offset(&Bank.Sounds[which]); }
        ZMSGID Message(const char* name)
        {
            return EngineData().RegisterZMsg(name, 0, __FILE__, __LINE__);
        }
        void ExpectFade(const ZSoundObject& object, float rate = 5.0f)
        {
            EXPECT_TRUE(object.HasAutoDelete());
            EXPECT_NE(object.m_lSoundFlags & 0x100000u, 0u);
            EXPECT_FLOAT_EQ(object.m_fFadeStartTime,
                static_cast<float>(SysInterface().m_fActualTime) + object.m_fDelay);
            EXPECT_FLOAT_EQ(object.m_fFadeInterval, rate);
            EXPECT_FLOAT_EQ(object.m_fFadeDestination, 0.0f);
        }
        static void ExpectVector(ZVector3& actual, float x, float y, float z)
        {
            EXPECT_FLOAT_EQ(actual.Get()[0], x);
            EXPECT_FLOAT_EQ(actual.Get()[1], y);
            EXPECT_FLOAT_EQ(actual.Get()[2], z);
        }

        PlaySoundBank Bank;
        PlaySoundDll* Sound = nullptr;
        ZGROUP* Grandparent = nullptr;
        ZGROUP* Parent = nullptr;
        ZSTDOBJ* Host = nullptr;
        ZSTDOBJ* OtherHost = nullptr;

    private:
        PlaySoundAudioEvents AudioEvents;
        std::vector<ZBaseConRout*> Events;
        std::vector<ZGEOM*> Geoms;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> ResolverIds;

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
        ZDllBase* PreviousSoundDll = nullptr;
    };

    TEST_F(AudioPlaySoundTest, AudioCurrentRoomUsesCameraStateAndNativeRootFallback)
    {
        auto* camera = MakeGeom<ZCAMERA>("audio camera");
        auto* room = MakeGeom<ZROOM>("audio room");
        auto* ownerRoom = MakeGeom<ZROOM>("audio owner room");
        Host->BaseGeom()->SetParent(ownerRoom->BaseGeom());
        camera->BaseGeom()->SetParent(ownerRoom->BaseGeom());
        camera->m_pCurrentRoom = room;
        EXPECT_EQ(Sound->GetCurrentRoom(camera), room);
        EXPECT_EQ(Sound->GetCurrentRoom(Host), ownerRoom);
        auto* previousRoot = EngineData().m_pRoot;
        auto* root = MakeGeom<ZROOM>("audio fallback root");
        EngineData().m_pRoot = root;
        camera->m_pCurrentRoom = nullptr;
        EXPECT_EQ(Sound->GetCurrentRoom(camera), root);
        EXPECT_EQ(Sound->GetCurrentRoom(nullptr), root);
        EngineData().m_pRoot = previousRoot;
        camera->CameraCon = 0;
        EXPECT_FALSE(Sound->ZDllSound::IsListenerFreeCam(camera));
        camera->CameraCon = 0x2000000;
        EXPECT_TRUE(Sound->ZDllSound::IsListenerFreeCam(camera));
        EXPECT_FALSE(Sound->ZDllSound::IsListenerFreeCam(nullptr));
        EXPECT_FALSE(Sound->ZDllSound::IsListenerFreeCam(Host));
    }

    TEST_F(AudioPlaySoundTest, AudioListenerRoomPreservesVirtualFreeCameraDoubleLookup)
    {
        auto* room = MakeGeom<ZROOM>("listener room");
        auto* outerRoom = MakeGeom<ZROOM>("outer listener room");
        Sound->PlayerListener = Host;
        Sound->CameraListener = OtherHost;
        Sound->RecordRoomLookups = true;
        Sound->RoomResults = {room};
        EXPECT_EQ(Sound->GetListenerRoom(), room);
        EXPECT_EQ(Sound->RoomLookups, std::vector<ZGEOM*>({Host}));
        Sound->RoomLookups.clear();
        Sound->PlayerListener = nullptr;
        EXPECT_EQ(Sound->GetListenerRoom(), room);
        EXPECT_EQ(Sound->RoomLookups, std::vector<ZGEOM*>({OtherHost}));
        Sound->RoomLookups.clear();
        Sound->PlayerListener = Host;
        Sound->FreeCam = true;
        Sound->RoomResults = {room, outerRoom};
        EXPECT_EQ(Sound->GetListenerRoom(), outerRoom);
        EXPECT_EQ(Sound->RoomLookups, std::vector<ZGEOM*>({OtherHost, room}));
        Sound->RoomLookups.clear();
        Sound->FreeCam = false;
        Sound->PlayerListener = Sound->CameraListener = nullptr;
        Sound->RoomResults = {room};
        EXPECT_EQ(Sound->GetListenerRoom(), room);
        EXPECT_EQ(Sound->RoomLookups, std::vector<ZGEOM*>({nullptr}));
    }

    TEST_F(AudioPlaySoundTest, SIAudioPreservesSpatialPlaybackTimingVolumeAndPoolRelease)
    {
        EXPECT_EQ(Audio__Playsound3D(Index(), 0), 0);
        const auto reference = Audio__Playsound3D(Index(), Host->GetRef());
        auto* sound = Sound->SRefToPtr(reference);
        ASSERT_NE(sound, nullptr);
        EXPECT_EQ(Sound->Owner, Parent);
        EXPECT_EQ(Sound->Index, static_cast<int>(Index()));
        EXPECT_EQ(Sound->Direction, Host->BaseGeom()->m_mMat.data);
        EXPECT_EQ(Sound->Position, Host->BaseGeom()->m_vPos.Get());
        sound->m_fCreateTime.secs = 1024;
        sound->m_fLatency = 0.5f;
        sound->m_fStartOffset = 0.25f;
        SysInterface().m_fRealTime.secs = 5632;
        EXPECT_FLOAT_EQ(Audio__Gettimeplayed(reference), 0.25f);
        Audio__Setvolume(reference, 128.0f);
        EXPECT_EQ(sound->m_iVolume, 0);
        Audio__Setvolume(reference, 356.0f);
        EXPECT_EQ(sound->m_iVolume, 100);
        Audio__Setsoundobjectautodelete(reference, false);
        EXPECT_FALSE(sound->HasAutoDelete());
        Audio__Setsoundobjectautodelete(reference, true);
        EXPECT_TRUE(sound->HasAutoDelete());
        SysInterface().m_pSoundDll = nullptr;
        EXPECT_FLOAT_EQ(Audio__Gettimeplayed(reference), 0.0f);
        EXPECT_FLOAT_EQ(Audio__Gettimeleft(reference), 0.0f);
        EXPECT_EQ(Audio__Playsound3D(Index(), Host->GetRef()), 0);
        SysInterface().m_pSoundDll = Sound;
        Audio__Stopsound(reference);
        EXPECT_EQ(Sound->SRefToPtr(reference), nullptr);
        EXPECT_FLOAT_EQ(Audio__Gettimeplayed(reference), 0.0f);
        EXPECT_FLOAT_EQ(Audio__Gettimeleft(reference), 0.0f);
        Audio__Stopsound(reference);
    }

    class ScriptSpeechActor final : public Hitman::ZHM3Actor
    {
    public:
        using ZHM3Actor::ZHM3Actor;
        int32_t HeadBoneIndex() const override { return 0; }
        bool GetIKBoneMatPos(int, ZMat3x3& matrix, ZVector3& position) const override
        {
            matrix.Reset();
            position = {0.0f, 0.0f, 0.0f};
            return true;
        }
        void SendCommand(ZMSGID, void*, ZGEOM*) override {}
        SREF PlaySpeechResourceWithFilter(uint32_t index, int event, float actor, float global, float repeat) override
        {
            ++Calls;
            Index = index;
            Event = event;
            ActorInterval = actor;
            GlobalInterval = global;
            RepeatInterval = repeat;
            EventsAtSpeech = Audio->AudioEvents;
            return 0;
        }
        PlaySoundDll* Audio = nullptr;
        int Calls = 0;
        uint32_t Index = 0;
        int Event = -1;
        float ActorInterval = -1.0f;
        float GlobalInterval = -1.0f;
        float RepeatInterval = -1.0f;
        int EventsAtSpeech = -1;
    };

    class ScriptSpeechGraph final : public ZSoundGraph
    {
    public:
        bool TestRooms(uint32_t first, uint32_t second, bool open) override
        {
            ++Calls;
            First = first;
            Second = second;
            TestOpen = open;
            return Audible;
        }
        bool Audible = true;
        int Calls = 0;
        uint32_t First = 0;
        uint32_t Second = 0;
        bool TestOpen = true;
    };

    struct AudioVoiceMaterialData
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};

        AudioVoiceMaterialData()
        {
            Root.m_MaterialDefinition.Offset = offsetof(AudioVoiceMaterialData, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(AudioVoiceMaterialData, Properties);
            Root.m_EnumDefinition.Offset = offsetof(AudioVoiceMaterialData, Enums);
            Root.m_StringDB.Offset = offsetof(AudioVoiceMaterialData, Strings);
            Root.m_MaterialData.Offset = offsetof(AudioVoiceMaterialData, Data);
        }
    };

    class AudioVoiceScriptTest : public AudioPlaySoundTest
    {
    protected:
        void SetUp() override
        {
            PreviousGame = g_pGameData;
            PreviousActorStaticAnims = Hitman::ZHM3Actor::bInitializedStaticAnimsZHM3Actor;
            PreviousHandsStaticAnims = ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS;
            PreviousSpeechTime = Hitman::ZHM3Actor::m_TimeOfLastAnyActorSpeech;
            PreviousMaterialDatabase = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            PreviousSoundContact = ZLNKWHANDS::m_MaterialProperty_SoundContact;
            PreviousSoundMaterial = ZLNKWHANDS::m_MaterialProperty_SoundMaterial;
            AudioPlaySoundTest::SetUp();
            PreviousConfiguration = SysInterface().m_pConfiguration;
            {
                struct RestoreConfigInit
                {
                    bool Previous = CConfiguration::m_bInitConfig;
                    ~RestoreConfigInit() { CConfiguration::m_bInitConfig = Previous; }
                } restore;
                CConfiguration::m_bInitConfig = false;
                Configuration = ZUniMemory::New<CConfiguration>();
            }
            ASSERT_NE(Configuration, nullptr);
            SysInterface().m_pConfiguration = Configuration;
            ASSERT_EQ(SysInterface().GetConfiguration(), Configuration);
            SysInterface().m_bUseGameController = false;
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialData));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            ASSERT_EQ(&BS_Runtime::ZMaterialDescriptionDB::Instance(), &Materials);
            // ZHM3GameData -> ZDefaultOptions needs configuration even in headless tests (PC 0x56A310).
            Game = ZUniMemory::New<Hitman::ZHM3GameData>();
            Game->m_pTotalWeaponPrims = Game->m_pUsedWeaponPrims = Game->m_pBigWeaponPrims = nullptr;
            Hero = MakeGeom<Hitman::ZHitman3>("voice player");
            Hero->ZIKLNKOBJ::CreateActionDispatcher();
            Hero->m_CurrentStatus = 0;
            Console = static_cast<Hitman::ZHitman3ControlConsoleStrafe*>(Hero->m_pControlConsoleStrafe);
            auto* room = MakeGeom<ZROOM>("voice event room");
            room->m_lRoomControl = 0;
            room->BaseGeom()->SetParent(Grandparent->BaseGeom());
            Parent->BaseGeom()->SetParent(room->BaseGeom());
            Actor = MakeGeom<ScriptSpeechActor>("script speaker");
            Actor->ZIKLNKOBJ::CreateActionDispatcher();
            Actor->BaseGeom()->SetParent(Parent->BaseGeom());
            Actor->BaseGeom()->m_lControl &= ~(ZCDYNAMIC | ZCHASDYNAMICPARENT);
            Actor->Audio = Sound;
            Actor->m_SoundDef.m_iSoundDefinitionIndex = Bank.Offset(&Bank.VoiceDefinition);
            Actor->m_ExtraFlags.m_bInContainer = false;
            Actor->BaseGeom()->m_vCen = {0.0f, 0.0f, 0.0f};
            Host->BaseGeom()->m_vCen = {0.0f, 0.0f, 0.0f};
            Level = ZUniMemory::New<Hitman::ZHM3LevelControl>();
            // The base has no producer; native level controllers install derived rout metadata.
            Level->InitBaseConRout(&Hitman::ZHM3LevelControlM13::ZHM3LevelControlM13_Producer.m_Data);
            Sound->CameraListener = Host;
        }
        void BeforeEngineTearDown() override
        {
            ZUniMemory::Delete(Console);
            if (Level)
                Level->End();
            ZUniMemory::Delete(Level);
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            Hitman::ZHM3Actor::bInitializedStaticAnimsZHM3Actor = PreviousActorStaticAnims;
            ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS = PreviousHandsStaticAnims;
            Hitman::ZHM3Actor::m_TimeOfLastAnyActorSpeech = PreviousSpeechTime;
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterialDatabase;
            ZLNKWHANDS::m_MaterialProperty_SoundContact = PreviousSoundContact;
            ZLNKWHANDS::m_MaterialProperty_SoundMaterial = PreviousSoundMaterial;
        }
        Hitman::ZHM3GameData* Game = nullptr;
        Hitman::ZHM3LevelControl* Level = nullptr;
        Hitman::ZHitman3* Hero = nullptr;
        Hitman::ZHitman3ControlConsoleStrafe* Console = nullptr;
        ScriptSpeechActor* Actor = nullptr;
        ZGameData* PreviousGame = nullptr;
        CConfiguration* Configuration = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        AudioVoiceMaterialData MaterialData;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterialDatabase = nullptr;
        decltype(ZLNKWHANDS::m_MaterialProperty_SoundContact) PreviousSoundContact{};
        decltype(ZLNKWHANDS::m_MaterialProperty_SoundMaterial) PreviousSoundMaterial{};
        bool PreviousActorStaticAnims = false;
        bool PreviousHandsStaticAnims = false;
        float PreviousSpeechTime = 0.0f;
    };

    TEST_F(AudioVoiceScriptTest, NativeSpeechFilterUsesFrameTimeHistoryAndRejectsWithoutChangingPitchOrCooldowns)
    {
        auto* dialog = MakeEvent<Hitman::ZHM3DialogControl>("DialogControl");
        ASSERT_NE(dialog, nullptr);
        dialog->Init();
        ZMessageResolver::ResolveAll();
        Actor->m_fActorPitch = 120.0f;
        SysInterface().FrameTime.secs = 100 * 1024;
        const auto first = Actor->ZHM3Actor::PlaySpeechResourceWithFilter(Index(), 0, 2.0f, 3.0f, 5.0f);
        auto* sound = Sound->SRefToPtr(first);
        ASSERT_NE(sound, nullptr);
        EXPECT_EQ(sound->m_lPitch, 120);
        EXPECT_FLOAT_EQ(sound->m_fLPCutOffFreq, 0.0f);
        EXPECT_FLOAT_EQ(sound->m_fInnerConeAngle, 360.0f);
        EXPECT_FLOAT_EQ(sound->m_fOuterConeAngle, 360.0f);
        EXPECT_EQ(sound->m_eSourceType, ZSoundObject::SOURCE_3D);
        EXPECT_EQ(sound->m_rSound, static_cast<int>(Index()));
        EXPECT_EQ(dialog->GetLastTimeOfSpeech(Index()), 100 * 1024);
        EXPECT_FLOAT_EQ(Actor->m_fTimeSinceLastOneliner, 100.0f);
        EXPECT_FLOAT_EQ(Hitman::ZHM3Actor::m_TimeOfLastAnyActorSpeech, 100.0f);
        const int creates = Sound->Creates;
        EXPECT_EQ(Actor->ZHM3Actor::PlaySpeechResourceWithFilter(Index(), 0, 0.0f, 0.0f, 0.0f), 0u);
        EXPECT_EQ(Sound->Creates, creates);
        Audio__Stopsound(first);
        SysInterface().FrameTime.secs = 101 * 1024;
        EXPECT_EQ(Actor->ZHM3Actor::PlaySpeechResourceWithFilter(Index(), 0, 2.0f, 3.0f, 5.0f), 0u);
        SysInterface().FrameTime.secs = 102 * 1024;
        EXPECT_EQ(Actor->ZHM3Actor::PlaySpeechResourceWithFilter(Index(), 0, 2.0f, 3.0f, 5.0f), 0u);
        EXPECT_EQ(Sound->Creates, creates);
        SysInterface().FrameTime.secs = 103 * 1024;
        const auto rejected = Actor->ZHM3Actor::PlaySpeechResourceWithFilter(Index(), 0, 2.0f, 3.0f, 5.0f);
        EXPECT_NE(rejected, 0u);
        EXPECT_EQ(Sound->SRefToPtr(rejected), nullptr);
        EXPECT_EQ(Sound->Creates, creates + 1);
        EXPECT_EQ(dialog->GetLastTimeOfSpeech(Index()), 100 * 1024);
        EXPECT_FLOAT_EQ(Actor->m_fTimeSinceLastOneliner, 100.0f);
        EXPECT_FLOAT_EQ(Hitman::ZHM3Actor::m_TimeOfLastAnyActorSpeech, 100.0f);
        SysInterface().FrameTime.secs = 105 * 1024;
        const auto accepted = Actor->ZHM3Actor::PlaySpeechResourceWithFilter(Index(), 0, 2.0f, 3.0f, 5.0f);
        ASSERT_NE(Sound->SRefToPtr(accepted), nullptr);
        EXPECT_EQ(dialog->GetLastTimeOfSpeech(Index()), 105 * 1024);
        EXPECT_FLOAT_EQ(Actor->m_fTimeSinceLastOneliner, 105.0f);
        EXPECT_FLOAT_EQ(Hitman::ZHM3Actor::m_TimeOfLastAnyActorSpeech, 105.0f);
        EXPECT_EQ(Sound->SRefToPtr(accepted)->m_lPitch, 120);
    }

    TEST_F(AudioVoiceScriptTest, NativeSpeechFilterWithoutDialogKeepsAllocatedVoiceAndDoesNotUpdateHistoryTimes)
    {
        Game->m_DialogControl = nullptr;
        ZMessageResolver::ResolveAll();
        SysInterface().FrameTime.secs = 100 * 1024;
        Actor->m_fActorPitch = -240.0f;
        const float before = Actor->m_fTimeSinceLastOneliner;
        const float globalBefore = Hitman::ZHM3Actor::m_TimeOfLastAnyActorSpeech;
        EXPECT_EQ(Actor->ZHM3Actor::PlaySpeechResourceWithFilter(Index(), 0, 0.0f, 0.0f, 0.0f), 0u);
        auto* sound = Sound->SRefToPtr(Actor->m_rSpeechSound);
        ASSERT_NE(sound, nullptr);
        EXPECT_EQ(sound->m_lPitch, -240);
        EXPECT_FLOAT_EQ(Actor->m_fTimeSinceLastOneliner, before);
        EXPECT_FLOAT_EQ(Hitman::ZHM3Actor::m_TimeOfLastAnyActorSpeech, globalBefore);
    }

    TEST_F(AudioVoiceScriptTest, AllSeventySpeechTypesUsePCIntervalsAndDefinitionBeforeVirtualDispatch)
    {
        // Exact 70-byte native selector at PC 0x6A834C, not a copy of the C++ switch.
        const unsigned char selector[] =
            "\x00\x01\x00\x02\x03\x04\x04\x04\x04\x04\x04\x04\x04\x04\x04\x04"
            "\x04\x04\x04\x04\x04\x04\x04\x05\x05\x05\x05\x04\x04\x04\x04\x04"
            "\x04\x00\x00\x05\x05\x05\x04\x04\x04\x04\x04\x04\x04\x04\x00\x00"
            "\x05\x05\x05\x05\x05\x05\x05\x05\x05\x04\x06\x00\x00\x04\x04\x04"
            "\x04\x04\x07\x07\x07\x07";
        static_assert(sizeof(selector) == 71);
        const float actorIntervals[] = {2, 0, 180, 15, 30, 5, 120};
        const float globalIntervals[] = {0, 0, 2, 0.5f, 1, 0, 1};
        const float repeatIntervals[] = {0, 0, 30, 5, 3, 0, 5};
        for (int type = 0; type < 70; ++type)
        {
            SCOPED_TRACE(type);
            Actor->Calls = 0;
            const int before = Sound->AudioEvents;
            Zhm3Actor__Playactorspeech(Actor->GetRef(), static_cast<eAudioType>(type), eAudioEvent_SHOT);
            EXPECT_EQ(Sound->AudioEvents, before + 1);
            const int group = selector[type];
            ASSERT_EQ(Actor->Calls, group == 7 ? 0 : 1);
            if (group == 7) continue;
            EXPECT_EQ(Actor->Index, Bank.VoiceEntries[type]);
            EXPECT_EQ(Actor->Event, 0);
            EXPECT_EQ(Actor->EventsAtSpeech, before + 1);
            EXPECT_FLOAT_EQ(Actor->ActorInterval, actorIntervals[group]);
            EXPECT_FLOAT_EQ(Actor->GlobalInterval, globalIntervals[group]);
            EXPECT_FLOAT_EQ(Actor->RepeatInterval, repeatIntervals[group]);
        }
    }

    TEST_F(AudioVoiceScriptTest, SpeechGatesPreserveEventOrderingAndNoEventMeansNoNotification)
    {
        SysInterface().m_pSoundDll = nullptr;
        Zhm3Actor__Playactorspeech(Actor->GetRef(), eAudioType_PAIN, eAudioEvent_PAIN);
        SysInterface().m_pSoundDll = Sound;
        Zhm3Actor__Playactorspeech(0, eAudioType_PAIN, eAudioEvent_PAIN);
        Hero->m_CurrentStatus = 0x40000;
        Zhm3Actor__Playactorspeech(Actor->GetRef(), eAudioType_PAIN, eAudioEvent_PAIN);
        Hero->m_CurrentStatus = 0;
        Actor->m_ExtraFlags.m_bInContainer = true;
        Zhm3Actor__Playactorspeech(Actor->GetRef(), eAudioType_PAIN, eAudioEvent_PAIN);
        Actor->m_ExtraFlags.m_bInContainer = false;
        EXPECT_EQ(Actor->Calls, 0);
        EXPECT_EQ(Sound->AudioEvents, 0);
        Game->m_LevelControl = nullptr;
        Zhm3Actor__Playactorspeech(Actor->GetRef(), eAudioType_PAIN, eAudioEvent_PAIN);
        EXPECT_EQ(Actor->Calls, 0);
        EXPECT_EQ(Sound->AudioEvents, 1);
        Game->m_LevelControl = Level;
        for (int type : {-1, 70, 256})
            Zhm3Actor__Playactorspeech(Actor->GetRef(), static_cast<eAudioType>(type), eAudioEvent_NONE);
        EXPECT_EQ(Actor->Calls, 0);
        Actor->m_SoundDef.m_iSoundDefinitionIndex = 0;
        Zhm3Actor__Playactorspeech(Actor->GetRef(), eAudioType_DIE, eAudioEvent_NONE);
        ASSERT_EQ(Actor->Calls, 1);
        EXPECT_EQ(Actor->Index, 0u);
        EXPECT_EQ(Sound->AudioEvents, 1);
    }

    TEST_F(AudioVoiceScriptTest, IdleSpeechUsesGraphAndStrictCameraDistanceNotPlayerDistance)
    {
        auto* listenerRoom = MakeGeom<ZROOM>("idle listener room");
        auto* actorRoom = MakeGeom<ZROOM>("idle speaker room");
        listenerRoom->m_lSoundGraphId = 17;
        actorRoom->m_lSoundGraphId = 29;
        OtherHost->BaseGeom()->SetParent(listenerRoom->BaseGeom());
        Actor->BaseGeom()->SetParent(actorRoom->BaseGeom());
        Sound->PlayerListener = OtherHost;
        OtherHost->BaseGeom()->m_vPos = {9000.0f, 0.0f, 0.0f};
        auto* graph = ZUniMemory::New<ScriptSpeechGraph>();
        Sound->m_pSoundGraph = graph;
        Zhm3Actor__Playactorspeech(Actor->GetRef(), eAudioType_IDLE, eAudioEvent_NONE);
        EXPECT_EQ(Actor->Calls, 1);
        EXPECT_EQ(graph->First, 17u);
        EXPECT_EQ(graph->Second, 29u);
        EXPECT_FALSE(graph->TestOpen);
        Host->BaseGeom()->m_vPos = {3000.0f, 0.0f, 0.0f};
        Zhm3Actor__Playactorspeech(Actor->GetRef(), eAudioType_IDLE, eAudioEvent_NONE);
        EXPECT_EQ(Actor->Calls, 1);
        Host->BaseGeom()->m_vPos = {2999.0f, 0.0f, 0.0f};
        graph->Audible = false;
        Zhm3Actor__Playactorspeech(Actor->GetRef(), eAudioType_IDLE, eAudioEvent_NONE);
        EXPECT_EQ(Actor->Calls, 1);
        graph->Audible = true;
        Host->BaseGeom()->m_vPos = {std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f};
        Zhm3Actor__Playactorspeech(Actor->GetRef(), eAudioType_IDLE, eAudioEvent_NONE);
        EXPECT_EQ(Actor->Calls, 1);
        Host->BaseGeom()->m_vPos = {2999.0f, 0.0f, 0.0f};
        Zhm3Actor__Playactorspeech(Actor->GetRef(), eAudioType_IDLE, eAudioEvent_NONE);
        EXPECT_EQ(Actor->Calls, 2);
        EXPECT_EQ(graph->Calls, 5);
        Sound->m_pSoundGraph = nullptr;
        ZUniMemory::Delete(graph);
        Zhm3Actor__Playactorspeech(Actor->GetRef(), eAudioType_IDLE, eAudioEvent_NONE);
        EXPECT_EQ(Actor->Calls, 3);
    }

    TEST_F(AudioPlaySoundTest, SoundVolumetricRandomAliasesAndVirtualScalePropertiesLoadWithNativeFilter)
    {
        static_assert(sizeof(ZSoundVolumetricRandom) == 0x70);
        static_assert(std::is_base_of_v<CBaseEvent<ZSNDOBJ>, ZSoundVolumetricRandom>);
        EXPECT_EQ(offsetof(ZSoundVolumetricRandom, m_mMat), 0x30u);
        EXPECT_EQ(offsetof(ZSoundVolumetricRandom, m_vPos), 0x54u);
        EXPECT_EQ(offsetof(ZSoundVolumetricRandom, m_bPending), 0x60u);
        EXPECT_EQ(offsetof(ZSoundVolumetricRandom, m_fScaleX), 0x64u);
        EXPECT_EQ(offsetof(ZSoundVolumetricRandom, m_fScaleY), 0x68u);
        EXPECT_EQ(offsetof(ZSoundVolumetricRandom, m_fScaleZ), 0x6Cu);
        for (const char* alias : {"SoundVolumetricRandom", "ZSNDOBJ_SoundVolumetricRandom"})
        {
            SCOPED_TRACE(alias);
            const auto* registration = ZBaseConRout::GetFactory().Find(alias);
            ASSERT_NE(registration, nullptr);
            EXPECT_STREQ(registration->ClassInfoName(), "ZSNDOBJ_SoundVolumetricRandom");
            EXPECT_STREQ(registration->RoutName(), "SoundVolumetricRandom");
            EXPECT_STREQ(registration->m_szGeomName, "ZSNDOBJ");
            EXPECT_EQ(registration->Size(), 112u);
            EXPECT_EQ(registration->RoutCases(), 16u);
            EXPECT_EQ(registration->m_lPrio, 0);
            auto* event = MakeEvent<ZSoundVolumetricRandom>(alias);
            ASSERT_NE(event, nullptr);
            EXPECT_EQ(event->m_lRoutCases, 16u);
            EXPECT_EQ(event->m_lEventAllocSize, 112u / 4);
            const auto& info = event->GetProperties();
            EXPECT_EQ(&info, &ZSoundVolumetricRandom::Info);
            EXPECT_EQ(info.Name, nullptr);
            EXPECT_EQ(info.Super, &ZEventBase::Info);
            auto* node = info.First;
            for (int axis = 0; axis < 3; ++axis)
            {
                ASSERT_NE(node, nullptr);
                EXPECT_EQ(node->m_Name, nullptr);
                EXPECT_EQ(node->m_Filter, 3u);
                auto* property = reinterpret_cast<RTP::ZVirtualProperty<float>*>(node);
                EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Virtual_float);
                node = node->m_Next;
            }
            EXPECT_EQ(node, nullptr);

            event->SetScaleX(1.0f);
            event->SetScaleY(2.0f);
            event->SetScaleZ(3.0f);
            PlaySoundStream<false> skipped(ISerializerStream::CONTENT_SimpleRepack);
            event->LoadObject(skipped);
            EXPECT_TRUE(skipped.Names.empty());
            EXPECT_FLOAT_EQ(event->m_fScaleX, 1.0f);
            EXPECT_FLOAT_EQ(event->m_fScaleY, 2.0f);
            EXPECT_FLOAT_EQ(event->m_fScaleZ, 3.0f);
            PlaySoundStream<false> input(ISerializerStream::CONTENT_LevelFile);
            input.Numbers = {4.0, -6.0, 8.0};
            event->LoadObject(input);
            float x = 0.0f, y = 0.0f, z = 0.0f;
            event->GetScaleX(x);
            event->GetScaleY(y);
            event->GetScaleZ(z);
            EXPECT_FLOAT_EQ(x, 4.0f);
            EXPECT_FLOAT_EQ(y, -6.0f);
            EXPECT_FLOAT_EQ(z, 8.0f);
            EXPECT_EQ(input.NumberCursor, 3u);
            EXPECT_EQ(input.Names, (std::vector<std::string>{"<anonymous>", "<anonymous>", "<anonymous>"}));
            EXPECT_EQ(input.Types, (std::vector<ISerializerStream::EPropertyType>{
                ISerializerStream::PT_Float32, ISerializerStream::PT_Float32, ISerializerStream::PT_Float32}));
            EXPECT_EQ(input.Footers, input.Types);
        }
    }

    TEST_F(AudioPlaySoundTest, SoundVolumetricRandomWithoutDllReturnsBeforeAccessingOwner)
    {
        auto* event = MakeEvent<ZSoundVolumetricRandom>("SoundVolumetricRandom");
        ASSERT_NE(event, nullptr);
        ASSERT_EQ(event->m_pBaseGeom, nullptr);
        SysInterface().m_pSoundDll = nullptr;
        for (bool pending : {false, true})
        {
            event->m_bPending = pending;
            event->FrameUpdate();
            EXPECT_EQ(event->m_bPending, pending);
        }
        EXPECT_EQ(Sound->Lookups, 0);
        EXPECT_EQ(Sound->Creates, 0);
    }

    TEST_F(AudioPlaySoundTest, SoundVolumetricRandomMovesOnceAndPlayingRearmsForInactiveOrFlag40)
    {
        auto* owner = MakeGeom<ZSNDOBJ>("volumetric random owner");
        auto* base = owner->BaseGeom();
        base->m_mMat.Get()[0] = -1.0f;
        base->m_mMat.Get()[4] = -1.0f;
        base->m_vPos = {10.0f, 20.0f, 30.0f};
        ZMat3x3 cachedMatrix;
        ZVector3 cachedPosition;
        owner->GetRootTM(cachedMatrix, cachedPosition);
        auto* event = MakeEvent<ZSoundVolumetricRandom>("SoundVolumetricRandom");
        ASSERT_NE(event, nullptr);
        owner->AttachEvent(*event);
        event->SetScaleX(4.0f);
        event->SetScaleY(-6.0f);
        event->SetScaleZ(8.0f);
        event->m_bPending = false;
        event->Init();
        EXPECT_TRUE(event->m_bPending);
        ExpectVector(event->m_vPos, 10.0f, 20.0f, 30.0f);
        for (int i = 0; i < 9; ++i)
            EXPECT_FLOAT_EQ(event->m_mMat.Get()[i], cachedMatrix.Get()[i]);
        EXPECT_FLOAT_EQ(event->m_fScaleX, 4.0f);
        EXPECT_FLOAT_EQ(event->m_fScaleY, -6.0f);
        EXPECT_FLOAT_EQ(event->m_fScaleZ, 8.0f);

        base->m_vPos = {100.0f, 200.0f, 300.0f};
        base->m_mMat.Reset();
        event->FrameUpdate();
        EXPECT_FALSE(event->m_bPending);
        const float halfExtents[] = {2.0f, 3.0f, 4.0f};
        for (int i = 0; i < 3; ++i)
        {
            EXPECT_GE(base->m_vPos.Get()[i], cachedPosition.Get()[i] - halfExtents[i]);
            EXPECT_LE(base->m_vPos.Get()[i], cachedPosition.Get()[i] + halfExtents[i]);
        }
        for (int i = 0; i < 9; ++i)
            EXPECT_FLOAT_EQ(base->m_mMat.Get()[i], cachedMatrix.Get()[i]);
        base->m_vPos = {100.0f, 200.0f, 300.0f};
        event->FrameUpdate();
        EXPECT_FALSE(event->m_bPending);
        ExpectVector(base->m_vPos, 100.0f, 200.0f, 300.0f);

        auto* object = Sound->AllocateObject();
        ASSERT_NE(object, nullptr);
        owner->m_rZSoundRef = object->m_lKey;
        ASSERT_EQ(owner->GetSoundObject(), object);
        event->SetScaleX(0.0f);
        event->SetScaleY(0.0f);
        event->SetScaleZ(0.0f);
        for (bool flaggedPlaying : {false, true})
        {
            SCOPED_TRACE(flaggedPlaying);
            object->m_lSoundFlags = 0;
            object->m_eState = STATE_PLAYING;
            event->FrameUpdate();
            EXPECT_TRUE(event->m_bPending);
            ExpectVector(base->m_vPos, 100.0f, 200.0f, 300.0f);
            event->FrameUpdate();
            EXPECT_TRUE(event->m_bPending);
            ExpectVector(base->m_vPos, 100.0f, 200.0f, 300.0f);

            object->m_eState = flaggedPlaying ? STATE_PLAYING : STATE_STOPPED;
            object->m_lSoundFlags = flaggedPlaying ? 0x40u : 0u;
            base->m_mMat.Reset();
            event->FrameUpdate();
            EXPECT_FALSE(event->m_bPending);
            ExpectVector(base->m_vPos, 10.0f, 20.0f, 30.0f);
            for (int i = 0; i < 9; ++i)
                EXPECT_FLOAT_EQ(base->m_mMat.Get()[i], cachedMatrix.Get()[i]);
            EXPECT_EQ(object->m_eState, flaggedPlaying ? STATE_PLAYING : STATE_STOPPED);
            EXPECT_EQ(object->m_lSoundFlags, flaggedPlaying ? 0x40u : 0u);
            EXPECT_EQ(owner->m_rZSoundRef, object->m_lKey);
            base->m_vPos = {100.0f, 200.0f, 300.0f};
            event->FrameUpdate();
            EXPECT_FALSE(event->m_bPending);
            ExpectVector(base->m_vPos, 100.0f, 200.0f, 300.0f);
        }
        EXPECT_EQ(Sound->Creates, 0);
    }

    TEST_F(AudioPlaySoundTest, SoundSplineAliasesHaveNativeMetadataAndConstructorDefaults)
    {
        for (const char* alias : {"SoundSpline", "ZSNDOBJ_SoundSpline"})
        {
            SCOPED_TRACE(alias);
            const auto* registration = ZBaseConRout::GetFactory().Find(alias);
            ASSERT_NE(registration, nullptr);
            EXPECT_STREQ(registration->ClassInfoName(), "ZSNDOBJ_SoundSpline");
            EXPECT_STREQ(registration->RoutName(), "SoundSpline");
            EXPECT_STREQ(registration->m_szGeomName, "ZSNDOBJ");
            EXPECT_EQ(registration->Size(), 136u);
            EXPECT_EQ(registration->RoutCases(), 16u);
            auto* event = MakeEvent<ZSoundSpline>(alias);
            ASSERT_NE(event, nullptr);
            EXPECT_EQ(event->m_lRoutCases, 16u);
            EXPECT_EQ(event->m_lEventAllocSize, 136u / 4);
            EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
            EXPECT_EQ(event->m_pSamples, nullptr);
            EXPECT_TRUE(event->m_bApplyVolume);
            EXPECT_FLOAT_EQ(event->m_fVolume, 0.0f);
            EXPECT_FLOAT_EQ(event->m_fPan, 0.0f);
            for (auto word : event->m_ZeroedStorage) EXPECT_EQ(word, 0u);
        }
    }

    TEST_F(AudioPlaySoundTest, SoundSplinePropertiesHaveFiveAnonymousNativeFields)
    {
        auto* event = MakeEvent<ZSoundSpline>("SoundSpline");
        ASSERT_NE(event, nullptr);
        const auto& info = event->GetProperties();
        EXPECT_EQ(&info, &ZSoundSpline::Info);
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        auto* splines = reinterpret_cast<RTP::ZDataProperty<REFTAB>*>(info.First);
        ASSERT_NE(splines, nullptr);
        EXPECT_EQ(splines->m_VirtualTable, &RTP::VirtualTables::Data_REFTAB);
        EXPECT_EQ(splines->m_Node.m_Name, nullptr);
        EXPECT_EQ(splines->m_Node.m_Filter, 3u);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(splines->m_Offset), 0x5Cu - 4);
        auto* serializable = reinterpret_cast<unsigned char*>(static_cast<ZSerializableBase*>(event));
        EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(splines->m_Offset),
            reinterpret_cast<unsigned char*>(&event->m_Splines));
        auto* node = splines->m_Node.m_Next;
        for (uintptr_t offset : {0x78u, 0x7Cu, 0x80u, 0x84u})
        {
            ASSERT_NE(node, nullptr);
            auto* property = reinterpret_cast<RTP::ZDataProperty<float>*>(node);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, 3u);
            EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Data_float);
            EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset), offset - 4);
            EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(property->m_Offset),
                reinterpret_cast<unsigned char*>(event) + offset);
            node = node->m_Next;
        }
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(AudioPlaySoundTest, SoundSplinePostInitNormalizesAuthoredValuesAndOnlyConverts3dSource)
    {
        auto* proxy = MakeGeom<ZSNDOBJ>("sound spline owner");
        proxy->BaseGeom()->SetParent(Parent->BaseGeom());
        proxy->m_rZSoundRef = Sound->AddSound3d(Parent, Index(), nullptr, nullptr);
        auto* object = proxy->GetSoundObject();
        ASSERT_NE(object, nullptr);
        auto* event = MakeEvent<ZSoundSpline>("SoundSpline");
        ASSERT_NE(event, nullptr);
        proxy->AttachEvent(*event);
        for (float invalid : {0.0f, -2.0f})
        {
            event->m_fSampleSpacing = invalid;
            event->m_fAttenuationFactor = invalid;
            event->m_fPanFactor = -3.0f;
            event->m_fMaxDistance = 7.0f;
            object->SetSourceType(ZSoundObject::SOURCE_3D);
            event->PostInit();
            EXPECT_FLOAT_EQ(event->m_fSampleSpacing, 1.0f);
            EXPECT_FLOAT_EQ(event->m_fAttenuationFactor, 1.0f);
            EXPECT_FLOAT_EQ(event->m_fPanFactor, 3.0f);
            EXPECT_FLOAT_EQ(event->m_fMaxDistance, 7.0f);
            EXPECT_FLOAT_EQ(event->m_fRadius, 50.0f);
            EXPECT_EQ(object->GetSourceType(), ZSoundObject::SOURCE_2D_PURE);
        }
        event->m_fSampleSpacing = 2.0f;
        event->m_fAttenuationFactor = 4.0f;
        event->m_fPanFactor = 0.0f;
        object->SetSourceType(ZSoundObject::SOURCE_2D);
        event->PostInit();
        EXPECT_FLOAT_EQ(event->m_fSampleSpacing, 2.0f);
        EXPECT_FLOAT_EQ(event->m_fAttenuationFactor, 4.0f);
        EXPECT_FLOAT_EQ(event->m_fPanFactor, 0.0f);
        EXPECT_FLOAT_EQ(event->m_fRadius, 100.0f);
        EXPECT_EQ(object->GetSourceType(), ZSoundObject::SOURCE_2D);
    }

    TEST_F(AudioPlaySoundTest, SoundSplineFrameUpdateSilencesAttenuatesAndPreservesLowerPlayingVolume)
    {
        auto* proxy = MakeGeom<ZSNDOBJ>("sound spline owner");
        proxy->BaseGeom()->SetParent(Parent->BaseGeom());
        proxy->m_rZSoundRef = Sound->AddSound3d(Parent, Index(), nullptr, nullptr);
        auto* object = proxy->GetSoundObject();
        ASSERT_NE(object, nullptr);
        object->m_fMaxDist = 10000.0f;
        ASSERT_TRUE(object->IsPlaying());
        auto* event = MakeEvent<ZSoundSpline>("SoundSpline");
        ASSERT_NE(event, nullptr);
        proxy->AttachEvent(*event);
        event->m_fSampleSpacing = 1.0f;
        event->m_fAttenuationFactor = 1.0f;
        event->m_fPanFactor = 1.0f;
        event->m_fMaxDistance = 0.0f;
        event->PostInit();
        Sound->PlayerListener = Host;
        Sound->CameraListener = OtherHost;
        Host->BaseGeom()->m_vPos = {100.0f, 200.0f, 300.0f};
        OtherHost->BaseGeom()->m_vPos = {100.0f, 200.0f, 300.0f};
        event->m_lSampleCount = 0;
        object->SetVolumeAttenuation(0.75f);
        object->SetPan(123);
        event->FrameUpdate();
        EXPECT_FLOAT_EQ(object->GetVolumeAttenuation(), 0.0f);
        EXPECT_EQ(object->GetPan(), 0);

        event->m_pSamples = static_cast<ZVector3*>(ZUniMemory::Allocate(sizeof(ZVector3)));
        ASSERT_NE(event->m_pSamples, nullptr);
        event->m_lSampleCount = 1;
        event->m_pSamples[0] = {100.0f, 200.0f, 325.0f};
        event->FrameUpdate();
        EXPECT_TRUE(event->m_bApplyVolume);
        EXPECT_FLOAT_EQ(event->m_fVolume, 1.0f);
        EXPECT_FLOAT_EQ(object->GetVolumeAttenuation(), 1.0f);
        EXPECT_EQ(object->GetPan(), 0);

        Sound->FreeCam = true;
        event->m_pSamples[0] = {100.0f, 200.0f, 500.0f};
        event->FrameUpdate();
        ASSERT_GT(event->m_fVolume, 0.0f);
        ASSERT_LT(event->m_fVolume, 1.0f);
        EXPECT_FLOAT_EQ(object->GetVolumeAttenuation(), event->m_fVolume);
        EXPECT_LT(object->GetPan(), 0);
        const float lowerVolume = event->m_fVolume * 0.25f;
        object->SetVolumeAttenuation(lowerVolume);
        object->SetPan(123);
        event->FrameUpdate();
        EXPECT_FALSE(event->m_bApplyVolume);
        EXPECT_FLOAT_EQ(object->GetVolumeAttenuation(), lowerVolume);
        EXPECT_EQ(object->GetPan(), static_cast<int>(event->m_fPan));
        object->m_lSoundFlags &= ~0x4000u;
        event->FrameUpdate();
        EXPECT_TRUE(event->m_bApplyVolume);
        EXPECT_FLOAT_EQ(object->GetVolumeAttenuation(), event->m_fVolume);
    }

    TEST_F(AudioPlaySoundTest, FactoryAliasesHaveNativeMetadataAndEventBufferAllocation)
    {
        for (const char* alias : {"Audio_PlaySound", "ZGEOM_Audio_PlaySound"})
        {
            SCOPED_TRACE(alias);
            const auto* registration = ZBaseConRout::GetFactory().Find(alias);
            ASSERT_NE(registration, nullptr);
            EXPECT_STREQ(registration->ClassInfoName(), "ZGEOM_Audio_PlaySound");
            EXPECT_STREQ(registration->RoutName(), "Audio_PlaySound");
            EXPECT_STREQ(registration->m_szGeomName, "ZGEOM");
            EXPECT_EQ(registration->Size(), 0x3Cu);
            EXPECT_EQ(registration->RoutCases(), 32u);
            EXPECT_EQ(registration->m_lPrio, 0);
            auto* event = Event(false, alias);
            ASSERT_NE(event, nullptr);
            EXPECT_STREQ(event->EventName(), "Audio_PlaySound");
            EXPECT_EQ(event->GetRoutClassInfo()->Size(), registration->Size());
            EXPECT_EQ(event->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_EQ(event->m_lRoutCases, 32u);
            EXPECT_EQ(event->m_lEventAllocSize, 0x3Cu / 4);
            EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
            EXPECT_EQ(event->m_lSoundIndex, 0u);
            EXPECT_EQ(event->m_rSound, 0u);
            EXPECT_EQ(event->m_pBaseGeom, nullptr);
        }
    }

    TEST_F(AudioPlaySoundTest, ConstructorUsesEngineRegisteredActivateAndDeactivateIds)
    {
        Message("AudioPlaySoundTest.BeforeActivate");
        const auto activate = Message("Activate");
        Message("AudioPlaySoundTest.BeforeDeactivate");
        const auto deactivate = Message("Deactivate");
        ASSERT_NE(activate, deactivate);
        auto* first = Event(false);
        auto* second = Event(false);
        ASSERT_NE(first, nullptr);
        ASSERT_NE(second, nullptr);
        EXPECT_EQ(first->m_msgActivate, activate);
        EXPECT_EQ(first->m_msgDeactivate, deactivate);
        EXPECT_EQ(second->m_msgActivate, activate);
        EXPECT_EQ(second->m_msgDeactivate, deactivate);
        EXPECT_EQ(Sound->Creates, 0);
    }

    TEST_F(AudioPlaySoundTest, PropertiesMatchAnonymousPcChainAndSerializableRelativeOffsets)
    {
        auto* event = Event(false);
        ASSERT_NE(event, nullptr);
        const auto& info = event->GetProperties();
        EXPECT_EQ(&info, &ZAudio_PlaySound::Info);
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        auto* index = reinterpret_cast<RTP::ZDataProperty<uint32_t>*>(info.First);
        ASSERT_NE(index, nullptr);
        EXPECT_EQ(index->m_VirtualTable, &RTP::VirtualTables::Data_uint);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(index->m_Offset), 0x2Cu);
        auto* activate = reinterpret_cast<RTP::ZDataProperty<ZMsg>*>(index->m_Node.m_Next);
        ASSERT_NE(activate, nullptr);
        EXPECT_EQ(activate->m_VirtualTable, &RTP::VirtualTables::Data_ZMsg);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(activate->m_Offset), 0x30u);
        auto* deactivate = reinterpret_cast<RTP::ZDataProperty<ZMsg>*>(activate->m_Node.m_Next);
        ASSERT_NE(deactivate, nullptr);
        EXPECT_EQ(deactivate->m_VirtualTable, &RTP::VirtualTables::Data_ZMsg);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(deactivate->m_Offset), 0x32u);
        auto* reference = reinterpret_cast<RTP::ZDataProperty<uint32_t>*>(deactivate->m_Node.m_Next);
        ASSERT_NE(reference, nullptr);
        EXPECT_EQ(reference->m_VirtualTable, &RTP::VirtualTables::Data_uint);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(reference->m_Offset), 0x34u);
        EXPECT_EQ(reference->m_Node.m_Next, nullptr);
        int count = 0;
        for (auto* node = info.First; node; node = node->m_Next, ++count)
        {
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, count < 3 ? 3u : 2u);
        }
        EXPECT_EQ(count, 4);
        auto* serializable = reinterpret_cast<unsigned char*>(static_cast<ZSerializableBase*>(event));
        EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(index->m_Offset),
            reinterpret_cast<unsigned char*>(&event->m_lSoundIndex));
        EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(activate->m_Offset),
            reinterpret_cast<unsigned char*>(&event->m_msgActivate));
        EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(deactivate->m_Offset),
            reinterpret_cast<unsigned char*>(&event->m_msgDeactivate));
        EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(reference->m_Offset),
            reinterpret_cast<unsigned char*>(&event->m_rSound));
    }

    TEST_F(AudioPlaySoundTest, PlayCreatesRealRetainedSoundUsingImmediateParentAndOwnerLocalTransform)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        Parent->BaseGeom()->m_vPos = {100.0f, 200.0f, 300.0f};
        auto* base = Host->BaseGeom();
        base->m_vPos = {11.0f, -22.0f, 33.0f};
        base->m_mMat.data[0] = 0.0f;
        base->m_mMat.data[1] = 1.0f;
        base->m_mMat.data[2] = 0.0f;
        event->m_lSoundIndex = Index();
        event->PlaySound();
        ASSERT_NE(event->m_rSound, 0u);
        auto* object = Sound->SRefToPtr(event->m_rSound);
        ASSERT_NE(object, nullptr);
        EXPECT_EQ(Sound->Creates, 1);
        EXPECT_EQ(Sound->Owner, Parent);
        EXPECT_NE(Sound->Owner, Host);
        EXPECT_NE(Sound->Owner, Grandparent);
        EXPECT_EQ(Sound->Index, Index());
        EXPECT_EQ(Sound->Direction, base->m_mMat.data);
        EXPECT_EQ(Sound->Position, base->m_vPos.Get());
        EXPECT_EQ(Sound->AudioEvents, 0);
        EXPECT_EQ(object->m_rParent, Parent->GetRef());
        EXPECT_EQ(object->m_rGeomRef, 0u);
        EXPECT_EQ(object->GetOrigSoundIdx(), Index());
        EXPECT_EQ(object->GetSoundIdx(), Index());
        EXPECT_EQ(object->GetSourceType(), ZSoundObject::SOURCE_3D);
        EXPECT_TRUE(object->IsPlaying());
        EXPECT_FALSE(object->HasAutoDelete());
        EXPECT_FLOAT_EQ(object->GetMinDistance(), Bank.Sounds[0].m_fMinDist * 100.0f);
        ExpectVector(object->m_vLocalPos, 11.0f, -22.0f, 33.0f);
        ExpectVector(object->m_vLocalOrient, 0.0f, 1.0f, 0.0f);
        ExpectVector(object->m_vPosition, 111.0f, 178.0f, 333.0f);
    }

    TEST_F(AudioPlaySoundTest, StopEnablesAutoDeleteAndSchedulesPointTwoSecondFadeThenClearsReference)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        event->PlaySound();
        const auto reference = event->m_rSound;
        auto* object = Sound->SRefToPtr(reference);
        ASSERT_NE(object, nullptr);
        object->SetVolumeAttenuation(0.6f);
        object->SetDelay(0.25f);
        event->StopSound();
        EXPECT_EQ(event->m_rSound, 0u);
        EXPECT_EQ(event->m_lSoundIndex, Index());
        EXPECT_EQ(Sound->SRefToPtr(reference), object);
        EXPECT_TRUE(object->IsPlaying());
        ExpectFade(*object, 3.0f);
        const float start = object->m_fFadeStartTime;
        SysInterface().m_fActualTime = TIMETYPE(20);
        event->StopSound();
        EXPECT_EQ(event->m_rSound, 0u);
        EXPECT_FLOAT_EQ(object->m_fFadeStartTime, start);
        EXPECT_EQ(Sound->Creates, 1);
    }

    TEST_F(AudioPlaySoundTest, StopZeroAndStaleReferencesIsHarmless)
    {
        auto* event = Event(false);
        ASSERT_NE(event, nullptr);
        for (ZREF reference : {0u, 0xFFFFFFFFu})
        {
            event->m_rSound = reference;
            event->StopSound();
            EXPECT_EQ(event->m_rSound, 0u);
        }
        EXPECT_EQ(Sound->Creates, 0);
    }

    TEST_F(AudioPlaySoundTest, StopClearsAnExpiredNativePoolReference)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        event->PlaySound();
        const auto reference = event->m_rSound;
        auto* object = Sound->SRefToPtr(reference);
        ASSERT_NE(object, nullptr);
        Sound->RemovePlayBuffer(reference);
        ZSoundObject::DestroyAndRelease(object);
        ASSERT_EQ(Sound->SRefToPtr(reference), nullptr);
        event->StopSound();
        EXPECT_EQ(event->m_rSound, 0u);
        EXPECT_EQ(event->m_lSoundIndex, Index());
    }

    TEST_F(AudioPlaySoundTest, StopHandlesResolvedNonPlayingSoundWithoutSchedulingFade)
    {
        auto* event = Event(false);
        ASSERT_NE(event, nullptr);
        auto* object = Sound->AllocateObject();
        ASSERT_NE(object, nullptr);
        const auto reference = Sound->SPtrToRef(object);
        ASSERT_NE(reference, 0u);
        object->SetAutoDelete(false);
        object->m_fFadeStartTime = 123.0f;
        object->m_fFadeInterval = 4.0f;
        object->m_fFadeDestination = 0.5f;
        event->m_rSound = reference;
        event->StopSound();
        EXPECT_EQ(event->m_rSound, 0u);
        EXPECT_TRUE(object->HasAutoDelete());
        EXPECT_EQ(object->m_eState, STATE_DEPRICATED);
        EXPECT_FLOAT_EQ(object->m_fFadeStartTime, 0.0f);
        EXPECT_FLOAT_EQ(object->m_fFadeInterval, 0.0f);
        EXPECT_FLOAT_EQ(object->m_fFadeDestination, 0.0f);
        EXPECT_EQ(Sound->Creates, 0);
    }

    TEST_F(AudioPlaySoundTest, StopWithoutDllClearsReferenceWithoutTouchingLiveSound)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        event->PlaySound();
        auto* object = Sound->SRefToPtr(event->m_rSound);
        ASSERT_NE(object, nullptr);
        const int lookups = Sound->Lookups;
        SysInterface().m_pSoundDll = nullptr;
        event->StopSound();
        EXPECT_EQ(event->m_rSound, 0u);
        EXPECT_EQ(Sound->Lookups, lookups);
        EXPECT_FALSE(object->HasAutoDelete());
        EXPECT_EQ(object->m_lSoundFlags & 0x100000u, 0u);
    }

    TEST_F(AudioPlaySoundTest, PlayGuardsMissingDllAndZeroIndexBeforeRequiringOwner)
    {
        auto* event = Event(false);
        ASSERT_NE(event, nullptr);
        event->m_rSound = 0xFFFFFFFFu;
        event->PlaySound();
        EXPECT_EQ(event->m_rSound, 0u);
        EXPECT_EQ(Sound->Creates, 0);
        SysInterface().m_pSoundDll = nullptr;
        event->m_lSoundIndex = Index();
        event->m_rSound = 0xFFFFFFFFu;
        event->PlaySound();
        EXPECT_EQ(event->m_rSound, 0u);
        EXPECT_EQ(event->m_pBaseGeom, nullptr);
        EXPECT_EQ(Sound->Creates, 0);
    }

    TEST_F(AudioPlaySoundTest, PlayWithoutDllClearsOldReferenceWithoutCreatingOrTouchingSound)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        event->PlaySound();
        auto* old = Sound->SRefToPtr(event->m_rSound);
        ASSERT_NE(old, nullptr);
        const int lookups = Sound->Lookups;
        SysInterface().m_pSoundDll = nullptr;
        event->PlaySound();
        EXPECT_EQ(event->m_rSound, 0u);
        EXPECT_EQ(event->m_lSoundIndex, Index());
        EXPECT_EQ(Sound->Creates, 1);
        EXPECT_EQ(Sound->Lookups, lookups);
        EXPECT_FALSE(old->HasAutoDelete());
        EXPECT_EQ(old->m_lSoundFlags & 0x100000u, 0u);
    }

    TEST_F(AudioPlaySoundTest, PlayingZeroIndexStillStopsPreviousSound)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        event->PlaySound();
        auto* previous = Sound->SRefToPtr(event->m_rSound);
        ASSERT_NE(previous, nullptr);
        event->m_lSoundIndex = 0;
        event->PlaySound();
        EXPECT_EQ(event->m_rSound, 0u);
        EXPECT_EQ(Sound->Creates, 1);
        ExpectFade(*previous);
    }

    TEST_F(AudioPlaySoundTest, ReplacementFadesOldSoundBeforeCreatingAndRetainingNewSound)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        event->PlaySound();
        const auto oldReference = event->m_rSound;
        auto* old = Sound->SRefToPtr(oldReference);
        ASSERT_NE(old, nullptr);
        Sound->PreviousSound = oldReference;
        event->m_lSoundIndex = Index(1);
        event->PlaySound();
        ASSERT_NE(event->m_rSound, 0u);
        EXPECT_NE(event->m_rSound, oldReference);
        EXPECT_TRUE(Sound->OldAutoDeleteAtCreate);
        EXPECT_TRUE(Sound->OldFadingAtCreate);
        EXPECT_FLOAT_EQ(Sound->OldFadeRateAtCreate, 5.0f);
        ExpectFade(*old);
        auto* replacement = Sound->SRefToPtr(event->m_rSound);
        ASSERT_NE(replacement, nullptr);
        EXPECT_FALSE(replacement->HasAutoDelete());
        EXPECT_EQ(replacement->GetOrigSoundIdx(), Index(1));
        EXPECT_EQ(Sound->Creates, 2);
    }

    TEST_F(AudioPlaySoundTest, StalePreviousReferenceDoesNotPreventNewPlayback)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        event->m_rSound = 0xFFFFFFFFu;
        event->PlaySound();
        ASSERT_NE(event->m_rSound, 0u);
        EXPECT_NE(event->m_rSound, 0xFFFFFFFFu);
        auto* object = Sound->SRefToPtr(event->m_rSound);
        ASSERT_NE(object, nullptr);
        EXPECT_FALSE(object->HasAutoDelete());
    }

    TEST_F(AudioPlaySoundTest, InvalidNonzeroIndexFailsAfterStoppingOldPlayback)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        event->PlaySound();
        auto* old = Sound->SRefToPtr(event->m_rSound);
        ASSERT_NE(old, nullptr);
        event->m_lSoundIndex = sizeof(Bank) + 64;
        event->PlaySound();
        EXPECT_EQ(event->m_rSound, 0u);
        EXPECT_EQ(Sound->Creates, 2);
        ExpectFade(*old);
    }

    TEST_F(AudioPlaySoundTest, FailedOrUnresolvableGroupCreationLeavesNoReference)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        Sound->FailCreation = true;
        event->PlaySound();
        EXPECT_EQ(event->m_rSound, 0u);
        Sound->FailCreation = false;
        Sound->ReturnStale = true;
        event->PlaySound();
        EXPECT_EQ(event->m_rSound, 0u);
        EXPECT_EQ(Sound->Creates, 2);
    }

    TEST_F(AudioPlaySoundTest, FailedPostCreationLookupPreservesReturnedReferenceWithoutDereference)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        Sound->HideAfterGroupLookup = true;
        event->PlaySound();
        ASSERT_NE(event->m_rSound, 0u);
        EXPECT_EQ(event->m_rSound, Sound->LastCreated);
        EXPECT_GE(Sound->CreatedLookups, 2);
        Sound->HideAfterGroupLookup = false;
        auto* object = Sound->SRefToPtr(event->m_rSound);
        ASSERT_NE(object, nullptr);
        EXPECT_TRUE(object->HasAutoDelete());
    }

    TEST_F(AudioPlaySoundTest, CopyDataCopiesOnlyConfigurationAndDoesNotStopEitherLiveSound)
    {
        auto* source = Event();
        auto* target = Event(false);
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        OtherHost->AttachEvent(*target);
        source->m_lSoundIndex = Index();
        target->m_lSoundIndex = Index(1);
        source->PlaySound();
        target->PlaySound();
        const auto sourceSound = source->m_rSound;
        const auto targetSound = target->m_rSound;
        auto* old = Sound->SRefToPtr(targetSound);
        auto* original = Sound->SRefToPtr(sourceSound);
        ASSERT_NE(old, nullptr);
        ASSERT_NE(original, nullptr);
        source->m_msgActivate = 0x8123;
        source->m_msgDeactivate = 0xFEDC;
        source->m_TimerInterval = 1.25f;
        source->m_fTimePassed.secs = 1234;
        source->m_lRoutCases = 0x1230;
        source->m_ClassCall = 1;
        source->m_Status = ZEventBase::STATUS_Loaded;
        target->m_TimerInterval = 0.75f;
        target->m_fTimePassed.secs = 4321;
        target->m_lRoutCases = 32;
        target->m_ClassCall = 0;
        const auto targetReference = target->GetRef();
        const auto* targetInfo = target->GetRoutClassInfo();
        const auto status = target->m_Status;
        const auto lists = target->m_lEventLists;
        const auto allocSize = target->m_lEventAllocSize;
        const int lookups = Sound->Lookups;
        static_cast<ZEventBase*>(target)->CopyData(source);
        EXPECT_EQ(target->m_lSoundIndex, source->m_lSoundIndex);
        EXPECT_EQ(target->m_msgActivate, source->m_msgActivate);
        EXPECT_EQ(target->m_msgDeactivate, source->m_msgDeactivate);
        EXPECT_EQ(target->m_rSound, 0u);
        EXPECT_EQ(source->m_rSound, sourceSound);
        EXPECT_EQ(Sound->Lookups, lookups);
        EXPECT_FALSE(old->HasAutoDelete());
        EXPECT_FALSE(original->HasAutoDelete());
        EXPECT_EQ(old->m_lSoundFlags & 0x100000u, 0u);
        EXPECT_EQ(original->m_lSoundFlags & 0x100000u, 0u);
        EXPECT_FLOAT_EQ(target->m_TimerInterval, 0.75f);
        EXPECT_EQ(target->m_fTimePassed.secs, 4321);
        EXPECT_EQ(target->m_lRoutCases, 32u);
        EXPECT_EQ(target->m_ClassCall, 0);
        EXPECT_EQ(target->m_Status, status);
        EXPECT_EQ(target->m_lEventLists, lists);
        EXPECT_EQ(target->m_lEventAllocSize, allocSize);
        EXPECT_EQ(target->m_pBaseGeom, OtherHost);
        EXPECT_EQ(target->m_pScheduleEvent, nullptr);
        EXPECT_EQ(target->GetRef(), targetReference);
        EXPECT_EQ(ZEventBase::RefToPtr(targetReference), target);
        EXPECT_EQ(target->GetRoutClassInfo(), targetInfo);
    }

    TEST_F(AudioPlaySoundTest, SelfCopyResetsRuntimeReferenceWithoutStoppingSound)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        event->PlaySound();
        auto* object = Sound->SRefToPtr(event->m_rSound);
        ASSERT_NE(object, nullptr);
        const auto activate = event->m_msgActivate;
        const auto deactivate = event->m_msgDeactivate;
        event->CopyData(event);
        EXPECT_EQ(event->m_lSoundIndex, Index());
        EXPECT_EQ(event->m_msgActivate, activate);
        EXPECT_EQ(event->m_msgDeactivate, deactivate);
        EXPECT_EQ(event->m_rSound, 0u);
        EXPECT_FALSE(object->HasAutoDelete());
        EXPECT_EQ(object->m_lSoundFlags & 0x100000u, 0u);
    }

    TEST_F(AudioPlaySoundTest, CommandActivatesDeactivatesAndIgnoresUnknownMessagesAndPayload)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        int payload = 123;
        EXPECT_EQ(event->Command(Message("AudioPlaySoundTest.Unknown"), &payload), 0);
        EXPECT_EQ(Sound->Creates, 0);
        EXPECT_EQ(static_cast<ZEventBase*>(event)->Command(event->m_msgActivate, &payload), 0);
        auto* object = Sound->SRefToPtr(event->m_rSound);
        ASSERT_NE(object, nullptr);
        const auto reference = event->m_rSound;
        EXPECT_EQ(event->Command(Message("AudioPlaySoundTest.Unknown"), nullptr), 0);
        EXPECT_EQ(event->m_rSound, reference);
        EXPECT_FALSE(object->HasAutoDelete());
        EXPECT_EQ(event->Command(event->m_msgDeactivate, &payload), 0);
        EXPECT_EQ(event->m_rSound, 0u);
        ExpectFade(*object);
        EXPECT_EQ(Sound->Creates, 1);
        EXPECT_EQ(payload, 123);
    }

    TEST_F(AudioPlaySoundTest, CoincidentCommandIdsTakeActivateOnlyIncludingZero)
    {
        for (ZMSGID id : {static_cast<ZMSGID>(0x8123), static_cast<ZMSGID>(0)})
        {
            SCOPED_TRACE(id);
            auto* event = Event();
            ASSERT_NE(event, nullptr);
            event->m_lSoundIndex = Index();
            event->m_msgActivate = event->m_msgDeactivate = id;
            EXPECT_EQ(event->Command(id, nullptr), 0);
            ASSERT_NE(event->m_rSound, 0u);
            auto* object = Sound->SRefToPtr(event->m_rSound);
            ASSERT_NE(object, nullptr);
            EXPECT_FALSE(object->HasAutoDelete());
            EXPECT_EQ(object->m_lSoundFlags & 0x100000u, 0u);
            const auto oldReference = event->m_rSound;
            EXPECT_EQ(event->Command(id, nullptr), 0);
            EXPECT_NE(event->m_rSound, oldReference);
            ASSERT_NE(event->m_rSound, 0u);
            ExpectFade(*object);
            auto* replacement = Sound->SRefToPtr(event->m_rSound);
            ASSERT_NE(replacement, nullptr);
            EXPECT_FALSE(replacement->HasAutoDelete());
        }
        EXPECT_EQ(Sound->Creates, 4);
    }

    TEST_F(AudioPlaySoundTest, DistinctZeroDeactivateIdStopsRatherThanBeingIgnored)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        event->m_msgActivate = 0x8123;
        event->m_msgDeactivate = 0;
        EXPECT_EQ(event->Command(0x8123, nullptr), 0);
        auto* object = Sound->SRefToPtr(event->m_rSound);
        ASSERT_NE(object, nullptr);
        EXPECT_EQ(event->Command(0, nullptr), 0);
        EXPECT_EQ(event->m_rSound, 0u);
        ExpectFade(*object);
        EXPECT_EQ(Sound->Creates, 1);
    }

    TEST_F(AudioPlaySoundTest, InheritedDoEventRoutesCommandCaseToPlayAndStop)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        EXPECT_EQ(event->DoEvent(0x20, event->m_msgActivate, nullptr), 0);
        ASSERT_NE(event->m_rSound, 0u);
        EXPECT_EQ(event->DoEvent(0x20, event->m_msgDeactivate, nullptr), 0);
        EXPECT_EQ(event->m_rSound, 0u);
        EXPECT_EQ(Sound->Creates, 1);
    }

    TEST_F(AudioPlaySoundTest, DestructorFadesLiveSoundAndReleasesNativeEventReference)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        event->PlaySound();
        const auto reference = event->GetRef();
        const auto soundReference = event->m_rSound;
        auto* object = Sound->SRefToPtr(soundReference);
        ASSERT_NE(object, nullptr);
        DestroyEvent(event);
        EXPECT_EQ(ZEventBase::RefToPtr(reference), nullptr);
        EXPECT_EQ(Sound->SRefToPtr(soundReference), object);
        ExpectFade(*object);
    }

    TEST_F(AudioPlaySoundTest, DestructorToleratesStaleSoundAndMissingDll)
    {
        auto* stale = Event(false);
        ASSERT_NE(stale, nullptr);
        stale->m_rSound = 0xFFFFFFFFu;
        DestroyEvent(stale);
        auto* live = Event();
        ASSERT_NE(live, nullptr);
        live->m_lSoundIndex = Index();
        live->PlaySound();
        auto* object = Sound->SRefToPtr(live->m_rSound);
        ASSERT_NE(object, nullptr);
        SysInterface().m_pSoundDll = nullptr;
        DestroyEvent(live);
        EXPECT_FALSE(object->HasAutoDelete());
        EXPECT_EQ(object->m_lSoundFlags & 0x100000u, 0u);
    }

    TEST_F(AudioPlaySoundTest, LevelLoadUsesIndexThenMessageNamesAndSkipsRuntimeReference)
    {
        auto* event = Event(false);
        ASSERT_NE(event, nullptr);
        event->m_rSound = 0xFFFFFFFFu;
        event->m_TimerInterval = 0.75f;
        PlaySoundStream<false> input(ISerializerStream::CONTENT_LevelFile);
        input.Numbers = {static_cast<double>(Index(1))};
        input.Strings = {"AudioPlaySoundTest.LevelActivate", "AudioPlaySoundTest.LevelDeactivate"};
        static_cast<ZSerializable*>(event)->LoadObject(input);
        EXPECT_EQ(event->m_lSoundIndex, Index(1));
        EXPECT_EQ(event->m_msgActivate, Message("AudioPlaySoundTest.LevelActivate"));
        EXPECT_EQ(event->m_msgDeactivate, Message("AudioPlaySoundTest.LevelDeactivate"));
        EXPECT_EQ(event->m_rSound, 0xFFFFFFFFu);
        EXPECT_FLOAT_EQ(event->m_TimerInterval, 0.75f);
        EXPECT_EQ(input.NumberCursor, 1u);
        EXPECT_EQ(input.StringCursor, 2u);
        EXPECT_EQ(input.Names, (std::vector<std::string>{"<anonymous>", "<anonymous>", "<anonymous>"}));
        EXPECT_EQ(input.Types, (std::vector<ISerializerStream::EPropertyType>{
            ISerializerStream::PT_UInt32, ISerializerStream::PT_String, ISerializerStream::PT_String}));
        EXPECT_EQ(input.Footers, input.Types);
        EXPECT_EQ(Sound->Creates, 0);
    }

    TEST_F(AudioPlaySoundTest, EmptyLevelMessagesClearConstructorIdsAndZeroIndexDoesNotPlay)
    {
        auto* event = Event(false);
        ASSERT_NE(event, nullptr);
        PlaySoundStream<false> input(ISerializerStream::CONTENT_LevelFile);
        input.Numbers = {0};
        input.Strings = {"", ""};
        event->LoadObject(input);
        EXPECT_EQ(event->m_lSoundIndex, 0u);
        EXPECT_EQ(event->m_msgActivate, 0);
        EXPECT_EQ(event->m_msgDeactivate, 0);
        EXPECT_EQ(event->Command(0, nullptr), 0);
        EXPECT_EQ(event->m_rSound, 0u);
        EXPECT_EQ(Sound->Creates, 0);
    }

    TEST_F(AudioPlaySoundTest, SavedGameRoundTripIncludesBaseConfigurationIdsAndRuntimeReference)
    {
        auto* source = Event(false);
        auto* target = Event(false, "ZGEOM_Audio_PlaySound");
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        source->m_TimerInterval = 0.75f;
        source->m_fTimePassed.secs = 1234;
        source->m_lRoutCases = 32;
        source->m_ClassCall = 0;
        source->m_lSoundIndex = Index(1);
        source->m_msgActivate = 0x8123;
        source->m_msgDeactivate = 0xFEDC;
        source->m_rSound = 0xFFFFFFFFu;
        const auto targetRef = target->GetRef();
        PlaySoundStream<true> output(ISerializerStream::CONTENT_SavedGame);
        static_cast<ZSerializable*>(source)->SaveObject(output);
        EXPECT_EQ(output.Numbers, (std::vector<double>{0.75, 1234, 32, 0,
            static_cast<double>(Index(1)), 0x8123, 0xFEDC, 0xFFFFFFFFu}));
        EXPECT_TRUE(output.Strings.empty());
        EXPECT_EQ(output.Names, (std::vector<std::string>{
            "m_TimeInterval", "m_fTimePassed", "m_lRoutCases", "m_ClassCall",
            "<anonymous>", "<anonymous>", "<anonymous>", "<anonymous>"}));
        EXPECT_EQ(output.Types, (std::vector<ISerializerStream::EPropertyType>{
            ISerializerStream::PT_Float32, ISerializerStream::PT_Int32,
            ISerializerStream::PT_UInt32, ISerializerStream::PT_UInt8,
            ISerializerStream::PT_UInt32, ISerializerStream::PT_UInt16,
            ISerializerStream::PT_UInt16, ISerializerStream::PT_UInt32}));
        EXPECT_EQ(output.Footers, output.Types);
        PlaySoundStream<false> input(ISerializerStream::CONTENT_SavedGame);
        input.Numbers = output.Numbers;
        static_cast<ZSerializable*>(target)->LoadObject(input);
        EXPECT_EQ(input.NumberCursor, 8u);
        EXPECT_EQ(input.Names, output.Names);
        EXPECT_EQ(input.Types, output.Types);
        EXPECT_EQ(input.Footers, input.Types);
        EXPECT_FLOAT_EQ(target->m_TimerInterval, source->m_TimerInterval);
        EXPECT_EQ(target->m_fTimePassed.secs, source->m_fTimePassed.secs);
        EXPECT_EQ(target->m_lRoutCases, source->m_lRoutCases);
        EXPECT_EQ(target->m_ClassCall, source->m_ClassCall);
        EXPECT_EQ(target->m_lSoundIndex, source->m_lSoundIndex);
        EXPECT_EQ(target->m_msgActivate, source->m_msgActivate);
        EXPECT_EQ(target->m_msgDeactivate, source->m_msgDeactivate);
        EXPECT_EQ(target->m_rSound, source->m_rSound);
        EXPECT_EQ(target->GetRef(), targetRef);
        EXPECT_EQ(target->m_pBaseGeom, nullptr);
        EXPECT_EQ(Sound->Creates, 0);
    }

    TEST_F(AudioPlaySoundTest, SimpleRepackSkipsEntirePropertyChainInBothDirections)
    {
        auto* event = Event(false);
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        event->m_msgActivate = 0x8123;
        event->m_msgDeactivate = 0xFEDC;
        event->m_rSound = 0xFFFFFFFFu;
        PlaySoundStream<true> output(ISerializerStream::CONTENT_SimpleRepack);
        PlaySoundStream<false> input(ISerializerStream::CONTENT_SimpleRepack);
        event->SaveObject(output);
        event->LoadObject(input);
        EXPECT_TRUE(output.Names.empty());
        EXPECT_TRUE(input.Names.empty());
        EXPECT_EQ(event->m_lSoundIndex, Index());
        EXPECT_EQ(event->m_msgActivate, 0x8123);
        EXPECT_EQ(event->m_msgDeactivate, 0xFEDC);
        EXPECT_EQ(event->m_rSound, 0xFFFFFFFFu);
    }
}
