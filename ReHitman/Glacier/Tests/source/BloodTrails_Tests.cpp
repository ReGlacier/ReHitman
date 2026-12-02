#include <BloodMoney/Game/ZBloodTrails.h>
#include <BloodMoney/Game/ZHM3GameData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Glacier/System/CConfiguration.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>
#include <cstddef>

#include <string>
#include <vector>

namespace
{
    using namespace Glacier;
    using namespace Hitman;

    struct BloodTrailsProbe : ZBloodTrails
    {
        using ZBloodTrails::ZBloodTrails;
        using ZProjectMarks::AddActive;
        using ZProjectMarks::CreateMark;
        using ZProjectMarks::IsTimeForSeeableDecal;
        using ZProjectMarks::UpdateActiveMarks;
        using ZBloodTrails::RunMark;
        void CalcCenSize() override {}
        void FadeMark(uint32_t mark, float fade) override { Faded.push_back(mark); Opacity = fade; }
        void RemoveMark(uint32_t mark) override { Removed.push_back(mark); }
        std::vector<uint32_t> Removed;
        std::vector<uint32_t> Faded;
        float Opacity = 0.0f;
    };

    struct RecordingBloodStream : IOutputSerializerStream
    {
        RecordingBloodStream() : IOutputSerializerStream(TYPE_Tags, CONTENT_SimpleRepack) {}
        ~RecordingBloodStream() override { End(); }
        void Skip() override {}
        void ExchangeContainer(ZToken, unsigned int*) override {}
        void ExchangeRaw(ZToken, void*, unsigned int) override {}
        ZToken GetToken(const char* name) override
        {
            Names.emplace_back(name ? name : "");
            return ZToken(static_cast<int32_t>(Names.size()));
        }
        void BeginArray(ZToken, unsigned int count) override { Arrays.push_back(count); }
        void EndArray() override { ++ArrayEnds; }
        void ExchangeHeader(ZToken, EPropertyType) override {}
        void ExchangeFooter(EPropertyType) override {}
        void ExchangeData(ZSerializable*) override {}
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override {}
        void ExchangeData(void*, const ZEnumInfo*) override {}
        void ExchangeData(zstring&) override {}
        void ExchangeData(const char*&) override {}
        void ExchangeData(double&) override {}
        void ExchangeData(float& value) override { Floats.push_back(value); }
        void ExchangeData(uint8_t&) override {}
        void ExchangeData(int8_t&) override {}
        void ExchangeData(uint16_t&) override {}
        void ExchangeData(int16_t&) override {}
        void ExchangeData(uint32_t&) override {}
        void ExchangeData(int32_t&) override {}
        void ExchangeData(bool&) override {}
        std::vector<std::string> Names;
        std::vector<unsigned> Arrays;
        std::vector<float> Floats;
        unsigned ArrayEnds = 0;
    };

