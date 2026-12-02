#include <BloodMoney/Game/OnLevel/ZUsePoint.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZSTL/MYSTR.h>
#include <Tests/EngineFixture.h>

#include <bit>
#include <cstring>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;
    using Hitman::ZUsePoint;

    static_assert(sizeof(ZUsePoint) == 0x20);

    static_assert(std::is_same_v<decltype(&ZUsePoint::LoadSave), decltype(&ZSTDOBJ::LoadSave)>);
    static_assert(std::is_same_v<decltype(&ZUsePoint::LoadObject), decltype(&ZSTDOBJ::LoadObject)>);
    static_assert(std::is_same_v<decltype(&ZUsePoint::SaveObject), decltype(&ZSTDOBJ::SaveObject)>);
    static_assert(std::is_same_v<decltype(&ZUsePoint::ClassInit), decltype(&ZSTDOBJ::ClassInit)>);
    static_assert(std::is_same_v<decltype(&ZUsePoint::ClassCommand), decltype(&ZSTDOBJ::ClassCommand)>);

    class UsePointSystem final : public ZSysInterface
    {
    public:
        UsePointSystem() : ZSysInterface(0) {}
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
            if (file) EXPECT_NE(std::strstr(file, "ZUsePoint.cpp"), nullptr);
            EXPECT_LT(RandomCalls, 2u);
            const auto index = RandomCalls++;
            return Random[index % 2];
        }
        float Random[2] = {0.25f, 0.75f};
        unsigned RandomCalls = 0;
    };

    class UsePointSceneRender final : public ZRender
    {
    public:
        UsePointSceneRender() : ZRender(0, nullptr) {}
        void Flip() override { ADD_FAILURE(); }
        void DrawMouse(int) override { ADD_FAILURE(); }
        void UpdateBaseGeom(ZBaseGeom* geom) override { EXPECT_NE(geom, nullptr); }
        void RemoveBaseGeom(ZBaseGeom* geom) override { EXPECT_NE(geom, nullptr); }
    };

    class UsePointProbe final : public ZUsePoint
    {
    public:
        using ZUsePoint::ZUsePoint;
        void SetWorldPosition(const ZVector3& position) override { Position = position; ++Moves; }
        void CopyExData(const ZGEOM* source) override { CopiedSource = source; ++Copies; }
        ZVector3 Position;
        const ZGEOM* CopiedSource = nullptr;
        unsigned Moves = 0, Copies = 0;
    };

    class UsePointStream final : public ISerializerStream
    {
    public:
        UsePointStream(bool saving, EContent content) : ISerializerStream(TYPE_DataOnly, content), Saving(saving) {}
        ~UsePointStream() override { End(); }
        bool IsSaving() const override { return Saving; }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        void ExchangeREF(ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(ZToken, REFTAB*) override { ADD_FAILURE(); }
        ZToken GetToken(const char* name) override { EXPECT_EQ(name, nullptr); ++Tokens; return ZToken::Void; }
        void BeginArray(ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(ZToken, EPropertyType type) override { Types.push_back(type); }
        void ExchangeFooter(EPropertyType type) override { Footers.push_back(type); }
        void ExchangeData(ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(ZBitfieldBase*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*& value) override
        {
            ++StringCalls;
            if (Saving) ReferenceName = value;
            else value = ReferenceName;
        }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float& value) override
        {
            FloatAddress = &value;
            ++FloatCalls;
            if (Saving) Probability = value;
            else value = Probability;
        }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t& value) override
        {
            ++ReferenceCalls;
            if (Saving) Reference = value;
            else value = Reference;
        }
        void ExchangeData(int32_t&) override { ADD_FAILURE(); }
        void ExchangeData(bool& value) override
        {
            BoolAddress = &value;
            ++BoolCalls;
            if (Saving) Locked = value;
            else value = Locked;
        }
        bool Saving;
        float Probability = 0.0f;
        bool Locked = false;
        uint32_t Reference = 0;
        const char* ReferenceName = "UsePointBox";
        float* FloatAddress = nullptr;
        bool* BoolAddress = nullptr;
        unsigned Tokens = 0, FloatCalls = 0, BoolCalls = 0, StringCalls = 0, ReferenceCalls = 0;
        std::vector<EPropertyType> Types, Footers;
    };

    void ExchangeOwn(ZUsePoint& point, UsePointStream& stream)
    {
        auto properties = point.GetProperties();
        properties.Super = nullptr;
        if (stream.IsSaving()) RTP::SaveSerializable(&point, &properties, stream);
        else RTP::LoadSerializable(&point, &properties, stream);
    }

    class UsePointTest : public Tests::EngineFixture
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
            PreviousRender = g_pRenderDll;
            EngineFixture::SetUp();
            RandomSystem = ZUniMemory::New<UsePointSystem>();
            RandomSystem->SetEngineData(&EngineData());
            g_pSysInterface = RandomSystem;
            Window = ZUniMemory::New<UsePointSceneRender>();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 16384, 1024, 4096);
            auto* rootBase = ZGeomBuffer::Instance().AllocGeom("UsePointRoot", ZROOM::m_TypeId, nullptr);
            ASSERT_NE(rootBase, nullptr);
            Root = static_cast<ZROOM*>(rootBase->GetGeom());
            EngineData().m_pRoot = Root;
            Point = static_cast<ZUsePoint*>(Root->CreateGeom("UsePoint", ZUsePoint::m_TypeId, false));
            Box = Root->CreateGeom("UsePointBox", ZSTDOBJ::m_TypeId, false);
            ASSERT_NE(Point, nullptr);
            ASSERT_NE(Box, nullptr);
            Probe = Make<UsePointProbe>("use point probe");
            Box->BaseGeom()->m_mMat.Reset();
            Box->BaseGeom()->m_vSize = ZVector3(12, 8, 20);
            Box->BaseGeom()->m_vPos = ZVector3(100, 200, 300);
        }
        void TearDown() override
        {
            while (ManualCount)
            {
                auto* geom = Manual[--ManualCount];
                auto* base = geom->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl = 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineData().m_pRoot = nullptr;
            if (Root) Root->Delete();
            ZUniMemory::Delete(Window);
            g_pSysInterface = &SysInterface();
            if (RandomSystem) RandomSystem->SetEngineData(nullptr);
            ZUniMemory::Delete(RandomSystem);
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            g_pRenderDll = PreviousRender;
        }
        template <typename T> T* Make(const char* name)
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            Manual[ManualCount++] = geom;
            return geom;
        }
        ZUsePoint* Point = nullptr;
        UsePointProbe* Probe = nullptr;
        ZGEOM* Box = nullptr;
        ZROOM* Root = nullptr;
        UsePointSystem* RandomSystem = nullptr;
        UsePointSceneRender* Window = nullptr;
        ZGEOM* Manual[8]{};
        unsigned ManualCount = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZRenderBaseDll* PreviousRender = nullptr;
    };
}

