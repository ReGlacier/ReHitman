#include <BloodMoney/Game/ZHM3ScopeDescriptor.h>
#include <BloodMoney/Game/OnLevel/ZZoneControl.h>
#include <BloodMoney/Game/ZWheelChairLock.h>
#include <BloodMoney/Game/ZHM3Actor.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <BloodMoney/Game/LevelControls/ZHM3LevelControl.h>
#include <BloodMoney/Game/UI/ZHM3MenuElements.h>
#include <BloodMoney/Game/UI/ZHM3MenuFactory.h>
#include <BloodMoney/Game/UI/ZOnlineElements.h>
#include <BloodMoney/Game/UI/Elements/ZOnlineLevelStats.h>
#include <Glacier/Animation/Manager.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/GameBase/Boid/ZHumanBoid.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Render/Draw/ZRenderDraw.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/System/CConfiguration.h>
#include <Tests/EngineFixture.h>

#include <cstddef>
#include <cstring>
#include <type_traits>
#include <initializer_list>
#include <vector>

namespace
{
    using namespace Glacier;
    using Hitman::ZHM3Actor;
    using Hitman::ZHM3ScopeDescriptor;
    using Hitman::ZWheelChairLock;
    using Hitman::ZZoneControl;

    static_assert(sizeof(ZHM3ScopeDescriptor) == 0x48);
    static_assert(sizeof(ZZoneControl) == 0x50);
    static_assert(sizeof(ZWheelChairLock) == 0x3C);
    static_assert(std::is_same_v<decltype(&ZHM3ScopeDescriptor::Init), decltype(&ZBaseConRout::Init)>);
    static_assert(std::is_same_v<decltype(&ZZoneControl::FrameUpdate), decltype(&ZBaseConRout::FrameUpdate)>);
    static_assert(std::is_same_v<decltype(&ZWheelChairLock::CopyData), decltype(&ZBaseConRout::CopyData)>);
    static_assert(std::is_same_v<decltype(&ZWheelChairLock::LoadObject), decltype(&ZBaseConRout::LoadObject)>);

