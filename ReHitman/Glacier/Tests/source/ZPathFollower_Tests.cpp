#include <BloodMoney/Game/PF/ZPathFollower.h>
#include <BloodMoney/Game/OnLevel/ZUsePoint.h>
#include <Glacier/CBaseEvent.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZLIST.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZSTL/MYSTR.h>
#include <Tests/EngineFixture.h>

#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <stdexcept>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using Hitman::EScriptPathType;
    using Hitman::ZPathFollower;
    using Hitman::ZUsePoint;

    static_assert(sizeof(ZPathFollower) == 0x6C);
    static_assert(std::is_base_of_v<CBaseEvent<ZGEOM>, ZPathFollower>);
    static_assert(std::is_same_v<ZPathFollower::ePathType, EScriptPathType>);
    static_assert(std::is_same_v<std::underlying_type_t<EScriptPathType>, int>);
    static_assert(std::is_same_v<decltype(&ZPathFollower::GetNextWaypoint), ZREF (ZPathFollower::*)()>);
    static_assert(std::is_same_v<decltype(&ZPathFollower::UnknownCommand), decltype(&ZBaseConRout::UnknownCommand)>);
    static_assert(static_cast<int>(EScriptPathType::LOOPING) == 0);
    static_assert(static_cast<int>(EScriptPathType::PINGPONG) == 1);
    static_assert(static_cast<int>(EScriptPathType::RANDOM) == 2);
    static_assert(static_cast<int>(EScriptPathType::ONEWAY) == 3);
    static_assert(offsetof(ZPathFollower, m_WaypointLists) == 0x30);
    static_assert(offsetof(ZPathFollower, m_pCurrentWaypointList) == 0x4C);
    static_assert(offsetof(ZPathFollower, m_iWaypointListCount) == 0x50);
    static_assert(offsetof(ZPathFollower, m_iWaypointCount) == 0x54);
    static_assert(offsetof(ZPathFollower, m_ePathType) == 0x58);
    static_assert(offsetof(ZPathFollower, m_bUseWalk) == 0x5C);
    static_assert(offsetof(ZPathFollower, m_bUseClosestOnStart) == 0x5D);
    static_assert(offsetof(ZPathFollower, m_bPlayAnimsWhileWalking) == 0x5E);
    static_assert(offsetof(ZPathFollower, m_iWaypointDirection) == 0x60);
    static_assert(offsetof(ZPathFollower, m_iWaypointIndex) == 0x64);
    static_assert(offsetof(ZPathFollower, m_bValid) == 0x68);

    class PathFollowerSystem final : public ZSysInterface
    {
    public:
        PathFollowerSystem() : ZSysInterface(0) {}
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
            ++Calls;
            return Value;
        }
        float Value = 0.0f;
        unsigned Calls = 0;
    };

    class PathFollowerHost final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;
        using ZSTDOBJ::SendCommand;
        void SendCommand(ZMSGID message, void* data, ZGEOM* target) override
        {
            EXPECT_EQ(message, 2116u);
            EXPECT_EQ(data, nullptr);
            EXPECT_EQ(target, nullptr);
            ++Ended;
        }
        unsigned Ended = 0;
    };

    class PathFollowerStream final : public ISerializerStream
    {
    public:
        PathFollowerStream(bool saving = false)
            : ISerializerStream(TYPE_DataOnly, CONTENT_SimpleRepack), Saving(saving) {}
        ~PathFollowerStream() override { End(); }
        bool IsSaving() const override { return Saving; }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        void ExchangeREF(ZToken, IREFConverter* converter) override
        {
            ++References;
            if (Saving) Reference = converter->GetRef();
            else converter->SetRef(Reference);
        }
        void ExchangeReftab(ZToken, REFTAB* table) override { Table = table; ++Tables; }
        ZToken GetToken(const char* name) override { EXPECT_EQ(name, nullptr); return ZToken::Void; }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, EPropertyType) override { ++Headers; }
        void ExchangeFooter(EPropertyType) override { ++Footers; }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void* value, const ZEnumInfo* info) override
        {
            ASSERT_EQ(info->GetSize(), sizeof(Integer));
            Enum = info;
            Address = value;
            if (Saving) std::memcpy(&Integer, value, sizeof(Integer));
            else std::memcpy(value, &Integer, sizeof(Integer));
        }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float&) override { ADD_FAILURE(); }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t&) override { ADD_FAILURE(); }
        void ExchangeData(int32_t& value) override
        {
            Address = &value;
            if (Saving) Integer = value;
            else value = Integer;
        }
        void ExchangeData(bool& value) override
        {
            Address = &value;
            if (Saving) Boolean = value;
            else value = Boolean;
        }
        bool Saving;
        bool Boolean = false;
        int Integer = 0;
        ZREF Reference = 0;
        REFTAB* Table = nullptr;
        const ZEnumInfo* Enum = nullptr;
        void* Address = nullptr;
        unsigned References = 0, Tables = 0, Headers = 0, Footers = 0;
    };

    template <typename T>
    void ExpectProperty(RTP::cNode* node, RTP::tVirtualTable<RTP::ZDataProperty<T>>* table, uintptr_t offset)
    {
        const auto* property = reinterpret_cast<const RTP::ZDataProperty<T>*>(node);
        EXPECT_EQ(property->m_VirtualTable, table);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset) + RTP::SerializableSubobjectDelta<ZPathFollower>(), offset);
    }

    class PathFollowerTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            EngineFixture::SetUp();
            Random = ZUniMemory::New<PathFollowerSystem>();
            Random->SetEngineData(&EngineData());
            g_pSysInterface = Random;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 32, 32768, 4096, 8192);
            Host = Geom<PathFollowerHost>();
            Follower = Event();
            ASSERT_NE(Follower, nullptr);
        }
        void TearDown() override
        {
            while (EventCount)
            {
                auto* event = Events[--EventCount];
                event->m_pBaseGeom = nullptr;
                event->Delete();
            }
            while (GeomCount)
            {
                auto* geom = Geoms[--GeomCount];
                auto* base = geom->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            g_pSysInterface = &SysInterface();
            if (Random) Random->SetEngineData(nullptr);
            ZUniMemory::Delete(Random);
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }
        template <typename T> T* Geom()
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>("path follower test", base);
            Geoms[GeomCount++] = geom;
            base->m_mMat.Reset();
            base->m_vPos = ZVector3(0, 0, 0);
            return geom;
        }
        ZPathFollower* Event(const char* name = "PathFollower")
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            EXPECT_NE(event, nullptr);
            if (!event) return nullptr;
            Events[EventCount++] = event;
            auto* follower = dynamic_cast<ZPathFollower*>(event);
            EXPECT_NE(follower, nullptr);
            if (!follower) return nullptr;
            follower->m_pBaseGeom = Host;
            follower->m_iWaypointListCount = 0;
            follower->m_iWaypointCount = 0;
            follower->m_ePathType = EScriptPathType::LOOPING;
            follower->m_bUseWalk = false;
            follower->m_bUseClosestOnStart = false;
            follower->m_bPlayAnimsWhileWalking = false;
            follower->m_iWaypointDirection = 1;
            follower->m_iWaypointIndex = -1;
            return follower;
        }
        ZLIST* List(std::initializer_list<ZREF> refs = {})
        {
            auto* list = Geom<ZLIST>();
            list->m_pZList = ZUniMemory::New<REFTAB>(4, 0);
            for (auto ref : refs) list->m_pZList->Add(ref);
            return list;
        }
        ZSTDOBJ* Waypoint(float x, float y = 0.0f, float z = 0.0f)
        {
            auto* point = Geom<ZSTDOBJ>();
            point->BaseGeom()->m_vPos = ZVector3(x, y, z);
            return point;
        }
        ZUsePoint* UsePoint(float probability, bool locked = false)
        {
            auto* point = Geom<ZUsePoint>();
            point->m_fProbability = probability;
            point->m_bLocked = locked;
            return point;
        }
        void Select(ZLIST* list)
        {
            Follower->SetExternalWaypointList(list->GetRef());
            EXPECT_EQ(Follower->m_pCurrentWaypointList, list);
        }
        void ExpectSelection(ZGEOM* list, int count, int index, int direction, bool valid)
        {
            EXPECT_EQ(Follower->m_pCurrentWaypointList, list);
            EXPECT_EQ(Follower->m_iWaypointCount, count);
            EXPECT_EQ(Follower->m_iWaypointIndex, index);
            EXPECT_EQ(Follower->m_iWaypointDirection, direction);
            EXPECT_EQ(Follower->m_bValid, valid);
        }
        void ExpectSequence(std::initializer_list<int> indices, ZLIST* list)
        {
            for (int index : indices)
            {
                SCOPED_TRACE(index);
                EXPECT_EQ(Follower->GetNextWaypoint(), list->m_pZList->GetRefNr(index));
                EXPECT_EQ(Follower->m_iWaypointIndex, index);
            }
        }
        PathFollowerHost* Host = nullptr;
        ZPathFollower* Follower = nullptr;
        PathFollowerSystem* Random = nullptr;
        ZGEOM* Geoms[32]{};
        ZBaseConRout* Events[8]{};
        unsigned GeomCount = 0, EventCount = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };
}