TEST_F(UsePointTest, FactoryRegistersNativeSizeTypeParentAndIdentity)
{
    auto* producer = ZGEOM::GetFactory().Find(0x200445u);
    ASSERT_NE(producer, nullptr);
    EXPECT_EQ(producer->Size(), 0x20u);
    EXPECT_EQ(Point->GetOldClassInfo(), ZUsePoint::m_OldClassInfo);
    EXPECT_EQ(Point->GetOldClassInfo()->Type(), 0x200445u);
    EXPECT_STREQ(Point->GetOldClassInfo()->ParentClass(), "ZSTDOBJ");
    EXPECT_STREQ(ZUsePoint::FactoryName, "ZUsePoint");
    uint32_t id = 0, mask = 0;
    Point->GetObjectIdAndMask(id, mask);
    EXPECT_EQ(id, ZUsePoint::m_Id);
    EXPECT_EQ(mask, ZUsePoint::m_Mask);
    EXPECT_EQ(Point->GetObjectId(), id);
    EXPECT_EQ(ZUsePoint::GetClassId(), id);
    EXPECT_TRUE(Point->IsDerivedFrom<ZUsePoint>());
    EXPECT_TRUE(Point->IsDerivedFrom<ZSTDOBJ>());
    EXPECT_FALSE(Box->IsDerivedFrom<ZUsePoint>());
}