    class DescriptorStream final : public ISerializerStream
    {
    public:
        DescriptorStream(bool saving, EContent content) : ISerializerStream(TYPE_DataOnly, content), Saving(saving) {}
        ~DescriptorStream() override { End(); }
        bool IsSaving() const override { return Saving; }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB* rooms) override
        {
            Rooms = rooms;
            ++RoomCalls;
        }
        ZToken GetToken(const char* name) override { EXPECT_EQ(name, nullptr); ++Tokens; return ZToken::Void; }
        void BeginArray(ZToken, unsigned int count) override { Arrays.push_back(count); }
        void EndArray() override {}
        void ExchangeHeader(ZToken, EPropertyType type) override { Types.push_back(type); }
        void ExchangeFooter(EPropertyType type) override { Footers.push_back(type); }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase* value, const ZEnumInfo* info) override
        {
            BitfieldAddress = value;
            EnumInfo = info;
            if (Saving) Bits = value->GetBitfield();
            else value->SetBitfield(Bits);
        }
        void ExchangeData(void* value, const ZEnumInfo* info) override
        {
            EnumInfo = info;
            ASSERT_EQ(info->GetSize(), sizeof(EnumValue));
            if (Saving) std::memcpy(&EnumValue, value, sizeof(EnumValue));
            else std::memcpy(value, &EnumValue, sizeof(EnumValue));
            ++EnumCalls;
        }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float& value) override
        {
            FloatAddresses.push_back(&value);
            if (Saving) Floats.push_back(value);
            else
            {
                ASSERT_LT(FloatIndex, Floats.size());
                value = Floats[FloatIndex++];
            }
        }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t& value) override { if (Saving) Unsigned = value; else value = Unsigned; }
        void ExchangeData(int32_t& value) override
        {
            IntAddress = &value;
            if (Saving) Integer = value;
            else value = Integer;
        }
        void ExchangeData(bool& value) override
        {
            BoolAddress = &value;
            if (Saving) Boolean = value;
            else value = Boolean;
        }

        bool Saving;
        std::vector<float> Floats;
        std::vector<float*> FloatAddresses;
        std::vector<EPropertyType> Types, Footers;
        std::vector<uint32_t> Arrays;
        size_t FloatIndex = 0;
        int Tokens = 0, EnumCalls = 0, RoomCalls = 0;
        int32_t Integer = 0, EnumValue = 0;
        uint32_t Bits = 0, Unsigned = 0;
        bool Boolean = false;
        bool* BoolAddress = nullptr;
        int32_t* IntAddress = nullptr;
        ZBitfieldBase* BitfieldAddress = nullptr;
        const ZEnumInfo* EnumInfo = nullptr;
        REFTAB* Rooms = nullptr;
    };

    void ExchangeOwn(ZEventBase& event, DescriptorStream& stream)
    {
        auto properties = event.GetProperties();
        properties.Super = nullptr;
        if (stream.IsSaving()) RTP::SaveSerializable(&event, &properties, stream);
        else RTP::LoadSerializable(&event, &properties, stream);
    }

    class WheelActorProbe final : public ZHM3Actor
    {
    public:
        using ZHM3Actor::ZHM3Actor;
        void LoadSaveActor(Glacier::ZPackedInput*) override
        {
            ADD_FAILURE() << "Wheelchair tests must not invoke actor serialization";
        }
        bool IsOnStairs() const override { ++StairQueries; return false; }
        void SetActorRootTM(const float* matrix, const float* position) override
        {
            std::memcpy(Matrix.data, matrix, sizeof(Matrix.data));
            Position = position;
            ++Transforms;
        }
        mutable unsigned StairQueries = 0;
        unsigned Transforms = 0;
        ZMat3x3 Matrix;
        ZVector3 Position;
    };

    class StairContactActorProbe final : public ZHM3Actor
    {
    public:
        using ZHM3Actor::ZHM3Actor;
        void LoadSaveActor(Glacier::ZPackedInput*) override
        {
            ADD_FAILURE() << "Stair-contact tests must not invoke actor serialization";
        }
        ZREF GetContactGeom() override { ++ContactQueries; return Contact; }
        unsigned ContactQueries = 0;
        ZREF Contact = 0;
    };

    class WheelParentProbe final : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        void SetRootTM(const ZMat3x3& matrix, const ZVector3& position) override
        {
            Matrix = matrix;
            Position = position;
            ++Transforms;
        }
        unsigned Transforms = 0;
        ZMat3x3 Matrix;
        ZVector3 Position;
    };

    class WheelDrawProbe final : public ZRenderDraw
    {
    public:
        const ZBone* GetBaseGeomBones(const ZBaseGeom* base) override
        {
            EXPECT_EQ(base, Owner);
            ++Queries;
            return Bones;
        }
        void CalcBoneLightSources(ZRenderEntryBones*, float*) override { ADD_FAILURE(); }
        ZRenderViewBase* NewView(ZRender*, uint32_t, uint32_t) override { ADD_FAILURE(); return nullptr; }
        const ZBaseGeom* Owner = nullptr;
        ZBone Bones[3];
        unsigned Queries = 0;
    };

    class WheelRenderProbe final : public ZRender
    {
    public:
        WheelRenderProbe() : ZRender(0, nullptr) {}
        ZRenderDrawBase* GetDrawBase() override { return Draw; }
        void Flip() override { ADD_FAILURE(); }
        void DrawMouse(int) override { ADD_FAILURE(); }
        void UpdateBaseGeom(ZBaseGeom*) override {}
        void RemoveBaseGeom(ZBaseGeom*) override {}
        WheelDrawProbe* Draw = nullptr;
    };

    // Constructed, zero-backed game state, following GameEventsRTTI_Tests' profile fixture.
    class WheelGame
    {
    public:
        WheelGame() : Storage{} { znew_placement(&Data); }
        ~WheelGame()
        {
            auto* menus = static_cast<Hitman::ZHM3MenuElements*>(Data.m_pMenuElements);
            if (menus)
            {
                if (menus->m_pHM3MenuFactory)
                    ZUniMemory::Delete(static_cast<Hitman::ZOnlineLevelStats*>(menus->m_pHM3MenuFactory->m_pOnlineLevelStats));
                if (menus->m_pHM3MenuFactory) menus->m_pHM3MenuFactory->m_pOnlineLevelStats = nullptr;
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
            Data.~ZHM3GameData();
        }
        union
        {
            uint8_t Storage[sizeof(Hitman::ZHM3GameData)];
            Hitman::ZHM3GameData Data;
        };
    };

    class ScopeZoneWheelTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            PreviousContactDust = ZIKLNKOBJ::ContactDepris;
            PreviousGame = g_pGameData;
            PreviousAnimation = Animation::instance;
            g_pGameData = nullptr;
            MaterialStream.Root.m_MaterialDefinition.Offset = offsetof(EmptyMaterials, Materials);
            MaterialStream.Root.m_PropertyDefinition.Offset = offsetof(EmptyMaterials, Properties);
            MaterialStream.Root.m_EnumDefinition.Offset = offsetof(EmptyMaterials, Enums);
            MaterialStream.Root.m_StringDB.Offset = offsetof(EmptyMaterials, Strings);
            MaterialStream.Root.m_MaterialData.Offset = offsetof(EmptyMaterials, Data);
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 24, 32768, 4096, 8192);
        }
        void TearDown() override
        {
            // These dependency events remain STATUS_New, so Delete intentionally skips End.
            for (unsigned i = 0; i < EventCount; ++i)
                if (auto* level = dynamic_cast<Hitman::ZHM3LevelControl*>(Events[i])) level->End();
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            SysInterface().m_pConfiguration = nullptr;
            ZUniMemory::Delete(Configuration);
            for (const auto& saved : Actors)
            {
                saved.Actor->m_Model = saved.Model;
                saved.Actor->m_pkBoid = nullptr;
                ZUniMemory::Delete(saved.Boid);
            }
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
                base->m_lPrim = 0;
                base->m_lControl = 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
            ZIKLNKOBJ::ContactDepris = PreviousContactDust;
            Animation::instance = PreviousAnimation;
        }
        template <typename T> T* Event(const char* name)
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            EXPECT_NE(event, nullptr);
            if (event) Events[EventCount++] = event;
            return dynamic_cast<T*>(event);
        }
        template <typename T> T* PoisonedEvent(const ZROUTCLASSINFO& info)
        {
            auto* storage = ZEventBuffer::Instance().AllocEventRam(sizeof(T));
            std::memset(reinterpret_cast<uint8_t*>(storage) + 0x30, 0xA5, sizeof(T) - 0x30);
            auto* event = znew_placement(reinterpret_cast<T*>(storage));
            event->InitBaseConRout(&info);
            Events[EventCount++] = event;
            return event;
        }
        template <typename T> T* Geom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms[GeomCount++] = geom;
            if constexpr (std::is_base_of_v<ZHM3Actor, T>)
                Actors.push_back({geom, geom->m_Model, geom->m_pkBoid});
            return geom;
        }
        WheelGame& GroundGame()
        {
            const bool initialize = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = initialize;
            SysInterface().m_pConfiguration = Configuration;
            Game = ZUniMemory::New<WheelGame>();
            return *Game;
        }
        void ExpectChain(const RTP::ZPropertyInfo& info, std::initializer_list<uint32_t> filters)
        {
            EXPECT_EQ(info.Super, &ZEventBase::Info);
            EXPECT_EQ(info.Name, nullptr);
            auto* node = info.First;
            for (auto filter : filters)
            {
                ASSERT_NE(node, nullptr);
                EXPECT_EQ(node->m_Name, nullptr);
                EXPECT_EQ(node->m_Filter, filter);
                auto* property = reinterpret_cast<RTP::cProperty*>(node);
                ASSERT_NE(property->m_VirtualTable, nullptr);
                EXPECT_NE(property->m_VirtualTable->Load, nullptr);
                EXPECT_NE(property->m_VirtualTable->Save, nullptr);
                node = node->m_Next;
            }
            EXPECT_EQ(node, nullptr);
        }
        struct EmptyMaterials
        {
            BS_Runtime::SRoot Root{};
            BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
            BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
            BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
            BS_Runtime::ZStringDB Strings{};
            BS_Runtime::ZStream Data{};
        } MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        TScenePropertyID PreviousContactDust{};
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZGameData* PreviousGame = nullptr;
        ZBaseConRout* Events[12]{};
        ZGEOM* Geoms[24]{};
        unsigned EventCount = 0, GeomCount = 0;
        struct ActorResources
        {
            ZHM3Actor* Actor;
            Animation::Model* Model;
            ZHumanBoid* Boid;
        };
        std::vector<ActorResources> Actors;
        Animation::Manager* PreviousAnimation = nullptr;
        WheelGame* Game = nullptr;
        CConfiguration* Configuration = nullptr;
    };
}