    class BloodTrailsTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            PreviousGame = g_pGameData;
            EngineFixture::SetUp();
            PreviousConfiguration = SysInterface().m_pConfiguration;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 32768, 4096, 8192);

        }
        void TearDown() override
        {
            while (Count)
            {
                auto& entry = Objects[--Count];
                auto* base = entry.Object->BaseGeom();
                base->m_lControl |= 0x80000000u;
                entry.Destroy(entry.Object);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }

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
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
        }
        void ConstructGame()
        {
            // ZHM3GameData constructs ZDefaultOptions before its trail controller;
            // the options constructor requires a live configuration even headlessly.
            const bool previousInitConfig = CConfiguration::m_bInitConfig;
            CConfiguration::m_bInitConfig = false;
            Configuration = ZUniMemory::New<CConfiguration>();
            CConfiguration::m_bInitConfig = previousInitConfig;
            SysInterface().m_pConfiguration = Configuration;
            Game = ZUniMemory::New<ZHM3GameData>();
            Game->m_pTotalWeaponPrims = Game->m_pUsedWeaponPrims = Game->m_pBigWeaponPrims = nullptr;
        }
        void InstallMaterials()
        {
            MaterialStream.Root.m_MaterialDefinition.Offset = offsetof(TrailMaterialStream, MaterialCount);
            MaterialStream.Root.m_PropertyDefinition.Offset = offsetof(TrailMaterialStream, PropertyCount);
            MaterialStream.Root.m_EnumDefinition.Offset = offsetof(TrailMaterialStream, Enums);
            MaterialStream.Root.m_StringDB.Offset = offsetof(TrailMaterialStream, Strings);
            MaterialStream.Root.m_MaterialData.Offset = offsetof(TrailMaterialStream, Resource);
            MaterialStream.Root.m_MaterialSize = sizeof(ZREF);
            MaterialStream.Material.m_ID = 1;
            MaterialStream.Property.m_Type = BS_Runtime::PT_ResID_Scene;
            MaterialStream.Property.m_Offset = 0;
            MaterialStream.Strings.StringTable.m_Size = 1;
            MaterialStream.NameRef.Offset = offsetof(TrailMaterialStream, Name);
            MaterialDatabase.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &MaterialDatabase;
        }
        template <typename T>
        T* Make()
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            auto* object = ZUniMemory::New<T>("blood test", base);
            Objects[Count++] = {object, [](ZGEOM* value) { ZUniMemory::Delete(static_cast<T*>(value)); }};
            return object;
        }
        struct Entry { ZGEOM* Object; void (*Destroy)(ZGEOM*); };
        struct TrailMaterialStream
        {
            BS_Runtime::SRoot Root{};
            BS_Runtime::ZArray<BS_Runtime::SMaterialDef> MaterialCount{1};
            BS_Runtime::SMaterialDef Material{};
            BS_Runtime::ZArray<BS_Runtime::SPropertyDef> PropertyCount{1};
            BS_Runtime::SPropertyDef Property{};
            BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
            BS_Runtime::ZStringDB Strings{};
            BS_Runtime::ZReference<BS_Runtime::ZStringData> NameRef{};
            char Name[12] = "BloodTrails";
            ZREF Resource = 0;
        } MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB MaterialDatabase;
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        Entry Objects[16]{};
        unsigned Count = 0;
        ZHM3GameData* Game = nullptr;
        ZGameData* PreviousGame = nullptr;
        CConfiguration* Configuration = nullptr;
        CConfiguration* PreviousConfiguration = nullptr;

        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };

    template <typename T>
    const RTP::cNode* CheckProperty(const RTP::cNode* node, unsigned offset, unsigned filter,
        RTP::tVirtualTable<RTP::ZDataProperty<T>>* table)
    {
        EXPECT_NE(node, nullptr);
        if (!node)
            return nullptr;
        const auto* property = reinterpret_cast<const RTP::ZDataProperty<T>*>(node);
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, filter);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset), offset);
        EXPECT_EQ(property->m_VirtualTable, table);
        return node->m_Next;
    }
}

TEST(BloodTrailsMetadata, PcLayoutsAndFactories)
{
    EXPECT_EQ(sizeof(ZBloodTrail), 0x1Cu);
    EXPECT_EQ(sizeof(ZProjectMarks), 0x64u);
    EXPECT_EQ(sizeof(ZBloodTrails), 0x590u);
    EXPECT_EQ(offsetof(ZBloodTrails, m_PreCalcPrims), 0x510u);
    EXPECT_STREQ(ZBloodTrail::FactoryName, "ZBloodTrail");
    EXPECT_STREQ(ZBloodTrails::FactoryName, "ZBloodTrails");
    EXPECT_NE(ZGEOM::GetFactory().Find(ZBloodTrail::m_TypeId), nullptr);
    EXPECT_NE(ZGEOM::GetFactory().Find(ZBloodTrails::m_TypeId), nullptr);
    EXPECT_EQ(ZBloodTrail::m_TypeId, 0x200456u);
    EXPECT_EQ(ZBloodTrails::m_TypeId, 0x200111u);
}

TEST(BloodTrailsMetadata, BloodTrailUsesPcWireOffsetsNotRuntimeMemberOffsets)
{
    EXPECT_EQ(ZBloodTrail::Info.Super, &ZSTDOBJ::Info);
    EXPECT_EQ(ZBloodTrail::Info.Name, nullptr);
    const auto* node = ZBloodTrail::Info.First;
    node = CheckProperty<int>(node, 0x0C, 2, &RTP::VirtualTables::Data_int);
    node = CheckProperty<int>(node, 0x10, 2, &RTP::VirtualTables::Data_int);
    node = CheckProperty<bool>(node, 0x14, 2, &RTP::VirtualTables::Data_bool);
    EXPECT_EQ(node, nullptr);
}