TEST_F(PathFollowerTest, FactoryRegistersBothNativeNamesSizeCasesAndPriority)
{
    auto* alias = Event("ZGEOM_PathFollower");
    ASSERT_NE(alias, nullptr);
    EXPECT_EQ(Follower->GetRoutClassInfo(), &ZPathFollower::ZPathFollower_Producer2.m_Data);
    EXPECT_EQ(alias->GetRoutClassInfo(), &ZPathFollower::ZPathFollower_Producer.m_Data);
    for (auto* follower : {Follower, alias})
    {
        const auto* info = follower->GetRoutClassInfo();
        EXPECT_EQ(info->Size(), 0x6Cu);
        EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_PathFollower");
        EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
        EXPECT_STREQ(follower->EventName(), "PathFollower");
        EXPECT_EQ(info->RoutCases(), 0u);
        EXPECT_EQ(info->m_lPrio, 0);
        EXPECT_EQ(follower->m_lRoutCases, 0u);
        EXPECT_EQ(follower->GetEventPriority(), ZEventBase::PRIORITY_Normal);
        EXPECT_EQ(&follower->GetProperties(), &ZPathFollower::Info);
        EXPECT_EQ(ZEventBase::RefToPtr(follower->GetRef()), follower);
    }
}

TEST_F(PathFollowerTest, ConstructorOnlyInitializesTableCurrentListAndValidityOnPoisonedArena)
{
    for (const unsigned char poison : {0xA5, 0x5A})
    {
        SCOPED_TRACE(static_cast<unsigned>(poison));
        auto* storage = ZEventBuffer::Instance().AllocEventRam(sizeof(ZPathFollower));
        ASSERT_NE(storage, nullptr);
        // Preserve the event arena's allocation-size header, as in the existing event fixtures.
        std::memset(reinterpret_cast<unsigned char*>(storage) + 0x30, poison, sizeof(ZPathFollower) - 0x30);
        auto* follower = znew_placement(reinterpret_cast<ZPathFollower*>(storage));
        follower->InitBaseConRout(&ZPathFollower::ZPathFollower_Producer.m_Data);
        Events[EventCount++] = follower;
        EXPECT_EQ(follower->m_WaypointLists.m_lRefsPrBlk, 4);
        EXPECT_EQ(follower->m_WaypointLists.EleSize, 1);
        EXPECT_EQ(follower->m_WaypointLists.Count(), 0);
        EXPECT_EQ(follower->m_WaypointLists.TabFirstPtr, nullptr);
        EXPECT_EQ(follower->m_WaypointLists.TabBlockPtr, nullptr);
        EXPECT_EQ(follower->m_pCurrentWaypointList, nullptr);
        EXPECT_TRUE(follower->m_bValid);
        const auto* bytes = reinterpret_cast<const unsigned char*>(follower);
        for (size_t i = 0x50; i < 0x68; ++i) EXPECT_EQ(bytes[i], poison) << i;
        for (size_t i = 0x69; i < 0x6C; ++i) EXPECT_EQ(bytes[i], poison) << i;
    }
}