TEST_F(ScopeZoneWheelTest, ActorIsOnStairsUsesVirtualContactAndReturnsFalseWithoutContact)
{
    static_assert(std::is_same_v<decltype(&ZHM3Actor::IsOnStairs), bool (ZHM3Actor::*)() const>);
    static_assert(sizeof(ZHM3Actor) == 0xB60);
    auto* actor = Geom<StairContactActorProbe>("stair actor");
    const ZActor* base = actor;
    EXPECT_FALSE(base->IsOnStairs());
    EXPECT_EQ(actor->ContactQueries, 1u);
}

TEST_F(ScopeZoneWheelTest, ActorIsOnStairsTestsOnlyContactControlBitEight)
{
    auto* actor = Geom<StairContactActorProbe>("stair actor");
    auto* contact = Geom<ZSTDOBJ>("stairs contact");
    actor->Contact = contact->GetRef();
    const ZActor* base = actor;
    for (uint32_t mask : {0u, 1u, 0x80u, 0x200u, 0x80000000u, 0xFFFFFEFFu})
    {
        contact->BaseGeom()->m_lControl = mask;
        EXPECT_FALSE(base->IsOnStairs()) << mask;
    }
    for (uint32_t mask : {0x100u, 0x101u, 0x80000100u, 0xFFFFFFFFu})
    {
        contact->BaseGeom()->m_lControl = mask;
        EXPECT_TRUE(base->IsOnStairs()) << mask;
    }
    actor->Contact = 0;
    EXPECT_FALSE(base->IsOnStairs());
    EXPECT_EQ(actor->ContactQueries, 11u);
    contact->BaseGeom()->m_lControl = 0;
}

TEST_F(ScopeZoneWheelTest, FactoryAliasesHavePcNamesSizesAndRoutCases)
{
    auto* scope = Event<ZHM3ScopeDescriptor>("ZHM3ScopeDescriptor");
    auto* scopeAlias = Event<ZHM3ScopeDescriptor>("ZGEOM_ZHM3ScopeDescriptor");
    auto* zone = Event<ZZoneControl>("ZoneControl");
    auto* zoneAlias = Event<ZZoneControl>("ZGEOM_ZoneControl");
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    auto* lockAlias = Event<ZWheelChairLock>("ZGEOM_WheelChairLock");
    ASSERT_NE(scope, nullptr); ASSERT_NE(scopeAlias, nullptr);
    ASSERT_NE(zone, nullptr); ASSERT_NE(zoneAlias, nullptr);
    ASSERT_NE(lock, nullptr); ASSERT_NE(lockAlias, nullptr);
    EXPECT_EQ(scope->GetRoutClassInfo(), static_cast<const ZROUTCLASSINFO*>(&ZHM3ScopeDescriptor::ZHM3ScopeDescriptor_Producer2.m_Data));
    EXPECT_EQ(scopeAlias->GetRoutClassInfo(), static_cast<const ZROUTCLASSINFO*>(&ZHM3ScopeDescriptor::ZHM3ScopeDescriptor_Producer.m_Data));
    EXPECT_EQ(zone->GetRoutClassInfo(), static_cast<const ZROUTCLASSINFO*>(&ZZoneControl::ZZoneControl_Producer2.m_Data));
    EXPECT_EQ(zoneAlias->GetRoutClassInfo(), static_cast<const ZROUTCLASSINFO*>(&ZZoneControl::ZZoneControl_Producer.m_Data));
    EXPECT_EQ(lock->GetRoutClassInfo(), static_cast<const ZROUTCLASSINFO*>(&ZWheelChairLock::ZWheelChairLock_Producer2.m_Data));
    EXPECT_EQ(lockAlias->GetRoutClassInfo(), static_cast<const ZROUTCLASSINFO*>(&ZWheelChairLock::ZWheelChairLock_Producer.m_Data));
    EXPECT_STREQ(scope->EventName(), "ZHM3ScopeDescriptor");
    EXPECT_STREQ(zone->EventName(), "ZoneControl");
    EXPECT_STREQ(lock->EventName(), "WheelChairLock");
    EXPECT_EQ(scope->m_lRoutCases, 32u);
    EXPECT_EQ(zone->m_lRoutCases, 0u);
    EXPECT_EQ(lock->m_lRoutCases, 48u);
    EXPECT_EQ(&scope->GetProperties(), &ZHM3ScopeDescriptor::Info);
    EXPECT_EQ(&zone->GetProperties(), &ZZoneControl::Info);
    EXPECT_EQ(&lock->GetProperties(), &ZWheelChairLock::Info);
}