TEST(BloodTrailsMetadata, BloodTrailsMatchesEveryPcPropertyDescriptor)
{
    EXPECT_EQ(ZBloodTrails::Info.Super, &ZSTDOBJ::Info);
    EXPECT_EQ(ZBloodTrails::Info.Name, nullptr);
    const auto* node = ZBloodTrails::Info.First;
    node = CheckProperty<uint32_t>(node, 0x10, 1, &RTP::VirtualTables::Data_uint);
    node = CheckProperty<float>(node, 0x1C, 1, &RTP::VirtualTables::Data_float);
    node = CheckProperty<float>(node, 0x20, 1, &RTP::VirtualTables::Data_float);
    node = CheckProperty<uint32_t[32]>(node, 0x50C, 1, &RTP::VirtualTables::Data_uint_32);
    node = CheckProperty<bool>(node, 0x24, 1, &RTP::VirtualTables::Data_bool);
    node = CheckProperty<float>(node, 0x28, 1, &RTP::VirtualTables::Data_float);
    node = CheckProperty<float>(node, 0x2C, 1, &RTP::VirtualTables::Data_float);
    EXPECT_EQ(node, nullptr);
}

TEST_F(BloodTrailsTest, ConstructorWiresInlineArraysAndInitializesOnlyPcState)
{
    auto* trails = Make<ZBloodTrails>();
    EXPECT_EQ(trails->m_pProjectMarksIds, trails->m_ProjectMarksIds);
    EXPECT_EQ(trails->m_pActivePrims, trails->m_ActivePrims);
    EXPECT_EQ(trails->m_pRemovePrims, trails->m_RemovePrims);
    EXPECT_EQ(trails->m_pStartFrame, trails->m_StartFrame);
    EXPECT_EQ(trails->m_PrimsArray, trails->m_PreCalcPrims);
    EXPECT_EQ(trails->m_lMaxNrMarks, 32u);
    EXPECT_EQ(trails->m_lMaxNrMarksTypes, 1u);
    EXPECT_EQ(trails->m_lMaxPersistentMarks, 24u);
    EXPECT_EQ(trails->m_lArrayIndex, 0xFFFFFFFFu);
    EXPECT_EQ(trails->m_lNrActive, 0u);
    EXPECT_EQ(trails->m_lNrRemove, 0u);
    EXPECT_EQ(trails->m_lReadCount, 0u);
    EXPECT_EQ(trails->m_lWriteCount, 0u);
    EXPECT_FALSE(trails->m_bStoreUV);
    EXPECT_FALSE(trails->m_bMarksRestored);
    EXPECT_FLOAT_EQ(trails->m_fFade, 8.0f);
    EXPECT_FLOAT_EQ(trails->m_fRemove, 10.0f);
    for (unsigned mark = 0; mark < 32; ++mark)
    {
        EXPECT_FLOAT_EQ(trails->m_vTrailMarkPosition[mark].x, 0.0f);
        EXPECT_FLOAT_EQ(trails->m_vTrailMarkPosition[mark].y, 0.0f);
        EXPECT_FLOAT_EQ(trails->m_vTrailMarkPosition[mark].z, 0.0f);
        EXPECT_FLOAT_EQ(trails->m_fTrailMarkAngle[mark], 0.0f);
        EXPECT_FLOAT_EQ(trails->m_fTrailMarkSize[mark], 0.0f);
    }
    EXPECT_EQ(&trails->GetProperties(), &ZBloodTrails::Info);
    EXPECT_EQ(trails->GetOldClassInfo(), ZBloodTrails::m_OldClassInfo);
    uint32_t id = 0, mask = 0;
    trails->GetObjectIdAndMask(id, mask);
    EXPECT_EQ(id, trails->GetObjectId());
    EXPECT_EQ(id, ZBloodTrails::m_Id);
    EXPECT_EQ(mask, ZBloodTrails::m_Mask);
}