TEST_F(UsePointTest, ConstructorInitializesAllFourNativeMembers)
{
    const auto* bytes = reinterpret_cast<const uint8_t*>(Point);
    EXPECT_EQ(reinterpret_cast<const uint8_t*>(&Point->m_fProbability) - bytes, 0x10);
    EXPECT_EQ(reinterpret_cast<const uint8_t*>(&Point->m_bLocked) - bytes, 0x14);
    EXPECT_EQ(reinterpret_cast<const uint8_t*>(&Point->m_rRelocBox) - bytes, 0x18);
    EXPECT_EQ(reinterpret_cast<const uint8_t*>(&Point->m_pRelocBox) - bytes, 0x1C);
    EXPECT_FLOAT_EQ(Point->m_fProbability, 1.0f);
    EXPECT_FALSE(Point->m_bLocked);
    EXPECT_EQ(Point->m_rRelocBox, 0u);
    EXPECT_EQ(Point->m_pRelocBox, nullptr);
}

TEST_F(UsePointTest, InfoMatchesAnonymousPcChainTypesFlagsOffsetsAndNullTerminator)
{
    EXPECT_EQ(&Point->GetProperties(), &ZUsePoint::Info);
    EXPECT_EQ(ZUsePoint::Info.Name, nullptr);
    EXPECT_EQ(ZUsePoint::Info.Super, &ZSTDOBJ::Info);
    auto* node = ZUsePoint::Info.First;
    ASSERT_NE(node, nullptr);
    EXPECT_EQ(node->m_Name, nullptr);
    EXPECT_EQ(node->m_Filter, 1u);
    auto* probability = reinterpret_cast<RTP::ZDataProperty<float>*>(node);
    EXPECT_EQ(probability->m_VirtualTable, &RTP::VirtualTables::Data_float);
    EXPECT_EQ(probability->m_Offset, CLASS_PROPERTY(ZUsePoint, m_fProbability));
    EXPECT_EQ(reinterpret_cast<uintptr_t>(probability->m_Offset) + RTP::SerializableSubobjectDelta<ZUsePoint>(), 0x10u);
    node = node->m_Next;
    ASSERT_NE(node, nullptr);
    EXPECT_EQ(node->m_Name, nullptr);
    EXPECT_EQ(node->m_Filter, 2u);
    auto* locked = reinterpret_cast<RTP::ZDataProperty<bool>*>(node);
    EXPECT_EQ(locked->m_VirtualTable, &RTP::VirtualTables::Data_bool);
    EXPECT_EQ(locked->m_Offset, CLASS_PROPERTY(ZUsePoint, m_bLocked));
    node = node->m_Next;
    ASSERT_NE(node, nullptr);
    EXPECT_EQ(node->m_Name, nullptr);
    EXPECT_EQ(node->m_Filter, 1u);
    auto* reloc = reinterpret_cast<RTP::ZDataProperty<ZGEOMREF>*>(node);
    EXPECT_EQ(reloc->m_VirtualTable, &RTP::VirtualTables::Data_ZGEOMREF);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(reloc->m_Offset) + RTP::SerializableSubobjectDelta<ZUsePoint>(), 0x18u);
    EXPECT_EQ(node->m_Next, nullptr);
}

