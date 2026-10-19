#include <BloodMoney/Game/ZBodyBagBox.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/System/CConfiguration.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>
#include <cstddef>
#include <type_traits>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    static_assert(sizeof(ZBodyBagBox) == 0x3C);

    static_assert(std::is_same_v<decltype(&ZBodyBagBox::ClassInit), decltype(&ZSTDOBJ::ClassInit)>);
    static_assert(std::is_same_v<decltype(&ZBodyBagBox::LoadSave), decltype(&ZSTDOBJ::LoadSave)>);

    class BodyBagPathfinder final : public PF4::ZInterface
    {
    public:
        bool MapLocation(const ZVector3& position, PF4::ZLocation& location) override
        {
            EXPECT_EQ(Adds, 0);
            ++Maps;
            Position = position;
            EXPECT_EQ(location.Component(), -1);
            EXPECT_EQ(location.Graph(), -1);
            EXPECT_EQ(location.Inside(), 0);
            if (MapSucceeds)
                location.Set(position, 7, 11, true);
            return MapSucceeds;
        }
        void AddNode(PF4::ZMetaNode* node, const PF4::ZLocation& location) override
        {
            EXPECT_EQ(Maps, 1);
            ++Adds;
            Node = node;
            OwnerAtAdd = node->GetOwner<ZBodyBagBox>();
            TypeAtAdd = node->m_Type;
            AddedLocation = location;
            node->m_Location = location;
        }
        ~BodyBagPathfinder() override = default;
        float* MapNodeIdx(PF4::ZDataRef, float*, float*, PF4::EPathWayActions&, unsigned int&) override { return nullptr; }
        int GetMetaId() override { return 0; }
        PF4::ZMetaNode* RemoveNode(PF4::ZMetaNode*) override { ++Removes; return nullptr; }
        void MoveNodeConstrained(PF4::ZMetaNode*, const ZVector3&) override {}
        bool TeleportNode(PF4::ZMetaNode*, const ZVector3&) override { return false; }
        int FindNodes(const PF4::ZLocation&, ZResult*, int, float, int) override { return 0; }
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
        void RemapDoorRefs(unsigned int*, unsigned int) override {}

        bool MapSucceeds = true;
        int Maps = 0;
        int Adds = 0;
        int Removes = 0;
        PF4::ZMetaNode* Node = nullptr;
        ZBodyBagBox* OwnerAtAdd = nullptr;
        int TypeAtAdd = 0;
        ZVector3 Position;
        PF4::ZLocation AddedLocation;
    };

    class CapacityStream final : public IOutputSerializerStream
    {
    public:
        CapacityStream() : IOutputSerializerStream(TYPE_Tags, CONTENT_SimpleRepack) {}
        ~CapacityStream() override { End(); }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override { EXPECT_EQ(name, nullptr); return ZToken::Void; }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, EPropertyType) override {}
        void ExchangeFooter(EPropertyType) override {}
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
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
            ++Calls;
            Address = &value;
            if (Reading) value = Value;
            else Value = value;
        }
        void ExchangeData(bool&) override { ADD_FAILURE(); }
        int Value = 0;
        int Calls = 0;
        int* Address = nullptr;
        bool Reading = false;
    };

    class BodyBagBoxTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousGame = g_pGameData;
            EngineFixture::SetUp();
            PreviousConfiguration = SysInterface().m_pConfiguration;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 8, 8192, 1024, 4096);
        }
        void TearDown() override
        {
            while (Count)
            {
                auto* geom = Objects[--Count];
                auto* base = geom->BaseGeom();
                base->SetParent(nullptr);
                base->SetNext(nullptr);
                base->SetPrev(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineData().m_pPathfinder4Data = nullptr;
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            SysInterface().m_pConfiguration = PreviousConfiguration;
            ZUniMemory::Delete(Configuration);
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }
        template <typename T> T* Make()
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>("body bag test", base);
            Objects[Count++] = geom;
            return geom;
        }
        void InstallGameAndPathfinder()
        {
            const bool previousInitConfig = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = previousInitConfig;
            SysInterface().m_pConfiguration = Configuration;
            Game = ZUniMemory::New<ZHM3GameData>();
            Game->m_pTotalWeaponPrims = Game->m_pUsedWeaponPrims = Game->m_pBigWeaponPrims = nullptr;
            Game->m_iPFBodyBagBoxTypeId = 37;
            EngineData().m_pPathfinder4Data = &Pathfinder;
        }
        BodyBagPathfinder Pathfinder;
        ZHM3GameData* Game = nullptr;

    private:
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZGameData* PreviousGame = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;
        CConfiguration* Configuration = nullptr;
        ZGEOM* Objects[8]{};
        int Count = 0;
    };

    TEST_F(BodyBagBoxTest, ConstructorInitializesSemanticNodeAndCapacity)
    {
        auto* box = Make<ZBodyBagBox>();
        EXPECT_EQ(offsetof(ZBodyBagBox, m_MetaNode), 0x10u);
        EXPECT_EQ(offsetof(ZBodyBagBox, m_iCapacity), 0x38u);
        EXPECT_STREQ(box->Name(), "body bag test");
        EXPECT_EQ(box->BaseGeom()->GetGeom(), box);
        EXPECT_EQ(box->m_iCapacity, 1);
        EXPECT_EQ(box->m_MetaNode.m_Data, nullptr);
        EXPECT_EQ(box->m_MetaNode.m_Type, 0);
        EXPECT_EQ(box->m_MetaNode.m_pBoid, nullptr);
        EXPECT_EQ(box->m_MetaNode.m_Next, nullptr);
        EXPECT_EQ(box->m_MetaNode.m_Prev, nullptr);
        EXPECT_EQ(box->m_MetaNode.m_Location.Component(), -1);
        EXPECT_EQ(box->m_MetaNode.m_Location.Graph(), -1);
        EXPECT_EQ(box->m_MetaNode.m_Location.Inside(), 0);
        EXPECT_EQ(box->m_MetaNode.m_Location.PADDING, 0);
        EXPECT_FALSE(box->m_MetaNode.IsRegistered());
    }

    TEST_F(BodyBagBoxTest, FactoryAndIdentityMatchPcRegistration)
    {
        auto* box = Make<ZBodyBagBox>();
        ZGEOM* geom = box;
        EXPECT_EQ(ZBodyBagBox::m_TypeId, 0x200452u);
        EXPECT_STREQ(ZBodyBagBox::FactoryName, "ZBodyBagBox");
        auto* producer = ZGEOM::GetFactory().Find(ZBodyBagBox::m_TypeId);
        ASSERT_NE(producer, nullptr);
        EXPECT_EQ(producer->Size(), 0x3Cu);
        EXPECT_STREQ(producer->ClassInfoName(), "ZBodyBagBox");
        EXPECT_STREQ(producer->ParentClass(), "ZSTDOBJ");
        EXPECT_EQ(geom->GetOldClassInfo(), ZBodyBagBox::m_OldClassInfo);
        EXPECT_EQ(geom->GetOldClassInfo(), producer);
        EXPECT_EQ(&geom->GetProperties(), &ZBodyBagBox::Info);
        EXPECT_EQ(geom->GetObjectId(), ZBodyBagBox::m_Id);
        uint32_t id = ~ZBodyBagBox::m_Id, mask = ~ZBodyBagBox::m_Mask;
        geom->GetObjectIdAndMask(id, mask);
        EXPECT_EQ(id, ZBodyBagBox::m_Id);
        EXPECT_EQ(mask, ZBodyBagBox::m_Mask);
    }

    TEST_F(BodyBagBoxTest, AnonymousRtpPropertySerializesOnlyCapacity)
    {
        auto* box = Make<ZBodyBagBox>();
        EXPECT_EQ(ZBodyBagBox::Info.Super, &ZSTDOBJ::Info);
        EXPECT_EQ(ZBodyBagBox::Info.Name, nullptr);
        auto* property = reinterpret_cast<RTP::ZDataProperty<int>*>(ZBodyBagBox::Info.First);
        ASSERT_NE(property, nullptr);
        EXPECT_EQ(property->m_Node.m_Next, nullptr);
        EXPECT_EQ(property->m_Node.m_Name, nullptr);
        EXPECT_EQ(property->m_Node.m_Filter, 1u);
        EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Data_int);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset), 0x34u);
        box->m_iCapacity = 9;
        box->m_MetaNode.m_Type = 123;
        CapacityStream stream;
        property->m_VirtualTable->Save(property, stream, *box);
        EXPECT_EQ(stream.Value, 9);
        EXPECT_EQ(stream.Address, &box->m_iCapacity);
        stream.Reading = true;
        stream.Value = -2;
        property->m_VirtualTable->Load(property, stream, *box);
        EXPECT_EQ(box->m_iCapacity, -2);
        EXPECT_EQ(box->m_MetaNode.m_Type, 123);
        EXPECT_EQ(stream.Calls, 2);
    }

    TEST_F(BodyBagBoxTest, ClassInit2MapsRootPointAndRegistersEmbeddedNode)
    {
        InstallGameAndPathfinder();
        auto* parent = Make<ZSTDOBJ>();
        auto* box = Make<ZBodyBagBox>();
        parent->BaseGeom()->SetPosSimple(ZVector3(100.0f, 200.0f, 300.0f));
        box->BaseGeom()->SetParent(parent->BaseGeom());
        box->BaseGeom()->SetPosSimple(ZVector3(4.0f, 5.0f, 6.0f));
        box->m_iCapacity = 8;
        ZGEOM* geom = box;
        geom->ClassInit2();
        EXPECT_EQ(Pathfinder.Maps, 1);
        EXPECT_EQ(Pathfinder.Adds, 1);
        EXPECT_EQ(Pathfinder.Node, &box->m_MetaNode);
        EXPECT_EQ(Pathfinder.OwnerAtAdd, box);
        EXPECT_EQ(Pathfinder.TypeAtAdd, 37);
        EXPECT_FLOAT_EQ(Pathfinder.Position.x, 104.0f);
        EXPECT_FLOAT_EQ(Pathfinder.Position.y, 205.0f);
        EXPECT_FLOAT_EQ(Pathfinder.Position.z, 306.0f);
        EXPECT_EQ(Pathfinder.AddedLocation.Graph(), 7);
        EXPECT_EQ(Pathfinder.AddedLocation.Component(), 11);
        EXPECT_EQ(Pathfinder.AddedLocation.Inside(), 1);
        EXPECT_EQ(box->m_iCapacity, 8);
        EXPECT_TRUE(box->m_MetaNode.IsRegistered());
    }

    TEST_F(BodyBagBoxTest, ClassInit2StillRegistersWhenMappingFails)
    {
        InstallGameAndPathfinder();
        Pathfinder.MapSucceeds = false;
        auto* box = Make<ZBodyBagBox>();
        box->ClassInit2();
        EXPECT_EQ(Pathfinder.Maps, 1);
        EXPECT_EQ(Pathfinder.Adds, 1);
        EXPECT_EQ(Pathfinder.Node, &box->m_MetaNode);
        EXPECT_EQ(Pathfinder.OwnerAtAdd, box);
        EXPECT_EQ(Pathfinder.TypeAtAdd, 37);
        EXPECT_EQ(Pathfinder.AddedLocation.Component(), -1);
        EXPECT_EQ(Pathfinder.AddedLocation.Graph(), -1);
        EXPECT_EQ(Pathfinder.AddedLocation.Inside(), 0);
        EXPECT_EQ(Pathfinder.Removes, 0);
    }
}