TEST_F(PathFollowerTest, SchemaHasTenAnonymousNodesWithNativeFiltersTypesAndOffsets)
{
    EXPECT_EQ(ZPathFollower::Info.Super, &ZEventBase::Info);
    EXPECT_EQ(ZPathFollower::Info.Name, nullptr);
    const unsigned filters[] = {3, 2, 2, 3, 3, 3, 3, 2, 2, 2};
    const uintptr_t offsets[] = {0x30, 0x4C, 0x54, 0x58, 0x5C, 0x5D, 0x5E, 0x60, 0x64, 0x68};
    auto* node = ZPathFollower::Info.First;
    for (unsigned i = 0; i < 10; ++i)
    {
        SCOPED_TRACE(i);
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, filters[i]);
        switch (i)
        {
            case 0: ExpectProperty(node, &RTP::VirtualTables::Data_REFTAB, offsets[i]); break;
            case 1: ExpectProperty(node, &RTP::VirtualTables::Data_ZGEOM_ptr, offsets[i]); break;
            case 2: case 7: case 8: ExpectProperty(node, &RTP::VirtualTables::Data_int, offsets[i]); break;
            case 3:
            {
                const auto* property = reinterpret_cast<const RTP::ZEnumProperty*>(node);
                EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Enum);
                EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset) + RTP::SerializableSubobjectDelta<ZPathFollower>(), offsets[i]);
                ASSERT_NE(property->m_Info, nullptr);
                EXPECT_EQ(property->m_Info->GetSize(), 4u);
                EXPECT_STREQ(property->m_Info->m_Name, "ePathType");
                const char* names[] = {"LOOPING", "PINGPONG", "RANDOM", "ONEWAY"};
                auto* entry = property->m_Info->m_Last;
                for (int value = 3; value >= 0; --value)
                {
                    ASSERT_NE(entry, nullptr);
                    EXPECT_EQ(entry->m_Value, value);
                    EXPECT_STREQ(entry->m_Name, names[value]);
                    entry = entry->m_Prev;
                }
                EXPECT_EQ(entry, nullptr);
                break;
            }
            default: ExpectProperty(node, &RTP::VirtualTables::Data_bool, offsets[i]); break;
        }
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr);
}

TEST_F(PathFollowerTest, CurrentListPropertyExchangesGenericGeometryRatherThanRequiringListType)
{
    auto* node = ZPathFollower::Info.First;
    ASSERT_NE(node, nullptr);
    ASSERT_NE(node->m_Next, nullptr);
    auto* property = reinterpret_cast<RTP::ZDataProperty<ZGEOM*>*>(node->m_Next);
    PathFollowerStream stream;
    stream.Reference = Host->GetRef();
    property->m_VirtualTable->Load(property, stream, *Follower);
    EXPECT_EQ(Follower->m_pCurrentWaypointList, Host);
    EXPECT_TRUE(Follower->m_bValid);
    stream.Saving = true;
    property->m_VirtualTable->Save(property, stream, *Follower);
    EXPECT_EQ(stream.Reference, Host->GetRef());
    stream.Saving = false;
    stream.Reference = 0;
    property->m_VirtualTable->Load(property, stream, *Follower);
    EXPECT_EQ(Follower->m_pCurrentWaypointList, nullptr);
    EXPECT_EQ(stream.References, 3u);
}