TEST_F(UsePointTest, SceneLoadChangesProbabilityAndNamedReferenceButNotLockOrCache)
{
    Point->m_bLocked = true;
    Point->m_pRelocBox = Probe;
    UsePointStream input(false, ISerializerStream::CONTENT_LevelFile);
    input.Probability = -2.5f;
    ExchangeOwn(*Point, input);
    EXPECT_FLOAT_EQ(Point->m_fProbability, -2.5f);
    EXPECT_EQ(input.FloatAddress, &Point->m_fProbability);
    EXPECT_EQ(Point->m_rRelocBox, Box->GetRef());
    EXPECT_TRUE(Point->m_bLocked);
    EXPECT_EQ(Point->m_pRelocBox, Probe);
    EXPECT_EQ(input.FloatCalls, 1u);
    EXPECT_EQ(input.StringCalls, 1u);
    EXPECT_EQ(input.BoolCalls, 0u);
    EXPECT_EQ(input.Types, (std::vector<ISerializerStream::EPropertyType>{ISerializerStream::PT_Float32, ISerializerStream::PT_String}));
    EXPECT_EQ(input.Types, input.Footers);
    EXPECT_TRUE(Point->PostLoad(input));
    EXPECT_EQ(Point->m_pRelocBox, Box);
}

TEST_F(UsePointTest, SavedGameLoadChangesOnlyLockAndLeavesSceneDataUntouched)
{
    Point->m_fProbability = 7.0f;
    Point->m_rRelocBox = Box->GetRef();
    Point->m_pRelocBox = Probe;
    UsePointStream input(false, ISerializerStream::CONTENT_SavedGame);
    input.Locked = true;
    ExchangeOwn(*Point, input);
    EXPECT_TRUE(Point->m_bLocked);
    EXPECT_EQ(input.BoolAddress, &Point->m_bLocked);
    EXPECT_FLOAT_EQ(Point->m_fProbability, 7.0f);
    EXPECT_EQ(Point->m_rRelocBox, Box->GetRef());
    EXPECT_EQ(Point->m_pRelocBox, Probe);
    EXPECT_EQ(input.BoolCalls, 1u);
    EXPECT_EQ(input.FloatCalls, 0u);
    EXPECT_EQ(input.StringCalls, 0u);
    EXPECT_EQ(input.ReferenceCalls, 0u);
    EXPECT_EQ(input.Types, (std::vector<ISerializerStream::EPropertyType>{ISerializerStream::PT_Bool}));
    EXPECT_TRUE(Point->PostLoad(input));
    EXPECT_EQ(Point->m_pRelocBox, Box);
}

TEST_F(UsePointTest, SavedGameSaveExchangesOneBoolAndNoSceneProperties)
{
    Point->m_bLocked = true;
    UsePointStream output(true, ISerializerStream::CONTENT_SavedGame);
    ExchangeOwn(*Point, output);
    EXPECT_TRUE(output.Locked);
    EXPECT_EQ(output.Tokens, 1u);
    EXPECT_EQ(output.BoolCalls, 1u);
    EXPECT_EQ(output.FloatCalls, 0u);
    EXPECT_EQ(output.StringCalls, 0u);
    EXPECT_EQ(output.ReferenceCalls, 0u);
    EXPECT_EQ(output.Types, output.Footers);
}

TEST_F(UsePointTest, ProbabilityCallbackRoundTripsUnclampedFloatBits)
{
    auto* property = reinterpret_cast<RTP::ZDataProperty<float>*>(ZUsePoint::Info.First);
    for (uint32_t bits : {0x80000000u, 0xC0400000u, 0x41200000u, 0x7FC12345u})
    {
        UsePointStream input(false, ISerializerStream::CONTENT_LevelFile);
        input.Probability = std::bit_cast<float>(bits);
        property->m_VirtualTable->Load(property, input, *Point);
        EXPECT_EQ(std::bit_cast<uint32_t>(Point->m_fProbability), bits);
        UsePointStream output(true, ISerializerStream::CONTENT_LevelFile);
        property->m_VirtualTable->Save(property, output, *Point);
        EXPECT_EQ(std::bit_cast<uint32_t>(output.Probability), bits);
        EXPECT_EQ(output.FloatAddress, &Point->m_fProbability);
    }
}

TEST_F(UsePointTest, RepackContentSkipsEveryOwnProperty)
{
    UsePointStream input(false, ISerializerStream::CONTENT_SimpleRepack);
    ExchangeOwn(*Point, input);
    EXPECT_EQ(input.Tokens, 0u);
    EXPECT_TRUE(input.Types.empty());
}