TEST_F(ScopeZoneWheelTest, ScopeConstructorDoesNotInventSceneDefaults)
{
    auto* scope = PoisonedEvent<ZHM3ScopeDescriptor>(ZHM3ScopeDescriptor::ZHM3ScopeDescriptor_Producer.m_Data);
    const auto* bytes = reinterpret_cast<const uint8_t*>(scope);
    for (size_t i = 0x30; i < sizeof(*scope); ++i) EXPECT_EQ(bytes[i], 0xA5);
}

TEST_F(ScopeZoneWheelTest, ScopeInfoUsesFourFloatsBoolAndSignedIntWithSceneOnlyFlags)
{
    ExpectChain(ZHM3ScopeDescriptor::Info, {1, 1, 1, 1, 1, 1});
    auto* node = ZHM3ScopeDescriptor::Info.First;
    const size_t offsets[] = {0x30, 0x34, 0x38, 0x3C};
    for (auto offset : offsets)
    {
        auto* property = reinterpret_cast<RTP::ZDataProperty<float>*>(node);
        EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Data_float);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset) + RTP::SerializableSubobjectDelta<ZHM3ScopeDescriptor>(), offset);
        node = node->m_Next;
    }
    auto* center = reinterpret_cast<RTP::ZDataProperty<bool>*>(node);
    EXPECT_EQ(center->m_VirtualTable, &RTP::VirtualTables::Data_bool);
    EXPECT_EQ(center->m_Offset, CLASS_PROPERTY(ZHM3ScopeDescriptor, m_bUseCenter));
    auto* zoom = reinterpret_cast<RTP::ZDataProperty<int>*>(node->m_Next);
    EXPECT_EQ(zoom->m_VirtualTable, &RTP::VirtualTables::Data_int);
    EXPECT_EQ(zoom->m_Offset, CLASS_PROPERTY(ZHM3ScopeDescriptor, m_iNumZoomLevels));
}

TEST_F(ScopeZoneWheelTest, ScopeSceneRoundTripUsesCorrectFieldAddressesAndDoesNotClamp)
{
    auto* scope = Event<ZHM3ScopeDescriptor>("ZHM3ScopeDescriptor");
    ASSERT_NE(scope, nullptr);
    DescriptorStream input(false, ISerializerStream::CONTENT_LevelFile);
    input.Floats = {-0.2f, 0.3f, 1.5f, -0.7f};
    input.Boolean = true;
    input.Integer = -17;
    ExchangeOwn(*scope, input);
    EXPECT_EQ(input.FloatAddresses, (std::vector<float*>{&scope->m_fViewX, &scope->m_fViewY, &scope->m_fViewWidth, &scope->m_fViewHeight}));
    EXPECT_EQ(input.BoolAddress, &scope->m_bUseCenter);
    EXPECT_EQ(input.IntAddress, &scope->m_iNumZoomLevels);
    EXPECT_EQ(input.Types, (std::vector<ISerializerStream::EPropertyType>{ISerializerStream::PT_Float32, ISerializerStream::PT_Float32,
        ISerializerStream::PT_Float32, ISerializerStream::PT_Float32, ISerializerStream::PT_Bool, ISerializerStream::PT_Int32}));
    EXPECT_EQ(input.Types, input.Footers);
    DescriptorStream output(true, ISerializerStream::CONTENT_LevelFile);
    ExchangeOwn(*scope, output);
    EXPECT_EQ(output.Floats, input.Floats);
    EXPECT_TRUE(output.Boolean);
    EXPECT_EQ(output.Integer, -17);
    EXPECT_EQ(output.Types, input.Types);
}

TEST_F(ScopeZoneWheelTest, ScopeViewRectCopiesFourValuesOnly)
{
    auto* scope = Event<ZHM3ScopeDescriptor>("ZHM3ScopeDescriptor");
    ASSERT_NE(scope, nullptr);
    scope->m_fViewX = 0.1f; scope->m_fViewY = 0.2f;
    scope->m_fViewWidth = 0.7f; scope->m_fViewHeight = 0.6f;
    float rectangle[6] = {-99, -99, -99, -99, -99, -99};
    scope->GetViewRect(&rectangle[1]);
    EXPECT_FLOAT_EQ(rectangle[0], -99); EXPECT_FLOAT_EQ(rectangle[5], -99);
    EXPECT_FLOAT_EQ(rectangle[1], 0.1f); EXPECT_FLOAT_EQ(rectangle[2], 0.2f);
    EXPECT_FLOAT_EQ(rectangle[3], 0.7f); EXPECT_FLOAT_EQ(rectangle[4], 0.6f);
}