TEST_F(PathFollowerTest, PropertyCallbacksExchangeExactTableEnumAndScalarAddresses)
{
    auto* node = ZPathFollower::Info.First;
    ASSERT_NE(node, nullptr);
    PathFollowerStream stream(true);
    auto* lists = reinterpret_cast<RTP::ZDataProperty<REFTAB>*>(node);
    lists->m_VirtualTable->Save(lists, stream, *Follower);
    EXPECT_EQ(stream.Table, &Follower->m_WaypointLists);
    EXPECT_EQ(stream.Tables, 1u);
    void* addresses[] = {
        &Follower->m_iWaypointCount, &Follower->m_ePathType, &Follower->m_bUseWalk,
        &Follower->m_bUseClosestOnStart, &Follower->m_bPlayAnimsWhileWalking,
        &Follower->m_iWaypointDirection, &Follower->m_iWaypointIndex, &Follower->m_bValid};
    ASSERT_NE(node->m_Next, nullptr);
    node = node->m_Next->m_Next;
    for (unsigned i = 0; i < 8; ++i)
    {
        SCOPED_TRACE(i);
        ASSERT_NE(node, nullptr);
        stream.Saving = false;
        stream.Integer = i == 1 ? 2 : -37;
        stream.Boolean = true;
        stream.Address = nullptr;
        if (i == 1)
        {
            auto* property = reinterpret_cast<RTP::ZEnumProperty*>(node);
            property->m_VirtualTable->Load(property, stream, *Follower);
            EXPECT_EQ(stream.Enum, property->m_Info);
            EXPECT_EQ(Follower->m_ePathType, EScriptPathType::RANDOM);
        }
        else if (i == 0 || i == 5 || i == 6)
        {
            auto* property = reinterpret_cast<RTP::ZDataProperty<int>*>(node);
            property->m_VirtualTable->Load(property, stream, *Follower);
            stream.Saving = true;
            stream.Integer = 0;
            property->m_VirtualTable->Save(property, stream, *Follower);
            EXPECT_EQ(stream.Integer, -37);
        }
        else
        {
            auto* property = reinterpret_cast<RTP::ZDataProperty<bool>*>(node);
            property->m_VirtualTable->Load(property, stream, *Follower);
            stream.Saving = true;
            stream.Boolean = false;
            property->m_VirtualTable->Save(property, stream, *Follower);
            EXPECT_TRUE(stream.Boolean);
        }
        EXPECT_EQ(stream.Address, addresses[i]);
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr);
}

TEST_F(PathFollowerTest, CopyDataCopiesOnlyNativePathStateAndIndependentReferenceTable)
{
    auto* source = Event();
    ASSERT_NE(source, nullptr);
    auto* first = List();
    auto* second = List();
    source->m_WaypointLists.Add(first->GetRef());
    source->m_WaypointLists.Add(0);
    source->m_WaypointLists.Add(second->GetRef());
    source->m_WaypointLists.Add(first->GetRef());
    source->m_ePathType = EScriptPathType::PINGPONG;
    source->m_iWaypointIndex = 7;
    source->m_iWaypointDirection = -1;
    source->m_pCurrentWaypointList = second;
    source->m_iWaypointListCount = 99;
    source->m_iWaypointCount = 42;
    source->m_bUseWalk = source->m_bUseClosestOnStart = source->m_bPlayAnimsWhileWalking = true;
    source->m_bValid = true;
    source->m_TimerInterval = 7.0f;
    source->m_pBaseGeom = first;
    Follower->m_WaypointLists.Add(Host->GetRef());
    Follower->m_bValid = false;
    Follower->m_TimerInterval = 3.0f;
    Follower->m_fTimePassed.secs = 12345;
    const auto ref = Follower->GetRef();
    const auto* info = Follower->GetRoutClassInfo();
    const unsigned char padding[] = {0x5A, 0xC3, 0x7E, 0x91};
    auto* bytes = reinterpret_cast<unsigned char*>(Follower);
    bytes[0x5F] = padding[0];
    std::memcpy(bytes + 0x69, padding + 1, 3);
    ZEventBase* target = Follower;
    target->CopyData(source);
    EXPECT_EQ(Follower->m_ePathType, EScriptPathType::PINGPONG);
    EXPECT_EQ(Follower->m_iWaypointListCount, 99);
    ExpectSelection(second, 42, 7, -1, false);
    EXPECT_FALSE(Follower->m_bUseWalk);
    EXPECT_FALSE(Follower->m_bUseClosestOnStart);
    EXPECT_FALSE(Follower->m_bPlayAnimsWhileWalking);
    EXPECT_EQ(Follower->m_pBaseGeom, Host);
    EXPECT_EQ(Follower->GetRef(), ref);
    EXPECT_EQ(Follower->GetRoutClassInfo(), info);
    EXPECT_FLOAT_EQ(Follower->m_TimerInterval, 3.0f);
    EXPECT_EQ(Follower->m_fTimePassed.secs, 12345);
    EXPECT_EQ(bytes[0x5F], padding[0]);
    EXPECT_EQ(std::memcmp(bytes + 0x69, padding + 1, 3), 0);
    ASSERT_EQ(Follower->m_WaypointLists.Count(), 4);
    for (int i = 0; i < 4; ++i)
        EXPECT_EQ(Follower->m_WaypointLists.GetRefNr(i), source->m_WaypointLists.GetRefNr(i));
    EXPECT_NE(Follower->m_WaypointLists.TabFirstPtr, source->m_WaypointLists.TabFirstPtr);
    source->m_WaypointLists.Clear();
    EXPECT_EQ(Follower->m_WaypointLists.Count(), 4);
}

TEST_F(PathFollowerTest, CopyDataWithSelfClearsTableButRetainsCopiedScalarsAndBooleans)
{
    auto* list = List();
    Follower->m_WaypointLists.Add(list->GetRef());
    Follower->m_iWaypointListCount = 8;
    Follower->m_iWaypointCount = 6;
    Follower->m_iWaypointIndex = 3;
    Follower->m_iWaypointDirection = -1;
    Follower->m_pCurrentWaypointList = list;
    Follower->m_ePathType = EScriptPathType::ONEWAY;
    Follower->m_bUseWalk = true;
    Follower->m_bValid = false;
    Follower->CopyData(Follower);
    EXPECT_EQ(Follower->m_WaypointLists.Count(), 0);
    EXPECT_EQ(Follower->m_iWaypointListCount, 8);
    EXPECT_EQ(Follower->m_ePathType, EScriptPathType::ONEWAY);
    EXPECT_TRUE(Follower->m_bUseWalk);
    ExpectSelection(list, 6, 3, -1, false);
}

