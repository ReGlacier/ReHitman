#include <BloodMoney/Game/OnLevel/ZInterestPoint.h>
#include <BloodMoney/Game/ZClothTracker.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/ZEntityTracker.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/MYSTR.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <limits>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;
    using Hitman::SClothPerception;
    using Hitman::ZHM3Actor;
    using Hitman::ZInterestPoint;

    // PC contract: CopyData 0x5C91C0, UpdateLocation 0x5C9220.
    static_assert(sizeof(ZInterestPoint) == 0x74);
    static_assert(std::is_convertible_v<ZInterestPoint*, CBaseEvent<ZGEOM>*>);
    static_assert(offsetof(ZInterestPoint, m_Location) == 0x30);
    static_assert(offsetof(ZInterestPoint, m_bOwnerIsActor) == 0x44);
    static_assert(offsetof(ZInterestPoint, m_fRadius) == 0x48);
    static_assert(offsetof(ZInterestPoint, m_fProbability) == 0x4C);
    static_assert(offsetof(ZInterestPoint, m_vPosition) == 0x50);
    static_assert(offsetof(ZInterestPoint, m_rSource) == 0x5C);
    static_assert(offsetof(ZInterestPoint, m_eInterestLevel) == 0x60);
    static_assert(offsetof(ZInterestPoint, m_eInterestType) == 0x64);
    static_assert(offsetof(ZInterestPoint, m_lUpdateInterval) == 0x68);
    static_assert(offsetof(ZInterestPoint, m_lFrameOffset) == 0x6C);
    static_assert(offsetof(ZInterestPoint, m_eActivationState) == 0x70);
    static_assert(std::is_same_v<decltype(ZInterestPoint::m_Location), PF4::ZLocation>);
    static_assert(std::is_same_v<decltype(ZInterestPoint::m_bOwnerIsActor), bool>);
    static_assert(std::is_same_v<decltype(ZInterestPoint::m_fRadius), float>);
    static_assert(std::is_same_v<decltype(ZInterestPoint::m_fProbability), float>);
    static_assert(std::is_same_v<decltype(ZInterestPoint::m_vPosition), ZVector3>);
    static_assert(std::is_same_v<decltype(ZInterestPoint::m_rSource), ZREF>);
    static_assert(std::is_same_v<decltype(ZInterestPoint::m_eInterestLevel), ZInterestPoint::eInterestLevel>);
    static_assert(std::is_same_v<decltype(ZInterestPoint::m_eInterestType), ZInterestPoint::eInterestType>);
    static_assert(std::is_same_v<decltype(ZInterestPoint::m_eActivationState), ZInterestPoint::eStartActivated>);
    static_assert(std::is_same_v<decltype(ZInterestPoint::m_lUpdateInterval), uint32_t>);
    static_assert(std::is_same_v<decltype(ZInterestPoint::m_lFrameOffset), uint32_t>);
    static_assert(std::is_same_v<std::underlying_type_t<ZInterestPoint::eInterestLevel>, int>);
    static_assert(std::is_same_v<std::underlying_type_t<ZInterestPoint::eInterestType>, int>);
    static_assert(std::is_same_v<std::underlying_type_t<ZInterestPoint::eStartActivated>, int>);
    static_assert(!std::is_convertible_v<ZInterestPoint::eInterestLevel, int>);
    static_assert(!std::is_convertible_v<ZInterestPoint::eInterestType, int>);
    static_assert(!std::is_convertible_v<ZInterestPoint::eStartActivated, int>);
    static_assert(static_cast<int>(ZInterestPoint::eInterestLevel::IL_Neutral) == 0);
    static_assert(static_cast<int>(ZInterestPoint::eInterestLevel::IL_Interesting) == 1);
    static_assert(static_cast<int>(ZInterestPoint::eInterestLevel::IL_Strange) == 2);
    static_assert(static_cast<int>(ZInterestPoint::eInterestLevel::IL_Suspicious) == 3);
    static_assert(static_cast<int>(ZInterestPoint::eInterestType::FOOD) == 0);
    static_assert(static_cast<int>(ZInterestPoint::eInterestType::DRINK) == 1);
    static_assert(static_cast<int>(ZInterestPoint::eInterestType::TOILET) == 2);
    static_assert(static_cast<int>(ZInterestPoint::eInterestType::INTERESTING) == 3);
    static_assert(static_cast<int>(ZInterestPoint::eStartActivated::False) == 0);
    static_assert(static_cast<int>(ZInterestPoint::eStartActivated::True) == 1);
    static_assert(std::is_same_v<decltype(&ZInterestPoint::UpdateLocation), void (ZInterestPoint::*)()>);
    static_assert(std::is_same_v<decltype(&ZInterestPoint::PostLoad), decltype(&ZBaseConRout::PostLoad)>);
    static_assert(std::is_same_v<decltype(&ZInterestPoint::UnknownCommand), decltype(&ZBaseConRout::UnknownCommand)>);

    template <typename T> struct InterestSavedValue
    {
        T& Value;
        T Previous;
        explicit InterestSavedValue(T& value) : Value(value), Previous(value) {}
        ~InterestSavedValue() { Value = Previous; }
    };

    void ExpectPosition(const ZVector3& actual, const ZVector3& expected)
    {
        EXPECT_FLOAT_EQ(actual.x, expected.x);
        EXPECT_FLOAT_EQ(actual.y, expected.y);
        EXPECT_FLOAT_EQ(actual.z, expected.z);
    }

    void ExpectLocation(const PF4::ZLocation& actual, const PF4::ZLocation& expected)
    {
        EXPECT_EQ(actual.Component(), expected.Component());
        EXPECT_EQ(actual.Graph(), expected.Graph());
        EXPECT_EQ(actual.Inside(), expected.Inside());
        ExpectPosition(actual.m_vPos, expected.m_vPos);
    }

    // Same empty, valid material database used by the real-actor message fixtures.
    struct InterestMaterials
    {
        BS_Runtime::SRoot Root{};
        BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
        BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
        BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
        BS_Runtime::ZStringDB Strings{};
        BS_Runtime::ZStream Data{};
        InterestMaterials()
        {
            Root.m_MaterialDefinition.Offset = offsetof(InterestMaterials, Materials);
            Root.m_PropertyDefinition.Offset = offsetof(InterestMaterials, Properties);
            Root.m_EnumDefinition.Offset = offsetof(InterestMaterials, Enums);
            Root.m_StringDB.Offset = offsetof(InterestMaterials, Strings);
            Root.m_MaterialData.Offset = offsetof(InterestMaterials, Data);
        }
    };

    class InterestSystem final : public ZSysInterface
    {
    public:
        InterestSystem() : ZSysInterface(0) {}
        void Init() override {}
        void PrintStatus() override {}
        bool WindowDoMessages(void*) override { return false; }
        void CloseDownMain() override {}
        void CloseAllWindows() override {}
        void ReloadDLLs() override {}
        void EditorMessage(int, void*, int) override {}
        ZDllBase* AddDll(const char*) override { return nullptr; }
        bool RemoveDll(ZDllBase*) override { return false; }
        void ReloadRender() override {}
        void CloseForRestart() override {}
        void InitConfiguration() override {}
        void SetGameName(const char*) override {}
        void SetEngineData(ZEngineDataBase* engine) override { m_pEngineData = engine; }
        MYSTR ConvertFileName(const char* name) override { return MYSTR(name ? name : ""); }
        void RunMain(char*) override {}
        bool RunMainOnce(bool) override { return false; }
        void DumpAutoShots() override {}
        TIMETYPE StepTime() override { return TIMETYPE(0); }
        void StillFrame() override {}
        void ClearTime() override {}
        void ResetTime() override {}
        void CalcCycSec() override {}
        void Sleep(float) override {}
        int64_t TimeStampCounter(const char*, int) override { return 0; }
        float FRand(char* file, int line) override
        {
            EXPECT_NE(file, nullptr);
            EXPECT_GT(line, 0);
            // Actor initialization must not consume the interest-point draws or scripted callback.
            if (file && std::strstr(file, "ZHM3Actor.cpp"))
                return 0.25f;
            ++RandomCalls;
            if (file) EXPECT_NE(std::strstr(file, "ZInterestPoint"), nullptr);
            if (OnRandom) OnRandom();
            return Random;
        }
        unsigned RandomCalls = 0;
        float Random = 0.25f;
        std::function<void()> OnRandom;
    };

    // Only PF4's existing virtual interface is mocked; tracker and locations are real.
    struct InterestPathfinder final : PF4::ZInterface
    {
        float* MapNodeIdx(PF4::ZDataRef, float*, float*, PF4::EPathWayActions&, unsigned int&) override { return nullptr; }
        int GetMetaId() override { return NextType++; }
        void AddNode(PF4::ZMetaNode*, const PF4::ZLocation&) override {}
        PF4::ZMetaNode* RemoveNode(PF4::ZMetaNode* node) override { return node; }
        void MoveNodeConstrained(PF4::ZMetaNode*, const ZVector3&) override {}
        bool TeleportNode(PF4::ZMetaNode*, const ZVector3&) override { return false; }
        int FindNodes(const PF4::ZLocation& source, ZResult* output, int capacity, float distance, int type) override
        {
            ++Queries;
            Source = &source;
            Capacity = capacity;
            Distance = distance;
            Type = type;
            if (OnQuery) OnQuery();
            EXPECT_LE(Results.size(), static_cast<size_t>(capacity));
            if (Results.size() > static_cast<size_t>(capacity)) return 0;
            for (size_t i = 0; i < Results.size(); ++i) output[i] = Results[i];
            return static_cast<int>(Results.size());
        }
        void AddObstacle(PF4::ZDynamicObstacle*, const PF4::ZLocation&) override {}
        void RemoveObstacle(PF4::ZDynamicObstacle*) override {}
        void MoveObstacle(PF4::ZDynamicObstacle*, const PF4::ZLocation&) override {}
        void AddObstacle(PF4::ZDynamicObstacle*, const ZVector3&) override {}
        void MoveObstacle(PF4::ZDynamicObstacle*, const ZVector3&) override {}
        void PushOutOfObstacles(PF4::ZMetaNode*, int, ZVector3&) override {}
        bool HasObstacles() override { return false; }
        bool FindPath(PF4::ZPathRequest*) override { return false; }
        void FreePath(PF4::ZPath*) override {}
        bool AllocateBufferPath(const PF4::ZPath&, PF4::ZPath*) override { return false; }
        float FindPathLength(PF4::ZPathRequest*) override { return 0.0f; }
        bool PositionInside(const ZVector3&) override { return false; }
        bool MapLocation(const ZVector3& position, PF4::ZLocation& location) override
        {
            ++Mappings;
            MappedPosition = position;
            location.Set(position, 7, 9, true);
            if (OnMap) OnMap();
            return MapResult;
        }
        bool MapValidLocation(const ZVector3&, PF4::ZLocation&) override { return false; }
        bool MapInside(const PF4::ZLocation&, PF4::ZLocation&, bool) override { return false; }
        float ComponentHeight(int, float, float) override { return 0.0f; }
        bool MapOntoComponent(const PF4::ZLocation&, PF4::ZLocation&) override { return false; }
        int FindComponents(const PF4::ZLocation&, int*, int, float) override { return 0; }
        int CloseExit(float*) override { return 0; }
        int CloseLinks(const ZVector3&, const ZVector3&, uint32_t) override { return 0; }
        int OpenLinks(const ZVector3&, const ZVector3&, uint32_t) override { return 0; }
        int GraphCount() override { return 0; }
        void FindCornersInGraph(int, int&, float*) override {}
        float FindWallIntersection(const PF4::ZLocation&, const float[2], float, float[2][3], float[3], bool&,
            PF4::ZLocation*, bool, bool) override { return 0.0f; }
        int FindWalls(const PF4::ZLocation&, float, float*) override { return 0; }
        int FindObstacles(const PF4::ZLocation&, PF4::ZDynamicObstacle**, int) override { return 0; }
        void RemapDoorRefs(ZREF*, uint32_t) override {}

        int NextType = 11, Queries = 0, Mappings = 0, Capacity = 0, Type = 0;
        float Distance = 0.0f;
        bool MapResult = true;
        ZVector3 MappedPosition;
        const PF4::ZLocation* Source = nullptr;
        std::vector<ZResult> Results;
        std::function<void()> OnMap, OnQuery;
    };

    class InterestActor final : public ZHM3Actor
    {
    public:
        using ZHM3Actor::ZHM3Actor;
        void SendCommand(ZMSGID message, void* data, ZGEOM* caller) override
        {
            EXPECT_EQ(message, 0x91Fu);
            EXPECT_EQ(caller, nullptr);
            ASSERT_NE(data, nullptr);
            // Copy the existing packet synchronously, never retain its stack pointer.
            Packets.push_back(*static_cast<const SClothPerception*>(data));
            std::array<float, 4> needs{};
            for (int need = 1; need <= 4; ++need) needs[need - 1] = GetNeedValue(need);
            NeedsAtSend.push_back(needs);
            if (OnSend) OnSend();
        }
        void SendCommand(ZREF, ZMSGID, void*) override { ADD_FAILURE() << "Wrong SendCommand overload"; }
        void SendCommand(ZGEOM*, ZMSGID, void*) override { ADD_FAILURE() << "Wrong SendCommand overload"; }
        std::vector<SClothPerception> Packets;
        std::vector<std::array<float, 4>> NeedsAtSend;
        std::function<void()> OnSend;
    };


    // No additional state: distinguish a copied vfptr from a no-op CopyData.
    class InterestVptrProbe final : public ZInterestPoint
    {
    public:
        int32_t Command(ZMSGID, ZDATA) override { return 1234; }
    };
    static_assert(sizeof(InterestVptrProbe) == sizeof(ZInterestPoint));

    class ZInterestPointTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            g_pGameData = nullptr;
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            System = ZUniMemory::New<InterestSystem>();
            System->SetEngineData(&EngineData());
            System->m_lFrameCount = 0;
            System->FrameTime.secs = 7 * 1024 + 256;
            g_pSysInterface = System;
            EngineData().m_pPathfinder4Data = &Pathfinder;
            EngineData().m_pEntityTracker = &Tracker;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 64, 0x80000, 8192, 0x20000);
            Root = MakeGeom<ZGROUP>("interest root");
            Root->m_pGroupFirst = nullptr;
            Root->m_pGroupLast = nullptr;
            Root->m_LightList = 0;
            Root->m_NrAttachGeom = 0;
            Owner = MakeGeom<ZSTDOBJ>("interest owner");
            Owner->BaseGeom()->SetParent(Root->BaseGeom());
            ZMessageResolver::ResolveAll();
            Activate = EngineData().RegisterZMsg("Activate", 0, __FILE__, __LINE__);
            Deactivate = EngineData().RegisterZMsg("DeactivateInterestPoint", 0, __FILE__, __LINE__);
            ASSERT_NE(Activate, 0u);
            ASSERT_NE(Deactivate, 0u);
            ASSERT_NE(Activate, Deactivate);
        }

        void TearDown() override
        {
            for (auto* event : Events) event->Delete();
            while (!Geoms.empty())
            {
                auto* geom = Geoms.back();
                Geoms.pop_back();
                if (auto* actor = dynamic_cast<ZHM3Actor*>(geom))
                {
                    ZUniMemory::Delete(actor->m_pkBoid);
                    actor->m_pkBoid = nullptr;
                }
                auto* base = geom->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineData().m_pEntityTracker = nullptr;
            EngineData().m_pPathfinder4Data = nullptr;
            g_pSysInterface = &SysInterface();
            if (System) System->SetEngineData(nullptr);
            ZUniMemory::Delete(System);
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers) saved.Resolver->m_MessageID = saved.Id;
        }

        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            base->m_mMat.Reset();
            base->m_vPos.Reset();
            base->m_vCen.Reset();
            base->m_vSize.Reset();
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms.push_back(geom);
            return geom;
        }

        ZInterestPoint* Create(const char* alias = "InterestPoint")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (event) Events.push_back(event);
            return dynamic_cast<ZInterestPoint*>(event);
        }

        ZInterestPoint* Attach(ZGEOM* owner = nullptr)
        {
            auto* point = Create();
            if (point)
            {
                (owner ? owner : Owner)->AttachEvent(*point);
                // Scene/property-owned fields are deliberately seeded before use.
                point->m_fRadius = 10.0f;
                point->m_fProbability = 1.0f;
                point->m_eInterestLevel = ZInterestPoint::eInterestLevel::IL_Strange;
                point->m_eInterestType = ZInterestPoint::eInterestType::FOOD;
                point->m_lUpdateInterval = 1;
                point->m_eActivationState = ZInterestPoint::eStartActivated::True;
                point->Init();
                point->m_lFrameOffset = 0;
            }
            return point;
        }

        InterestActor* Actor()
        {
            auto* actor = MakeGeom<InterestActor>("interest actor");
            actor->BaseGeom()->SetParent(Root->BaseGeom());
            actor->m_Entity.m_Data = actor;
            actor->m_Entity.m_Type = Tracker.ActorType();
            for (int need = 1; need <= 4; ++need) actor->SetNeedValue(need, 95.0f);
            return actor;
        }

        void ExpectQuery(const ZInterestPoint& point)
        {
            EXPECT_EQ(Pathfinder.Source, &point.m_Location);
            EXPECT_EQ(Pathfinder.Capacity, 16);
            EXPECT_EQ(Pathfinder.Type, Tracker.ActorType());
            EXPECT_FLOAT_EQ(Pathfinder.Distance, point.m_fRadius);
        }

        template <typename T>
        static RTP::cNode* DataProperty(RTP::cNode* node,
            RTP::tVirtualTable<RTP::ZDataProperty<T>>* table,
            const ZInterestPoint& point, const void* member, uint32_t filter)
        {
            if (!node) { ADD_FAILURE() << "Missing data property"; return nullptr; }
            const auto* property = reinterpret_cast<const RTP::ZDataProperty<T>*>(node);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, filter);
            EXPECT_EQ(property->m_VirtualTable, table);
            const auto* serializable = reinterpret_cast<const unsigned char*>(
                static_cast<const ZSerializableBase*>(&point));
            EXPECT_EQ(static_cast<const void*>(serializable + reinterpret_cast<uintptr_t>(property->m_Offset)), member);
            return node->m_Next;
        }

        static RTP::cNode* EnumProperty(RTP::cNode* node, const ZInterestPoint& point,
            const void* member, const char* name, std::initializer_list<const char*> entries)
        {
            if (!node) { ADD_FAILURE() << "Missing enum property"; return nullptr; }
            const auto* property = reinterpret_cast<const RTP::ZEnumProperty*>(node);
            EXPECT_EQ(node->m_Name, nullptr);
            EXPECT_EQ(node->m_Filter, 1u);
            EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Enum);
            const auto* serializable = reinterpret_cast<const unsigned char*>(
                static_cast<const ZSerializableBase*>(&point));
            EXPECT_EQ(static_cast<const void*>(serializable + reinterpret_cast<uintptr_t>(property->m_Offset)), member);
            if (!property->m_Info) { ADD_FAILURE() << "Missing enum info"; return node->m_Next; }
            EXPECT_STREQ(property->m_Info->m_Name, name);
            EXPECT_EQ(property->m_Info->GetSize(), 4u);
            int value = 0;
            for (const char* entry : entries)
                EXPECT_STREQ(property->m_Info->FindItem(static_cast<uint32_t>(value++)), entry);
            size_t count = 0;
            for (auto* entry = property->m_Info->m_Last; entry && count <= entries.size(); entry = entry->m_Prev)
                ++count;
            EXPECT_EQ(count, entries.size());
            return node->m_Next;
        }

        InterestPathfinder Pathfinder;
        ZEntityTracker Tracker{&Pathfinder};
        InterestSystem* System = nullptr;
        ZGROUP* Root = nullptr;
        ZSTDOBJ* Owner = nullptr;
        ZMSGID Activate = 0, Deactivate = 0;
        std::vector<ZBaseConRout*> Events;
    private:
        std::vector<ZGEOM*> Geoms;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> Resolvers;
        InterestMaterials MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        InterestSavedValue<BS_Runtime::ZMaterialDescriptionDB*> SavedMaterials{BS_Runtime::ZMaterialDescriptionDB::m_Instance};
        InterestSavedValue<ZGameData*> SavedGame{g_pGameData};
        InterestSavedValue<ZRenderBaseDll*> SavedRender{g_pRenderDll};
        InterestSavedValue<ZGeomBuffer*> SavedBuffer{ZGeomBuffer::m_Instance};
        InterestSavedValue<ZEventBuffer*> SavedEvents{ZEventBuffer::m_Instance};
        InterestSavedValue<ZGeomEventListBuffers*> SavedLists{ZGeomEventList::m_pGeomEventListBuffers};
        InterestSavedValue<uint32_t> SavedDeleteType{ZGeomBuffer::m_lDeleteGeomType};
        InterestSavedValue<const char*> SavedName{g_pGeomName};
        InterestSavedValue<ZBaseGeom*> SavedBase{g_pBaseGeom};
        InterestSavedValue<uint32_t> SavedDirectRef{ZEventBase::m_DirectRef};
        InterestSavedValue<bool> SavedLock{ZEventBase::m_LockCreation};
        InterestSavedValue<ZEventBase::EStatus> SavedStatus{ZEventBase::m_DefaultStatus};
        InterestSavedValue<TScenePropertyID> SavedDust{ZIKLNKOBJ::ContactDepris};
        InterestSavedValue<TAudioPropertyID> SavedContact{ZLNKWHANDS::m_MaterialProperty_SoundContact};
        InterestSavedValue<TAudioPropertyID> SavedSound{ZLNKWHANDS::m_MaterialProperty_SoundMaterial};
        InterestSavedValue<bool> SavedAnims{ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS};
        InterestSavedValue<ZMSGID> SavedCutSequenceEnd{ZLNKWHANDS::s_msgCutSequenceEnd};
    };

    TEST_F(ZInterestPointTest, BothAliasesExposeNativeFactoryMetadata)
    {
        auto& factory = ZBaseConRout::GetFactory();
        const auto* qualified = factory.Find("ZGEOM_InterestPoint");
        const auto* shortName = factory.Find("InterestPoint");
        ASSERT_NE(qualified, nullptr);
        ASSERT_NE(shortName, nullptr);
        EXPECT_EQ(qualified->m_pCreator, shortName->m_pCreator);
        for (const char* alias : {"ZGEOM_InterestPoint", "InterestPoint"})
        {
            SCOPED_TRACE(alias);
            auto* point = Create(alias);
            ASSERT_NE(point, nullptr);
            EXPECT_STREQ(point->EventName(), "InterestPoint");
            EXPECT_EQ(point->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_EQ(point->m_lRoutCases, 48u);
            EXPECT_EQ(point->m_lEventAllocSize, 0x74u / 4);
            EXPECT_EQ(ZEventBase::RefToPtr(point->GetRef()), point);
            const auto* info = point->GetRoutClassInfo();
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_InterestPoint");
            EXPECT_STREQ(info->RoutName(), "InterestPoint");
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
            EXPECT_EQ(info->m_lSize, 0x74u);
            EXPECT_EQ(info->m_lPrio, 0);
            EXPECT_EQ(info->RoutCases(), 48u);
        }
    }

    TEST_F(ZInterestPointTest, ConstructorInitializesLocationRadiusProbabilityButNotPropertyOwnedScalars)
    {
        auto& buffer = ZEventBuffer::Instance();
        ASSERT_EQ(buffer.m_lNrAllocatedEvents, 0u);
        ASSERT_NE(buffer.m_pEventRam, nullptr);
        std::memset(buffer.m_pEventRam, 0xA5, buffer.m_lEventRamSize);
        auto* point = Create();
        ASSERT_NE(point, nullptr);
        PF4::ZLocation expected;
        ExpectLocation(point->m_Location, expected);
        EXPECT_FLOAT_EQ(point->m_fRadius, 0.0f);
        EXPECT_FLOAT_EQ(point->m_fProbability, 0.0f);
        EXPECT_EQ(point->m_pBaseGeom, nullptr);
        const auto* bytes = reinterpret_cast<const unsigned char*>(point);
        // Inspect representations, not poisoned bool/enum values. ZVector3 may auto-zero.
        for (size_t offset = 0x44; offset < 0x48; ++offset) EXPECT_EQ(bytes[offset], 0xA5u);
        for (size_t offset = 0x5C; offset < sizeof(*point); ++offset) EXPECT_EQ(bytes[offset], 0xA5u);
    }

    TEST_F(ZInterestPointTest, SixAnonymousPropertiesHaveExactOrderFiltersTypesAndEnumSchema)
    {
        auto* point = Create();
        ASSERT_NE(point, nullptr);
        const auto& info = static_cast<ZEventBase*>(point)->GetProperties();
        EXPECT_EQ(&info, &ZInterestPoint::Info);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        EXPECT_EQ(info.Name, nullptr);
        auto* node = DataProperty(info.First, &RTP::VirtualTables::Data_float, *point, &point->m_fRadius, 3);
        node = DataProperty(node, &RTP::VirtualTables::Data_float, *point, &point->m_fProbability, 3);
        node = EnumProperty(node, *point, &point->m_eInterestLevel, "eInterestLevel",
            {"IL_Neutral", "IL_Interesting", "IL_Strange", "IL_Suspicious"});
        node = EnumProperty(node, *point, &point->m_eInterestType, "eInterestType",
            {"FOOD", "DRINK", "TOILET", "INTERESTING"});
        node = DataProperty(node, &RTP::VirtualTables::Data_uint, *point, &point->m_lUpdateInterval, 1);
        node = EnumProperty(node, *point, &point->m_eActivationState, "eStartActivated", {"False", "True"});
        EXPECT_EQ(node, nullptr);
    }

    TEST_F(ZInterestPointTest, CopyDataCopiesOnlyTheFirstPointerIncludingANonNativeVptr)
    {
        auto* source = Attach();
        auto* destination = Attach();
        ASSERT_NE(source, nullptr);
        ASSERT_NE(destination, nullptr);
        source->m_fRadius = 123.0f;
        source->m_lFrameOffset = 17;
        source->m_TimerInterval = 29.0f;
        destination->m_fRadius = -7.0f;
        destination->m_TimerInterval = 3.0f;
        std::array<unsigned char, sizeof(ZInterestPoint)> before{}, sourceBefore{};
        std::memcpy(before.data(), destination, before.size());
        std::memcpy(sourceBefore.data(), source, sourceBefore.size());
        static_cast<ZEventBase*>(destination)->CopyData(source);
        EXPECT_EQ(std::memcmp(destination, before.data(), before.size()), 0);
        EXPECT_EQ(std::memcmp(source, sourceBefore.data(), sourceBefore.size()), 0);

        const auto* info = ZBaseConRout::GetFactory().Find("InterestPoint");
        ASSERT_NE(info, nullptr);
        auto* probe = ZBaseConRout::ZRoutCreator::Create::Do<InterestVptrProbe>(*info);
        ASSERT_NE(probe, nullptr);
        Events.push_back(probe);
        EXPECT_NE(std::memcmp(probe, before.data(), sizeof(void*)), 0);
        static_cast<ZEventBase*>(destination)->CopyData(probe);
        EXPECT_EQ(std::memcmp(destination, probe, sizeof(void*)), 0);
        EXPECT_EQ(std::memcmp(reinterpret_cast<const unsigned char*>(destination) + sizeof(void*),
            before.data() + sizeof(void*), before.size() - sizeof(void*)), 0);
        // Restore the native vfptr before the factory destroys this native object.
        std::memcpy(static_cast<void*>(destination), before.data(), sizeof(void*));
        destination->CopyData(destination);
        EXPECT_EQ(std::memcmp(destination, before.data(), before.size()), 0);
    }

    TEST_F(ZInterestPointTest, CommandsChangeOnlyActivationWithoutSchedulingFrameUpdates)
    {
        auto* point = Attach();
        ASSERT_NE(point, nullptr);
        const auto cases = point->m_lRoutCases;
        const auto lists = point->m_lEventLists;
        const auto* schedule = point->m_pScheduleEvent;
        const int mappings = Pathfinder.Mappings;
        int payload = 27;
        point->m_eActivationState = static_cast<ZInterestPoint::eStartActivated>(7);
        const auto unknown = EngineData().RegisterZMsg("InterestPointIgnored", 0, __FILE__, __LINE__);
        EXPECT_EQ(point->Command(unknown, &payload), 0);
        EXPECT_EQ(static_cast<int>(point->m_eActivationState), 7);
        for (const auto message : {Deactivate, Activate, Activate, Deactivate})
        {
            EXPECT_EQ(point->Command(message, &payload), 0);
            EXPECT_EQ(point->m_eActivationState, message == Activate
                ? ZInterestPoint::eStartActivated::True : ZInterestPoint::eStartActivated::False);
            EXPECT_EQ(point->m_lRoutCases, cases);
            EXPECT_EQ(point->m_lEventLists, lists);
            EXPECT_EQ(point->m_pScheduleEvent, schedule);
        }
        EXPECT_EQ(payload, 27);
        EXPECT_EQ(Pathfinder.Mappings, mappings);
        EXPECT_EQ(Pathfinder.Queries, 0);
        EXPECT_EQ(System->RandomCalls, 0u);
    }

    TEST_F(ZInterestPointTest, StaticInitCachesWorldPositionMapsEvenOnFailureAndAssignsConsecutiveOffsets)
    {
        Owner->BaseGeom()->m_vPos = {12.0f, 34.0f, 56.0f};
        Pathfinder.MapResult = false;
        auto* first = Attach();
        ASSERT_NE(first, nullptr);
        EXPECT_FALSE(first->m_bOwnerIsActor);
        EXPECT_EQ(first->m_rSource, Owner->GetRef());
        ExpectPosition(first->m_vPosition, Owner->BaseGeom()->m_vPos);
        EXPECT_EQ(Pathfinder.Mappings, 1);
        ExpectPosition(Pathfinder.MappedPosition, first->m_vPosition);
        EXPECT_EQ(first->m_Location.Graph(), 7);
        EXPECT_EQ(first->m_Location.Component(), 9);
        EXPECT_EQ(first->m_Location.Inside(), 1u);
        // Do not assume a process-static counter starts at zero in this test's order.
        first->Init();
        const auto offset = first->m_lFrameOffset;
        auto* second = Create();
        ASSERT_NE(second, nullptr);
        Owner->AttachEvent(*second);
        second->Init();
        EXPECT_EQ(second->m_lFrameOffset, offset + uint32_t{1});
        second->Init();
        EXPECT_EQ(second->m_lFrameOffset, offset + uint32_t{2});
    }

    TEST_F(ZInterestPointTest, ActorInitAndUpdateCopyEntityLocationWithoutChangingCachedPositionOrMapping)
    {
        auto* actor = Actor();
        const int mappings = Pathfinder.Mappings;
        actor->m_Entity.m_Location.Set({11.0f, 22.0f, 33.0f}, 4, 5, true);
        actor->BaseGeom()->m_vPos = {100.0f, 200.0f, 300.0f};
        auto* point = Create();
        ASSERT_NE(point, nullptr);
        actor->AttachEvent(*point);
        point->m_vPosition = {-1.0f, -2.0f, -3.0f};
        point->Init();
        EXPECT_TRUE(point->m_bOwnerIsActor);
        EXPECT_EQ(point->m_rSource, actor->GetRef());
        ExpectLocation(point->m_Location, actor->m_Entity.m_Location);
        ExpectPosition(point->m_vPosition, {-1.0f, -2.0f, -3.0f});
        EXPECT_EQ(Pathfinder.Mappings, mappings);
        actor->m_Entity.m_Location.Set({44.0f, 55.0f, 66.0f}, 8, 10, false);
        point->UpdateLocation();
        ExpectLocation(point->m_Location, actor->m_Entity.m_Location);
        ExpectPosition(point->m_vPosition, {-1.0f, -2.0f, -3.0f});
        EXPECT_EQ(Pathfinder.Mappings, mappings);
    }

    // The source=0 fallback is not synthesized here: CalcDeriveIds gives the
    // ZGEOM root id/mask 0/0, so every real geometry owner passes that RTTI check.

    TEST_F(ZInterestPointTest, InactiveReturnsBeforeCadenceOrRandomEvenWithZeroPeriod)
    {
        auto* point = Attach();
        ASSERT_NE(point, nullptr);
        point->m_eActivationState = ZInterestPoint::eStartActivated::False;
        point->m_lUpdateInterval = 0;
        point->m_fProbability = -1.0f;
        Owner->BaseGeom()->m_vPos = {100.0f, 0.0f, 0.0f};
        point->FrameUpdate();
        EXPECT_EQ(Pathfinder.Mappings, 1);
        EXPECT_EQ(Pathfinder.Queries, 0);
        EXPECT_EQ(System->RandomCalls, 0u);
        ExpectPosition(point->m_vPosition, {0.0f, 0.0f, 0.0f});
    }

    TEST_F(ZInterestPointTest, CadenceUsesFrameOffsetAndUnsignedAdditionWraparound)
    {
        auto* point = Attach();
        ASSERT_NE(point, nullptr);
        struct Case { uint32_t Frame, Offset, Period; bool Due; };
        const Case cases[] = {
            {0, 0, 3, true}, {1, 0, 3, false}, {1, 2, 3, true},
            {4, 2, 3, true}, {5, 2, 3, false},
            {1, 0xFFFFFFFFu, 0x80000000u, true},
            {2, 0xFFFFFFFFu, 0x80000000u, false},
            {0x80000000u, 0, 0x80000000u, true},
            {0xFFFFFFFFu, 0, 0xFFFFFFFFu, true}};
        for (const auto& entry : cases)
        {
            SCOPED_TRACE(entry.Frame);
            SCOPED_TRACE(entry.Offset);
            System->m_lFrameCount = entry.Frame;
            point->m_lFrameOffset = entry.Offset;
            point->m_lUpdateInterval = entry.Period;
            const int before = Pathfinder.Queries;
            point->FrameUpdate();
            EXPECT_EQ(Pathfinder.Queries, before + (entry.Due ? 1 : 0));
            if (entry.Due) ExpectQuery(*point);
        }
        EXPECT_EQ(System->RandomCalls, 0u);
    }

    TEST_F(ZInterestPointTest, RefreshUsesStrictThreeDimensionalThirtyUnitDistanceOnlyWhenDue)
    {
        auto* point = Attach();
        ASSERT_NE(point, nullptr);
        struct Case { ZVector3 Position; bool Refresh; };
        const Case cases[] = {
            {{30.0f, 0.0f, 0.0f}, false}, {{0.0f, 30.0f, 0.0f}, false},
            {{0.0f, 0.0f, 30.0f}, false}, {{18.0f, 24.0f, 0.0f}, false},
            {{30.01f, 0.0f, 0.0f}, true}, {{0.0f, -30.01f, 0.0f}, true}};
        for (const auto& entry : cases)
        {
            point->m_vPosition.Reset();
            Owner->BaseGeom()->m_vPos = entry.Position;
            const int before = Pathfinder.Mappings;
            point->FrameUpdate();
            EXPECT_EQ(Pathfinder.Mappings, before + (entry.Refresh ? 1 : 0));
            ExpectPosition(point->m_vPosition, entry.Refresh ? entry.Position : ZVector3(0.0f));
        }
        point->m_lUpdateInterval = 2;
        System->m_lFrameCount = 1;
        Owner->BaseGeom()->m_vPos = {1000.0f, 2000.0f, 3000.0f};
        const int before = Pathfinder.Mappings;
        point->FrameUpdate();
        EXPECT_EQ(Pathfinder.Mappings, before);
    }

    TEST_F(ZInterestPointTest, ProbabilityDrawsOffCadenceAndUsesStrictGreaterComparison)
    {
        auto* point = Attach();
        ASSERT_NE(point, nullptr);
        struct Case { float Probability, Random; bool Draw, Query; };
        const float nan = std::numeric_limits<float>::quiet_NaN();
        const Case cases[] = {
            {0.5f, 0.5f, true, true}, {0.5f, 0.5001f, true, false},
            {0.0f, 0.0f, true, true}, {0.0f, 0.01f, true, false},
            {-0.1f, 0.0f, true, false}, {1.0f, 2.0f, false, true},
            {2.0f, 3.0f, false, true}, {nan, 0.75f, false, true},
            {0.5f, nan, true, true}};
        for (const auto& entry : cases)
        {
            SCOPED_TRACE(entry.Probability);
            point->m_fProbability = entry.Probability;
            System->Random = entry.Random;
            const auto draws = System->RandomCalls;
            const int queries = Pathfinder.Queries;
            point->FrameUpdate();
            EXPECT_EQ(System->RandomCalls, draws + (entry.Draw ? 1u : 0u));
            EXPECT_EQ(Pathfinder.Queries, queries + (entry.Query ? 1 : 0));
        }
        point->m_fProbability = 0.5f;
        point->m_lUpdateInterval = 2;
        System->m_lFrameCount = 1;
        System->Random = 0.25f;
        const auto draws = System->RandomCalls;
        const int queries = Pathfinder.Queries;
        point->FrameUpdate();
        EXPECT_EQ(System->RandomCalls, draws + 1);
        EXPECT_EQ(Pathfinder.Queries, queries);
    }

    TEST_F(ZInterestPointTest, RefreshPrecedesRejectedRandomAndCadenceIsRecheckedAfterRandom)
    {
        auto* point = Attach();
        ASSERT_NE(point, nullptr);
        point->m_fProbability = 0.5f;
        Owner->BaseGeom()->m_vPos = {40.0f, 0.0f, 0.0f};
        System->Random = 0.75f;
        System->OnRandom = [&]
        {
            EXPECT_EQ(Pathfinder.Mappings, 2);
            EXPECT_EQ(Pathfinder.Queries, 0);
            ExpectPosition(point->m_vPosition, Owner->BaseGeom()->m_vPos);
        };
        point->FrameUpdate();
        EXPECT_EQ(Pathfinder.Queries, 0);

        point->m_lUpdateInterval = 2;
        System->Random = 0.25f;
        System->OnRandom = [&] { System->m_lFrameCount = 1; };
        point->FrameUpdate(); // Initially due, no longer due after FRand.
        EXPECT_EQ(Pathfinder.Queries, 0);
        System->OnRandom = [&] { System->m_lFrameCount = 2; };
        point->FrameUpdate(); // Initially off-cadence, due after FRand.
        EXPECT_EQ(Pathfinder.Queries, 1);
        ExpectQuery(*point);
    }

    TEST_F(ZInterestPointTest, EveryNonzeroActivationValueRunsAndActorRefreshStillLeavesCachedPositionAlone)
    {
        auto* actor = Actor();
        const int mappings = Pathfinder.Mappings;
        auto* point = Attach(actor);
        ASSERT_NE(point, nullptr);
        point->m_eActivationState = static_cast<ZInterestPoint::eStartActivated>(-7);
        point->m_vPosition = {1.0f, 2.0f, 3.0f};
        actor->BaseGeom()->m_vPos = {100.0f, 200.0f, 300.0f};
        actor->m_Entity.m_Location.Set({9.0f, 8.0f, 7.0f}, 3, 6, true);
        point->FrameUpdate();
        EXPECT_EQ(Pathfinder.Queries, 1);
        EXPECT_EQ(Pathfinder.Mappings, mappings);
        ExpectLocation(point->m_Location, actor->m_Entity.m_Location);
        ExpectPosition(point->m_vPosition, {1.0f, 2.0f, 3.0f});
    }

    TEST_F(ZInterestPointTest, FourInterestTypesSendExistingPacketAndResetOnlySelectedNeedAfterDispatch)
    {
        auto* point = Attach();
        auto* actor = Actor();
        ASSERT_NE(point, nullptr);
        point->m_vPosition = {2.0f, 3.0f, 4.0f};
        Pathfinder.Results = {{6.25f, &actor->m_Entity}};
        const int events[] = {40, 41, 42, 39};
        for (int type = 0; type < 4; ++type)
        {
            SCOPED_TRACE(type);
            point->m_eInterestType = static_cast<ZInterestPoint::eInterestType>(type);
            point->m_eInterestLevel = static_cast<ZInterestPoint::eInterestLevel>(type);
            for (int need = 1; need <= 4; ++need) actor->SetNeedValue(need, 91.0f + need);
            actor->OnSend = [&]
            {
                EXPECT_FLOAT_EQ(actor->GetNeedValue(type + 1), 92.0f + type);
                actor->SetNeedValue(type + 1, 73.0f);
            };
            point->FrameUpdate();
            ASSERT_EQ(actor->Packets.size(), static_cast<size_t>(type + 1));
            const auto& packet = actor->Packets.back();
            EXPECT_EQ(packet.iEvent, events[type]);
            EXPECT_FLOAT_EQ(packet.fDistance, 6.25f);
            ExpectPosition(packet.vPosition, point->m_vPosition);
            EXPECT_EQ(packet.rPlayer, Owner->GetRef());
            EXPECT_EQ(packet.iState, type);
            EXPECT_EQ(packet.rSuit, 0u);
            EXPECT_FLOAT_EQ(packet.fTime, 7.25f);
            EXPECT_EQ(packet.iExtra, 0);
            for (int need = 1; need <= 4; ++need)
            {
                EXPECT_FLOAT_EQ(actor->NeedsAtSend.back()[need - 1], 91.0f + need);
                EXPECT_FLOAT_EQ(actor->GetNeedValue(need), need == type + 1 ? 0.0f : 91.0f + need);
            }
        }
        actor->OnSend = {};
    }

    TEST_F(ZInterestPointTest, NeedThresholdIsStrictlyGreaterThanNinety)
    {
        auto* point = Attach();
        auto* actor = Actor();
        ASSERT_NE(point, nullptr);
        Pathfinder.Results = {{1.0f, &actor->m_Entity}};
        const float nan = std::numeric_limits<float>::quiet_NaN();
        const float values[] = {-1.0f, 0.0f, 89.99f, 90.0f,
            std::nextafter(90.0f, 100.0f), 100.0f, nan};
        for (int type = 0; type < 4; ++type)
        {
            point->m_eInterestType = static_cast<ZInterestPoint::eInterestType>(type);
            for (const float value : values)
            {
                SCOPED_TRACE(type);
                SCOPED_TRACE(value);
                actor->SetNeedValue(type + 1, value);
                const auto before = actor->Packets.size();
                point->FrameUpdate();
                EXPECT_EQ(actor->Packets.size(), before + (value > 90.0f ? 1u : 0u));
                const float after = actor->GetNeedValue(type + 1);
                if (std::isnan(value)) EXPECT_TRUE(std::isnan(after));
                else EXPECT_FLOAT_EQ(after, value > 90.0f ? 0.0f : value);
            }
        }
    }

    TEST_F(ZInterestPointTest, FiltersExactMetaTypeAndStrictReturnedDistanceWithoutRecomputingWorldDistance)
    {
        auto* point = Attach();
        auto* actor = Actor();
        ASSERT_NE(point, nullptr);
        actor->BaseGeom()->m_vPos = {10000.0f, 20000.0f, 30000.0f};
        PF4::ZMetaNode hero, reservation, wrong;
        hero.m_Type = Tracker.HeroType();
        reservation.m_Type = Tracker.ReservedType();
        wrong.m_Type = Tracker.ActorType() | 0x100;
        // Null data is valid here only because these non-actor nodes must be filtered first.
        Pathfinder.Results = {{0.0f, &hero}, {0.0f, &reservation}, {0.0f, &wrong}};
        point->FrameUpdate();
        EXPECT_TRUE(actor->Packets.empty());
        const float distances[] = {std::nextafter(10.0f, 0.0f), 10.0f, 10.01f,
            -1.0f, std::numeric_limits<float>::quiet_NaN()};
        for (const float distance : distances)
        {
            SCOPED_TRACE(distance);
            actor->SetNeedValue(1, 95.0f);
            Pathfinder.Results = {{distance, &actor->m_Entity}};
            const auto before = actor->Packets.size();
            point->FrameUpdate();
            EXPECT_EQ(actor->Packets.size(), before + (distance < point->m_fRadius ? 1u : 0u));
            if (distance < point->m_fRadius)
                EXPECT_FLOAT_EQ(actor->Packets.back().fDistance, distance);
        }
        ExpectQuery(*point);
    }

    TEST_F(ZInterestPointTest, ProcessesAllSixteenResultsInOrderAndUsesLiveNeedAfterSynchronousSend)
    {
        auto* point = Attach();
        ASSERT_NE(point, nullptr);
        std::array<InterestActor*, 16> actors{};
        std::vector<int> order;
        for (int i = 0; i < 16; ++i)
        {
            actors[i] = Actor();
            actors[i]->OnSend = [&, i] { order.push_back(i); };
            Pathfinder.Results.push_back({static_cast<float>(i) * 0.25f, &actors[i]->m_Entity});
        }
        point->FrameUpdate();
        ExpectQuery(*point);
        ASSERT_EQ(order.size(), actors.size());
        for (int i = 0; i < 16; ++i)
        {
            EXPECT_EQ(order[i], i);
            ASSERT_EQ(actors[i]->Packets.size(), 1u);
            EXPECT_FLOAT_EQ(actors[i]->Packets[0].fDistance, static_cast<float>(i) * 0.25f);
            EXPECT_FLOAT_EQ(actors[i]->GetNeedValue(1), 0.0f);
            actors[i]->OnSend = {};
        }
        // The same actor returned twice cannot consume the same need twice.
        actors[0]->SetNeedValue(1, 95.0f);
        Pathfinder.Results = {{1.0f, &actors[0]->m_Entity}, {2.0f, &actors[0]->m_Entity}};
        point->FrameUpdate();
        EXPECT_EQ(actors[0]->Packets.size(), 2u);
        EXPECT_FLOAT_EQ(actors[0]->GetNeedValue(1), 0.0f);
    }
}
