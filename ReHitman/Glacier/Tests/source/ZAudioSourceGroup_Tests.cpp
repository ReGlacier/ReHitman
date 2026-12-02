#include <Glacier/Audio/ZAudioSourceGroup.h>
#include <Glacier/Audio/GlobalsWintel.h>
#include <Glacier/Audio/ZDllSoundWintel.h>
#include <Glacier/Audio/ZSoundObject.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZSNDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ZPackedInput.h>
#include <Glacier/Serializer/ZPackedOutput.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;

    static_assert(sizeof(void*) == 4);
    static_assert(sizeof(CBaseEvent<ZSNDOBJ>) == 0x30);
    static_assert(sizeof(ZAudioSourceGroup) == 0x50);
    static_assert(alignof(ZAudioSourceGroup) == 4);
    static_assert(std::is_convertible_v<ZAudioSourceGroup*, CBaseEvent<ZSNDOBJ>*>);
    static_assert(std::is_same_v<decltype(ZAudioSourceGroup::m_bGroupSources), bool>);
    static_assert(std::is_same_v<decltype(ZAudioSourceGroup::m_SourceGeoms), REFTAB>);
    static_assert(offsetof(ZAudioSourceGroup, m_Ref) == 0x0C);
    static_assert(offsetof(ZAudioSourceGroup, m_TimerInterval) == 0x10);
    static_assert(offsetof(ZAudioSourceGroup, m_fTimePassed) == 0x14);
    static_assert(offsetof(ZAudioSourceGroup, m_lRoutCases) == 0x18);
    static_assert(offsetof(ZAudioSourceGroup, m_lEventLists) == 0x1C);
    static_assert(offsetof(ZAudioSourceGroup, m_ClassCall) == 0x20);
    static_assert(offsetof(ZAudioSourceGroup, m_Status) == 0x21);
    static_assert(offsetof(ZAudioSourceGroup, m_lEventAllocSize) == 0x22);
    static_assert(offsetof(ZAudioSourceGroup, m_pBaseGeom) == 0x24);
    static_assert(offsetof(ZAudioSourceGroup, m_pScheduleEvent) == 0x28);
    static_assert(offsetof(ZAudioSourceGroup, m_pRoutClassInfo) == 0x2C);
    static_assert(offsetof(ZAudioSourceGroup, m_bGroupSources) == 0x30);
    static_assert(offsetof(ZAudioSourceGroup, m_SourceGeoms) == 0x34);
    static_assert(sizeof(REFTAB) == 0x1C);
    static_assert(std::is_same_v<decltype(&ZAudioSourceGroup::Init), void (ZAudioSourceGroup::*)()>);
    static_assert(std::is_same_v<decltype(&ZAudioSourceGroup::CopyData),
        void (ZAudioSourceGroup::*)(const ZEventBase*)>);
    static_assert(std::is_same_v<decltype(&ZAudioSourceGroup::GetProperties),
        const RTP::ZPropertyInfo& (ZAudioSourceGroup::*)() const>);

#define CHECK_GROUP_INHERITED_SLOT(Member) \
    static_assert(std::is_same_v<decltype(&ZAudioSourceGroup::Member), decltype(&ZBaseConRout::Member)>);
    CHECK_GROUP_INHERITED_SLOT(PreSave)
    CHECK_GROUP_INHERITED_SLOT(PostSave)
    CHECK_GROUP_INHERITED_SLOT(PreLoad)
    CHECK_GROUP_INHERITED_SLOT(PostLoad)
    CHECK_GROUP_INHERITED_SLOT(PostProcess)
    CHECK_GROUP_INHERITED_SLOT(LoadSave)
    CHECK_GROUP_INHERITED_SLOT(LoadObject)
    CHECK_GROUP_INHERITED_SLOT(SaveObject)
    CHECK_GROUP_INHERITED_SLOT(ExchangeObject)
    CHECK_GROUP_INHERITED_SLOT(SetToDefault)
    CHECK_GROUP_INHERITED_SLOT(GetTypeID)
    CHECK_GROUP_INHERITED_SLOT(GetEventPriority)
    CHECK_GROUP_INHERITED_SLOT(Init2)
    CHECK_GROUP_INHERITED_SLOT(PostInit)
    CHECK_GROUP_INHERITED_SLOT(PostInit2)
    CHECK_GROUP_INHERITED_SLOT(EventName)
    CHECK_GROUP_INHERITED_SLOT(ExpandBounds)
    CHECK_GROUP_INHERITED_SLOT(PreSaveGame)
    CHECK_GROUP_INHERITED_SLOT(RegisterInstance)
    CHECK_GROUP_INHERITED_SLOT(CheckPointSave)
    CHECK_GROUP_INHERITED_SLOT(CheckPointLoad)
    CHECK_GROUP_INHERITED_SLOT(Reset)
    CHECK_GROUP_INHERITED_SLOT(TimeUpdate)
    CHECK_GROUP_INHERITED_SLOT(FrameUpdate)
    CHECK_GROUP_INHERITED_SLOT(Command)
    CHECK_GROUP_INHERITED_SLOT(DoEvent)
    CHECK_GROUP_INHERITED_SLOT(End)
    CHECK_GROUP_INHERITED_SLOT(EditorCommand)
    CHECK_GROUP_INHERITED_SLOT(Remove)
    CHECK_GROUP_INHERITED_SLOT(SchedUpdate)
    CHECK_GROUP_INHERITED_SLOT(InitBaseConRout)
    CHECK_GROUP_INHERITED_SLOT(UnknownCommand)