TEST_F(PathFollowerTest, PostLoadCountsListsWithoutSelectingOrInitializingPathState)
{
    Follower->m_WaypointLists.Add(0);
    Follower->m_WaypointLists.Add(Host->GetRef());
    Follower->m_pCurrentWaypointList = Host;
    Follower->m_iWaypointCount = 13;
    Follower->m_iWaypointIndex = 5;
    Follower->m_iWaypointDirection = -1;
    Follower->m_bValid = false;
    PathFollowerStream stream;
    ZSerializable* serializable = Follower;
    EXPECT_TRUE(serializable->PostLoad(stream));
    EXPECT_EQ(Follower->m_iWaypointListCount, 2);
    ExpectSelection(Host, 13, 5, -1, false);
    Follower->m_WaypointLists.Clear();
    EXPECT_TRUE(serializable->PostLoad(stream));
    EXPECT_EQ(Follower->m_iWaypointListCount, 0);
    EXPECT_EQ(stream.References + stream.Tables + stream.Headers + stream.Footers, 0u);
}

TEST_F(PathFollowerTest, InitWithNoListsOnlyInvalidates)
{
    Follower->m_pCurrentWaypointList = Host;
    Follower->m_iWaypointCount = 13;
    Follower->m_iWaypointIndex = 5;
    Follower->m_iWaypointDirection = -1;
    Follower->m_iWaypointListCount = 7;
    Follower->Init();
    ExpectSelection(Host, 13, 5, -1, false);
    EXPECT_EQ(Follower->m_iWaypointListCount, 7);
}

TEST_F(PathFollowerTest, PostLoadThenInitSelectsFirstListRatherThanLast)
{
    auto* a = Waypoint(0);
    auto* b = Waypoint(1);
    auto* first = List({a->GetRef(), b->GetRef()});
    auto* second = List();
    Follower->m_WaypointLists.Add(first->GetRef());
    Follower->m_WaypointLists.Add(second->GetRef());
    PathFollowerStream stream;
    ASSERT_TRUE(Follower->PostLoad(stream));
    Follower->Init();
    EXPECT_EQ(Follower->m_iWaypointListCount, 2);
    ExpectSelection(first, 2, -1, 1, true);
}

TEST_F(PathFollowerTest, SetWaypointListUsesCachedUpperBoundAndLeavesStateUntouchedWhenRejected)
{
    auto* list = List({Host->GetRef(), Host->GetRef()});
    Follower->m_WaypointLists.Add(list->GetRef());
    Follower->m_iWaypointListCount = 0;
    Follower->m_pCurrentWaypointList = Host;
    Follower->m_iWaypointCount = 13;
    Follower->m_iWaypointIndex = 5;
    Follower->m_iWaypointDirection = -1;
    Follower->SetWaypointList(0);
    ExpectSelection(Host, 13, 5, -1, true);
    Follower->m_iWaypointListCount = 1;
    Follower->SetWaypointList(1);
    Follower->SetWaypointList(100);
    ExpectSelection(Host, 13, 5, -1, true);
    Follower->SetWaypointList(0);
    ExpectSelection(list, 2, -1, 1, true);
}

TEST_F(PathFollowerTest, SetWaypointListNullAndWrongTypesInvalidateWithoutResettingTraversal)
{
    Follower->m_WaypointLists.Add(0);
    Follower->m_WaypointLists.Add(Host->GetRef());
    Follower->m_iWaypointListCount = 2;
    Follower->m_iWaypointCount = 13;
    Follower->m_iWaypointIndex = 5;
    Follower->m_iWaypointDirection = -1;
    Follower->SetWaypointList(0);
    ExpectSelection(nullptr, 13, 5, -1, false);
    Follower->m_bValid = true;
    Follower->SetWaypointList(1);
    ExpectSelection(Host, 13, 5, -1, false);
}

TEST_F(PathFollowerTest, SetWaypointListShortListsInvalidateAndLongListsNeverRestoreValidity)
{
    auto* empty = List();
    auto* single = List({Host->GetRef()});
    auto* full = List({Host->GetRef(), Host->GetRef()});
    for (auto* list : {empty, single, full}) Follower->m_WaypointLists.Add(list->GetRef());
    Follower->m_iWaypointListCount = 3;
    Follower->SetWaypointList(0);
    ExpectSelection(empty, 0, -1, 1, false);
    Follower->m_bValid = true;
    Follower->SetWaypointList(1);
    ExpectSelection(single, 1, -1, 1, false);
    Follower->SetWaypointList(2);
    ExpectSelection(full, 2, -1, 1, false);
    Follower->Init();
    ExpectSelection(empty, 0, -1, 1, false);
}

TEST_F(PathFollowerTest, ExternalListIgnoresNullAndWrongTypesWithoutInvalidating)
{
    auto* list = List({Host->GetRef(), Host->GetRef()});
    Select(list);
    Follower->m_iWaypointIndex = 1;
    Follower->m_iWaypointDirection = -1;
    for (bool valid : {false, true})
    {
        Follower->m_bValid = valid;
        Follower->SetExternalWaypointList(0);
        Follower->SetExternalWaypointList(Host->GetRef());
        ExpectSelection(list, 2, 1, -1, valid);
    }
}

