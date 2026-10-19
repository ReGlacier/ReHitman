#include <Glacier/Audio/ZAudio_PlaySound.h>
#include <Glacier/Audio/GlobalsWintel.h>
#include <Glacier/Audio/SSoundDataInfo.h>
#include <Glacier/Audio/ZDllSoundWintel.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <string>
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

        PlaySoundBank()
        {
            InfoOffset = Offset(&Info);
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
        ZAudio_PlaySound* Event(bool attach = true, const char* alias = "Audio_PlaySound")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (!event) return nullptr;
            Events.push_back(event);
            auto* result = dynamic_cast<ZAudio_PlaySound*>(event);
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