TEST_F(UsePointTest, PostLoadClearsPriorCacheForNullAndMissingReferences)
{
    for (auto content : {ISerializerStream::CONTENT_LevelFile, ISerializerStream::CONTENT_SavedGame})
    {
        Point->m_pRelocBox = Box;
        Point->m_rRelocBox = 0;
        UsePointStream input(false, content);
        EXPECT_TRUE(Point->PostLoad(input));
        EXPECT_EQ(Point->m_pRelocBox, nullptr);
        EXPECT_EQ(input.Tokens, 0u);
    }
    Point->m_pRelocBox = Box;
    UsePointStream missing(false, ISerializerStream::CONTENT_LevelFile);
    missing.ReferenceName = "missing use point relocation geometry";
    ExchangeOwn(*Point, missing);
    EXPECT_EQ(Point->m_rRelocBox, 0u);
    EXPECT_TRUE(Point->PostLoad(missing));
    EXPECT_EQ(Point->m_pRelocBox, nullptr);
}

TEST_F(UsePointTest, CopyDataCopiesProbabilityOnlyAndAlwaysChainsGeomExtraData)
{
    Point->m_fProbability = -3.5f;
    Point->m_bLocked = false;
    Point->m_rRelocBox = 0;
    Point->m_pRelocBox = nullptr;
    Probe->m_fProbability = 0.25f;
    Probe->m_bLocked = true;
    Probe->m_rRelocBox = Box->GetRef();
    Probe->m_pRelocBox = Box;
    ZGEOM* destination = Probe;
    destination->CopyData(Point);
    EXPECT_FLOAT_EQ(Probe->m_fProbability, -3.5f);
    EXPECT_TRUE(Probe->m_bLocked);
    EXPECT_EQ(Probe->m_rRelocBox, Box->GetRef());
    EXPECT_EQ(Probe->m_pRelocBox, Box);
    EXPECT_EQ(Probe->Copies, 1u);
    EXPECT_EQ(Probe->CopiedSource, Point);
}

TEST_F(UsePointTest, CopyDataFromOtherClassLeavesProbabilityButStillCopiesExtraData)
{
    Probe->m_fProbability = 2.25f;
    Probe->CopyData(Box);
    EXPECT_FLOAT_EQ(Probe->m_fProbability, 2.25f);
    EXPECT_EQ(Probe->Copies, 1u);
    EXPECT_EQ(Probe->CopiedSource, Box);
}

TEST_F(UsePointTest, CopyDataAcceptsDerivedUsePointIdentity)
{
    auto* source = Make<UsePointProbe>("derived use point");
    source->m_fProbability = 9.5f;
    Probe->CopyData(source);
    EXPECT_FLOAT_EQ(Probe->m_fProbability, 9.5f);
    EXPECT_EQ(Probe->CopiedSource, source);
    Probe->CopyData(Probe);
    EXPECT_FLOAT_EQ(Probe->m_fProbability, 9.5f);
    EXPECT_EQ(Probe->Copies, 2u);
}

TEST_F(UsePointTest, RelocateWithoutCachedBoxDoesNotResolveReferenceOrConsumeRandom)
{
    Probe->m_rRelocBox = Box->GetRef();
    Probe->m_pRelocBox = nullptr;
    Probe->Relocate();
    EXPECT_EQ(RandomSystem->RandomCalls, 0u);
    EXPECT_EQ(Probe->Moves, 0u);
}

TEST_F(UsePointTest, RelocateConsumesXThenZAndUsesHalfYSizeForZ)
{
    Probe->m_pRelocBox = Box;
    Probe->Relocate();
    EXPECT_EQ(RandomSystem->RandomCalls, 2u);
    EXPECT_EQ(Probe->Moves, 1u);
    EXPECT_EQ(Probe->Position, ZVector3(97, 200, 311));
}