TEST_F(ScopeZoneWheelTest, ScopeSavedGameFilterSkipsAllOwnProperties)
{
    auto* scope = Event<ZHM3ScopeDescriptor>("ZHM3ScopeDescriptor");
    ASSERT_NE(scope, nullptr);
    DescriptorStream stream(true, ISerializerStream::CONTENT_SavedGame);
    ExchangeOwn(*scope, stream);
    EXPECT_EQ(stream.Tokens, 0);
    EXPECT_TRUE(stream.Types.empty());
}

TEST_F(ScopeZoneWheelTest, ZoneConstructorInitializesZeroMaskAndTwoEntryRoomBlocks)
{
    auto* zone = Event<ZZoneControl>("ZoneControl");
    ASSERT_NE(zone, nullptr);
    EXPECT_EQ(zone->m_eZone.GetBitfield(), 0u);
    EXPECT_EQ(zone->m_Rooms.PoolSize(), 2u);
    EXPECT_EQ(zone->m_Rooms.GetEleSize(), 1u);
    EXPECT_EQ(zone->m_Rooms.Count(), 0);
    EXPECT_EQ(zone->m_Rooms.TabFirstPtr, nullptr);
    zone->Init();
    EXPECT_EQ(zone->m_Rooms.Count(), 0);
}

TEST_F(ScopeZoneWheelTest, ZoneInfoIncludesLegacyPatchBetweenBitfieldAndRooms)
{
    ExpectChain(ZZoneControl::Info, {2, 1, 1});
    auto* bits = reinterpret_cast<RTP::ZDataProperty<ZBitfield<Hitman::ESecurityZone>>*>(ZZoneControl::Info.First);
    ASSERT_NE(bits->m_VirtualTable, nullptr);
    EXPECT_EQ(bits->m_VirtualTable->Load, bits->m_VirtualTable->Save);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(bits->m_Offset) + RTP::SerializableSubobjectDelta<ZZoneControl>(), 0x30u);
    auto* patch = reinterpret_cast<RTP::ZVirtualEnumProperty<int>*>(bits->m_Node.m_Next);
    ASSERT_NE(patch->m_Info, nullptr);
    EXPECT_STREQ(patch->m_Info->m_Name, "ESecurityZone_PATCH");
    EXPECT_EQ(patch->m_Info->GetSize(), 4u);
    const RTP::ZVirtualEnumProperty<int>::SetPMF setter = &ZZoneControl::SetSecurityZonePatch;
    const RTP::ZVirtualEnumProperty<int>::GetPMF getter = &ZZoneControl::GetSecurityZonePatch;
    EXPECT_EQ(patch->m_Set.__pfn, setter.__pfn); EXPECT_EQ(patch->m_Set.__delta, setter.__delta);
    EXPECT_EQ(patch->m_Get.__pfn, getter.__pfn); EXPECT_EQ(patch->m_Get.__delta, getter.__delta);
    auto* rooms = reinterpret_cast<RTP::ZDataProperty<REFTAB>*>(patch->m_Node.m_Next);
    EXPECT_EQ(rooms->m_VirtualTable, &RTP::VirtualTables::Data_REFTAB);
    EXPECT_EQ(rooms->m_Offset, CLASS_PROPERTY(ZZoneControl, m_Rooms));
}

TEST_F(ScopeZoneWheelTest, ZoneLegacyEnumLoadsAllNineOrdinalsIntoNativeMasks)
{
    auto* zone = Event<ZZoneControl>("ZoneControl");
    ASSERT_NE(zone, nullptr);
    const char* names[] = {"eZoneUNDEFINED_PATCH", "eZone1_PATCH", "eZone2_PATCH", "eZone2A_PATCH", "eZone2B_PATCH",
        "eZone3_PATCH", "eZone3A_PATCH", "eZone3B_PATCH", "eZoneMegaForbidden_PATCH"};
    const uint32_t masks[] = {0, 1, 2, 4, 8, 16, 32, 64, 128};
    for (int ordinal = 0; ordinal < 9; ++ordinal)
    {
        zone->m_eZone.SetBitfield(0xFFFFFFFFu);
        DescriptorStream input(false, ISerializerStream::CONTENT_LevelFile);
        input.EnumValue = ordinal;
        ExchangeOwn(*zone, input);
        EXPECT_EQ(zone->m_eZone.GetBitfield(), masks[ordinal]);
        EXPECT_EQ(input.EnumCalls, 1);
        ASSERT_NE(input.EnumInfo, nullptr);
        EXPECT_STREQ(input.EnumInfo->FindItem(static_cast<uint32_t>(ordinal)), names[ordinal]);
        EXPECT_EQ(input.RoomCalls, 1);
        EXPECT_EQ(input.Rooms, &zone->m_Rooms);
    }
}

TEST_F(ScopeZoneWheelTest, ZoneSavedGameUsesBitfieldOnlyAndPreservesCombinedMasks)
{
    auto* zone = Event<ZZoneControl>("ZoneControl");
    ASSERT_NE(zone, nullptr);
    DescriptorStream input(false, ISerializerStream::CONTENT_SavedGame);
    input.Bits = 0x92;
    ExchangeOwn(*zone, input);
    EXPECT_EQ(zone->m_eZone.GetBitfield(), 0x92u);
    EXPECT_EQ(input.BitfieldAddress, static_cast<ZBitfieldBase*>(&zone->m_eZone));
    ASSERT_NE(input.EnumInfo, nullptr);
    EXPECT_STREQ(input.EnumInfo->m_Name, "ESecurityZone");
    EXPECT_STREQ(input.EnumInfo->FindItem(128u), "eZoneMegaForbidden");
    EXPECT_EQ(input.Types, (std::vector<ISerializerStream::EPropertyType>{ISerializerStream::PT_Bitfield}));
    EXPECT_EQ(input.EnumCalls, 0); EXPECT_EQ(input.RoomCalls, 0);
    DescriptorStream output(true, ISerializerStream::CONTENT_SavedGame);
    ExchangeOwn(*zone, output);
    EXPECT_EQ(output.Bits, 0x92u);
    EXPECT_EQ(output.Types, input.Types);
}