#undef CHECK_GROUP_INHERITED_SLOT

    class GroupAudioHandles
    {
    public:
        GroupAudioHandles()
            : FrameReady(g_hFrameReady), EngineReady(g_hSoundEngineReady), Processed(g_hCmdFrameProcessed)
        {
            g_hFrameReady = g_hSoundEngineReady = g_hCmdFrameProcessed = nullptr;
        }
        ~GroupAudioHandles()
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

    // Observe the virtual DLL boundary, retaining production GroupSounds and ZRefAlloc.
    class GroupSoundDll final : public ZDllSoundWintel
    {
    public:
        struct ChainCall { uint32_t Previous; ZREF Reference; uint32_t Result; uint32_t Flags; };
        ZSoundObject* AllocateObject() override
        {
            ++Allocations;
            return ZDllSound::AllocateObject();
        }
        ZSoundObject* SRefToPtr(ZREF reference) override
        {
            Lookups.push_back(reference);
            return ZDllSound::SRefToPtr(reference);
        }
        ZREF SPtrToRef(ZSoundObject* object) override
        {
            Conversions.push_back(object);
            return object == MapToZero ? 0 : ZDllSound::SPtrToRef(object);
        }
        uint32_t AddToRefChain(uint32_t previous, ZREF reference) override
        {
            auto* object = ZDllSound::SRefToPtr(reference);
            const auto flags = object ? object->m_lSoundFlags : 0;
            const auto result = ZDllSound::AddToRefChain(previous, reference);
            Chains.push_back({previous, reference, result, flags});
            return result;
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
        ZSoundObject* MapToZero = nullptr;
        std::vector<ZREF> Lookups;
        std::vector<ZSoundObject*> Conversions;
        std::vector<ChainCall> Chains;
    };

    std::vector<ZREF> Values(const REFTAB& table)
    {
        std::vector<ZREF> values;
        RefRun run;
        table.RunInitNxtRef(&run);
        for (auto reference = table.RunNxtRef(&run); run; reference = table.RunNxtRef(&run))
            values.push_back(reference);
        return values;
    }

    struct GroupMemoryOutput final : IOutputStream
    {
        std::vector<char> Bytes;
        uint32_t Write(const void* data, uint32_t size) override
        {
            const auto* bytes = static_cast<const char*>(data);
            Bytes.insert(Bytes.end(), bytes, bytes + size);
            return size;
        }
    };

    struct GroupMemoryInput final : ZInputStreamBase
    {
        explicit GroupMemoryInput(const std::vector<char>& bytes) : Bytes(bytes) { m_ChangeEndianness = false; }
        uint32_t ReadRaw(char* data, uint32_t size) override
        {
            if (size > Bytes.size() - Offset)
            {
                ADD_FAILURE() << "Audio source group packed input overrun";
                return 0;
            }
            if (size) std::memcpy(data, Bytes.data() + Offset, size);
            Offset += size;
            return size;
        }
        uint32_t ReadChangeEndianness(char* data, uint32_t size, uint32_t mask) override
        {
            if (size > Bytes.size() - Offset)
            {
                ADD_FAILURE() << "Audio source group packed input overrun";
                return 0;
            }
            for (uint32_t i = 0; i < size; ++i) data[i ^ mask] = Bytes[Offset++];
            return size;
        }
        const std::vector<char>& Bytes;
        size_t Offset = 0;
    };

    struct EndGroupInput
    {
        ZPackedInput& Input;
        ~EndGroupInput() { Input.End(); }
    };

    template <typename T> void AppendGroupBytes(std::vector<char>& bytes, T value)
    {
        const auto* raw = reinterpret_cast<const char*>(&value);
        bytes.insert(bytes.end(), raw, raw + sizeof(value));
    }

    class AudioSourceGroupTest : public Tests::EngineFixture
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
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 8, 16384, 4096, 8192);
            Sound = ZUniMemory::New<GroupSoundDll>();
            SysInterface().m_pSoundDll = Sound;
            Sound->m_ObjectManager.Initialize();
            First = Sound->AllocateObject();
            Second = Sound->AllocateObject();
            ASSERT_NE(First, nullptr);
            ASSERT_NE(Second, nullptr);
            Sound->Allocations = 0;
            Host = MakeSource("source group first", First);
            Other = MakeSource("source group second", Second);
            ASSERT_NE(Host, nullptr);
            ASSERT_NE(Other, nullptr);
        }
        void TearDown() override
        {
            SysInterface().m_pSoundDll = Sound;
            for (auto* event : Events)
                if (event) event->Delete();
            for (auto* geom : Geoms) geom->m_rZSoundRef = 0;
            if (Sound)
            {
                auto* pool = Sound->m_ObjectManager.m_pObjects;
                if (pool)
                {
                    // Clear chain ownership before pool cleanup, including duplicate members.
                    for (int i = 0; i < 511; ++i)
                    {
                        if (!pool[i].m_lKey) continue;
                        pool[i].m_lChainIdxGroup = 0;
                        pool[i].m_rGeomRef = 0;
                    }
                    Sound->m_AllocRef.Initialize();
                    for (int i = 0; i < 511; ++i)
                        if (pool[i].m_lKey) ZSoundObject::DestroyAndRelease(&pool[i]);
                }
                ZUniMemory::Delete(Sound);
            }
            SysInterface().m_pSoundDll = PreviousSound;
            for (auto it = Geoms.rbegin(); it != Geoms.rend(); ++it) (*it)->Delete();
            EngineFixture::TearDown();

            g_pGameData = PreviousGame;
            for (const auto& saved : ResolverIds) saved.Resolver->m_MessageID = saved.Id;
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
        ZSNDOBJ* MakeSource(const char* name, ZSoundObject* sound = nullptr)
        {
            auto* base = EngineData().m_pGeomBuffer->AllocGeom(name, ZSNDOBJ::m_TypeId, nullptr);
            if (!base) return nullptr;
            auto* geom = static_cast<ZSNDOBJ*>(base->GetGeom());
            Geoms.push_back(geom);
            base->m_mMat.Reset();
            base->m_vPos = {0.0f, 0.0f, 0.0f};
            geom->m_rZSoundRef = sound ? sound->m_lKey : 0;
            return geom;
        }
        ZAudioSourceGroup* Event(bool attach = false, const char* alias = "Audio_GroupSources")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (!event) return nullptr;
            Events.push_back(event);
            auto* result = dynamic_cast<ZAudioSourceGroup*>(event);
            if (result)
            {
                // The PC constructor deliberately leaves this serialized byte untouched.
                result->m_bGroupSources = false;
                if (attach) Host->AttachEvent(*result);
            }
            return result;
        }
        void DestroyEvent(ZAudioSourceGroup* event)
        {
            for (auto*& owned : Events)
                if (owned == event) owned = nullptr;
            event->Delete();
        }
        void ExpectNoPlayback()
        {
            EXPECT_EQ(Sound->Allocations, 0);
            EXPECT_EQ(Sound->Creates, 0);
            EXPECT_EQ(Sound->Starts, 0);
            EXPECT_EQ(Sound->Stops, 0);
            EXPECT_EQ(Sound->AudioEvents, 0);
        }
        void ExpectGroupCalls(const std::vector<ZREF>& references)
        {
            ASSERT_EQ(Sound->Chains.size(), references.size());
            uint32_t previous = 0;
            for (size_t i = 0; i < references.size(); ++i)
            {
                SCOPED_TRACE(i);
                const auto& call = Sound->Chains[i];
                EXPECT_EQ(call.Previous, previous);
                EXPECT_EQ(call.Reference, references[i]);
                EXPECT_NE(call.Flags & 0x800000u, 0u);
                EXPECT_NE(call.Result, 0u);
                previous = call.Result;
            }
            EXPECT_EQ(Sound->m_AllocRef.GetChainLength(previous), references.size());
            ExpectNoPlayback();
        }
        void CheckBoolDoesNotGate(bool value)
        {
            auto* event = Event();
            ASSERT_NE(event, nullptr);
            event->m_bGroupSources = value;
            event->m_SourceGeoms.Add(Other->GetRef());
            event->m_SourceGeoms.Add(Host->GetRef());
            const auto status = event->m_Status;
            const auto lists = event->m_lEventLists;
            static_cast<ZEventBase*>(event)->Init();
            EXPECT_EQ(Sound->Lookups, (std::vector<ZREF>{
                Second->m_lKey, First->m_lKey, Second->m_lKey, First->m_lKey}));
            EXPECT_EQ(Sound->Conversions, (std::vector<ZSoundObject*>{Second, First}));
            ExpectGroupCalls({Second->m_lKey, First->m_lKey});
            EXPECT_EQ(First->m_lChainIdxGroup, Second->m_lChainIdxGroup);
            EXPECT_EQ(event->m_bGroupSources, value);
            EXPECT_EQ(event->m_Status, status);
            EXPECT_EQ(event->m_lEventLists, lists);
            EXPECT_EQ(event->m_pBaseGeom, nullptr);
            EXPECT_EQ(Values(event->m_SourceGeoms), (std::vector<ZREF>{Other->GetRef(), Host->GetRef()}));
        }

        GroupSoundDll* Sound = nullptr;
        ZSoundObject* First = nullptr;
        ZSoundObject* Second = nullptr;
        ZSNDOBJ* Host = nullptr;
        ZSNDOBJ* Other = nullptr;
    private:
        GroupAudioHandles AudioHandles;
        std::vector<ZBaseConRout*> Events;
        std::vector<ZSNDOBJ*> Geoms;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> ResolverIds;

        decltype(g_pGameData) PreviousGame = nullptr;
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
    };

    TEST_F(AudioSourceGroupTest, PlacementConstructorPreservesBothValidBoolRepresentations)
    {
        const auto* registration = ZBaseConRout::GetFactory().Find("Audio_GroupSources");
        ASSERT_NE(registration, nullptr);
        for (const unsigned char value : {0u, 1u})
        {
            SCOPED_TRACE(static_cast<unsigned>(value));
            // Deliberate placement construction tests writes hidden by zero-filled allocators.
            alignas(ZAudioSourceGroup) unsigned char storage[sizeof(ZAudioSourceGroup)];
            std::memset(storage, 0xA5, sizeof(storage));
            storage[0x30] = value;
            auto* event = znew_placement(reinterpret_cast<ZAudioSourceGroup*>(storage));
            event->InitBaseConRout(registration);
            EXPECT_EQ(storage[0x30], value);
            EXPECT_EQ(event->m_SourceGeoms.PoolSize(), 10u);
            EXPECT_EQ(event->m_SourceGeoms.Size(), 1u);
            EXPECT_EQ(event->m_SourceGeoms.Count(), 0);
            EXPECT_EQ(event->m_SourceGeoms.TabFirstPtr, nullptr);
            EXPECT_EQ(event->m_SourceGeoms.TabBlockPtr, nullptr);
            const auto reference = event->GetRef();
            event->~ZAudioSourceGroup();
            EXPECT_EQ(ZEventBase::RefToPtr(reference), nullptr);
        }
        EXPECT_TRUE(Sound->Lookups.empty());
        ExpectNoPlayback();
    }

    TEST_F(AudioSourceGroupTest, PcVtableRetainsAllThirtyTwoInheritedSlots)
    {
        // PC vtable 0x77C08C has 36 slots; only 0, 12, 14 and 18 are class-specific.
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        auto* base = ZUniMemory::New<ZBaseConRout>();
        base->InitBaseConRout(event->GetRoutClassInfo());
        const uintptr_t* actual = nullptr;
        const uintptr_t* inherited = nullptr;
        std::memcpy(&actual, event, sizeof(actual));
        std::memcpy(&inherited, base, sizeof(inherited));
        for (size_t slot = 1; slot < 36; ++slot)
        {
            if (slot == 12 || slot == 14 || slot == 18) continue;
            SCOPED_TRACE(slot);
            EXPECT_EQ(actual[slot], inherited[slot]);
        }
        ZUniMemory::Delete(base);
    }

    TEST_F(AudioSourceGroupTest, BothFactoryAliasesHavePcCasesPriorityAndEightyByteArenaStamp)
    {
        for (const char* alias : {"Audio_GroupSources", "ZSNDOBJ_Audio_GroupSources"})
        {
            SCOPED_TRACE(alias);
            const auto* registration = ZBaseConRout::GetFactory().Find(alias);
            ASSERT_NE(registration, nullptr);
            EXPECT_STREQ(registration->ClassInfoName(), "ZSNDOBJ_Audio_GroupSources");
            EXPECT_STREQ(registration->RoutName(), "Audio_GroupSources");
            EXPECT_STREQ(registration->m_szGeomName, "ZSNDOBJ");
            EXPECT_EQ(registration->Size(), 80u);
            EXPECT_EQ(registration->RoutCases(), 0u);
            EXPECT_EQ(registration->m_lPrio, 0);
            auto* event = Event(false, alias);
            ASSERT_NE(event, nullptr);
            EXPECT_EQ(event->GetRoutClassInfo(), registration);
            EXPECT_STREQ(event->EventName(), "Audio_GroupSources");
            EXPECT_EQ(event->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_EQ(event->m_lRoutCases, 0u);
            EXPECT_EQ(event->m_lEventAllocSize, 20u);
            EXPECT_EQ(event->m_pBaseGeom, nullptr);
            EXPECT_EQ(event->m_pScheduleEvent, nullptr);
            EXPECT_EQ(event->m_SourceGeoms.Count(), 0);
            EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
        }
        ExpectNoPlayback();
    }

    TEST_F(AudioSourceGroupTest, PcSchemaHasAnonymousBoolThenValueReftabAtSerializableRelativeOffsets)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        const auto& info = event->GetProperties();
        EXPECT_EQ(&info, &ZAudioSourceGroup::Info);
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        auto* boolean = reinterpret_cast<RTP::ZDataProperty<bool>*>(info.First);
        ASSERT_NE(boolean, nullptr);
        EXPECT_EQ(boolean->m_VirtualTable, &RTP::VirtualTables::Data_bool);
        EXPECT_EQ(boolean->m_Node.m_Name, nullptr);
        EXPECT_EQ(boolean->m_Node.m_Filter, 3u);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(boolean->m_Offset), 0x2Cu);
        auto* table = reinterpret_cast<RTP::ZDataProperty<REFTAB>*>(boolean->m_Node.m_Next);
        ASSERT_NE(table, nullptr);
        EXPECT_EQ(table->m_VirtualTable, &RTP::VirtualTables::Data_REFTAB);
        EXPECT_EQ(table->m_Node.m_Name, nullptr);
        EXPECT_EQ(table->m_Node.m_Filter, 3u);
        EXPECT_EQ(table->m_Node.m_Next, nullptr);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(table->m_Offset), 0x30u);
        auto* serializable = reinterpret_cast<unsigned char*>(static_cast<ZSerializableBase*>(event));
        EXPECT_EQ(serializable - reinterpret_cast<unsigned char*>(event), 4);
        EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(boolean->m_Offset),
            reinterpret_cast<unsigned char*>(&event->m_bGroupSources));
        EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(table->m_Offset),
            reinterpret_cast<unsigned char*>(&event->m_SourceGeoms));
    }

    TEST_F(AudioSourceGroupTest, CopyDataCopiesOnlyBoolPreservingPopulatedListAndEveryBaseByte)
    {
        auto* source = Event();
        auto* target = Event(true);
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        source->m_SourceGeoms.Add(Other->GetRef());
        target->m_SourceGeoms.Add(Host->GetRef());
        target->m_SourceGeoms.Add(0);
        target->m_SourceGeoms.Add(Host->GetRef());
        source->m_TimerInterval = 9.0f;
        target->m_TimerInterval = 0.75f;
        unsigned char baseBytes[0x30];
        std::memcpy(baseBytes, target, sizeof(baseBytes));
        auto* block = target->m_SourceGeoms.TabFirstPtr;
        for (bool value : {true, false})
        {
            source->m_bGroupSources = value;
            static_cast<ZEventBase*>(target)->CopyData(source);
            EXPECT_EQ(target->m_bGroupSources, value);
            EXPECT_EQ(std::memcmp(baseBytes, target, sizeof(baseBytes)), 0);
            EXPECT_EQ(target->m_SourceGeoms.TabFirstPtr, block);
            EXPECT_EQ(Values(target->m_SourceGeoms), (std::vector<ZREF>{Host->GetRef(), 0, Host->GetRef()}));
            EXPECT_EQ(Values(source->m_SourceGeoms), (std::vector<ZREF>{Other->GetRef()}));
            target->CopyData(target);
            EXPECT_EQ(target->m_bGroupSources, value);
            EXPECT_EQ(std::memcmp(baseBytes, target, sizeof(baseBytes)), 0);
            EXPECT_EQ(target->m_SourceGeoms.TabFirstPtr, block);
            EXPECT_EQ(Values(target->m_SourceGeoms), (std::vector<ZREF>{Host->GetRef(), 0, Host->GetRef()}));
        }
        EXPECT_TRUE(Sound->Lookups.empty());
        ExpectNoPlayback();
    }

    TEST_F(AudioSourceGroupTest, CopyDataNeitherPopulatesEmptyTargetNorClearsPopulatedTarget)
    {
        auto* empty = Event();
        auto* populated = Event();
        ASSERT_NE(empty, nullptr);
        ASSERT_NE(populated, nullptr);
        populated->m_bGroupSources = true;
        populated->m_SourceGeoms.Add(Other->GetRef());
        empty->CopyData(populated);
        EXPECT_TRUE(empty->m_bGroupSources);
        EXPECT_EQ(empty->m_SourceGeoms.Count(), 0);
        empty->m_bGroupSources = false;
        populated->CopyData(empty);
        EXPECT_FALSE(populated->m_bGroupSources);
        EXPECT_EQ(Values(populated->m_SourceGeoms), (std::vector<ZREF>{Other->GetRef()}));
        ExpectNoPlayback();
    }

    TEST_F(AudioSourceGroupTest, MissingDllReturnsBeforeSourceOwnerOrEngineDataAccess)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_SourceGeoms.Add(0);
        event->m_SourceGeoms.Add(0xFFFFFFFFu);
        auto* buffer = ZGeomBuffer::m_Instance;
        SysInterface().m_pSoundDll = nullptr;
        SysInterface().m_pEngineData = nullptr;
        ZGeomBuffer::m_Instance = nullptr;
        for (bool value : {false, true})
        {
            event->m_bGroupSources = value;
            event->Init();
        }
        ZGeomBuffer::m_Instance = buffer;
        SysInterface().m_pEngineData = &EngineData();
        SysInterface().m_pSoundDll = Sound;
        EXPECT_EQ(Values(event->m_SourceGeoms), (std::vector<ZREF>{0, 0xFFFFFFFFu}));
        EXPECT_EQ(event->m_pBaseGeom, nullptr);
        EXPECT_TRUE(Sound->Lookups.empty());
        EXPECT_TRUE(Sound->Conversions.empty());
        EXPECT_TRUE(Sound->Chains.empty());
        ExpectNoPlayback();
    }

    TEST_F(AudioSourceGroupTest, EmptyListNeedsNeitherOwnerNorEngineDataEvenWithSoundDll)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        SysInterface().m_pEngineData = nullptr;
        for (bool value : {false, true})
        {
            event->m_bGroupSources = value;
            event->Init();
        }
        SysInterface().m_pEngineData = &EngineData();
        EXPECT_EQ(event->m_pBaseGeom, nullptr);
        EXPECT_TRUE(Sound->Lookups.empty());
        EXPECT_TRUE(Sound->Conversions.empty());
        EXPECT_TRUE(Sound->Chains.empty());
        EXPECT_EQ(Sound->m_AllocRef.m_lNumLinks, 0);
        ExpectNoPlayback();
    }

    TEST_F(AudioSourceGroupTest, FalseSerializedBoolStillGroupsWithoutOwnerOrGameData)
    {
        CheckBoolDoesNotGate(false);
    }

    TEST_F(AudioSourceGroupTest, TrueSerializedBoolStillGroupsWithoutOwnerOrGameData)
    {
        CheckBoolDoesNotGate(true);
    }

    TEST_F(AudioSourceGroupTest, DuplicateSourcesReachRealChainApiInListOrder)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        for (auto* source : {Other, Host, Other, Host}) event->m_SourceGeoms.Add(source->GetRef());
        event->Init();
        ExpectGroupCalls({Second->m_lKey, First->m_lKey, Second->m_lKey, First->m_lKey});
        EXPECT_EQ(Sound->Conversions, (std::vector<ZSoundObject*>{Second, First, Second, First}));
        EXPECT_EQ(Values(event->m_SourceGeoms),
            (std::vector<ZREF>{Other->GetRef(), Host->GetRef(), Other->GetRef(), Host->GetRef()}));
    }

    TEST_F(AudioSourceGroupTest, MoreThanThirtyTwoSourcesTraverseEverySourceAndTemporaryBlock)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        std::vector<ZREF> geoms;
        std::vector<ZREF> sounds;
        for (int i = 0; i < 75; ++i)
        {
            auto* geom = i % 3 == 0 ? Other : Host;
            geoms.push_back(geom->GetRef());
            sounds.push_back(geom->m_rZSoundRef);
            event->m_SourceGeoms.Add(geom->GetRef());
        }
        event->Init();
        auto expectedLookups = sounds;
        expectedLookups.insert(expectedLookups.end(), sounds.begin(), sounds.end());
        EXPECT_EQ(Sound->Lookups, expectedLookups);
        EXPECT_EQ(Sound->Conversions.size(), 75u);
        ExpectGroupCalls(sounds);
        EXPECT_EQ(Values(event->m_SourceGeoms), geoms);
        EXPECT_EQ(event->m_SourceGeoms.PoolSize(), 10u);
    }

    TEST_F(AudioSourceGroupTest, MissingSoundsBecomeZeroEntriesWithoutEndingGroupingIteration)
    {
        auto* missing = MakeSource("source group missing sound");
        auto* stale = MakeSource("source group stale sound");
        auto* event = Event();
        ASSERT_NE(missing, nullptr);
        ASSERT_NE(stale, nullptr);
        ASSERT_NE(event, nullptr);
        stale->m_rZSoundRef = 0xFFFFFFFFu;
        for (auto* geom : {missing, Other, stale, Host, missing}) event->m_SourceGeoms.Add(geom->GetRef());
        event->Init();
        EXPECT_EQ(Sound->Lookups, (std::vector<ZREF>{
            0, Second->m_lKey, 0xFFFFFFFFu, First->m_lKey, 0,
            0, Second->m_lKey, 0, First->m_lKey, 0}));
        EXPECT_EQ(Sound->Conversions, (std::vector<ZSoundObject*>{nullptr, Second, nullptr, First, nullptr}));
        ExpectGroupCalls({Second->m_lKey, First->m_lKey});
        EXPECT_EQ(event->m_SourceGeoms.Count(), 5);
    }

    TEST_F(AudioSourceGroupTest, UsesPointerToReferenceConversionRatherThanGeometryStoredSoundKey)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        Sound->MapToZero = First;
        event->m_SourceGeoms.Add(Host->GetRef());
        event->m_SourceGeoms.Add(Other->GetRef());
        event->Init();
        EXPECT_EQ(Sound->Conversions, (std::vector<ZSoundObject*>{First, Second}));
        EXPECT_EQ(Sound->Lookups, (std::vector<ZREF>{First->m_lKey, Second->m_lKey, 0, Second->m_lKey}));
        ExpectGroupCalls({Second->m_lKey});
        EXPECT_EQ(First->m_lChainIdxGroup, 0u);
        EXPECT_EQ(First->m_lSoundFlags & 0x800000u, 0u);
        EXPECT_NE(Second->m_lSoundFlags & 0x800000u, 0u);
    }

    TEST_F(AudioSourceGroupTest, GroupingSetsFlagBeforeVirtualChainCallAndPreservesPlaybackState)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        First->m_lSoundFlags = 0x4010u;
        Second->m_lSoundFlags = 0x40u;
        First->m_eState = STATE_PLAYING;
        Second->m_eState = STATE_IDLE;
        First->m_fFadeInterval = 3.0f;
        Second->m_fFadeDestination = 0.375f;
        event->m_SourceGeoms.Add(Host->GetRef());
        event->m_SourceGeoms.Add(Other->GetRef());
        event->Init();
        ExpectGroupCalls({First->m_lKey, Second->m_lKey});
        EXPECT_EQ(First->m_lSoundFlags, 0x804010u);
        EXPECT_EQ(Second->m_lSoundFlags, 0x800040u);
        EXPECT_EQ(First->m_eState, STATE_PLAYING);
        EXPECT_EQ(Second->m_eState, STATE_IDLE);
        EXPECT_FLOAT_EQ(First->m_fFadeInterval, 3.0f);
        EXPECT_FLOAT_EQ(Second->m_fFadeDestination, 0.375f);
        ASSERT_EQ(Sound->Chains.size(), 2u);
        const auto head = Sound->Chains[0].Result;
        EXPECT_EQ(First->m_lChainIdxGroup, head);
        EXPECT_EQ(Second->m_lChainIdxGroup, Sound->Chains[1].Result);
        auto* link = Sound->m_AllocRef.GetLink(head);
        ASSERT_NE(link, nullptr);
        EXPECT_EQ(link->m_rRef, First->m_lKey);
        link = Sound->m_AllocRef.GetLink(link->m_lNext);
        ASSERT_NE(link, nullptr);
        EXPECT_EQ(link->m_rRef, Second->m_lKey);
        EXPECT_EQ(link->m_lNext, ZRefAlloc::REFCHAIN_END);
    }

    TEST_F(AudioSourceGroupTest, ReinitializationStartsNewGroupWithoutClearingSourcesOrOldChain)
    {
        auto* event = Event();
        ASSERT_NE(event, nullptr);
        event->m_SourceGeoms.Add(Host->GetRef());
        event->m_SourceGeoms.Add(Other->GetRef());
        event->Init();
        const auto oldHead = First->m_lChainIdxGroup;
        event->Init();
        ASSERT_EQ(Sound->Chains.size(), 4u);
        EXPECT_EQ(Sound->Chains[0].Previous, 0u);
        EXPECT_EQ(Sound->Chains[2].Previous, 0u);
        EXPECT_NE(First->m_lChainIdxGroup, oldHead);
        EXPECT_EQ(First->m_lChainIdxGroup, Second->m_lChainIdxGroup);
        EXPECT_EQ(Sound->m_AllocRef.GetChainLength(oldHead), 2u);
        EXPECT_EQ(Sound->m_AllocRef.GetChainLength(First->m_lChainIdxGroup), 2u);
        EXPECT_EQ(event->m_SourceGeoms.Count(), 2);
        ExpectNoPlayback();
    }

    TEST_F(AudioSourceGroupTest, BothAliasesAttachDetachAndDestroyWithoutOwningSourcesOrSoundGroups)
    {
        for (const char* alias : {"Audio_GroupSources", "ZSNDOBJ_Audio_GroupSources"})
        {
            auto* event = Event(true, alias);
            ASSERT_NE(event, nullptr);
            const auto reference = event->GetRef();
            event->m_SourceGeoms.Add(Host->GetRef());
            event->m_SourceGeoms.Add(Other->GetRef());
            event->Init();
            const auto chain = First->m_lChainIdxGroup;
            EXPECT_TRUE(event->IsAttached());
            Host->RemoveEventFromList(event);
            event->DetachFromGeom();
            EXPECT_FALSE(event->IsAttached());
            Other->AttachEvent(*event);
            EXPECT_EQ(event->m_pBaseGeom, Other);
            EXPECT_EQ(event->GetRef(), reference);
            DestroyEvent(event);
            EXPECT_EQ(ZEventBase::RefToPtr(reference), nullptr);
            EXPECT_EQ(ZGEOM::RefToPtr(Host->GetRef()), Host);
            EXPECT_EQ(ZGEOM::RefToPtr(Other->GetRef()), Other);
            EXPECT_EQ(First->m_lChainIdxGroup, chain);
            EXPECT_EQ(Second->m_lChainIdxGroup, chain);
            EXPECT_EQ(Sound->m_AllocRef.GetChainLength(chain), 2u);
        }
        ExpectNoPlayback();
    }

    TEST_F(AudioSourceGroupTest, InheritedCallbacksNeverGroupOrAlterSerializedConfiguration)
    {
        auto* event = Event(true);
        ASSERT_NE(event, nullptr);
        event->m_bGroupSources = true;
        event->m_SourceGeoms.Add(Other->GetRef());
        unsigned char before[0x30];
        std::memcpy(before, event, sizeof(before));
        ZEventBase* base = event;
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
        for (int command : {0x8, 0x10, 0x20, 0x1000}) EXPECT_EQ(base->DoEvent(command, 0, nullptr), 0);
        EXPECT_EQ(event->UnknownCommand(0, nullptr), 0);
        EXPECT_EQ(std::memcmp(before, event, sizeof(before)), 0);
        EXPECT_TRUE(event->m_bGroupSources);
        EXPECT_EQ(Values(event->m_SourceGeoms), (std::vector<ZREF>{Other->GetRef()}));
        EXPECT_TRUE(Sound->Lookups.empty());
        EXPECT_TRUE(Sound->Conversions.empty());
        EXPECT_TRUE(Sound->Chains.empty());
        ExpectNoPlayback();
    }

    TEST_F(AudioSourceGroupTest, SavedGameRoundTripCopiesBoolBaseAndRawRefsWithoutInitializingAudio)
    {
        for (bool value : {false, true})
        {
            auto* source = Event();
            auto* target = Event(false, "ZSNDOBJ_Audio_GroupSources");
            ASSERT_NE(source, nullptr);
            ASSERT_NE(target, nullptr);
            source->m_bGroupSources = value;
            source->m_TimerInterval = 0.75f;
            source->m_fTimePassed.secs = 1234;
            source->m_lRoutCases = 0;
            source->m_ClassCall = 0;
            const std::vector<ZREF> references{Other->GetRef(), 0, Host->GetRef(), Other->GetRef(), 0xFEDCBA98u};
            for (auto ref : references) source->m_SourceGeoms.Add(ref);
            target->m_bGroupSources = !value;
            target->m_SourceGeoms.Add(0x11111111u);
            const auto targetRef = target->GetRef();
            GroupMemoryOutput memory;
            {
                ZPackedOutput output(memory, nullptr, ISerializerStream::TYPE_Tags,
                    ISerializerStream::CONTENT_SavedGame, false);
                static_cast<ZSerializable*>(source)->SaveObject(output);
                output.End();
            }
            GroupMemoryInput bytes(memory.Bytes);
            ZPackedInput input(&bytes);
            EndGroupInput end{input};
            static_cast<ZSerializable*>(target)->LoadObject(input);
            EXPECT_EQ(target->m_bGroupSources, value);
            EXPECT_EQ(Values(target->m_SourceGeoms), references);
            EXPECT_EQ(target->m_SourceGeoms.PoolSize(), 10u);
            EXPECT_EQ(target->m_SourceGeoms.Size(), 1u);
            EXPECT_FLOAT_EQ(target->m_TimerInterval, 0.75f);
            EXPECT_EQ(target->m_fTimePassed.secs, 1234);
            EXPECT_EQ(target->m_lRoutCases, 0u);
            EXPECT_EQ(target->m_ClassCall, 0u);
            EXPECT_EQ(target->GetRef(), targetRef);
            EXPECT_EQ(target->m_pBaseGeom, nullptr);
            EXPECT_TRUE(static_cast<bool>(input.CheckTag(ZPackedStream::TAG_EndOfStream)));
            EXPECT_EQ(bytes.Offset, memory.Bytes.size());
        }
        EXPECT_TRUE(Sound->Lookups.empty());
        EXPECT_TRUE(Sound->Chains.empty());
        ExpectNoPlayback();
    }

    TEST_F(AudioSourceGroupTest, SavedGameEmptyListReplacesPopulatedTargetUnlikeCopyData)
    {
        auto* source = Event();
        auto* target = Event();
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        source->m_bGroupSources = true;
        target->m_SourceGeoms.Add(Host->GetRef());
        GroupMemoryOutput memory;
        {
            ZPackedOutput output(memory, nullptr, ISerializerStream::TYPE_Tags,
                ISerializerStream::CONTENT_SavedGame, false);
            static_cast<ZSerializable*>(source)->SaveObject(output);
            output.End();
        }
        GroupMemoryInput bytes(memory.Bytes);
        ZPackedInput input(&bytes);
        EndGroupInput end{input};
        static_cast<ZSerializable*>(target)->LoadObject(input);
        EXPECT_TRUE(target->m_bGroupSources);
        EXPECT_EQ(target->m_SourceGeoms.Count(), 0);
        EXPECT_TRUE(static_cast<bool>(input.CheckTag(ZPackedStream::TAG_EndOfStream)));
        EXPECT_TRUE(Sound->Lookups.empty());
        ExpectNoPlayback();
    }

    TEST_F(AudioSourceGroupTest, AuthoredLevelLoadsBoolAndReferenceNamesWithoutLoadingBaseOrGrouping)
    {
        for (bool value : {false, true})
        {
            auto* event = Event();
            ASSERT_NE(event, nullptr);
            event->m_bGroupSources = !value;
            event->m_TimerInterval = 0.75f;
            event->m_SourceGeoms.Add(Host->GetRef());
            // Same packed transport as REFTABRtp: one empty name resolves to zero REF.
            const char signature[] = "IOPacked v0.1";
            std::vector<char> wire(signature, signature + sizeof(signature));
            AppendGroupBytes<uint8_t>(wire, 0);
            AppendGroupBytes<uint32_t>(wire, ISerializerStream::TYPE_LevelFile);
            AppendGroupBytes<uint32_t>(wire, ISerializerStream::CONTENT_LevelFile);
            AppendGroupBytes<int32_t>(wire, 0);
            AppendGroupBytes<uint32_t>(wire, 1);
            AppendGroupBytes<char>(wire, '\0');
            AppendGroupBytes<uint32_t>(wire, 0);
            AppendGroupBytes<uint8_t>(wire, ZPackedStream::TAG_Bool);
            AppendGroupBytes<uint8_t>(wire, value ? 1 : 0);
            AppendGroupBytes<uint8_t>(wire, ZPackedStream::TAG_Container);
            AppendGroupBytes<uint32_t>(wire, 3);
            for (int i = 0; i < 3; ++i)
            {
                AppendGroupBytes<uint8_t>(wire, ZPackedStream::TAG_String);
                AppendGroupBytes<uint32_t>(wire, 0);
            }
            AppendGroupBytes<uint8_t>(wire, ZPackedStream::TAG_EndOfStream);
            GroupMemoryInput bytes(wire);
            ZPackedInput input(&bytes);
            EndGroupInput end{input};
            static_cast<ZSerializable*>(event)->LoadObject(input);
            EXPECT_EQ(event->m_bGroupSources, value);
            EXPECT_EQ(Values(event->m_SourceGeoms), (std::vector<ZREF>{0, 0, 0}));
            EXPECT_FLOAT_EQ(event->m_TimerInterval, 0.75f);
            EXPECT_EQ(event->m_lRoutCases, 0u);
            EXPECT_EQ(event->m_pBaseGeom, nullptr);
            EXPECT_TRUE(static_cast<bool>(input.CheckTag(ZPackedStream::TAG_EndOfStream)));
            EXPECT_EQ(bytes.Offset, wire.size());
        }
        EXPECT_TRUE(Sound->Lookups.empty());
        EXPECT_TRUE(Sound->Chains.empty());
        ExpectNoPlayback();
    }
}