TEST_F(BloodTrailsTest, ClassInitPublishesSceneReferenceAndResolvesMaterialProperty)
{
    InstallMaterials();
    auto* trails = Make<ZBloodTrails>();
    trails->m_iBloodTrailsProperty = -1;
    trails->ClassInit();
    int reference = 0;
    EngineData().GetSceneCom()->GetVal("rBloodTrails", &reference);
    EXPECT_EQ(static_cast<ZREF>(reference), trails->GetRef());
    EXPECT_EQ(trails->m_iBloodTrailsProperty, 0);
    EXPECT_TRUE(trails->BaseGeom()->ChkEvents());
}

TEST_F(BloodTrailsTest, MissingMaterialResourceDoesNotAllocateAMark)
{
    InstallMaterials();
    auto* trails = Make<ZBloodTrails>();
    COLI collision;
    collision.m_iColiMaterialDescId = 0; // PC falls back to material one.
    EXPECT_EQ(trails->CreateBloodTrail(&collision, 10.0f, 30.0f), 0u);
    EXPECT_EQ(trails->m_lWriteCount, 0u);
    EXPECT_EQ(trails->m_lNrActive, 0u);
    EXPECT_FLOAT_EQ(trails->m_fTrailMarkSize[0], 0.0f);
}

TEST_F(BloodTrailsTest, NativeFactoryConstructsBothBloodClasses)
{
    for (uint32_t type : {ZBloodTrail::m_TypeId, ZBloodTrails::m_TypeId})
    {
        auto* base = EngineData().m_pGeomBuffer->AllocGeom("blood factory", type, nullptr);
        ASSERT_NE(base, nullptr);
        ASSERT_NE(base->GetGeom(), nullptr);
        EXPECT_EQ(base->GetGeom()->GetOldClassInfo()->m_lType, type);
        base->GetGeom()->Delete();
    }
}

TEST_F(BloodTrailsTest, BloodTrailInitIsNoOpAndSecondInitActivatesParentAndSelf)
{
    auto* parent = Make<ZSTDOBJ>();
    auto* trail = Make<ZBloodTrail>();
    trail->BaseGeom()->m_pParent = parent->BaseGeom();
    parent->BaseGeom()->m_lControl |= ZCINACTIVE;
    trail->BaseGeom()->m_lControl |= ZCINACTIVE;
    trail->m_iTrailIndex = 11;
    trail->m_iElementNr = 22;
    EXPECT_EQ(&trail->GetProperties(), &ZBloodTrail::Info);
    EXPECT_EQ(trail->GetOldClassInfo(), ZBloodTrail::m_OldClassInfo);
    uint32_t id = 0, mask = 0;
    trail->GetObjectIdAndMask(id, mask);
    EXPECT_EQ(id, trail->GetObjectId());
    EXPECT_EQ(id, ZBloodTrail::m_Id);
    EXPECT_EQ(mask, ZBloodTrail::m_Mask);
    trail->ClassInit();
    EXPECT_FALSE(trail->m_bIsRegistered);
    EXPECT_EQ(trail->m_iTrailIndex, 11);
    EXPECT_EQ(trail->m_iElementNr, 22);
    trail->ClassInit2();
    EXPECT_TRUE(parent->BaseGeom()->Active());
    EXPECT_TRUE(trail->BaseGeom()->Active());
    trail->BaseGeom()->m_pParent = nullptr;
}

TEST_F(BloodTrailsTest, BloodTrailRegistersExactlyOnce)
{
    ConstructGame();
    ASSERT_EQ(SysInterface().GetConfiguration(), Configuration);
    ASSERT_EQ(g_pGameData, Game);
    ASSERT_NE(Game->m_pTrailControl, nullptr);
    EXPECT_EQ(Game->m_pTrailControl->m_ElementCount, 0u);
    auto* trail = Make<ZBloodTrail>();
    EXPECT_FALSE(trail->m_bIsRegistered);
    trail->PostClassInit2();
    EXPECT_TRUE(trail->m_bIsRegistered);
    EXPECT_EQ(Game->m_pTrailControl->m_ElementCount, 1u);
    EXPECT_EQ(Game->m_pTrailControl->m_pTrails[0][0], trail);
    trail->PostClassInit2();
    EXPECT_TRUE(trail->m_bIsRegistered);
    EXPECT_EQ(Game->m_pTrailControl->m_ElementCount, 1u);
    EXPECT_EQ(Game->m_pTrailControl->m_pTrails[0][0], trail);
}