TEST_F(ScopeZoneWheelTest, ZoneInitRemovesUnresolvedAndNonGroupGeometries)
{
    auto* zone = Event<ZZoneControl>("ZoneControl");
    auto* nonRoom = Geom<ZSTDOBJ>("not a room");
    ASSERT_NE(zone, nullptr);
    zone->m_Rooms.Add(0);
    zone->m_Rooms.Add(nonRoom->GetRef());
    zone->Init();
    EXPECT_EQ(zone->m_Rooms.Count(), 0);
}

TEST_F(ScopeZoneWheelTest, ZoneInitRetainsExplicitRoomsAndTheirDuplicates)
{
    auto* zone = Event<ZZoneControl>("ZoneControl");
    auto* room = Geom<ZROOM>("room");
    ASSERT_NE(zone, nullptr);
    zone->m_Rooms.Add(room->GetRef()); zone->m_Rooms.Add(room->GetRef());
    zone->Init();
    EXPECT_EQ(zone->m_Rooms.Count(), 2);
    EXPECT_EQ(zone->m_Rooms.GetRefNr(0), room->GetRef());
    EXPECT_EQ(zone->m_Rooms.GetRefNr(1), room->GetRef());
}

TEST_F(ScopeZoneWheelTest, ZoneInitExpandsNestedGroupRoomsAndIsIdempotent)
{
    auto* zone = Event<ZZoneControl>("ZoneControl");
    auto* group = Geom<ZGROUP>("group");
    auto* nested = Geom<ZGROUP>("nested");
    auto* first = Geom<ZROOM>("first room");
    auto* second = Geom<ZROOM>("nested room");
    auto* leaf = Geom<ZSTDOBJ>("leaf");
    ASSERT_NE(zone, nullptr);
    group->AttachGeom(first, false); group->AttachGeom(nested, false);
    nested->AttachGeom(second, false); nested->AttachGeom(leaf, false);
    zone->m_Rooms.Add(group->GetRef());
    zone->Init();
    EXPECT_EQ(zone->m_Rooms.Count(), 2);
    EXPECT_TRUE(zone->m_Rooms.Exists(first->GetRef()));
    EXPECT_TRUE(zone->m_Rooms.Exists(second->GetRef()));
    EXPECT_FALSE(zone->m_Rooms.Exists(group->GetRef()));
    zone->Init();
    EXPECT_EQ(zone->m_Rooms.Count(), 2);
    group->DetachGeom(first->BaseGeom(), false); group->DetachGeom(nested->BaseGeom(), false);
    nested->DetachGeom(second->BaseGeom(), false); nested->DetachGeom(leaf->BaseGeom(), false);
}

TEST_F(ScopeZoneWheelTest, ZoneCopyDataDoesNotCopyMaskOrRoomOwnership)
{
    auto* source = Event<ZZoneControl>("ZoneControl");
    auto* destination = Event<ZZoneControl>("ZoneControl");
    ASSERT_NE(source, nullptr); ASSERT_NE(destination, nullptr);
    source->m_eZone.SetBitfield(128); source->m_Rooms.Add(17);
    destination->m_eZone.SetBitfield(4); destination->m_Rooms.Add(23);
    auto* block = destination->m_Rooms.TabFirstPtr;
    destination->CopyData(source);
    EXPECT_EQ(destination->m_eZone.GetBitfield(), 4u);
    EXPECT_EQ(destination->m_Rooms.TabFirstPtr, block);
    EXPECT_EQ(destination->m_Rooms.GetRefNr(0), 23u);
    EXPECT_EQ(source->m_Rooms.GetRefNr(0), 17u);
}

TEST_F(ScopeZoneWheelTest, WheelConstructorClearsOnlyTargetReference)
{
    auto* lock = PoisonedEvent<ZWheelChairLock>(ZWheelChairLock::ZWheelChairLock_Producer.m_Data);
    EXPECT_EQ(lock->m_rActor.GetRef(), 0u);
    const auto* bytes = reinterpret_cast<const uint8_t*>(lock);
    for (size_t i = 0x34; i < sizeof(*lock); ++i) EXPECT_EQ(bytes[i], 0xA5);
}

TEST_F(ScopeZoneWheelTest, WheelInfoHasOneSceneOnlyGeomReferenceAndNoRuntimeCacheProperties)
{
    ExpectChain(ZWheelChairLock::Info, {1});
    auto* property = reinterpret_cast<RTP::ZDataProperty<ZGEOMREF>*>(ZWheelChairLock::Info.First);
    EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Data_ZGEOMREF);
    EXPECT_EQ(property->m_Offset, CLASS_PROPERTY(ZWheelChairLock, m_rActor));
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    ASSERT_NE(lock, nullptr);
    DescriptorStream output(true, ISerializerStream::CONTENT_SavedGame);
    ExchangeOwn(*lock, output);
    EXPECT_EQ(output.Tokens, 0);
}

