#include <Glacier/Audio/ZAudio_AttachToGeom.h>
#include <Glacier/Audio/GlobalsWintel.h>
#include <Glacier/Audio/SSoundDataInfo.h>
#include <Glacier/Audio/ZDllSoundWintel.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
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

    static_assert(sizeof(ZAudio_AttachToGeom) == 0x34);
    static_assert(std::is_same_v<decltype(ZAudio_AttachToGeom::m_lSoundIndex), uint32_t>);
    static_assert(std::is_base_of_v<CBaseEvent<ZGEOM>, ZAudio_AttachToGeom>);
    static_assert(std::is_same_v<decltype(&ZAudio_AttachToGeom::Init), void (ZAudio_AttachToGeom::*)()>);
    static_assert(std::is_same_v<decltype(&ZAudio_AttachToGeom::Command), decltype(&ZEventBase::Command)>);
    static_assert(std::is_same_v<decltype(&ZAudio_AttachToGeom::CopyData),
        void (ZAudio_AttachToGeom::*)(const ZEventBase*)>);
    static_assert(std::is_same_v<decltype(&ZAudio_AttachToGeom::DoEvent), decltype(&ZBaseConRout::DoEvent)>);
    static_assert(std::is_same_v<decltype(&ZAudio_AttachToGeom::LoadObject), decltype(&ZBaseConRout::LoadObject)>);
    static_assert(std::is_same_v<decltype(&ZAudio_AttachToGeom::SaveObject), decltype(&ZBaseConRout::SaveObject)>);

    struct AttachSoundBank
    {
        uint32_t InfoOffset{};
        SSoundDataInfo Info{};
        SSound Sounds[2]{};
        SWave Waves[2]{};

        AttachSoundBank()
        {
            InfoOffset = Offset(&Info);
            for (int i = 0; i < 2; ++i)
            {
                Sounds[i].m_lWaveOffset = Offset(&Waves[i]);
                auto* bytes = reinterpret_cast<unsigned char*>(&Sounds[i]);
                bytes[0x26] = ZSoundObject::SOURCE_3D;
                bytes[0x27] = 100;
                bytes[0x28] = bytes[0x29] = bytes[0x2A] = 0;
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

    // Wintel destruction closes these globals even without a synthesizer.
    class AttachSoundAudioEvents
    {
    public:
        AttachSoundAudioEvents()
            : FrameReady(g_hFrameReady), EngineReady(g_hSoundEngineReady), Processed(g_hCmdFrameProcessed)
        {
            g_hFrameReady = g_hSoundEngineReady = g_hCmdFrameProcessed = nullptr;
        }
        ~AttachSoundAudioEvents()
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

    class AttachSoundDll final : public ZDllSoundWintel
    {
    public:
        ZREF AddSound3d(ZGEOM* owner, int index, float* direction, float* position) override
        {
            ++Creates;
            Owner = owner;
            Index = index;
            // Init passes stack temporaries: capture values, never retain their addresses.
            for (int i = 0; i < 9; ++i) Direction[i] = direction[i];
            for (int i = 0; i < 3; ++i) Position[i] = position[i];
            LastCreated = FailCreation ? 0 : ZDllSound::AddSound3d(owner, index, direction, position);
            return LastCreated;
        }
        ZSoundObject* SRefToPtr(ZREF reference) override
        {
            ++Lookups;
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
        float Direction[9]{};
        float Position[3]{};
        ZREF LastCreated = 0;
        bool FailCreation = false;
    };

    class AttachSoundInput : public IInputSerializerStream
    {
    public:
        bool Visit(ISerializerVisitor*) override { return true; }
    };

    // Transport only; production SaveObject/LoadObject traverse the RTP chain.
    template <bool Saving>
    class AttachSoundStream final : public std::conditional_t<Saving, IOutputSerializerStream, AttachSoundInput>
    {
    public:
        explicit AttachSoundStream(ISerializerStream::EContent content)
        {
            this->m_Type = ISerializerStream::TYPE_TagsAndDictionary;
            this->m_Content = content;
        }
        ~AttachSoundStream() override { this->End(); }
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
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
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
        std::vector<std::string> Names;
        std::vector<ISerializerStream::EPropertyType> Types;
        std::vector<ISerializerStream::EPropertyType> Footers;
        size_t NumberCursor = 0;
    };

    class AudioAttachToGeomTest : public Tests::EngineFixture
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
            Room = MakeGeom<ZROOM>("attach sound room");
            Ancestor = MakeGeom<ZGROUP>("attach sound ancestor");
            Parent = MakeGeom<ZGROUP>("attach sound parent");
            Host = MakeGeom<ZSTDOBJ>("attach sound owner");
            ASSERT_NE(Room, nullptr);
            ASSERT_NE(Ancestor, nullptr);
            ASSERT_NE(Parent, nullptr);
            ASSERT_NE(Host, nullptr);
            // Avoid renderer registration, but retain real factory ancestor/type flags.
            Ancestor->BaseGeom()->SetParent(Room->BaseGeom());
            Parent->BaseGeom()->SetParent(Ancestor->BaseGeom());
            Host->BaseGeom()->SetParent(Parent->BaseGeom());
            ASSERT_TRUE(Room->BaseGeom()->IsDerivedFrom<ZROOM>());
            ASSERT_FALSE(Parent->BaseGeom()->IsDerivedFrom<ZROOM>());
            ASSERT_EQ(Host->BaseGeom()->ParentGroup(), Parent);
            ASSERT_EQ(Parent->BaseGeom()->GetOwnerRoom(), Room);
            PreviousSoundDll = SysInterface().m_pSoundDll;
            Sound = ZUniMemory::New<AttachSoundDll>();
            SysInterface().m_pSoundDll = Sound;
            Sound->m_ObjectManager.Initialize();
            ASSERT_TRUE(Sound->InstallSounds(reinterpret_cast<char*>(&Bank), sizeof(Bank)));
        }

        void TearDown() override
        {
            SysInterface().m_pSoundDll = Sound;
            for (auto* event : Events)
                if (event) event->Delete();
            if (Sound)
            {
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
            }
            SysInterface().m_pSoundDll = PreviousSoundDll;
            for (auto* geom : Geoms)
            {
                geom->BaseGeom()->SetParent(nullptr);
                if (geom->IsDerivedFrom<ZGROUP>())
                {
                    auto* group = static_cast<ZGROUP*>(geom);
                    group->m_pGroupFirst = group->m_pGroupLast = nullptr;
                    group->m_NrAttachGeom = 0;
                }
            }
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

        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = EngineData().m_pGeomBuffer->AllocGeom(name, T::m_TypeId, nullptr);
            if (!base) return nullptr;
            auto* geom = static_cast<T*>(base->GetGeom());
            Geoms.push_back(geom);
            base->m_mMat.Reset();
            base->m_vPos = {0.0f, 0.0f, 0.0f};
            if constexpr (std::is_base_of_v<ZGROUP, T>)
            {
                geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
                geom->m_NrAttachGeom = 0;
            }
            return geom;
        }
        ZAudio_AttachToGeom* Event(bool attach = true, const char* alias = "Audio_AttachToGeom")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (!event) return nullptr;
            Events.push_back(event);
            auto* result = dynamic_cast<ZAudio_AttachToGeom*>(event);
            if (result && attach) Host->AttachEvent(*result);
            return result;
        }
        void DestroyEvent(ZAudio_AttachToGeom* event)
        {
            for (auto*& owned : Events)
                if (owned == event) owned = nullptr;
            event->Delete();
        }
        uint32_t Index(int which = 0) const { return Bank.Offset(&Bank.Sounds[which]); }

        AttachSoundBank Bank;
        AttachSoundDll* Sound = nullptr;
        ZROOM* Room = nullptr;
        ZGROUP* Ancestor = nullptr;
        ZGROUP* Parent = nullptr;
        ZSTDOBJ* Host = nullptr;

    private:
        AttachSoundAudioEvents AudioEvents;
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

    TEST_F(AudioAttachToGeomTest, FactoryAliasesHavePcMetadataAndZeroInitializedIndex)
    {
        for (const char* alias : {"Audio_AttachToGeom", "ZGEOM_Audio_AttachToGeom"})
        {
            SCOPED_TRACE(alias);
            const auto* registration = ZBaseConRout::GetFactory().Find(alias);
            ASSERT_NE(registration, nullptr);
            EXPECT_STREQ(registration->ClassInfoName(), "ZGEOM_Audio_AttachToGeom");
            EXPECT_STREQ(registration->RoutName(), "Audio_AttachToGeom");
            EXPECT_STREQ(registration->m_szGeomName, "ZGEOM");
            EXPECT_EQ(registration->Size(), 52u);
            EXPECT_EQ(registration->RoutCases(), 32u);
            EXPECT_EQ(registration->m_lPrio, 0);
            auto* event = Event(false, alias);
            ASSERT_NE(event, nullptr);
            EXPECT_STREQ(event->EventName(), "Audio_AttachToGeom");
            EXPECT_EQ(event->GetRoutClassInfo(), registration);
            EXPECT_EQ(event->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_EQ(event->m_lRoutCases, 32u);
            EXPECT_EQ(event->m_lEventAllocSize, 13u);
            EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
            EXPECT_EQ(event->m_lSoundIndex, 0u);
            EXPECT_EQ(event->m_pBaseGeom, nullptr);
        }
        EXPECT_EQ(Sound->Creates, 0);
    }

    TEST_F(AudioAttachToGeomTest, PropertiesContainOnlyAnonymousFilteredUintAtSerializableRelativeOffset)
    {
        auto* event = Event(false);
        ASSERT_NE(event, nullptr);
        const auto& info = event->GetProperties();
        EXPECT_EQ(&info, &ZAudio_AttachToGeom::Info);
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        auto* index = reinterpret_cast<RTP::ZDataProperty<uint32_t>*>(info.First);
        ASSERT_NE(index, nullptr);
        EXPECT_EQ(index->m_VirtualTable, &RTP::VirtualTables::Data_uint);
        EXPECT_EQ(index->m_Node.m_Name, nullptr);
        EXPECT_EQ(index->m_Node.m_Filter, 3u);
        EXPECT_EQ(index->m_Node.m_Next, nullptr);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(index->m_Offset), 0x2Cu);
        auto* serializable = reinterpret_cast<unsigned char*>(static_cast<ZSerializableBase*>(event));
        EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(index->m_Offset),
            reinterpret_cast<unsigned char*>(&event->m_lSoundIndex));
    }

    TEST_F(AudioAttachToGeomTest, LevelLoadReadsOnlySoundIndexWithoutPlaying)
    {
        auto* event = Event(false);
        ASSERT_NE(event, nullptr);
        event->m_TimerInterval = 0.75f;
        AttachSoundStream<false> input(ISerializerStream::CONTENT_LevelFile);
        input.Numbers = {static_cast<double>(Index(1))};
        static_cast<ZSerializable*>(event)->LoadObject(input);
        EXPECT_EQ(event->m_lSoundIndex, Index(1));
        EXPECT_FLOAT_EQ(event->m_TimerInterval, 0.75f);
        EXPECT_EQ(input.NumberCursor, 1u);
        EXPECT_EQ(input.Names, (std::vector<std::string>{"<anonymous>"}));
        EXPECT_EQ(input.Types, (std::vector<ISerializerStream::EPropertyType>{ISerializerStream::PT_UInt32}));
        EXPECT_EQ(input.Footers, input.Types);
        EXPECT_EQ(Sound->Creates, 0);
    }

    TEST_F(AudioAttachToGeomTest, SavedGameRoundTripPreservesBaseConfigurationAndUnsignedIndex)
    {
        auto* source = Event(false);
        auto* target = Event(false, "ZGEOM_Audio_AttachToGeom");
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        source->m_TimerInterval = 0.75f;
        source->m_fTimePassed.secs = 1234;
        source->m_lRoutCases = 32;
        source->m_ClassCall = 0;
        source->m_lSoundIndex = 0xFEDCBA98u;
        const auto targetRef = target->GetRef();
        AttachSoundStream<true> output(ISerializerStream::CONTENT_SavedGame);
        static_cast<ZSerializable*>(source)->SaveObject(output);
        EXPECT_EQ(output.Numbers, (std::vector<double>{0.75, 1234, 32, 0, 0xFEDCBA98u}));
        EXPECT_EQ(output.Names, (std::vector<std::string>{
            "m_TimeInterval", "m_fTimePassed", "m_lRoutCases", "m_ClassCall", "<anonymous>"}));
        EXPECT_EQ(output.Types, (std::vector<ISerializerStream::EPropertyType>{
            ISerializerStream::PT_Float32, ISerializerStream::PT_Int32,
            ISerializerStream::PT_UInt32, ISerializerStream::PT_UInt8, ISerializerStream::PT_UInt32}));
        EXPECT_EQ(output.Footers, output.Types);
        AttachSoundStream<false> input(ISerializerStream::CONTENT_SavedGame);
        input.Numbers = output.Numbers;
        static_cast<ZSerializable*>(target)->LoadObject(input);
        EXPECT_EQ(input.NumberCursor, 5u);
        EXPECT_EQ(input.Names, output.Names);
        EXPECT_EQ(input.Types, output.Types);
        EXPECT_EQ(input.Footers, input.Types);
        EXPECT_FLOAT_EQ(target->m_TimerInterval, source->m_TimerInterval);
        EXPECT_EQ(target->m_fTimePassed.secs, source->m_fTimePassed.secs);
        EXPECT_EQ(target->m_lRoutCases, source->m_lRoutCases);
        EXPECT_EQ(target->m_ClassCall, source->m_ClassCall);
        EXPECT_EQ(target->m_lSoundIndex, source->m_lSoundIndex);
        EXPECT_EQ(target->GetRef(), targetRef);
        EXPECT_EQ(target->m_pBaseGeom, nullptr);
        EXPECT_EQ(Sound->Creates, 0);
    }

    TEST_F(AudioAttachToGeomTest, CopyDataCopiesOnlySoundIndexAndSupportsSelfCopy)
    {
        auto* source = Event(false);
        auto* target = Event();
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        source->m_lSoundIndex = 0xFEDCBA98u;
        source->m_TimerInterval = 5.0f;
        target->m_TimerInterval = 0.75f;
        const auto targetRef = target->GetRef();
        ZEventBase* base = target;
        base->CopyData(source);
        EXPECT_EQ(target->m_lSoundIndex, source->m_lSoundIndex);
        EXPECT_FLOAT_EQ(target->m_TimerInterval, 0.75f);
        EXPECT_EQ(target->m_pBaseGeom, Host);
        EXPECT_EQ(target->GetRef(), targetRef);
        base->CopyData(target);
        EXPECT_EQ(target->m_lSoundIndex, 0xFEDCBA98u);
        EXPECT_EQ(Sound->Creates, 0);
    }

    TEST_F(AudioAttachToGeomTest, MissingDllShortCircuitsBeforeOwnerLookupEvenWithNonzeroIndex)
    {
        auto* event = Event(false);
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        SysInterface().m_pSoundDll = nullptr;
        event->Init();
        EXPECT_EQ(event->m_lSoundIndex, Index());
        EXPECT_EQ(event->m_pBaseGeom, nullptr);
        EXPECT_EQ(Sound->Creates, 0);
        EXPECT_EQ(Sound->Lookups, 0);
        EXPECT_EQ(Sound->AudioEvents, 0);
    }

    TEST_F(AudioAttachToGeomTest, ZeroIndexShortCircuitsBeforeOwnerLookupWithDllPresent)
    {
        auto* event = Event(false);
        ASSERT_NE(event, nullptr);
        event->Init();
        EXPECT_EQ(event->m_pBaseGeom, nullptr);
        EXPECT_EQ(Sound->Creates, 0);
        EXPECT_EQ(Sound->Lookups, 0);
        EXPECT_EQ(Sound->AudioEvents, 0);
    }

    TEST_F(AudioAttachToGeomTest, InitCreatesSoundOnActualAncestorRoomUsingOwnerRootTransform)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index(1);
        Ancestor->BaseGeom()->m_vPos = {100.0f, 200.0f, 300.0f};
        Parent->BaseGeom()->m_vPos = {10.0f, 20.0f, 30.0f};
        Parent->BaseGeom()->m_mMat.data[6] = -1.0f;
        Parent->BaseGeom()->m_mMat.data[4] = -1.0f;
        Host->BaseGeom()->m_vPos = {1.0f, 2.0f, 3.0f};
        Host->BaseGeom()->m_mMat.data[4] = -1.0f;
        Host->BaseGeom()->m_mMat.data[2] = -1.0f;
        ZMat3x3 expectedMat;
        expectedMat.Reset();
        ZVector3 expectedPos{0.0f, 0.0f, 0.0f};
        Host->GetRootMatPos(expectedMat, expectedPos);
        ASSERT_EQ(Parent->BaseGeom()->GetOwnerRoom(), Room);
        ASSERT_NE(static_cast<ZGROUP*>(Room), Parent);
        event->Init();
        ASSERT_EQ(Sound->Creates, 1);
        EXPECT_EQ(Sound->Owner, Room);
        EXPECT_EQ(Sound->Index, static_cast<int>(Index(1)));
        for (int i = 0; i < 9; ++i) EXPECT_FLOAT_EQ(Sound->Direction[i], expectedMat.data[i]);
        for (int i = 0; i < 3; ++i) EXPECT_FLOAT_EQ(Sound->Position[i], expectedPos.Get()[i]);
        EXPECT_FLOAT_EQ(Sound->Position[0], 109.0f);
        EXPECT_FLOAT_EQ(Sound->Position[1], 218.0f);
        EXPECT_FLOAT_EQ(Sound->Position[2], 333.0f);
        EXPECT_FLOAT_EQ(Sound->Direction[6], -1.0f);
        EXPECT_FLOAT_EQ(Sound->Direction[4], 1.0f);
        EXPECT_FLOAT_EQ(Sound->Direction[2], -1.0f);
        EXPECT_EQ(Sound->AudioEvents, 0);
        auto* object = Sound->ZDllSound::SRefToPtr(Sound->LastCreated);
        ASSERT_NE(object, nullptr);
        EXPECT_TRUE(object->HasAutoDelete());
        EXPECT_EQ(object->m_lSoundFlags & 0x100000u, 0u);
        EXPECT_EQ(object->m_rParent, Room->GetRef());
        EXPECT_FLOAT_EQ(object->GetMinDistance(), Bank.Sounds[1].m_fMinDist * 100.0f);
    }

    TEST_F(AudioAttachToGeomTest, IdentityOwnerTransformPassesInitializedIdentityAndZeroPosition)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        event->Init();
        ASSERT_EQ(Sound->Creates, 1);
        ZMat3x3 identity;
        identity.Reset();
        for (int i = 0; i < 9; ++i)
            EXPECT_FLOAT_EQ(Sound->Direction[i], identity.data[i]);
        for (float value : Sound->Position) EXPECT_FLOAT_EQ(value, 0.0f);
        EXPECT_EQ(Sound->Owner, Room);
    }

    TEST_F(AudioAttachToGeomTest, RepeatedInitAddsIndependentSoundAndDeletionDoesNotStopEither)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        event->Init();
        const auto firstRef = Sound->LastCreated;
        auto* first = Sound->ZDllSound::SRefToPtr(firstRef);
        ASSERT_NE(first, nullptr);
        const auto firstFlags = first->m_lSoundFlags;
        const auto firstFadeInterval = first->m_fFadeInterval;
        const auto firstFadeDestination = first->m_fFadeDestination;
        event->m_lSoundIndex = Index(1);
        event->Init();
        ASSERT_EQ(Sound->Creates, 2);
        const auto secondRef = Sound->LastCreated;
        ASSERT_NE(secondRef, firstRef);
        auto* second = Sound->ZDllSound::SRefToPtr(secondRef);
        ASSERT_NE(second, nullptr);
        EXPECT_EQ(Sound->ZDllSound::SRefToPtr(firstRef), first);
        EXPECT_EQ(first->m_lSoundFlags, firstFlags);
        EXPECT_FLOAT_EQ(first->m_fFadeInterval, firstFadeInterval);
        EXPECT_FLOAT_EQ(first->m_fFadeDestination, firstFadeDestination);
        EXPECT_TRUE(first->HasAutoDelete());
        EXPECT_TRUE(second->HasAutoDelete());
        EXPECT_EQ(second->m_lSoundFlags & 0x100000u, 0u);
        const auto secondFlags = second->m_lSoundFlags;
        const int lookups = Sound->Lookups;
        DestroyEvent(event);
        EXPECT_EQ(Sound->Lookups, lookups);
        EXPECT_EQ(Sound->Creates, 2);
        EXPECT_EQ(Sound->ZDllSound::SRefToPtr(firstRef), first);
        EXPECT_EQ(Sound->ZDllSound::SRefToPtr(secondRef), second);
        EXPECT_EQ(first->m_lSoundFlags, firstFlags);
        EXPECT_EQ(second->m_lSoundFlags, secondFlags);
        EXPECT_EQ(Sound->AudioEvents, 0);
    }

    TEST_F(AudioAttachToGeomTest, FailedCreationDoesNotStopExistingSoundAndNextInitCanRetry)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_lSoundIndex = Index();
        event->Init();
        const auto previousRef = Sound->LastCreated;
        auto* previous = Sound->ZDllSound::SRefToPtr(previousRef);
        ASSERT_NE(previous, nullptr);
        const auto previousFlags = previous->m_lSoundFlags;
        const auto previousFadeInterval = previous->m_fFadeInterval;
        Sound->FailCreation = true;
        const int lookups = Sound->Lookups;
        event->Init();
        EXPECT_EQ(Sound->Creates, 2);
        EXPECT_EQ(Sound->LastCreated, 0u);
        EXPECT_EQ(Sound->Lookups, lookups);
        EXPECT_EQ(event->m_lSoundIndex, Index());
        EXPECT_EQ(event->m_pBaseGeom, Host);
        EXPECT_EQ(Sound->ZDllSound::SRefToPtr(previousRef), previous);
        EXPECT_EQ(previous->m_lSoundFlags, previousFlags);
        EXPECT_FLOAT_EQ(previous->m_fFadeInterval, previousFadeInterval);
        EXPECT_EQ(Sound->AudioEvents, 0);
        Sound->FailCreation = false;
        event->Init();
        EXPECT_EQ(Sound->Creates, 3);
        EXPECT_NE(Sound->LastCreated, 0u);
        EXPECT_NE(Sound->LastCreated, previousRef);
        EXPECT_EQ(Sound->ZDllSound::SRefToPtr(previousRef), previous);
        EXPECT_EQ(previous->m_lSoundFlags, previousFlags);
    }
}