TEST_F(BloodTrailsTest, BloodTrailCopyDoesNotCopyItsOwnRuntimeState)
{
    auto* source = Make<ZBloodTrail>();
    auto* destination = Make<ZBloodTrail>();
    source->m_iTrailIndex = 10;
    source->m_iElementNr = 20;
    source->m_bIsRegistered = true;
    destination->m_iTrailIndex = 30;
    destination->m_iElementNr = 40;
    destination->CopyData(source);
    EXPECT_EQ(destination->m_iTrailIndex, 30);
    EXPECT_EQ(destination->m_iElementNr, 40);
    EXPECT_FALSE(destination->m_bIsRegistered);
}

TEST_F(BloodTrailsTest, ZeroCapacityRejectsMarkBeforeAccessingRenderer)
{
    auto* trails = Make<BloodTrailsProbe>();
    trails->m_lMaxNrMarks = 0;
    EXPECT_EQ(trails->CreateMark(nullptr, 0, 1.0f, 1.0f, nullptr, 0.0f), 0xFFFFFFFFu);
    EXPECT_EQ(trails->m_lWriteCount, 0u);
    EXPECT_EQ(trails->m_lNrActive, 0u);
}

TEST_F(BloodTrailsTest, RingAllocationReusesRemovedSlotAndRecyclesOldest)
{
    auto* trails = Make<BloodTrailsProbe>();
    EXPECT_EQ(trails->AddActive(), 0u);
    EXPECT_EQ(trails->m_lNrActive, 1u);
    trails->m_lNrRemove = 2;
    trails->m_RemovePrims[0] = 9;
    trails->m_RemovePrims[1] = 12;
    EXPECT_EQ(trails->AddActive(), 9u);
    EXPECT_EQ(trails->m_RemovePrims[0], 12u);
    EXPECT_EQ(trails->AddActive(), 12u);
    trails->m_lNrActive = 31;
    trails->m_lReadCount = 31;
    trails->m_ActivePrims[31] = 7;
    EXPECT_EQ(trails->AddActive(), 7u);
    EXPECT_EQ(trails->m_lReadCount, 0u);
    ASSERT_EQ(trails->Removed.size(), 1u);
    EXPECT_EQ(trails->Removed[0], 7u);
}

TEST_F(BloodTrailsTest, RunTimerHonorsPauseAndClampsAtZero)
{
    auto* trails = Make<BloodTrailsProbe>();
    trails->m_fRunFrameTime[0] = 1.0f;
    SysInterface().DeltaFrameTime = 0.25f;
    EngineData().m_bPause = true;
    trails->RunMark(0);
    EXPECT_FLOAT_EQ(trails->m_fRunFrameTime[0], 1.0f);
    EngineData().m_bPause = false;
    trails->RunMark(0);
    EXPECT_FLOAT_EQ(trails->m_fRunFrameTime[0], 0.75f);
    SysInterface().DeltaFrameTime = 1.0f;
    trails->RunMark(0);
    EXPECT_FLOAT_EQ(trails->m_fRunFrameTime[0], 0.0f);
    trails->m_fRunFrameTime[0] = -1.0f;
    trails->RunMark(0);
    EXPECT_FLOAT_EQ(trails->m_fRunFrameTime[0], -1.0f);
}