TEST_F(PathFollowerTest, ExternalListResetsTraversalButNeverChangesValidityOrRegisteredLists)
{
    auto* empty = List();
    auto* single = List({Host->GetRef()});
    auto* full = List({Host->GetRef(), Host->GetRef()});
    Follower->m_WaypointLists.Add(Host->GetRef());
    Follower->m_iWaypointListCount = 17;
    for (bool valid : {true, false})
    {
        for (auto* list : {empty, single, full})
        {
            Follower->m_bValid = valid;
            Follower->m_iWaypointIndex = 9;
            Follower->m_iWaypointDirection = -1;
            Select(list);
            ExpectSelection(list, list->m_pZList->Count(), -1, 1, valid);
            EXPECT_EQ(Follower->m_iWaypointListCount, 17);
            EXPECT_EQ(Follower->m_WaypointLists.Count(), 1);
            EXPECT_EQ(Follower->m_WaypointLists.GetRefNr(0), Host->GetRef());
        }
    }
}

TEST_F(PathFollowerTest, SetWaypointIndexAcceptsEndpointsAndAssertsOutsideCachedCount)
{
    auto* list = List({Host->GetRef(), Host->GetRef(), Host->GetRef()});
    Select(list);
    Follower->SetWaypointIndex(0);
    EXPECT_EQ(Follower->m_iWaypointIndex, 0);
    Follower->SetWaypointIndex(2);
    EXPECT_EQ(Follower->m_iWaypointIndex, 2);
    EXPECT_THROW(Follower->SetWaypointIndex(-1), std::runtime_error);
    EXPECT_THROW(Follower->SetWaypointIndex(3), std::runtime_error);
    EXPECT_EQ(Follower->m_iWaypointIndex, 2);
    Follower->m_iWaypointCount = 0;
    EXPECT_THROW(Follower->SetWaypointIndex(0), std::runtime_error);
}

TEST_F(PathFollowerTest, LoopingStartsAtZeroAndWrapsWithoutDuplicatingEndpoint)
{
    auto* a = Waypoint(0);
    auto* b = Waypoint(1);
    auto* c = Waypoint(2);
    auto* list = List({a->GetRef(), b->GetRef(), c->GetRef()});
    Select(list);
    ExpectSequence({0, 1, 2, 0, 1, 2, 0}, list);
    EXPECT_EQ(Follower->m_iWaypointDirection, 1);
    EXPECT_EQ(Host->Ended, 0u);
    EXPECT_EQ(Random->Calls, 0u);
}

TEST_F(PathFollowerTest, PingPongReversesAtBothEndsWithoutRepeatingEndpoints)
{
    auto* a = Waypoint(0);
    auto* b = Waypoint(1);
    auto* c = Waypoint(2);
    auto* list = List({a->GetRef(), b->GetRef(), c->GetRef()});
    Select(list);
    Follower->m_ePathType = EScriptPathType::PINGPONG;
    ExpectSequence({0, 1, 2, 1}, list);
    EXPECT_EQ(Follower->m_iWaypointDirection, -1);
    ExpectSequence({0, 1}, list);
    EXPECT_EQ(Follower->m_iWaypointDirection, 1);
    ExpectSequence({2, 1, 0, 1}, list);
    EXPECT_EQ(Host->Ended, 0u);
}

TEST_F(PathFollowerTest, PingPongWithTwoWaypointsAlternates)
{
    auto* a = Waypoint(0);
    auto* b = Waypoint(1);
    auto* list = List({a->GetRef(), b->GetRef()});
    Select(list);
    Follower->m_ePathType = EScriptPathType::PINGPONG;
    ExpectSequence({0, 1, 0, 1, 0, 1}, list);
}

TEST_F(PathFollowerTest, OneWaySendsEndMessageOnEveryCallAfterReachingLastWaypoint)
{
    auto* a = Waypoint(0);
    auto* b = Waypoint(1);
    auto* list = List({a->GetRef(), b->GetRef()});
    Select(list);
    Follower->m_ePathType = EScriptPathType::ONEWAY;
    ExpectSequence({0, 1}, list);
    EXPECT_EQ(Host->Ended, 0u);
    for (unsigned calls = 1; calls <= 3; ++calls)
    {
        ExpectSequence({1}, list);
        EXPECT_EQ(Host->Ended, calls);
    }
    EXPECT_TRUE(Follower->m_bValid);
}

TEST_F(PathFollowerTest, NextWaypointRejectsNullOrNonListPointerWithoutTouchingState)
{
    Follower->m_iWaypointIndex = 5;
    Follower->m_iWaypointDirection = -1;
    Follower->m_iWaypointCount = 13;
    EXPECT_EQ(Follower->GetNextWaypoint(), 0u);
    ExpectSelection(nullptr, 13, 5, -1, true);
    Follower->m_pCurrentWaypointList = Host;
    EXPECT_EQ(Follower->GetNextWaypoint(), 0u);
    ExpectSelection(Host, 13, 5, -1, true);
    EXPECT_EQ(Random->Calls, 0u);
    EXPECT_EQ(Host->Ended, 0u);
}