TEST_F(UsePointTest, RelocateUsesCacheAndIgnoresLockedProbabilityAndReference)
{
    Probe->m_rRelocBox = Point->GetRef();
    Probe->m_pRelocBox = Box;
    Probe->m_bLocked = true;
    Probe->m_fProbability = 0.0f;
    Probe->Relocate();
    EXPECT_EQ(Probe->Position, ZVector3(97, 200, 311));
    EXPECT_EQ(RandomSystem->RandomCalls, 2u);
    EXPECT_TRUE(Probe->m_bLocked);
    EXPECT_FLOAT_EQ(Probe->m_fProbability, 0.0f);
    EXPECT_EQ(Probe->m_rRelocBox, Point->GetRef());
    EXPECT_EQ(Probe->m_pRelocBox, Box);
}

TEST_F(UsePointTest, RelocateDoesNotRotateSizeExtentsWithBoxMatrix)
{
    Box->BaseGeom()->m_mMat.data[0] = 1; Box->BaseGeom()->m_mMat.data[1] = 0; Box->BaseGeom()->m_mMat.data[2] = 0;
    Box->BaseGeom()->m_mMat.data[3] = 0; Box->BaseGeom()->m_mMat.data[4] = 1; Box->BaseGeom()->m_mMat.data[5] = 0;
    Box->BaseGeom()->m_mMat.data[6] = 0; Box->BaseGeom()->m_mMat.data[7] = 0; Box->BaseGeom()->m_mMat.data[8] = -1;
    Probe->m_pRelocBox = Box;
    Probe->Relocate();
    EXPECT_EQ(Probe->Position, ZVector3(97, 200, 311));
}

TEST_F(UsePointTest, RelocateUsesWorldBoxPositionRatherThanParentLocalPosition)
{
    Root->BaseGeom()->m_vPos = ZVector3(7, 11, 13);
    Probe->m_pRelocBox = Box;
    Probe->Relocate();
    EXPECT_EQ(Probe->Position, ZVector3(104, 211, 324));
}

TEST_F(UsePointTest, RelocateRoundsOnlyFinalCoordinatesLikePcX87Stores)
{
    Box->BaseGeom()->m_vSize = ZVector3(4, 4, 4);
    Box->BaseGeom()->m_vPos = ZVector3(16777216.0f, 7, 16777216.0f);
    RandomSystem->Random[0] = RandomSystem->Random[1] = 0.75f;
    Probe->m_pRelocBox = Box;
    Probe->Relocate();
    EXPECT_FLOAT_EQ(Probe->Position.x, 16777216.0f);
    EXPECT_FLOAT_EQ(Probe->Position.z, 16777216.0f);
    EXPECT_FLOAT_EQ(Probe->Position.y, 7.0f);
    EXPECT_NE(Probe->Position.x, 16777218.0f);
    EXPECT_NE(Probe->Position.z, 16777218.0f);
}

TEST_F(UsePointTest, RelocateDoesNotClampRandomValuesOrInventZeroSizeFallback)
{
    Probe->m_pRelocBox = Box;
    RandomSystem->Random[0] = -1.0f;
    RandomSystem->Random[1] = 2.0f;
    Probe->Relocate();
    EXPECT_EQ(Probe->Position, ZVector3(82, 200, 336));
    RandomSystem->RandomCalls = 0;
    Box->BaseGeom()->m_vSize = ZVector3(0, 0, 0);
    Probe->Relocate();
    EXPECT_EQ(Probe->Position, ZVector3(100, 200, 300));
    EXPECT_EQ(RandomSystem->RandomCalls, 2u);
}

TEST_F(UsePointTest, RelocateAlsoMovesFactoryGeometryThroughInheritedWorldSetter)
{
    Point->m_rRelocBox = Box->GetRef();
    UsePointStream input(false, ISerializerStream::CONTENT_LevelFile);
    ASSERT_TRUE(Point->PostLoad(input));
    Point->Relocate();
    ZVector3 world;
    Point->GetWorldPosition(world);
    EXPECT_EQ(world, ZVector3(97, 200, 311));
    EXPECT_EQ(RandomSystem->RandomCalls, 2u);
}