TEST_F(ScopeZoneWheelTest, WheelInitResolvesRockingBoneAndSetsOnlyRelayFlag)
{
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    auto* actor = Geom<WheelActorProbe>("wheel target");
    ASSERT_NE(lock, nullptr);
    Animation::Manager manager;
    auto* previous = EngineData().m_AnimationManager;
    char names[] = "root\0ROCKING\0";
    manager.m_BoneNames.m_Names = names;
        manager.m_BoneNames.m_Size = sizeof(names);
        manager.m_BoneNames.m_Count = 2;
    EngineData().m_AnimationManager = &manager;
    lock->m_rActor.m_Value = actor->GetRef();
    actor->m_Flags.m_LoadSaveMask = 0x81000001u;
    lock->Init();
    EXPECT_EQ(lock->m_pActor, actor);
    EXPECT_EQ(lock->m_iBoneId, 1);
    EXPECT_EQ(actor->m_Flags.m_LoadSaveMask, 0x81004001u);
    manager.m_BoneNames = {};
    lock->Init();
    EXPECT_EQ(lock->m_iBoneId, 1023);
    EngineData().m_AnimationManager = previous;
}

TEST_F(ScopeZoneWheelTest, WheelCommandIgnoresOtherMessagesAndDeactivatesWithoutForwarding)
{
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    ASSERT_NE(lock, nullptr);
    EXPECT_EQ(lock->Command(0x914, nullptr), 0);
    EXPECT_EQ(lock->m_lRoutCases, 48u);
    EXPECT_EQ(lock->Command(ZWheelChairLock::kDeactivateFrameUpdate, nullptr), 0);
    EXPECT_EQ(lock->m_lRoutCases, 32u);
    EXPECT_EQ(lock->Command(ZWheelChairLock::kDeactivateFrameUpdate, nullptr), 0);
    EXPECT_EQ(lock->m_lRoutCases, 32u);
}

TEST_F(ScopeZoneWheelTest, WheelReferenceCallbackWritesOnlyReferenceNotRuntimeCache)
{
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    auto* actor = Geom<WheelActorProbe>("cached target");
    ASSERT_NE(lock, nullptr);
    lock->m_pActor = actor;
    lock->m_iBoneId = 731;
    auto* property = reinterpret_cast<RTP::ZDataProperty<ZGEOMREF>*>(ZWheelChairLock::Info.First);
    DescriptorStream input(false, ISerializerStream::CONTENT_SavedGame);
    input.Unsigned = actor->GetRef();
    property->m_VirtualTable->Load(property, input, *lock);
    EXPECT_EQ(lock->m_rActor.GetRef(), actor->GetRef());
    EXPECT_EQ(lock->m_pActor, actor);
    EXPECT_EQ(lock->m_iBoneId, 731);
    DescriptorStream output(true, ISerializerStream::CONTENT_SavedGame);
    property->m_VirtualTable->Save(property, output, *lock);
    EXPECT_EQ(output.Unsigned, actor->GetRef());
    EXPECT_EQ(output.Types, (std::vector<ISerializerStream::EPropertyType>{ISerializerStream::PT_UInt32}));
}

TEST_F(ScopeZoneWheelTest, WheelFrameUpdateSkipsMissingModelAndLookupWithoutTouchingHost)
{
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    auto* actor = Geom<WheelActorProbe>("wheel target");
    ASSERT_NE(lock, nullptr);
    lock->m_pActor = actor;
    actor->m_Model = nullptr;
    lock->FrameUpdate();
    Animation::Model model;
    model.m_BoneIdToIndexLookup = nullptr;
    actor->m_Model = &model;
    lock->FrameUpdate();
    EXPECT_EQ(actor->StairQueries, 0u);
    EXPECT_EQ(actor->Transforms, 0u);
    actor->m_Model = nullptr;
}

TEST_F(ScopeZoneWheelTest, WheelFrameUpdateMapsBoneAndTransformsHostAndBoidTracker)
{
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    auto* target = Geom<WheelActorProbe>("wheel target");
    auto* host = Geom<WheelActorProbe>("wheel passenger");
    ASSERT_NE(lock, nullptr);
    WheelDrawProbe draw;
    WheelRenderProbe render;
    render.Draw = &draw;
    Animation::Model model;
    uint8_t lookup[] = {0, 2};
    model.m_BoneIdToIndexLookup = lookup;
    model.m_Valid = true;
    target->m_Model = &model;
    target->m_pBoneModify = ZUniMemory::New<ZBoneModifyBase>(3);
    target->m_ActorState = ZActor::ACTORSTATE_UNCONSCIOUS;
    auto* parent = Geom<WheelParentProbe>("wheel target parent");
    parent->BaseGeom()->m_mMat.Reset();
    parent->BaseGeom()->m_vPos = ZVector3(0.0f);
    target->BaseGeom()->m_pParent = parent->BaseGeom();
    target->BaseGeom()->m_mMat.Reset();
    target->BaseGeom()->m_vPos = ZVector3(10, 20, 30);
    draw.Owner = target->BaseGeom();
    draw.Bones[2]._Mat.Reset();
    draw.Bones[2]._Pos = ZVector3(1, 2, 3);
    ZHumanBoid boid(1, nullptr, nullptr, host);
    host->m_pkBoid = &boid;
    boid.m_kPosition = ZVector3(-7, -8, -9);
    lock->m_pActor = target;
    lock->m_iBoneId = 1;
    lock->m_pBaseGeom = host;
    lock->FrameUpdate();
    EXPECT_EQ(draw.Queries, 1u);
    EXPECT_EQ(host->Transforms, 1u);
    EXPECT_EQ(host->Position, ZVector3(11, 22, 33));
    EXPECT_EQ(boid.m_Tracker, host->Position);
    EXPECT_EQ(boid.m_kPosition, ZVector3(-7, -8, -9));
    EXPECT_EQ(target->StairQueries, 1u);
    for (unsigned i = 0; i < 9; ++i) EXPECT_FLOAT_EQ(host->Matrix.data[i], draw.Bones[2]._Mat.data[i]);
    target->m_Model = nullptr;
    host->m_pkBoid = nullptr;
    lock->m_pBaseGeom = nullptr;
}

