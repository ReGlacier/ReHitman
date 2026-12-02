#include <Glacier/EventBase/ZMusicLocations.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Audio/ZMusicControllerBase.h>
#include <Glacier/Audio/ZSoundDllBase.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;

    static_assert(sizeof(ZMusicLocations) == 0xE8);
    static_assert(std::is_convertible_v<ZMusicLocations*, CBaseEvent<ZGEOM>*>);
    static_assert(offsetof(ZMusicLocations, m_Objects) == 0x30);
    static_assert(offsetof(ZMusicLocations, m_lMusicId) == 0xDC);
    static_assert(offsetof(ZMusicLocations, m_pVolumes) == 0xE0);
    static_assert(offsetof(ZMusicLocations, m_bInside) == 0xE4);
    static_assert(std::is_same_v<decltype(ZMusicLocations::m_Objects), REFTAB32>);
    static_assert(std::is_same_v<decltype(ZMusicLocations::m_lMusicId), uint32_t>);
    static_assert(std::is_same_v<decltype(ZMusicLocations::m_pVolumes), REFTAB*>);
    static_assert(std::is_same_v<decltype(ZMusicLocations::m_bInside), bool>);
    static_assert(std::is_same_v<decltype(&ZMusicLocations::UpdateLocation),
        bool (ZMusicLocations::*)(ZGEOM*)>);
    static_assert(std::is_same_v<decltype(&ZMusicLocations::CopyData), decltype(&ZBaseConRout::CopyData)>);
    static_assert(std::is_same_v<decltype(&ZMusicLocations::Command), decltype(&ZBaseConRout::Command)>);
    static_assert(std::is_same_v<decltype(&ZMusicLocations::DoEvent), decltype(&ZBaseConRout::DoEvent)>);
    static_assert(std::is_same_v<decltype(&ZMusicLocations::Init2), decltype(&ZBaseConRout::Init2)>);

    struct MusicLocationCall
    {
        ZREF Id;
        bool Inside;
        bool StateAtCall;
    };

    class MusicLocationController final : public ZMusicControllerBase
    {
    public:
        void SetLocation(ZREF id, bool inside) override
        {
            Calls.push_back({id, inside, Watched ? Watched->m_bInside : false});
        }

        ZMusicLocations* Watched = nullptr;
        std::vector<MusicLocationCall> Calls;
    };

    enum class MusicSoundQuery { Camera, FreeCam, Player, Room, Controller };

    // Implement the abstract sound API locally: no audio device or shared test
    // source is needed, and listener selection still runs in UpdateLocation.
    class MusicLocationSound final : public ZSoundDllBase
    {
    public:
        void Initialize() override {}
        ZSoundObject* AllocateObject() override { return nullptr; }
        bool AddNewPlayBuffer(ZSoundObject*) override { return false; }
        bool AddNewPlayBuffer(ZREF) override { return false; }
        void RemovePlayBuffer(ZREF) override {}
        void CalcPriority(ZSoundObject*) override {}
        ZAudioTypeBase::ZPackedBase* GetPackedObject(int) override { return nullptr; }
        uint32_t GetMapping(uint32_t, uint32_t) override { return 0; }
        void AdjustExit(ZROOM*, int, float) override {}
        SExit* GetExit(uint32_t) override { return nullptr; }
        void RegisterAudioEvents(SAudioEvent*, SAudioEventNoiseLevel*) override {}
        void SetMaxGraphReflections(uint8_t) override {}
        void ActorRegister(ZGEOM*) override {}
        void ActorRemove(ZGEOM*) override {}
        void InstallSoundGraph(char*, int) override {}
        void InitializeSoundGraph() override {}
        void InstallWavesWait() override {}
        bool InstallWaves(int, const char*) override { return false; }
        bool InstallSounds(char*, uint32_t) override { return false; }
        bool InstallStreamWaves(int, const char*) override { return false; }
        bool InstallWaveHeaders(int, const char*) override { return false; }
        void InitFrame() override {}
        bool RenderFrame() override { return false; }
        void DispatchSoundEvents() override {}
        char* TEMPCALCSOUNDGRAPH(uint32_t*) override { return nullptr; }
        ZSoundGraph* GetGraph() override { return nullptr; }
        void MuteAllWaves(float) override {}
        bool AddEvent(ZGROUP*, float*, int, uint32_t, uint32_t, uint32_t) override { return false; }
        ZGEOM* GetPlayerListener() override
        {
            Queries.push_back(MusicSoundQuery::Player);
            return Player;
        }
        ZGEOM* GetCameraListener() override
        {
            Queries.push_back(MusicSoundQuery::Camera);
            return Camera;
        }
        EListenerMode GetListenerMode() override { return LISTENER_MODE_DEFAULT; }
        bool IsListenerFreeCam(ZGEOM* camera) override
        {
            Queries.push_back(MusicSoundQuery::FreeCam);
            EXPECT_EQ(camera, Camera);
            return FreeCam;
        }
        ZMusicControllerBase* GetMusicController() override
        {
            Queries.push_back(MusicSoundQuery::Controller);
            ++ControllerQueries;
            if (Watched) StatesAtControllerLookup.push_back(Watched->m_bInside);
            return SecondController && ControllerQueries % 2 == 0 ? SecondController : Controller;
        }
        void InitSoundPack() override {}
        void InitSoundPackPS2() override {}
        void InitSoundPackXBox() override {}
        void InitSoundPackGC() override {}
        void InitSoundPackXenon() override {}
        bool IsPlayingMono(ZREF) override { return false; }
        void EnableMultiListeners(bool) override {}
        bool ListenerEnable(int, ZREF, ZREF) override { return false; }
        bool ListenerDisable(int) override { return false; }
        void SetFmvVolume(int) override {}
        void SetMasterVolume(int) override {}
        float GetPitchChange(int) override { return 0.0f; }
        void DeleteSnd(ZREF) override {}
        void DeleteSoundPtr(ZSoundObject*) override {}
        ZSoundObject* AddSound(int, ZGEOM*, float*, float*) override { return nullptr; }
        ZREF AddSound3d(ZGEOM*, int, float*, float*) override { return 0; }
        ZREF AddSound2d(int) override { return 0; }
        ZSoundObject* SRefToPtr(ZREF) override { return nullptr; }
        ZREF SPtrToRef(ZSoundObject*) override { return 0; }
        uint32_t AddToRefChain(uint32_t, ZREF) override { return 0; }
        void FreeRefChain(uint32_t) override {}
        void NotifyStopped(ZREF, SSndMsg*) override {}
        void NotifyStarted(ZREF, SSourceStarted*) override {}
        void DeleteRefChain(uint32_t) override {}
        void GetRefChainObjects(uint32_t, REFTAB32*) override {}
        void Pause(bool, bool) override {}
        bool IsPaused() override { return false; }
        void EnableDiscWarning(bool) override {}
        bool MemStreamCreate(char*) override { return false; }
        void MemStreamDestroy() override {}
        int32_t MemStreamPushData(char*, int) override { return 0; }
        int32_t MemStreamBufferSize() override { return 0; }
        ZROOM* GetListenerRoom() override
        {
            Queries.push_back(MusicSoundQuery::Room);
            return Room;
        }

        ZGEOM* Player = nullptr;
        ZGEOM* Camera = nullptr;
        ZROOM* Room = nullptr;
        bool FreeCam = false;
        ZMusicControllerBase* Controller = nullptr;
        ZMusicControllerBase* SecondController = nullptr;
        ZMusicLocations* Watched = nullptr;
        unsigned ControllerQueries = 0;
        std::vector<MusicSoundQuery> Queries;
        std::vector<bool> StatesAtControllerLookup;
    };

    class MusicLocationVolume final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;
        bool CheckPointInside(ZVector3& point, float tolerance) override
        {
            if (Visits) Visits->push_back(this);
            Points.push_back(point);
            Tolerances.push_back(tolerance);
            const auto index = Points.size() - 1;
            if (index < Answers.size()) return Answers[index];
            if (UseLocalBounds)
                return std::fabs(point.x) <= Limit && std::fabs(point.y) <= Limit
                    && std::fabs(point.z) <= Limit;
            return Inside;
        }

        bool Inside = true;
        bool UseLocalBounds = false;
        float Limit = 5.0f;
        std::vector<ZGEOM*>* Visits = nullptr;
        std::vector<ZVector3> Points;
        std::vector<float> Tolerances;
        std::vector<bool> Answers;
    };

    class MusicLocationRemovalProbe final : public ZMusicLocations
    {
    public:
        void Remove() override { ++Removals; }
        unsigned Removals = 0;
    };

    class MusicLocationCountedTable final : public REFTAB
    {
    public:
        explicit MusicLocationCountedTable(unsigned* destructions)
            : REFTAB(1, 0), Destructions(destructions) {}
        ~MusicLocationCountedTable() override { ++*Destructions; }
    private:
        unsigned* Destructions;
    };

    class ZMusicLocationsTest : public Tests::EngineFixture
    {
    public:
        ZMusicLocationsTest() {}
        ~ZMusicLocationsTest() override {}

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
            PreviousRoomId = ZROOM::m_Id;
            PreviousRoomMask = ZROOM::m_Mask;
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds.push_back({&resolver, resolver.m_MessageID});
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            // EngineFixture does not validate the scene's type hierarchy. A zero
            // room mask would otherwise classify every ordinary volume as a room.
            ZROOM::m_Id = ZROOM::m_TypeId;
            ZROOM::m_Mask = 0xFFFFFFFFu;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 32, 32768, 4096, 8192);
            PreviousSound = SysInterface().m_pSoundDll;
            znew_placement(&Sound);
            SoundConstructed = true;
            SysInterface().m_pSoundDll = &Sound;
            znew_placement(&Music);
            MusicConstructed = true;
            Sound.Controller = &Music;
            Root = MakeGeom<ZSTDOBJ>("music test root");
        }

        void TearDown() override
        {
            for (auto* event : Events)
            {
                // Native ZMusicLocations does not own/delete this runtime table.
                ZUniMemory::Delete(event->m_pVolumes);
                event->m_pVolumes = nullptr;
                event->m_pBaseGeom = nullptr;
                event->Delete();
            }
            while (!Geoms.empty()) DestroyLastGeom();
            if (MusicConstructed)
            {
                Sound.Controller = nullptr;
                Music.~MusicLocationController();
                MusicConstructed = false;
            }
            SysInterface().m_pSoundDll = PreviousSound;
            if (SoundConstructed)
            {
                Sound.~MusicLocationSound();
                SoundConstructed = false;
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
            ZROOM::m_Id = PreviousRoomId;
            ZROOM::m_Mask = PreviousRoomMask;
        }

        template <typename T>
        T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            base->m_mMat.Reset();
            base->m_vPos.Reset();
            base->m_vCen.Reset();
            auto* geom = ZUniMemory::New<T>(name, base);
            if constexpr (std::is_base_of_v<ZGROUP, T>)
            {
                geom->m_pGroupFirst = nullptr;
                geom->m_pGroupLast = nullptr;
                geom->m_LightList = 0;
                geom->m_NrAttachGeom = 0;
            }
            if constexpr (std::is_same_v<T, MusicLocationVolume>) geom->Visits = &Visits;
            if (Root) base->SetParent(Root->BaseGeom());
            Geoms.push_back(geom);
            return geom;
        }

        void DestroyLastGeom()
        {
            auto* geom = Geoms.back();
            Geoms.pop_back();
            auto* base = geom->BaseGeom();
            base->SetParent(nullptr);
            base->m_lControl |= 0x80000000u;
            ZUniMemory::Delete(geom);
            base->m_pExtraGeom = nullptr;
            base->~ZBaseGeom();
        }

        ZMusicLocations* Create(const char* alias = "MusicLocationDef")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (!event) return nullptr;
            auto* music = dynamic_cast<ZMusicLocations*>(event);
            if (!music)
            {
                ADD_FAILURE() << "Factory returned the wrong event class";
                event->Delete();
                return nullptr;
            }
            Events.push_back(music);
            return music;
        }

        MusicLocationRemovalProbe* CreateProbe()
        {
            const auto* info = ZBaseConRout::GetFactory().Find("MusicLocationDef");
            if (!info) return nullptr;
            auto* event = ZBaseConRout::ZRoutCreator::Create::Do<MusicLocationRemovalProbe>(*info);
            if (event) Events.push_back(event);
            return event;
        }

        void Watch(ZMusicLocations* event)
        {
            event->m_lMusicId = 0xFEDC1234u;
            Sound.Watched = event;
            Music.Watched = event;
        }

        void SetVolumes(ZMusicLocations* event, std::initializer_list<ZREF> references)
        {
            event->m_pVolumes = ZUniMemory::New<REFTAB>(
                references.size() ? static_cast<int>(references.size()) : 1, 0);
            for (auto reference : references) event->m_pVolumes->Add(reference);
        }

        static void ExpectRefs(const REFTAB& table, std::initializer_list<ZREF> expected)
        {
            ASSERT_EQ(table.Count(), static_cast<int>(expected.size()));
            int index = 0;
            for (auto reference : expected) EXPECT_EQ(table.GetRefNr(index++), reference);
        }

        static void ExpectPoint(const ZVector3& point, float x, float y, float z)
        {
            EXPECT_FLOAT_EQ(point.x, x);
            EXPECT_FLOAT_EQ(point.y, y);
            EXPECT_FLOAT_EQ(point.z, z);
        }

        static void ExpectCall(const MusicLocationCall& call, ZREF id, bool inside)
        {
            EXPECT_EQ(call.Id, id);
            EXPECT_EQ(call.Inside, inside);
            EXPECT_EQ(call.StateAtCall, inside);
        }

        template <typename T>
        static RTP::cNode* Property(RTP::cNode* node,
            RTP::tVirtualTable<RTP::ZDataProperty<T>>* table, const ZMusicLocations* event,
            const void* member, std::ptrdiff_t offset, uint32_t filter)
        {
            if (!node)
            {
                ADD_FAILURE() << "Missing property at " << offset;
                return nullptr;
            }
            const auto* property = reinterpret_cast<const RTP::ZDataProperty<T>*>(node);
            EXPECT_EQ(property->m_Node.m_Name, nullptr);
            EXPECT_EQ(property->m_Node.m_Filter, filter);
            EXPECT_EQ(property->m_VirtualTable, table);
            const auto* serializable = reinterpret_cast<const unsigned char*>(
                static_cast<const ZSerializableBase*>(event));
            const auto* address = serializable + reinterpret_cast<uintptr_t>(property->m_Offset);
            EXPECT_EQ(static_cast<const void*>(address), member);
            EXPECT_EQ(address - reinterpret_cast<const unsigned char*>(event), offset);
            return property->m_Node.m_Next;
        }

        // Keep both probes inactive until SetUp: the controller's base
        // constructor dereferences g_pSysInterface to register with the sound DLL.
        // Their lifetimes end explicitly before EngineFixture tears globals down.
        union { MusicLocationSound Sound; };
        union { MusicLocationController Music; };
        bool SoundConstructed = false;
        bool MusicConstructed = false;
        std::vector<ZGEOM*> Visits;
        std::vector<ZMusicLocations*> Events;
        ZSTDOBJ* Root = nullptr;

    private:
        std::vector<ZGEOM*> Geoms;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        decltype(ZGeomEventList::m_pGeomEventListBuffers) PreviousEventLists = nullptr;
        decltype(ZGeomBuffer::m_lDeleteGeomType) PreviousDeleteType{};
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZREF PreviousDirectRef = 0;
        bool PreviousLock = false;
        decltype(ZEventBase::m_DefaultStatus) PreviousStatus{};
        uint32_t PreviousRoomId = 0, PreviousRoomMask = 0;
        ZDllBase* PreviousSound = nullptr;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> ResolverIds;
    };

    TEST_F(ZMusicLocationsTest, FactoryAliasesAndNativeRegistration)
    {
        auto& factory = ZBaseConRout::GetFactory();
        const auto* qualified = factory.Find("ZGEOM_MusicLocationDef");
        const auto* shortName = factory.Find("MusicLocationDef");
        ASSERT_NE(qualified, nullptr);
        ASSERT_NE(shortName, nullptr);
        EXPECT_EQ(qualified->m_pCreator, shortName->m_pCreator);
        for (const char* alias : {"ZGEOM_MusicLocationDef", "MusicLocationDef"})
        {
            SCOPED_TRACE(alias);
            auto* event = Create(alias);
            ASSERT_NE(event, nullptr);
            EXPECT_STREQ(event->EventName(), "MusicLocationDef");
            EXPECT_EQ(event->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_EQ(event->m_lRoutCases, 16u);
            EXPECT_EQ(event->m_lEventAllocSize, 0xE8u / 4);
            EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
            const auto* info = event->GetRoutClassInfo();
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_MusicLocationDef");
            EXPECT_STREQ(info->RoutName(), "MusicLocationDef");
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
            EXPECT_EQ(info->m_lSize, 0xE8u);
            EXPECT_EQ(info->m_lPrio, 0);
            EXPECT_EQ(info->RoutCases(), 16u);
        }
    }

    TEST_F(ZMusicLocationsTest, PoisonedConstructionPreservesMusicIdAndTailPadding)
    {
        auto& buffer = ZEventBuffer::Instance();
        ASSERT_EQ(buffer.m_lNrAllocatedEvents, 0u);
        ASSERT_NE(buffer.m_pEventRam, nullptr);
        std::memset(buffer.m_pEventRam, 0xA5, buffer.m_lEventRamSize);
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        EXPECT_EQ(event->m_Objects.Count(), 0);
        EXPECT_EQ(event->m_Objects.m_lRefsPrBlk, 32);
        EXPECT_EQ(event->m_Objects.EleSize, 1);
        EXPECT_EQ(event->m_Objects.BlkSize, 32);
        EXPECT_EQ(event->m_Objects.TabFirstPtr, nullptr);
        EXPECT_EQ(event->m_Objects.TabBlockPtr, nullptr);
        EXPECT_EQ(event->m_pVolumes, nullptr);
        EXPECT_FALSE(event->m_bInside);
        const auto* bytes = reinterpret_cast<const unsigned char*>(event);
        for (size_t offset : {size_t{0xDC}, size_t{0xDD}, size_t{0xDE}, size_t{0xDF},
            size_t{0xE5}, size_t{0xE6}, size_t{0xE7}})
            EXPECT_EQ(bytes[offset], 0xA5u) << offset;
    }

    TEST_F(ZMusicLocationsTest, AnonymousPropertiesHaveNativeParentOrderTypesOffsetsAndFilters)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        const auto& info = static_cast<ZEventBase*>(event)->GetProperties();
        EXPECT_EQ(&info, &ZMusicLocations::Info);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        EXPECT_EQ(info.Name, nullptr);
        auto* node = Property(info.First, &RTP::VirtualTables::Data_REFTAB32,
            event, &event->m_Objects, 0x30, 3);
        node = Property(node, &RTP::VirtualTables::Data_uint, event, &event->m_lMusicId, 0xDC, 3);
        node = Property(node, &RTP::VirtualTables::Data_REFTAB_ptr, event, &event->m_pVolumes, 0xE0, 3);
        node = Property(node, &RTP::VirtualTables::Data_bool, event, &event->m_bInside, 0xE4, 2);
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(ZMusicLocationsTest, DestructionDoesNotDeleteRuntimeVolumeTable)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        unsigned destructions = 0;
        auto* table = ZUniMemory::New<MusicLocationCountedTable>(&destructions);
        table->Add(0x1234u);
        event->m_pVolumes = table;
        event->Delete();
        Events.pop_back();
        EXPECT_EQ(destructions, 0u);
        if (destructions == 0)
        {
            ExpectRefs(*table, {0x1234u});
            ZUniMemory::Delete(table);
        }
        EXPECT_EQ(destructions, 1u);
    }

    TEST_F(ZMusicLocationsTest, PostInitAssignsRoomsAndCopiesOrderedDuplicateNonRoomsWithoutConsumingObjects)
    {
        auto* event = CreateProbe();
        ASSERT_NE(event, nullptr);
        Watch(event);
        event->m_bInside = true;
        auto* room = MakeGeom<ZROOM>("music room");
        auto* otherRoom = MakeGeom<ZROOM>("other music room");
        auto* first = MakeGeom<MusicLocationVolume>("first music volume");
        auto* second = MakeGeom<MusicLocationVolume>("second music volume");
        auto* expired = MakeGeom<ZSTDOBJ>("expired music object");
        const ZREF stale = expired->GetRef();
        DestroyLastGeom();
        ASSERT_EQ(ZGEOM::RefToPtr(stale), nullptr);
        const std::initializer_list<ZREF> input = {room->GetRef(), 0, first->GetRef(), stale,
            otherRoom->GetRef(), second->GetRef(), first->GetRef(), room->GetRef()};
        for (auto ref : input) event->m_Objects.Add(ref);
        auto* inputBlock = event->m_Objects.TabFirstPtr;
        event->PostInit();
        EXPECT_EQ(event->Removals, 0u);
        EXPECT_EQ(room->m_lMusicId, event->m_lMusicId);
        EXPECT_EQ(otherRoom->m_lMusicId, event->m_lMusicId);
        ASSERT_NE(event->m_pVolumes, nullptr);
        EXPECT_NE(event->m_pVolumes, static_cast<REFTAB*>(&event->m_Objects));
        EXPECT_EQ(event->m_pVolumes->m_lRefsPrBlk, 3);
        EXPECT_EQ(event->m_pVolumes->EleSize, 1);
        ExpectRefs(*event->m_pVolumes, {first->GetRef(), second->GetRef(), first->GetRef()});
        ExpectRefs(event->m_Objects, input);
        EXPECT_EQ(event->m_Objects.TabFirstPtr, inputBlock);
        EXPECT_TRUE(event->m_bInside);
        EXPECT_TRUE(Sound.Queries.empty());
        EXPECT_TRUE(Music.Calls.empty());
    }

    TEST_F(ZMusicLocationsTest, PostInitRoomsOnlyRemovesAfterAssigningMusicWithoutAllocating)
    {
        auto* event = CreateProbe();
        ASSERT_NE(event, nullptr);
        Watch(event);
        auto* room = MakeGeom<ZROOM>("room only");
        event->m_Objects.Add(room->GetRef());
        event->m_Objects.Add(room->GetRef());
        event->PostInit();
        EXPECT_EQ(room->m_lMusicId, event->m_lMusicId);
        EXPECT_EQ(event->Removals, 1u);
        EXPECT_EQ(event->m_pVolumes, nullptr);
        EXPECT_FALSE(event->m_bInside);
        ExpectRefs(event->m_Objects, {room->GetRef(), room->GetRef()});
    }

    TEST_F(ZMusicLocationsTest, PostInitEmptyNullAndStaleOnlyRemoveWithoutAllocating)
    {
        auto* event = CreateProbe();
        ASSERT_NE(event, nullptr);
        Watch(event);
        event->m_bInside = true;
        event->PostInit();
        EXPECT_EQ(event->Removals, 1u);
        EXPECT_EQ(event->m_pVolumes, nullptr);
        auto* expired = MakeGeom<ZSTDOBJ>("expired only object");
        const ZREF stale = expired->GetRef();
        DestroyLastGeom();
        ASSERT_EQ(ZGEOM::RefToPtr(stale), nullptr);
        event->m_Objects.Add(0);
        event->m_Objects.Add(stale);
        event->PostInit();
        EXPECT_EQ(event->Removals, 2u);
        EXPECT_EQ(event->m_pVolumes, nullptr);
        EXPECT_TRUE(event->m_bInside);
        ExpectRefs(event->m_Objects, {0, stale});
    }

    TEST_F(ZMusicLocationsTest, PostInitNoSoundStillAssignsRoomsButDoesNotAllocateOrResetState)
    {
        auto* event = CreateProbe();
        ASSERT_NE(event, nullptr);
        Watch(event);
        event->m_bInside = true;
        auto* room = MakeGeom<ZROOM>("silent room");
        auto* volume = MakeGeom<MusicLocationVolume>("silent volume");
        event->m_Objects.Add(volume->GetRef());
        event->m_Objects.Add(room->GetRef());
        SysInterface().m_pSoundDll = nullptr;
        event->PostInit();
        EXPECT_EQ(event->Removals, 1u);
        EXPECT_EQ(room->m_lMusicId, event->m_lMusicId);
        EXPECT_EQ(event->m_pVolumes, nullptr);
        EXPECT_TRUE(event->m_bInside);
        ExpectRefs(event->m_Objects, {volume->GetRef(), room->GetRef()});
    }

    TEST_F(ZMusicLocationsTest, PostInitRemovalLeavesExistingVolumePointerUntouched)
    {
        auto* event = CreateProbe();
        ASSERT_NE(event, nullptr);
        Watch(event);
        SetVolumes(event, {0x1234u});
        auto* saved = event->m_pVolumes;
        event->PostInit();
        EXPECT_EQ(event->Removals, 1u);
        EXPECT_EQ(event->m_pVolumes, saved);
        auto* volume = MakeGeom<MusicLocationVolume>("saved pointer volume");
        event->m_Objects.Add(volume->GetRef());
        SysInterface().m_pSoundDll = nullptr;
        event->PostInit();
        EXPECT_EQ(event->Removals, 2u);
        EXPECT_EQ(event->m_pVolumes, saved);
        ExpectRefs(*saved, {0x1234u});
    }

    TEST_F(ZMusicLocationsTest, EmptyFramePreservesInsideStateAndDoesNotQuerySound)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        SetVolumes(event, {});
        for (bool inside : {false, true})
        {
            event->m_bInside = inside;
            event->FrameUpdate();
            EXPECT_EQ(event->m_bInside, inside);
        }
        EXPECT_TRUE(Sound.Queries.empty());
        EXPECT_TRUE(Music.Calls.empty());
    }

    TEST_F(ZMusicLocationsTest, HelperEnterStayLeaveAndOutsideHaveNativeReturnValues)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        Sound.Player = MakeGeom<ZSTDOBJ>("listener");
        auto* volume = MakeGeom<MusicLocationVolume>("state volume");
        EXPECT_TRUE(event->UpdateLocation(volume));
        EXPECT_TRUE(event->m_bInside);
        EXPECT_TRUE(event->UpdateLocation(volume));
        ASSERT_EQ(Music.Calls.size(), 1u);
        ExpectCall(Music.Calls[0], event->m_lMusicId, true);
        EXPECT_EQ(Sound.ControllerQueries, 2u);
        volume->Inside = false;
        EXPECT_FALSE(event->UpdateLocation(volume));
        EXPECT_FALSE(event->m_bInside);
        EXPECT_TRUE(event->UpdateLocation(volume));
        ASSERT_EQ(Music.Calls.size(), 2u);
        ExpectCall(Music.Calls[1], event->m_lMusicId, false);
        EXPECT_EQ(Sound.ControllerQueries, 4u);
        EXPECT_EQ(Sound.StatesAtControllerLookup, (std::vector<bool>{true, true, false, false}));
        EXPECT_EQ(volume->Tolerances, (std::vector<float>{-10.0f, -10.0f, -10.0f, -10.0f}));
    }

    TEST_F(ZMusicLocationsTest, NullControllerStillUpdatesStateAndUsesOneLookupPerTransition)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        Sound.Controller = nullptr;
        Sound.Player = MakeGeom<ZSTDOBJ>("listener");
        auto* volume = MakeGeom<MusicLocationVolume>("null controller volume");
        EXPECT_TRUE(event->UpdateLocation(volume));
        EXPECT_TRUE(event->m_bInside);
        EXPECT_EQ(Sound.ControllerQueries, 1u);
        EXPECT_TRUE(event->UpdateLocation(volume));
        EXPECT_EQ(Sound.ControllerQueries, 1u);
        volume->Inside = false;
        EXPECT_FALSE(event->UpdateLocation(volume));
        EXPECT_FALSE(event->m_bInside);
        EXPECT_EQ(Sound.ControllerQueries, 2u);
        EXPECT_TRUE(event->UpdateLocation(volume));
        EXPECT_EQ(Sound.ControllerQueries, 2u);
        EXPECT_EQ(Sound.StatesAtControllerLookup, (std::vector<bool>{true, false}));
        EXPECT_TRUE(Music.Calls.empty());
    }

    TEST_F(ZMusicLocationsTest, TransitionCallsControllerReturnedBySecondLookupNotFirst)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        MusicLocationController second;
        second.Watched = event;
        Sound.SecondController = &second;
        Sound.Player = MakeGeom<ZSTDOBJ>("listener");
        auto* volume = MakeGeom<MusicLocationVolume>("second controller volume");
        EXPECT_TRUE(event->UpdateLocation(volume));
        volume->Inside = false;
        EXPECT_FALSE(event->UpdateLocation(volume));
        EXPECT_TRUE(Music.Calls.empty());
        ASSERT_EQ(second.Calls.size(), 2u);
        ExpectCall(second.Calls[0], event->m_lMusicId, true);
        ExpectCall(second.Calls[1], event->m_lMusicId, false);
        EXPECT_EQ(Sound.ControllerQueries, 4u);
        Sound.SecondController = nullptr;
    }

    TEST_F(ZMusicLocationsTest, NullVolumeIsOutsideWithAndWithoutPreviousInsideState)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        Sound.Player = MakeGeom<ZSTDOBJ>("listener");
        EXPECT_TRUE(event->UpdateLocation(nullptr));
        EXPECT_FALSE(event->m_bInside);
        EXPECT_TRUE(Music.Calls.empty());
        event->m_bInside = true;
        EXPECT_FALSE(event->UpdateLocation(nullptr));
        EXPECT_FALSE(event->m_bInside);
        ASSERT_EQ(Music.Calls.size(), 1u);
        ExpectCall(Music.Calls[0], event->m_lMusicId, false);
        EXPECT_EQ(Sound.ControllerQueries, 2u);
    }

    TEST_F(ZMusicLocationsTest, MissingEffectiveListenerIsOutsideAndNeverChecksVolume)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        auto* volume = MakeGeom<MusicLocationVolume>("no listener volume");
        EXPECT_TRUE(event->UpdateLocation(volume));
        EXPECT_FALSE(event->m_bInside);
        EXPECT_EQ(Sound.Queries, (std::vector<MusicSoundQuery>{MusicSoundQuery::Camera,
            MusicSoundQuery::FreeCam, MusicSoundQuery::Player}));
        event->m_bInside = true;
        EXPECT_FALSE(event->UpdateLocation(volume));
        EXPECT_FALSE(event->m_bInside);
        EXPECT_TRUE(volume->Points.empty());
        ASSERT_EQ(Music.Calls.size(), 1u);
        ExpectCall(Music.Calls[0], event->m_lMusicId, false);
    }

    TEST_F(ZMusicLocationsTest, OrdinaryListenerPrefersPlayerCenterOverCamera)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        event->m_bInside = true;
        Sound.Player = MakeGeom<ZSTDOBJ>("player listener");
        Sound.Camera = MakeGeom<ZSTDOBJ>("camera listener");
        Sound.Player->BaseGeom()->m_vPos = ZVector3(10, 20, 30);
        Sound.Player->BaseGeom()->m_vCen = ZVector3(1, 2, 3);
        Sound.Camera->BaseGeom()->m_vPos = ZVector3(100, 200, 300);
        auto* volume = MakeGeom<MusicLocationVolume>("player choice volume");
        EXPECT_TRUE(event->UpdateLocation(volume));
        ASSERT_EQ(volume->Points.size(), 1u);
        ExpectPoint(volume->Points[0], 11, 22, 33);
        EXPECT_EQ(Sound.Queries, (std::vector<MusicSoundQuery>{MusicSoundQuery::Camera,
            MusicSoundQuery::FreeCam, MusicSoundQuery::Player}));
        EXPECT_TRUE(Music.Calls.empty());
    }

    TEST_F(ZMusicLocationsTest, OrdinaryListenerFallsBackToCameraCenter)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        event->m_bInside = true;
        Sound.Camera = MakeGeom<ZSTDOBJ>("fallback camera");
        Sound.Camera->BaseGeom()->m_vPos = ZVector3(10, 20, 30);
        Sound.Camera->BaseGeom()->m_vCen = ZVector3(4, 5, 6);
        auto* volume = MakeGeom<MusicLocationVolume>("camera choice volume");
        EXPECT_TRUE(event->UpdateLocation(volume));
        ASSERT_EQ(volume->Points.size(), 1u);
        ExpectPoint(volume->Points[0], 14, 25, 36);
        EXPECT_EQ(Sound.Queries, (std::vector<MusicSoundQuery>{MusicSoundQuery::Camera,
            MusicSoundQuery::FreeCam, MusicSoundQuery::Player}));
    }

    TEST_F(ZMusicLocationsTest, FreeCameraUsesRealListenerRoomInsteadOfPlayerOrCamera)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        event->m_bInside = true;
        Sound.FreeCam = true;
        Sound.Player = MakeGeom<ZSTDOBJ>("ignored player");
        Sound.Camera = MakeGeom<ZSTDOBJ>("free camera");
        Sound.Room = MakeGeom<ZROOM>("effective listener room");
        Sound.Player->BaseGeom()->m_vPos = ZVector3(100, 200, 300);
        Sound.Camera->BaseGeom()->m_vPos = ZVector3(400, 500, 600);
        Sound.Room->BaseGeom()->m_vPos = ZVector3(10, 20, 30);
        Sound.Room->BaseGeom()->m_vCen = ZVector3(7, 8, 9);
        auto* volume = MakeGeom<MusicLocationVolume>("room choice volume");
        EXPECT_TRUE(event->UpdateLocation(volume));
        ASSERT_EQ(volume->Points.size(), 1u);
        ExpectPoint(volume->Points[0], 17, 28, 39);
        EXPECT_EQ(Sound.Queries, (std::vector<MusicSoundQuery>{MusicSoundQuery::Camera,
            MusicSoundQuery::FreeCam, MusicSoundQuery::Room}));
    }

    TEST_F(ZMusicLocationsTest, FreeCameraWithNoRoomDoesNotFallBackToAvailableListeners)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        Sound.FreeCam = true;
        Sound.Player = MakeGeom<ZSTDOBJ>("ignored player");
        Sound.Camera = MakeGeom<ZSTDOBJ>("ignored free camera");
        auto* volume = MakeGeom<MusicLocationVolume>("missing room volume");
        EXPECT_TRUE(event->UpdateLocation(volume));
        EXPECT_FALSE(event->m_bInside);
        EXPECT_TRUE(volume->Points.empty());
        EXPECT_EQ(Sound.Queries, (std::vector<MusicSoundQuery>{MusicSoundQuery::Camera,
            MusicSoundQuery::FreeCam, MusicSoundQuery::Room}));
        EXPECT_TRUE(Music.Calls.empty());
        event->m_bInside = true;
        EXPECT_FALSE(event->UpdateLocation(volume));
        EXPECT_FALSE(event->m_bInside);
        EXPECT_TRUE(volume->Points.empty());
        ASSERT_EQ(Music.Calls.size(), 1u);
        ExpectCall(Music.Calls[0], event->m_lMusicId, false);
    }

    TEST_F(ZMusicLocationsTest, PlayerRemainsEffectiveWhenCameraIsNull)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        Sound.Player = MakeGeom<ZSTDOBJ>("player without camera");
        auto* volume = MakeGeom<MusicLocationVolume>("no camera volume");
        EXPECT_TRUE(event->UpdateLocation(volume));
        EXPECT_TRUE(event->m_bInside);
        ASSERT_EQ(volume->Points.size(), 1u);
        ASSERT_EQ(Music.Calls.size(), 1u);
        ExpectCall(Music.Calls[0], event->m_lMusicId, true);
    }

    TEST_F(ZMusicLocationsTest, ListenerCenterTraversesParentsThenConvertsToVolumeLocalCoordinates)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        auto* listenerParent = MakeGeom<ZSTDOBJ>("listener transform parent");
        listenerParent->BaseGeom()->m_vPos = ZVector3(100, 200, 300);
        Sound.Player = MakeGeom<ZSTDOBJ>("transformed listener");
        Sound.Player->BaseGeom()->SetParent(listenerParent->BaseGeom());
        Sound.Player->BaseGeom()->m_vPos = ZVector3(10, 20, 30);
        Sound.Player->BaseGeom()->m_vCen = ZVector3(1, 2, 3);
        auto* volumeParent = MakeGeom<ZSTDOBJ>("volume transform parent");
        volumeParent->BaseGeom()->m_vPos = ZVector3(90, 180, 270);
        auto* volume = MakeGeom<MusicLocationVolume>("transformed volume");
        volume->BaseGeom()->SetParent(volumeParent->BaseGeom());
        volume->BaseGeom()->m_vPos = ZVector3(10, 20, 30);
        volume->BaseGeom()->m_vCen = ZVector3(999, 999, 999);
        EXPECT_TRUE(event->UpdateLocation(volume));
        ASSERT_EQ(volume->Points.size(), 1u);
        ExpectPoint(volume->Points[0], 11, 22, 33);
        EXPECT_EQ(volume->Tolerances, (std::vector<float>{-10.0f}));
    }

    TEST_F(ZMusicLocationsTest, LocalDistanceChangesDriveContainmentRatherThanRawWorldPosition)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        Sound.Player = MakeGeom<ZSTDOBJ>("moving listener");
        Sound.Player->BaseGeom()->m_vPos = ZVector3(100, 200, 300);
        Sound.Player->BaseGeom()->m_vCen = ZVector3(3, 4, 5);
        auto* volume = MakeGeom<MusicLocationVolume>("bounded local volume");
        volume->BaseGeom()->m_vPos = ZVector3(100, 200, 300);
        volume->UseLocalBounds = true;
        EXPECT_TRUE(event->UpdateLocation(volume));
        EXPECT_TRUE(event->m_bInside);
        Sound.Player->BaseGeom()->m_vPos.x += 3.0f;
        EXPECT_FALSE(event->UpdateLocation(volume));
        EXPECT_FALSE(event->m_bInside);
        ASSERT_EQ(volume->Points.size(), 2u);
        ExpectPoint(volume->Points[0], 3, 4, 5);
        ExpectPoint(volume->Points[1], 6, 4, 5);
        EXPECT_EQ(volume->Tolerances, (std::vector<float>{-10.0f, -10.0f}));
        ASSERT_EQ(Music.Calls.size(), 2u);
        ExpectCall(Music.Calls[0], event->m_lMusicId, true);
        ExpectCall(Music.Calls[1], event->m_lMusicId, false);
    }

    TEST_F(ZMusicLocationsTest, InitiallyOutsideFirstVolumeStopsBeforeLaterInsideVolume)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        Sound.Player = MakeGeom<ZSTDOBJ>("listener");
        auto* outside = MakeGeom<MusicLocationVolume>("first outside");
        outside->Inside = false;
        auto* inside = MakeGeom<MusicLocationVolume>("later inside");
        SetVolumes(event, {outside->GetRef(), inside->GetRef()});
        event->FrameUpdate();
        EXPECT_FALSE(event->m_bInside);
        EXPECT_EQ(Visits, (std::vector<ZGEOM*>{outside}));
        EXPECT_TRUE(inside->Points.empty());
        EXPECT_TRUE(Music.Calls.empty());
        ExpectRefs(*event->m_pVolumes, {outside->GetRef(), inside->GetRef()});
    }

    TEST_F(ZMusicLocationsTest, InsideFirstVolumeEntersAndStopsBeforeLaterVolumesOrDuplicates)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        Sound.Player = MakeGeom<ZSTDOBJ>("listener");
        auto* inside = MakeGeom<MusicLocationVolume>("first inside");
        auto* outside = MakeGeom<MusicLocationVolume>("later outside");
        outside->Inside = false;
        SetVolumes(event, {inside->GetRef(), outside->GetRef(), inside->GetRef()});
        event->FrameUpdate();
        EXPECT_TRUE(event->m_bInside);
        EXPECT_EQ(Visits, (std::vector<ZGEOM*>{inside}));
        ASSERT_EQ(Music.Calls.size(), 1u);
        ExpectCall(Music.Calls[0], event->m_lMusicId, true);
        event->FrameUpdate();
        EXPECT_TRUE(event->m_bInside);
        EXPECT_EQ(Visits, (std::vector<ZGEOM*>{inside, inside}));
        EXPECT_EQ(Music.Calls.size(), 1u);
        EXPECT_EQ(Sound.ControllerQueries, 2u);
    }

    TEST_F(ZMusicLocationsTest, LeavingFirstVolumeContinuesInOrderAndReentersSecondInSameFrame)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        event->m_bInside = true;
        Sound.Player = MakeGeom<ZSTDOBJ>("listener");
        auto* outside = MakeGeom<MusicLocationVolume>("leaving volume");
        outside->Inside = false;
        auto* inside = MakeGeom<MusicLocationVolume>("entering volume");
        auto* skipped = MakeGeom<MusicLocationVolume>("unvisited volume");
        SetVolumes(event, {outside->GetRef(), inside->GetRef(), skipped->GetRef()});
        event->FrameUpdate();
        EXPECT_TRUE(event->m_bInside);
        EXPECT_EQ(Visits, (std::vector<ZGEOM*>{outside, inside}));
        EXPECT_TRUE(skipped->Points.empty());
        ASSERT_EQ(Music.Calls.size(), 2u);
        ExpectCall(Music.Calls[0], event->m_lMusicId, false);
        ExpectCall(Music.Calls[1], event->m_lMusicId, true);
        EXPECT_EQ(Sound.StatesAtControllerLookup, (std::vector<bool>{false, false, true, true}));
    }

    TEST_F(ZMusicLocationsTest, DuplicateOutsideVolumeIsVisitedAgainThenStopsBeforeLaterInside)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        event->m_bInside = true;
        Sound.Player = MakeGeom<ZSTDOBJ>("listener");
        auto* outside = MakeGeom<MusicLocationVolume>("duplicate outside");
        outside->Inside = false;
        auto* inside = MakeGeom<MusicLocationVolume>("skipped inside");
        SetVolumes(event, {outside->GetRef(), outside->GetRef(), inside->GetRef()});
        event->FrameUpdate();
        EXPECT_FALSE(event->m_bInside);
        EXPECT_EQ(Visits, (std::vector<ZGEOM*>{outside, outside}));
        EXPECT_TRUE(inside->Points.empty());
        ASSERT_EQ(Music.Calls.size(), 1u);
        ExpectCall(Music.Calls[0], event->m_lMusicId, false);
        EXPECT_EQ(Sound.ControllerQueries, 2u);
        ExpectRefs(*event->m_pVolumes, {outside->GetRef(), outside->GetRef(), inside->GetRef()});
    }

    TEST_F(ZMusicLocationsTest, DuplicateReferenceIsNotDeduplicatedBeforeSecondContainmentResult)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        event->m_bInside = true;
        Sound.Player = MakeGeom<ZSTDOBJ>("listener");
        auto* volume = MakeGeom<MusicLocationVolume>("changing duplicate");
        volume->Answers = {false, true};
        SetVolumes(event, {volume->GetRef(), volume->GetRef()});
        event->FrameUpdate();
        EXPECT_TRUE(event->m_bInside);
        EXPECT_EQ(Visits, (std::vector<ZGEOM*>{volume, volume}));
        ASSERT_EQ(Music.Calls.size(), 2u);
        ExpectCall(Music.Calls[0], event->m_lMusicId, false);
        ExpectCall(Music.Calls[1], event->m_lMusicId, true);
    }

    TEST_F(ZMusicLocationsTest, NullAndStaleFrameReferencesUseHelperOutsideEarlyBreakSemantics)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        Sound.Player = MakeGeom<ZSTDOBJ>("listener");
        auto* inside = MakeGeom<MusicLocationVolume>("later valid volume");
        auto* expired = MakeGeom<ZSTDOBJ>("expired frame volume");
        const ZREF stale = expired->GetRef();
        DestroyLastGeom();
        ASSERT_EQ(ZGEOM::RefToPtr(stale), nullptr);
        SetVolumes(event, {0, stale, inside->GetRef()});
        event->FrameUpdate();
        EXPECT_FALSE(event->m_bInside);
        EXPECT_TRUE(Visits.empty());
        EXPECT_TRUE(Music.Calls.empty());
        event->m_bInside = true;
        event->FrameUpdate();
        EXPECT_FALSE(event->m_bInside);
        EXPECT_TRUE(Visits.empty());
        ASSERT_EQ(Music.Calls.size(), 1u);
        ExpectCall(Music.Calls[0], event->m_lMusicId, false);
        EXPECT_EQ(Sound.ControllerQueries, 2u);
        EXPECT_EQ(Sound.Queries.size(), 11u);
        ExpectRefs(*event->m_pVolumes, {0, stale, inside->GetRef()});
    }

    TEST_F(ZMusicLocationsTest, FrameStillLeavesThenEntersWithoutMusicController)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        Watch(event);
        event->m_bInside = true;
        Sound.Controller = nullptr;
        Sound.Player = MakeGeom<ZSTDOBJ>("listener");
        auto* outside = MakeGeom<MusicLocationVolume>("silent leaving volume");
        outside->Inside = false;
        auto* inside = MakeGeom<MusicLocationVolume>("silent entering volume");
        SetVolumes(event, {outside->GetRef(), inside->GetRef()});
        event->FrameUpdate();
        EXPECT_TRUE(event->m_bInside);
        EXPECT_EQ(Visits, (std::vector<ZGEOM*>{outside, inside}));
        EXPECT_EQ(Sound.ControllerQueries, 2u);
        EXPECT_EQ(Sound.StatesAtControllerLookup, (std::vector<bool>{false, true}));
        EXPECT_TRUE(Music.Calls.empty());
    }
}