TEST_F(PathFollowerTest, NextWaypointDoesNotGateTraversalOnStickyValidityFlag)
{
    auto* a = Waypoint(0);
    auto* b = Waypoint(1);
    auto* list = List({a->GetRef(), b->GetRef()});
    Select(list);
    Follower->m_bValid = false;
    ExpectSequence({0, 1, 0}, list);
    EXPECT_FALSE(Follower->m_bValid);
}

TEST_F(PathFollowerTest, ClosestSkipsNullRefsUsesThreeDimensionalDistanceAndKeepsFirstTie)
{
    auto* far = Waypoint(0, 0, 9);
    auto* first = Waypoint(0, 3, 4);
    auto* tie = Waypoint(5, 0, 0);
    auto* list = List({0, far->GetRef(), first->GetRef(), tie->GetRef()});
    Select(list);
    EXPECT_EQ(static_cast<ZREF>(Follower->GetClosestWaypoint()), first->GetRef());
    EXPECT_EQ(Follower->m_iWaypointIndex, 2);
    EXPECT_EQ(Random->Calls, 0u);
}

TEST_F(PathFollowerTest, ClosestUsesOwnerRootPointRatherThanWorldOrigin)
{
    Host->BaseGeom()->m_vPos = ZVector3(100, 200, 300);
    auto* origin = Waypoint(0);
    auto* near = Waypoint(100, 200, 301);
    auto* list = List({origin->GetRef(), near->GetRef()});
    Select(list);
    EXPECT_EQ(static_cast<ZREF>(Follower->GetClosestWaypoint()), near->GetRef());
    EXPECT_EQ(Follower->m_iWaypointIndex, 1);
}

TEST_F(PathFollowerTest, ClosestUsesStrictHundredMillionDistanceBoundAndRetainsIndexWhenNoneFound)
{
    auto* boundary = Waypoint(100000000.0f);
    auto* beyond = Waypoint(200000000.0f);
    auto* list = List({0, boundary->GetRef(), beyond->GetRef()});
    Select(list);
    Follower->m_iWaypointIndex = 9;
    EXPECT_EQ(Follower->GetClosestWaypoint(), 0);
    EXPECT_EQ(Follower->m_iWaypointIndex, 9);
    list->m_pZList->Clear();
    EXPECT_EQ(Follower->GetClosestWaypoint(), 0);
    EXPECT_EQ(Follower->m_iWaypointIndex, 9);
}

TEST_F(PathFollowerTest, ClosestWithoutListStorageReturnsZeroAndWithoutOwnerAsserts)
{
    auto* list = Geom<ZLIST>();
    Follower->m_pCurrentWaypointList = list;
    Follower->m_iWaypointIndex = 7;
    EXPECT_EQ(Follower->GetClosestWaypoint(), 0);
    EXPECT_EQ(Follower->m_iWaypointIndex, 7);
    Follower->m_pBaseGeom = nullptr;
    EXPECT_THROW(Follower->GetClosestWaypoint(), std::runtime_error);
}

TEST_F(PathFollowerTest, ClosestOnStartIsUsedOnlyBeforeFirstNonRandomWaypoint)
{
    auto* a = Waypoint(100);
    auto* b = Waypoint(1);
    auto* c = Waypoint(200);
    auto* list = List({a->GetRef(), b->GetRef(), c->GetRef()});
    for (auto mode : {EScriptPathType::LOOPING, EScriptPathType::PINGPONG, EScriptPathType::ONEWAY})
    {
        Select(list);
        Follower->m_ePathType = mode;
        Follower->m_bUseClosestOnStart = true;
        ExpectSequence({1, 2}, list);
    }
    EXPECT_EQ(Host->Ended, 0u);
    EXPECT_EQ(Random->Calls, 0u);
}

TEST_F(PathFollowerTest, RandomWithNoEligiblePointsReturnsZeroWithoutRngOrIndexMutation)
{
    auto* locked = UsePoint(100.0f, true);
    auto* current = UsePoint(1.0f);
    auto* list = List({current->GetRef(), locked->GetRef()});
    Select(list);
    Follower->m_iWaypointIndex = 0;
    EXPECT_EQ(Follower->GetRndUsePoint(), 0);
    EXPECT_EQ(Follower->m_iWaypointIndex, 0);
    list->m_pZList->Clear();
    EXPECT_EQ(Follower->GetRndUsePoint(), 0);
    EXPECT_EQ(Random->Calls, 0u);
}

TEST_F(PathFollowerTest, RandomWithOneEligibleZeroWeightPointReturnsItWithoutRng)
{
    auto* current = UsePoint(1.0f);
    auto* locked = UsePoint(100.0f, true);
    auto* only = UsePoint(0.0f);
    auto* list = List({current->GetRef(), locked->GetRef(), only->GetRef()});
    Select(list);
    Follower->m_iWaypointIndex = 0;
    EXPECT_EQ(static_cast<ZREF>(Follower->GetRndUsePoint()), only->GetRef());
    EXPECT_EQ(Follower->m_iWaypointIndex, 0);
    EXPECT_EQ(Random->Calls, 0u);
}

TEST_F(PathFollowerTest, RandomUsesProbabilityWeightsAndStrictCumulativeComparison)
{
    auto* first = UsePoint(1.0f);
    auto* second = UsePoint(3.0f);
    auto* list = List({first->GetRef(), second->GetRef()});
    Select(list);
    Random->Value = 0.0f;
    EXPECT_EQ(static_cast<ZREF>(Follower->GetRndUsePoint()), first->GetRef());
    Random->Value = 0.249f;
    EXPECT_EQ(static_cast<ZREF>(Follower->GetRndUsePoint()), first->GetRef());
    Random->Value = 0.25f;
    EXPECT_EQ(static_cast<ZREF>(Follower->GetRndUsePoint()), second->GetRef());
    Random->Value = 0.99f;
    EXPECT_EQ(static_cast<ZREF>(Follower->GetRndUsePoint()), second->GetRef());
    EXPECT_EQ(Random->Calls, 4u);
    EXPECT_EQ(Follower->m_iWaypointIndex, -1);
}