TEST_F(ScopeZoneWheelTest, WheelOrientationProjectsForwardOntoGroundAndPreservesPosition)
{
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    auto* target = Geom<WheelActorProbe>("wheel target");
    auto* parent = Geom<WheelParentProbe>("wheel parent");
    ASSERT_NE(lock, nullptr);
    auto& game = GroundGame().Data;
    auto* level = Event<Hitman::ZHM3LevelControl>("LevelControlHideout");
    ASSERT_NE(level, nullptr);
    game.m_LevelControl = level;
    level->m_vN = ZVector3(0, 0.8f, 0.6f);
    parent->BaseGeom()->m_mMat.Reset();
    parent->BaseGeom()->m_vPos = ZVector3(17, 19, 23);
    target->BaseGeom()->SetParent(parent->BaseGeom());
    lock->m_pActor = target;
    lock->SetWheelChairOrientation();
    EXPECT_EQ(parent->Transforms, 1u);
    EXPECT_EQ(parent->Position, ZVector3(17, 19, 23));
    EXPECT_FLOAT_EQ(parent->Matrix.data[3], 0);
    EXPECT_FLOAT_EQ(parent->Matrix.data[4], 0.8f);
    EXPECT_FLOAT_EQ(parent->Matrix.data[5], 0.6f);
    EXPECT_NEAR(vdot(parent->Matrix.data, &parent->Matrix.data[3]), 0.0f, 1e-6f);
    EXPECT_NEAR(vdot(&parent->Matrix.data[6], &parent->Matrix.data[3]), 0.0f, 1e-6f);
    EXPECT_NEAR(vdot(parent->Matrix.data, parent->Matrix.data), 1.0f, 1e-6f);
    EXPECT_NEAR(vdot(&parent->Matrix.data[6], &parent->Matrix.data[6]), 1.0f, 1e-6f);
    level->m_vN = ZVector3(0, 2, 0);
    lock->SetWheelChairOrientation();
    EXPECT_FLOAT_EQ(parent->Matrix.data[4], 2.0f);
    EXPECT_FLOAT_EQ(vdot(parent->Matrix.data, parent->Matrix.data), 1.0f);
    EXPECT_FLOAT_EQ(vdot(&parent->Matrix.data[6], &parent->Matrix.data[6]), 1.0f);
    level->m_vN = ZVector3(0, 0, 0);
    lock->SetWheelChairOrientation();
    for (float component : parent->Matrix.data) EXPECT_FLOAT_EQ(component, 0.0f);
    EXPECT_EQ(parent->Position, ZVector3(17, 19, 23));
    target->BaseGeom()->SetParent(nullptr);
}

TEST_F(ScopeZoneWheelTest, WheelFrameUpdateOrientsAwakeTargetOnlyAfterLookupValidation)
{
    auto* lock = Event<ZWheelChairLock>("WheelChairLock");
    auto* target = Geom<WheelActorProbe>("wheel target");
    auto* host = Geom<WheelActorProbe>("wheel passenger");
    auto* parent = Geom<WheelParentProbe>("wheel parent");
    ASSERT_NE(lock, nullptr);
    GroundGame();
    auto* level = Event<Hitman::ZHM3LevelControl>("LevelControlHideout");
    ASSERT_NE(level, nullptr);
    level->m_vN = ZVector3(0, 1, 0);
    WheelDrawProbe draw;
    WheelRenderProbe render;
    render.Draw = &draw;
    draw.Owner = target->BaseGeom();
    draw.Bones[0]._Mat.Reset();
    draw.Bones[0]._Pos = ZVector3(3, 4, 5);
    Animation::Model model;
    model.m_Valid = true;
    model.m_BoneIdToIndexLookup = nullptr;
    target->m_Model = &model;
    target->m_ActorState = ZActor::ACTORSTATE_AWAKE;
    target->m_pBoneModify = ZUniMemory::New<ZBoneModifyBase>(1);
    target->BaseGeom()->SetParent(parent->BaseGeom());
    lock->m_pActor = target;
    lock->m_iBoneId = 0;
    lock->m_pBaseGeom = host;
    lock->FrameUpdate();
    EXPECT_EQ(parent->Transforms, 0u);
    uint8_t lookup[] = {0};
    model.m_BoneIdToIndexLookup = lookup;
    lock->FrameUpdate();
    EXPECT_EQ(parent->Transforms, 1u);
    EXPECT_EQ(host->Transforms, 1u);
    EXPECT_EQ(host->m_pkBoid->m_Tracker, host->Position);
    target->m_ActorState = ZActor::ACTORSTATE_UNCONSCIOUS;
    lock->FrameUpdate();
    EXPECT_EQ(parent->Transforms, 1u);
    EXPECT_EQ(host->Transforms, 2u);
    target->BaseGeom()->SetParent(nullptr);
    target->m_Model = nullptr;
    lock->m_pBaseGeom = nullptr;
}