TEST_F(BloodTrailsTest, FrameUpdateRemovesAndFadesOnlyNonPersistentMarks)
{
    auto* trails = Make<BloodTrailsProbe>();
    trails->m_lMaxPersistentMarks = 1;
    trails->m_lReadCount = 0;
    trails->m_lWriteCount = 3;
    trails->m_lNrActive = 3;
    for (unsigned i = 0; i < 3; ++i)
    {
        trails->m_ActivePrims[i] = static_cast<uint8_t>(i);
        trails->m_fRunFrameTime[i] = 2.0f;
    }
    trails->m_StartFrame[0] = 60;
    trails->m_StartFrame[1] = 180;
    trails->m_StartFrame[2] = 1;
    SysInterface().FrameTime = TIMETYPE(12);
    SysInterface().DeltaFrameTime = 0.5f;
    EngineData().m_bPause = false;
    trails->UpdateActiveMarks();
    EXPECT_EQ(trails->m_lFrameCount, 720);
    EXPECT_EQ(trails->m_lReadCount, 1u);
    EXPECT_EQ(trails->m_lNrRemove, 1u);
    EXPECT_EQ(trails->m_RemovePrims[0], 0u);
    ASSERT_EQ(trails->Removed.size(), 1u);
    EXPECT_EQ(trails->Removed[0], 0u);
    ASSERT_EQ(trails->Faded.size(), 1u);
    EXPECT_EQ(trails->Faded[0], 1u);
    EXPECT_FLOAT_EQ(trails->Opacity, 0.5f);
    EXPECT_FLOAT_EQ(trails->m_fRunFrameTime[0], 2.0f);
    EXPECT_FLOAT_EQ(trails->m_fRunFrameTime[1], 1.5f);
    EXPECT_FLOAT_EQ(trails->m_fRunFrameTime[2], 1.5f);
}

TEST_F(BloodTrailsTest, SeeableIntervalUsesRawFixedPointTicks)
{
    auto* trails = Make<BloodTrailsProbe>();
    trails->m_fTimeBetweenVisibleMarks = 0.5f;
    SysInterface().FrameTime.secs = 511;
    EXPECT_FALSE(trails->IsTimeForSeeableDecal());
    SysInterface().FrameTime.secs = 512;
    EXPECT_TRUE(trails->IsTimeForSeeableDecal());
    EXPECT_EQ(trails->m_ttLastSeeableDecal.secs, 512);
    SysInterface().FrameTime.secs = 1023;
    EXPECT_FALSE(trails->IsTimeForSeeableDecal());
    SysInterface().FrameTime.secs = 1024;
    EXPECT_TRUE(trails->IsTimeForSeeableDecal());
}

TEST_F(BloodTrailsTest, EmptyRestoreRunsOnceAndCreatesAFrameCall)
{
    auto* trails = Make<ZBloodTrails>();
    trails->ClassFrameUpdate();
    EXPECT_TRUE(trails->m_bMarksRestored);
    ASSERT_NE(trails->m_pExData, nullptr);
    EXPECT_TRUE(trails->BaseGeom()->ChkEvents());
    trails->ClassFrameUpdate();
    EXPECT_EQ(trails->m_lWriteCount, 0u);
}

TEST_F(BloodTrailsTest, SerializationPreservesPcEntryOrderAndArrayBoundaries)
{
    auto* trails = Make<BloodTrailsProbe>();
    for (unsigned i = 0; i < 32; ++i)
    {
        trails->m_vTrailMarkPosition[i] = ZVector3{float(i), float(i + 1), float(i + 2)};
        trails->m_fTrailMarkAngle[i] = float(i + 3);
        trails->m_fTrailMarkSize[i] = float(i + 4);
    }
    RecordingBloodStream stream;
    trails->LoadSave(stream, true);
    ASSERT_EQ(stream.Arrays.size(), 32u);
    EXPECT_EQ(stream.ArrayEnds, 32u);
    ASSERT_EQ(stream.Floats.size(), 160u);
    ASSERT_GE(stream.Names.size(), 96u);
    const auto firstEntry = stream.Names.size() - 96;
    for (unsigned i = 0; i < 32; ++i)
    {
        EXPECT_EQ(stream.Arrays[i], 3u);
        EXPECT_EQ(stream.Names[firstEntry + 3 * i], "m_vTrailMarkPosition[i]");
        EXPECT_EQ(stream.Names[firstEntry + 3 * i + 1], "m_fTrailMarkAngle[i]");
        EXPECT_EQ(stream.Names[firstEntry + 3 * i + 2], "m_fTrailMarkSize[i]");
        for (unsigned j = 0; j < 5; ++j)
            EXPECT_FLOAT_EQ(stream.Floats[5 * i + j], float(i + j));
    }
    EXPECT_FALSE(trails->BaseGeom()->ChkEvents());
    trails->LoadSave(stream, false);
    EXPECT_TRUE(trails->BaseGeom()->ChkEvents());
}