TEST_F(PathFollowerTest, RandomAssignsGenericGeometryUnitWeightAndExcludesLockedAndCurrent)
{
    auto* current = UsePoint(1000.0f);
    auto* locked = UsePoint(1000.0f, true);
    auto* generic = Waypoint(0);
    auto* weighted = UsePoint(3.0f);
    auto* list = List({current->GetRef(), locked->GetRef(), generic->GetRef(), weighted->GetRef()});
    Select(list);
    Follower->m_iWaypointIndex = 0;
    Random->Value = 0.249f;
    EXPECT_EQ(static_cast<ZREF>(Follower->GetRndUsePoint()), generic->GetRef());
    Random->Value = 0.25f;
    EXPECT_EQ(static_cast<ZREF>(Follower->GetRndUsePoint()), weighted->GetRef());
    EXPECT_EQ(Follower->m_iWaypointIndex, 0);
    EXPECT_EQ(Random->Calls, 2u);
}

TEST_F(PathFollowerTest, RandomRoundsInverseToFloatButAccumulatesProductsAtExtendedPrecision)
{
    auto* first = UsePoint(1.0f);
    auto* second = UsePoint(4.0f);
    auto* third = UsePoint(2.0f);
    auto* list = List({first->GetRef(), second->GetRef(), third->GetRef()});
    Select(list);
    // 5 * float(1/7) is above float(5/7), but rounds down to it in a float accumulator.
    Random->Value = 5.0f / 7.0f;
    EXPECT_EQ(static_cast<ZREF>(Follower->GetRndUsePoint()), second->GetRef());
    first->m_fProbability = 5.0f;
    second->m_fProbability = 2.0f;
    third->m_bLocked = true;
    // A double inverse would place the boundary below the same random value.
    EXPECT_EQ(static_cast<ZREF>(Follower->GetRndUsePoint()), first->GetRef());
    EXPECT_EQ(Random->Calls, 2u);
    EXPECT_EQ(Follower->m_iWaypointIndex, -1);
}

TEST_F(PathFollowerTest, RandomFallsBackToLastEligiblePointForUnselectedCumulativeRange)
{
    auto* first = UsePoint(1.0f);
    auto* last = UsePoint(1.0f);
    auto* locked = UsePoint(100.0f, true);
    auto* list = List({first->GetRef(), last->GetRef(), locked->GetRef()});
    Select(list);
    Random->Value = 1.0f;
    EXPECT_EQ(static_cast<ZREF>(Follower->GetRndUsePoint()), last->GetRef());
    first->m_fProbability = last->m_fProbability = 0.0f;
    Random->Value = 0.0f;
    EXPECT_EQ(static_cast<ZREF>(Follower->GetRndUsePoint()), last->GetRef());
    EXPECT_EQ(Random->Calls, 2u);
    EXPECT_EQ(Follower->m_iWaypointIndex, -1);
}

TEST_F(PathFollowerTest, RandomAssertsAtSixtyFourEntriesBeforeFiltering)
{
    auto* locked = UsePoint(1.0f, true);
    auto* list = List();
    for (int i = 0; i < 63; ++i) list->m_pZList->Add(locked->GetRef());
    Select(list);
    EXPECT_EQ(Follower->GetRndUsePoint(), 0);
    list->m_pZList->Add(locked->GetRef());
    EXPECT_THROW(Follower->GetRndUsePoint(), std::runtime_error);
    EXPECT_EQ(Random->Calls, 0u);
    EXPECT_EQ(Follower->m_iWaypointIndex, -1);
}

TEST_F(PathFollowerTest, RandomNextIgnoresClosestOnStartResolvesSelectedIndexAndExcludesItNextTime)
{
    auto* near = Waypoint(0);
    auto* far = Waypoint(100);
    auto* list = List({near->GetRef(), far->GetRef()});
    Select(list);
    Follower->m_ePathType = EScriptPathType::RANDOM;
    Follower->m_bUseClosestOnStart = true;
    Random->Value = 0.75f;
    ExpectSequence({1}, list);
    EXPECT_EQ(Random->Calls, 1u);
    ExpectSequence({0, 1, 0}, list);
    EXPECT_EQ(Random->Calls, 1u);
    EXPECT_EQ(Host->Ended, 0u);
}

TEST_F(PathFollowerTest, RandomNextWithNoEligiblePointUsesTableIndexLookupAndReturnsZero)
{
    auto* locked = UsePoint(1.0f, true);
    auto* list = List({locked->GetRef()});
    Select(list);
    Follower->m_ePathType = EScriptPathType::RANDOM;
    // Preserve the existing REFTAB lookup contract, including its end-of-cursor zero behavior.
    const auto expectedIndex = static_cast<int>(list->m_pZList->GetIndex(0));
    EXPECT_EQ(Follower->GetNextWaypoint(), 0u);
    EXPECT_EQ(Follower->m_iWaypointIndex, expectedIndex);
    EXPECT_EQ(Random->Calls, 0u);
    EXPECT_TRUE(Follower->m_bValid);
}
