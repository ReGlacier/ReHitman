#include <Glacier/Geom/ZBulletMarks.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/ZEventBase.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/Geom/ExGeomData.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Physics/COLI.h>
#include <Glacier/Render/Draw/ZRenderDraw.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/IOutputSerializerStream.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <limits>
#include <type_traits>

namespace
{
    using namespace Glacier;

    static_assert(std::is_same_v<decltype(&ZBulletMarks::CreateBulletMark),
        void (ZBulletMarks::*)(const COLI*, uint32_t, float, float)>);

    struct BulletProbe : ZBulletMarks
    {
        using ZBulletMarks::ZBulletMarks;
        using ZProjectMarks::IsTimeForSeeableDecal;
        void CalcCenSize() override {}
    };

    struct BulletDraw final : ZRenderDraw
    {
        uint32_t AddMark(const float* position, const float* normal, uint32_t array, uint32_t prim,
            float width, float height, const float* uv, bool store, float rotation) override
        {
            Position = ZVector3{position[0], position[1], position[2]};
            Normal = ZVector3{normal[0], normal[1], normal[2]};
            Array = array; Prim = prim; Width = width; Height = height;
            StoreUV = store; Rotation = rotation;
            std::copy_n(uv, 4, UV);
            ++Adds;
            return Fail ? 0 : 100 + Adds;
        }
        void ModifyMark(uint32_t handle, float opacity) override
        {
            ModifiedHandle = handle; Opacity = opacity; ++Modifications;
        }
        void RemoveMark(uint32_t handle) override { Removed = handle; ++Removals; }
        void SetMarkCallBack(uint32_t, DecalViewCallback_t, void*, uint32_t) override { ++Callbacks; }
        void CalcBoneLightSources(ZRenderEntryBones*, float*) override { ADD_FAILURE(); }
        ZRenderViewBase* NewView(ZRender*, uint32_t, uint32_t) override { ADD_FAILURE(); return nullptr; }
        unsigned Adds = 0, Modifications = 0, Removals = 0, Callbacks = 0;
        uint32_t Array = 0, Prim = 0, ModifiedHandle = 0, Removed = 0;
        ZVector3 Position{}, Normal{};
        float Width = 0, Height = 0, Rotation = 0, UV[4]{}, Opacity = 0;
        bool StoreUV = true, Fail = false;
    };

    struct BulletWindow final : ZRender
    {
        BulletWindow() : ZRender(0, nullptr) {}
        ZRenderDrawBase* GetDrawBase() override { return Draw; }
        void Flip() override { ADD_FAILURE(); }
        void DrawMouse(int) override { ADD_FAILURE(); }
        void UpdateBaseGeom(ZBaseGeom*) override {}
        void RemoveBaseGeom(ZBaseGeom*) override {}
        BulletDraw* Draw = nullptr;
    };

    struct BulletPrimitiveLoadStream final : IOutputSerializerStream
    {
        BulletPrimitiveLoadStream() : IOutputSerializerStream(TYPE_Tags, CONTENT_SimpleRepack) {}
        ~BulletPrimitiveLoadStream() override { End(); }
        bool IsSaving() const override { return false; }
        void Skip() override {}
        void ExchangeContainer(ZToken, unsigned int*) override {}
        void ExchangeRaw(ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        ZToken GetToken(const char*) override { return ZToken(int32_t{1}); }
        void BeginArray(ZToken, unsigned int count) override
        {
            EXPECT_EQ(count, 64u); ++Arrays;
        }
        void EndArray() override { ++Ends; }
        void ExchangeHeader(ZToken, EPropertyType type) override
        {
            EXPECT_EQ(type, PT_UInt32); ++Headers;
        }
        void ExchangeFooter(EPropertyType type) override
        {
            EXPECT_EQ(type, PT_UInt32); ++Footers;
        }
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
        void ExchangeData(uint32_t& value) override { value = 700u + ++UInts; }
        void ExchangeData(int32_t&) override { ADD_FAILURE(); }
        void ExchangeData(bool&) override { ADD_FAILURE(); }
        unsigned Arrays = 0, Ends = 0, Headers = 0, Footers = 0, UInts = 0;
    };

    ZFactory<ZGEOM>::ProducerData* BulletClassByName()
    {
        auto& factory = ZGEOM::GetFactory();
        for (auto it = factory.Begin(); it != factory.End(); ++it)
            if (it->m_szClassInfoName && std::strcmp(it->m_szClassInfoName, "ZBulletMarks") == 0)
                return *it;
        return nullptr;
    }

    template <typename T>
    const RTP::cNode* BulletProperty(const RTP::cNode* node, unsigned offset,
        RTP::tVirtualTable<RTP::ZDataProperty<T>>* table)
    {
        EXPECT_NE(node, nullptr);
        if (!node) return nullptr;
        const auto* property = reinterpret_cast<const RTP::ZDataProperty<T>*>(node);
        EXPECT_EQ(node->m_Name, nullptr); EXPECT_EQ(node->m_Filter, 1u);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset), offset);
        EXPECT_EQ(property->m_VirtualTable, table);
        return node->m_Next;
    }

    class BulletMarksTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName; PreviousBase = g_pBaseGeom;
            PreviousVisible = ZCheckVisible::m_pCheckVisible;
            PreviousCallbackMask = ZCheckVisible::m_CallbackWantedMask;
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 32768, 4096, 8192);
            Draw = ZUniMemory::New<BulletDraw>();
            Window = ZUniMemory::New<BulletWindow>();
            Window->Draw = Draw;
            Marks = Make<BulletProbe>();
            Receiver = Make<ZSTDOBJ>();
            Receiver->BaseGeom()->m_mMat.Reset();
            // PC leaves visibility settings and embedded array contents to scene initialization.
            Marks->m_bMakeVisible = false;
            Marks->m_fTimeBetweenVisibleMarks = 0.5f;
            Marks->m_fMinDistBetweenSeeables = -1.0f;
            std::fill_n(Marks->m_ProjectMarksIds, 64, 0u);
            std::fill_n(Marks->m_ActivePrims, 64, uint8_t{0});
            std::fill_n(Marks->m_RemovePrims, 64, 0u);
            std::fill_n(Marks->m_StartFrame, 64, 0);
            std::fill_n(Marks->m_PreCalcPrims, 64, 0u);
            SysInterface().FrameTime.secs = 0;
            SysInterface().m_bWantBlood = true;
            EngineData().m_bPause = false;
        }
        void TearDown() override
        {
            ZUniMemory::Delete(Visible);
            EngineData().m_pRoot = nullptr;
            while (Count)
            {
                auto* geom = Objects[--Count];
                auto* base = geom->BaseGeom();
                base->m_pParent = nullptr;
                base->SetPrev(nullptr); base->SetNext(nullptr);
                base->m_lDrawId = 0; base->m_lPrim = 0; base->m_lControl = 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Window);
            ZUniMemory::Delete(Draw);
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName; g_pBaseGeom = PreviousBase;
            ZCheckVisible::m_pCheckVisible = PreviousVisible;
            ZCheckVisible::m_CallbackWantedMask = PreviousCallbackMask;
        }
        template <typename T> T* Make()
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>("bullet test", base);
            Objects[Count++] = geom;
            return geom;
        }
        COLI Collision()
        {
            COLI collision;
            collision.lp = ZVector3{1, 2, 3}; collision.ln = ZVector3{0, -200, 0};
            collision.cp = ZVector3{1, 0, 3}; collision.ColiRef = Receiver->GetRef();
            collision.vP1 = ZVector3{0, 0, 0}; collision.vP2 = ZVector3{0, 1, 0};
            collision.vP3 = ZVector3{1, 0, 0};
            return collision;
        }
        void InstallVisibility()
        {
            Visible = ZUniMemory::New<ZCheckVisible>();
            // Direct construction bypasses the event factory's rout metadata initialization.
            Visible->InitBaseConRout(&ZCheckVisible::ZCheckVisible_Producer.m_Data);
            auto& space = Visible->m_Space;
            space.m_vLow = ZVector3{-800, -100, -800};
            space.m_vHigh = ZVector3{800, 100, 800};
            space.m_vCellSize = ZVector3{100, 200, 100};
            space.m_vCellSizeInv = ZVector3{0.01f, 0.005f, 0.01f};
            Marks->m_bMakeVisible = true;
        }
        ZEventBase* ClassCall()
        {
            if (!Marks->m_pExData) return nullptr;
            ZGeomEventListBuffers::ValueRun run{};
            Marks->m_pExData->_Events.InitValueRun(run);
            while (!run.m_bFin)
            {
                auto* event = ZEventBase::RefToPtr(Marks->m_pExData->_Events.GetValueFromValueRun(run));
                if (event && event->m_ClassCall) return event;
                Marks->m_pExData->_Events.NextValueRun(run);
            }
            return nullptr;
        }
        BulletProbe* Marks = nullptr;
        ZSTDOBJ* Receiver = nullptr;
        BulletDraw* Draw = nullptr;
        BulletWindow* Window = nullptr;
        ZCheckVisible* Visible = nullptr;
        ZGEOM* Objects[16]{};
        unsigned Count = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZCheckVisible* PreviousVisible = nullptr;
        uint16_t PreviousCallbackMask = 0;
    };
}

TEST(BulletMarksMetadata, NativeLayoutAndNamedRegistrationMatchNumericLookup)
{
    EXPECT_EQ(sizeof(ZProjectMarks), 0x64u);
    EXPECT_EQ(sizeof(ZBulletMarks), 0x4A4u);
    EXPECT_EQ(offsetof(ZBulletMarks, m_ProjectMarksIds), 0x64u);
    EXPECT_EQ(offsetof(ZBulletMarks, m_ActivePrims), 0x164u);
    EXPECT_EQ(offsetof(ZBulletMarks, m_RemovePrims), 0x1A4u);
    EXPECT_EQ(offsetof(ZBulletMarks, m_StartFrame), 0x2A4u);
    EXPECT_EQ(offsetof(ZBulletMarks, m_PreCalcPrims), 0x3A4u);
    EXPECT_EQ(sizeof(ZBulletMarks::m_ProjectMarksIds), 64u * sizeof(uint32_t));
    EXPECT_EQ(sizeof(ZBulletMarks::m_ActivePrims), 64u * sizeof(uint8_t));
    EXPECT_EQ(sizeof(ZBulletMarks::m_RemovePrims), 64u * sizeof(uint32_t));
    EXPECT_EQ(sizeof(ZBulletMarks::m_StartFrame), 64u * sizeof(int32_t));
    EXPECT_EQ(sizeof(ZBulletMarks::m_PreCalcPrims), 64u * sizeof(uint32_t));
    EXPECT_EQ(ZBulletMarks::MAX_NR_MARKS, 64u);
    EXPECT_EQ(ZBulletMarks::MAX_NR_MARK_TYPES, 32u);
    EXPECT_EQ(ZBulletMarks::MAX_PRECALC_PRIMS, 64u);
    EXPECT_EQ(ZBulletMarks::m_TypeId, 0x2000EEu);
    auto* named = BulletClassByName();
    ASSERT_NE(named, nullptr);
    EXPECT_EQ(ZGEOM::GetFactory().Find(0x2000EEu), named);
    EXPECT_EQ(named->Type(), 0x2000EEu);
    EXPECT_EQ(named->Size(), 0x4A4u);
    EXPECT_FALSE(named->m_bResourceLinked);
    EXPECT_STREQ(named->ParentClass(), "ZSTDOBJ");
    EXPECT_EQ(named, ZBulletMarks::m_OldClassInfo);
    EXPECT_NE(named->m_pCreator, nullptr);
    EXPECT_NE(named->m_pSetTypeIDAndMask, nullptr);
    EXPECT_EQ(named->m_pClassId, &ZBulletMarks::m_Id);
    EXPECT_EQ(named->m_pMaskId, &ZBulletMarks::m_Mask);
    EXPECT_STREQ(ZBulletMarks::FactoryName, "ZBulletMarks");
}

TEST(BulletMarksMetadata, SevenAnonymousPcPropertiesEndWithPrimitiveArray)
{
    EXPECT_EQ(ZBulletMarks::Info.Name, nullptr);
    EXPECT_EQ(ZBulletMarks::Info.Super, &ZSTDOBJ::Info);
    const auto* node = ZBulletMarks::Info.First;
    node = BulletProperty<uint32_t>(node, 0x10, &RTP::VirtualTables::Data_uint);
    node = BulletProperty<float>(node, 0x1C, &RTP::VirtualTables::Data_float);
    node = BulletProperty<float>(node, 0x20, &RTP::VirtualTables::Data_float);
    node = BulletProperty<bool>(node, 0x24, &RTP::VirtualTables::Data_bool);
    node = BulletProperty<float>(node, 0x28, &RTP::VirtualTables::Data_float);
    node = BulletProperty<float>(node, 0x2C, &RTP::VirtualTables::Data_float);
    node = BulletProperty<uint32_t[64]>(node, 0x3A0, &RTP::VirtualTables::Data_uint_64);
    EXPECT_EQ(node, nullptr);
}

TEST_F(BulletMarksTest, PrimitivePropertyCallbackLoadsAll64UIntsIntoEmbeddedStorage)
{
    auto* node = ZBulletMarks::Info.First;
    for (unsigned i = 0; i < 6; ++i)
    {
        ASSERT_NE(node, nullptr);
        node = node->m_Next;
    }
    ASSERT_NE(node, nullptr);
    auto* property = reinterpret_cast<RTP::ZDataProperty<uint32_t[64]>*>(node);
    ASSERT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Data_uint_64);
    BulletPrimitiveLoadStream stream;
    property->m_VirtualTable->Load(property, stream, *Marks);
    EXPECT_EQ(stream.Arrays, 1u); EXPECT_EQ(stream.Ends, 1u);
    EXPECT_EQ(stream.Headers, 64u); EXPECT_EQ(stream.Footers, 64u);
    ASSERT_EQ(stream.UInts, 64u);
    for (unsigned i = 0; i < 64; ++i)
        EXPECT_EQ(Marks->m_PreCalcPrims[i], 701u + i) << "Primitive index " << i;
    EXPECT_EQ(Marks->m_PrimsArray, Marks->m_PreCalcPrims);
    EXPECT_EQ(Marks->m_lMaxNrMarksTypes, 32u);
}

TEST_F(BulletMarksTest, SeeableHelperUsesHalfSecondBoundaryAndStampsOnlyOnSuccess)
{
    Marks->m_fTimeBetweenVisibleMarks = 0.5f;
    SysInterface().FrameTime.secs = 511;
    EXPECT_FALSE(Marks->IsTimeForSeeableDecal());
    EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 0);
    SysInterface().FrameTime.secs = 512;
    EXPECT_TRUE(Marks->IsTimeForSeeableDecal());
    EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 512);
    SysInterface().FrameTime.secs = 1023;
    EXPECT_FALSE(Marks->IsTimeForSeeableDecal());
    EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 512);
    SysInterface().FrameTime.secs = 1024;
    EXPECT_TRUE(Marks->IsTimeForSeeableDecal());
    EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 1024);
}

TEST_F(BulletMarksTest, SeeableHelperComparesLow32BitsOfTruncated64BitInterval)
{
    // PC __ftol2 produces 4294968320 ticks; the signed comparison uses low EAX (1024).
    Marks->m_fTimeBetweenVisibleMarks = 4194305.0f;
    SysInterface().FrameTime.secs = 1023;
    EXPECT_FALSE(Marks->IsTimeForSeeableDecal());
    EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 0);
    SysInterface().FrameTime.secs = 1024;
    EXPECT_TRUE(Marks->IsTimeForSeeableDecal());
    EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 1024);
}

TEST_F(BulletMarksTest, SeeableHelperUsesX87IntegerIndefiniteForInvalidConversions)
{
    const float firstOverflowInterval =
        -static_cast<float>((std::numeric_limits<int64_t>::min)()) / TIMETYPE::kTicksPerSecond;
    const float intervals[]{
        std::numeric_limits<float>::quiet_NaN(),
        std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity(),
        (std::numeric_limits<float>::max)(),
        std::numeric_limits<float>::lowest(),
        firstOverflowInterval,
        -firstOverflowInterval * 2.0f};
    for (const float interval : intervals)
    {
        SCOPED_TRACE(interval);
        Marks->m_fTimeBetweenVisibleMarks = interval;
        Marks->m_ttLastSeeableDecal.secs = 10;
        // The low dword of x87's integer-indefinite result is zero, not INT32_MIN.
        SysInterface().FrameTime.secs = 9;
        EXPECT_FALSE(Marks->IsTimeForSeeableDecal());
        EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 10);
        SysInterface().FrameTime.secs = 10;
        EXPECT_TRUE(Marks->IsTimeForSeeableDecal());
        EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 10);
    }
}

TEST_F(BulletMarksTest, SeeableHelperElapsedSubtractionWrapsAcrossSigned32BitBoundary)
{
    Marks->m_fTimeBetweenVisibleMarks = 1.0f / 1024.0f;
    Marks->m_ttLastSeeableDecal.secs = std::numeric_limits<int32_t>::max();
    SysInterface().FrameTime.secs = std::numeric_limits<int32_t>::max();
    EXPECT_FALSE(Marks->IsTimeForSeeableDecal());
    EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, std::numeric_limits<int32_t>::max());
    SysInterface().FrameTime.secs = std::numeric_limits<int32_t>::min();
    EXPECT_TRUE(Marks->IsTimeForSeeableDecal());
    EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, std::numeric_limits<int32_t>::min());
}

TEST_F(BulletMarksTest, SeeableHelperComparesNegativeIntervalAgainstBackwardsElapsedTime)
{
    Marks->m_fTimeBetweenVisibleMarks = -0.5f;
    SysInterface().FrameTime.secs = -513;
    EXPECT_FALSE(Marks->IsTimeForSeeableDecal());
    EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 0);
    SysInterface().FrameTime.secs = -512;
    EXPECT_TRUE(Marks->IsTimeForSeeableDecal());
    EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, -512);
}

TEST_F(BulletMarksTest, ConstructorWiresAllArraysAndPreservesBaseDefaults)
{
    EXPECT_EQ(Marks->m_pProjectMarksIds, Marks->m_ProjectMarksIds);
    EXPECT_EQ(Marks->m_pActivePrims, Marks->m_ActivePrims);
    EXPECT_EQ(Marks->m_pRemovePrims, Marks->m_RemovePrims);
    EXPECT_EQ(Marks->m_pStartFrame, Marks->m_StartFrame);
    EXPECT_EQ(Marks->m_PrimsArray, Marks->m_PreCalcPrims);
    EXPECT_EQ(Marks->m_lMaxNrMarks, 64u); EXPECT_EQ(Marks->m_lMaxNrMarksTypes, 32u);
    EXPECT_EQ(Marks->m_lMaxPersistentMarks, 32u);
    EXPECT_EQ(Marks->m_lArrayIndex, std::numeric_limits<uint32_t>::max());
    EXPECT_FALSE(Marks->m_bStoreUV);
    EXPECT_EQ(Marks->m_lFrameCount, 0); EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 0);
    EXPECT_FLOAT_EQ(Marks->m_fFade, 8); EXPECT_FLOAT_EQ(Marks->m_fRemove, 10);
    EXPECT_EQ(Marks->m_lNrRemove, 0u); EXPECT_EQ(Marks->m_lNrActive, 0u);
    EXPECT_EQ(Marks->m_lWriteCount, 0u); EXPECT_EQ(Marks->m_lReadCount, 0u);
    EXPECT_EQ(&Marks->GetProperties(), &ZBulletMarks::Info);
    EXPECT_EQ(Marks->GetOldClassInfo(), ZBulletMarks::m_OldClassInfo);
    uint32_t id = 0, mask = 0;
    Marks->GetObjectIdAndMask(id, mask);
    EXPECT_EQ(id, Marks->GetObjectId()); EXPECT_EQ(id, ZBulletMarks::m_Id);
    EXPECT_EQ(mask, ZBulletMarks::m_Mask);
}

TEST_F(BulletMarksTest, EngineClassLookupAllocatesAndDeletesRealFactoryObjectsRepeatedly)
{
    const auto* info = BulletClassByName();
    ASSERT_NE(info, nullptr);
    EXPECT_EQ(EngineData().GetGeomClassInfo(0x2000EEu), info);
    for (unsigned cycle = 0; cycle < 2; ++cycle)
    {
        auto* base = EngineData().m_pGeomBuffer->AllocGeom("bullet factory", info->Type(), nullptr);
        ASSERT_NE(base, nullptr);
        auto* geom = base->GetGeom();
        ASSERT_NE(geom, nullptr);
        auto* marks = dynamic_cast<ZBulletMarks*>(geom);
        EXPECT_NE(marks, nullptr);
        if (marks)
        {
            EXPECT_EQ(marks->GetOldClassInfo(), info);
            EXPECT_EQ(&marks->GetProperties(), &ZBulletMarks::Info);
            EXPECT_EQ(marks->m_pProjectMarksIds, marks->m_ProjectMarksIds);
            EXPECT_EQ(marks->m_pActivePrims, marks->m_ActivePrims);
            EXPECT_EQ(marks->m_pRemovePrims, marks->m_RemovePrims);
            EXPECT_EQ(marks->m_pStartFrame, marks->m_StartFrame);
            EXPECT_EQ(marks->m_PrimsArray, marks->m_PreCalcPrims);
            EXPECT_EQ(marks->m_lMaxNrMarks, 64u); EXPECT_EQ(marks->m_lMaxNrMarksTypes, 32u);
            EXPECT_EQ(marks->m_lMaxPersistentMarks, 32u);
            EXPECT_FALSE(marks->m_bStoreUV);
        }
        geom->Delete();
    }
}

TEST_F(BulletMarksTest, ClassInitReplacesSceneReferenceAndEnablesFrameClassCall)
{
    EngineData().GetSceneCom()->SetVal("rBulletMarks", Receiver->GetRef(), CCOM_TYPE_GEOMREF);
    Marks->ClassInit();
    int reference = 0;
    EngineData().GetSceneCom()->GetVal("rBulletMarks", &reference);
    EXPECT_EQ(static_cast<ZREF>(reference), Marks->GetRef());
    auto* event = ClassCall(); ASSERT_NE(event, nullptr);
    EXPECT_NE(event->m_lRoutCases & 16u, 0u);
    EXPECT_EQ(event->m_pBaseGeom, Marks);
}

TEST_F(BulletMarksTest, CreationForwardsSquareSizeRotationContactAndFourZeroUvs)
{
    const auto collision = Collision();
    Marks->CreateBulletMark(&collision, 31, 42.5f, -0.75f);
    EXPECT_EQ(Draw->Adds, 1u); EXPECT_EQ(Draw->Prim, 31u);
    EXPECT_EQ(Draw->Array, std::numeric_limits<uint32_t>::max());
    EXPECT_EQ(Draw->Position, collision.cp); EXPECT_NE(Draw->Position, collision.lp);
    EXPECT_EQ(Draw->Normal, collision.ln);
    EXPECT_FLOAT_EQ(Draw->Width, 42.5f); EXPECT_FLOAT_EQ(Draw->Height, 42.5f);
    EXPECT_FLOAT_EQ(Draw->Rotation, -0.75f); EXPECT_FALSE(Draw->StoreUV);
    for (float uv : Draw->UV) EXPECT_FLOAT_EQ(uv, 0);
    EXPECT_EQ(Marks->m_ProjectMarksIds[0], 101u);
    EXPECT_EQ(Marks->m_ActivePrims[0], 0u); EXPECT_EQ(Marks->m_StartFrame[0], 0);
    EXPECT_EQ(Marks->m_lWriteCount, 1u); EXPECT_EQ(Marks->m_lNrActive, 1u);
    EXPECT_EQ(Draw->Callbacks, 0u); EXPECT_EQ(Draw->Modifications, 0u);
}

TEST_F(BulletMarksTest, DisabledBloodDoesNotGateBulletCreation)
{
    SysInterface().m_bWantBlood = false;
    const auto collision = Collision();
    Marks->CreateBulletMark(&collision, 7, 20, 1.25f);
    EXPECT_EQ(Draw->Adds, 1u); EXPECT_EQ(Marks->m_ProjectMarksIds[0], 101u);
    EXPECT_EQ(Marks->m_lWriteCount, 1u);
}

TEST_F(BulletMarksTest, RendererFailureLeavesRingAndPendingReuseUntouched)
{
    Draw->Fail = true;
    Marks->m_lNrRemove = 1; Marks->m_RemovePrims[0] = 9;
    Marks->m_ProjectMarksIds[9] = 909; Marks->m_StartFrame[9] = 77;
    const auto collision = Collision();
    Marks->CreateBulletMark(&collision, 3, 20, 0);
    EXPECT_EQ(Draw->Adds, 1u); EXPECT_EQ(Draw->Removals, 0u);
    EXPECT_EQ(Marks->m_lWriteCount, 0u); EXPECT_EQ(Marks->m_lReadCount, 0u);
    EXPECT_EQ(Marks->m_lNrActive, 0u); EXPECT_EQ(Marks->m_lNrRemove, 1u);
    EXPECT_EQ(Marks->m_RemovePrims[0], 9u); EXPECT_EQ(Marks->m_ProjectMarksIds[9], 909u);
    EXPECT_EQ(Marks->m_StartFrame[9], 77);
}

TEST_F(BulletMarksTest, InheritedReuseWritesSelectedSlotAndWrapsAt64)
{
    Marks->m_lWriteCount = 63; Marks->m_lReadCount = 63;
    Marks->m_lNrRemove = 1; Marks->m_RemovePrims[0] = 47;
    Marks->m_StartFrame[47] = 88;
    const auto collision = Collision();
    Marks->CreateBulletMark(&collision, 2, 10, 0);
    EXPECT_EQ(Marks->m_ActivePrims[63], 47u); EXPECT_EQ(Marks->m_ProjectMarksIds[47], 101u);
    EXPECT_EQ(Marks->m_StartFrame[47], 0); EXPECT_EQ(Marks->m_lNrRemove, 0u);
    EXPECT_EQ(Marks->m_lWriteCount, 0u); EXPECT_EQ(Marks->m_lReadCount, 63u);
    EXPECT_EQ(Draw->Removals, 0u);
}

TEST_F(BulletMarksTest, InheritedFrameUpdateKeepsNewest32MarksPersistent)
{
    const auto collision = Collision();
    for (unsigned i = 0; i < 32; ++i) Marks->CreateBulletMark(&collision, 1, 10, 0);
    SysInterface().FrameTime.secs = 20 * 1024;
    Marks->ClassFrameUpdate();
    EXPECT_EQ(Marks->m_lWriteCount, 32u); EXPECT_EQ(Marks->m_lReadCount, 0u);
    EXPECT_EQ(Draw->Removals, 0u); EXPECT_EQ(Draw->Modifications, 0u);
    EXPECT_EQ(Draw->Callbacks, 0u);
}

TEST_F(BulletMarksTest, DisabledVisibilityDoesNotConsumeElapsedInterval)
{
    InstallVisibility(); Marks->m_bMakeVisible = false;
    SysInterface().FrameTime.secs = 2048;
    const auto collision = Collision();
    Marks->CreateBulletMark(&collision, 1, 10, 0);
    EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 0);
    EXPECT_EQ(Visible->m_iNumSeeables, 0u); EXPECT_EQ(Draw->Adds, 1u);
}

TEST_F(BulletMarksTest, VisibilityUsesFixedPointBoundaryAndTypeFour)
{
    InstallVisibility(); Marks->m_fFade = 2.5f; Marks->m_fRemove = 9;
    const auto collision = Collision();
    SysInterface().FrameTime.secs = 511;
    Marks->CreateBulletMark(&collision, 1, 10, 0);
    EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 0); EXPECT_EQ(Visible->m_iNumSeeables, 0u);
    SysInterface().FrameTime.secs = 512;
    Marks->CreateBulletMark(&collision, 1, 10, 0);
    EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 512);
    ASSERT_EQ(Visible->m_iNumSeeables, 1u);
    EXPECT_EQ(Visible->m_Seeables[0].wDecalType, 4u);
    EXPECT_EQ(Visible->m_Seeables[0].wTime, 150);
    EXPECT_TRUE(Visible->m_Seeables[0].IsDecal());
    SysInterface().FrameTime.secs = 1023;
    Marks->CreateBulletMark(&collision, 1, 10, 0);
    EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 512); EXPECT_EQ(Visible->m_iNumSeeables, 1u);
    SysInterface().FrameTime.secs = 1024;
    Marks->CreateBulletMark(&collision, 1, 10, 0);
    EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 1024); EXPECT_EQ(Visible->m_iNumSeeables, 2u);
}

TEST_F(BulletMarksTest, FailedRendererStillCreatesSeeableEvenWithBloodDisabled)
{
    InstallVisibility(); Draw->Fail = true; SysInterface().m_bWantBlood = false;
    Marks->m_fFade = 3; SysInterface().FrameTime.secs = 512;
    const auto collision = Collision();
    Marks->CreateBulletMark(&collision, 1, 10, 0);
    EXPECT_EQ(Draw->Adds, 1u); EXPECT_EQ(Marks->m_lWriteCount, 0u);
    EXPECT_EQ(Marks->m_lNrActive, 0u); EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 512);
    ASSERT_EQ(Visible->m_iNumSeeables, 1u);
    EXPECT_EQ(Visible->m_Seeables[0].wDecalType, 4u);
    EXPECT_EQ(Visible->m_Seeables[0].wTime, 180);
    EXPECT_TRUE(Visible->m_Seeables[0].IsDecal());
}

TEST_F(BulletMarksTest, MinimumDistanceSuppressesNearbySeeablesButStillConsumesInterval)
{
    InstallVisibility(); Marks->m_fMinDistBetweenSeeables = 50;
    auto collision = Collision();
    SysInterface().FrameTime.secs = 512;
    Marks->CreateBulletMark(&collision, 1, 10, 0);
    ASSERT_EQ(Visible->m_iNumSeeables, 1u);
    SysInterface().FrameTime.secs = 1024;
    Marks->CreateBulletMark(&collision, 1, 10, 0);
    EXPECT_EQ(Visible->m_iNumSeeables, 1u);
    EXPECT_EQ(Marks->m_ttLastSeeableDecal.secs, 1024);
    collision.cp.x += 100;
    SysInterface().FrameTime.secs = 1536;
    Marks->CreateBulletMark(&collision, 1, 10, 0);
    EXPECT_EQ(Visible->m_iNumSeeables, 2u); EXPECT_EQ(Draw->Adds, 3u);
}

TEST_F(BulletMarksTest, InheritedFrameUpdateFadesAndRemovesOnlyOldNonpersistentMark)
{
    Marks->m_lWriteCount = 33; Marks->m_lNrActive = 33;
    for (unsigned i = 0; i < 33; ++i)
    {
        Marks->m_ActivePrims[i] = static_cast<uint8_t>(i);
        Marks->m_ProjectMarksIds[i] = 101 + i;
        Marks->m_StartFrame[i] = 60;
    }
    SysInterface().FrameTime.secs = 10 * 1024;
    Marks->ClassFrameUpdate();
    EXPECT_EQ(Draw->Modifications, 1u); EXPECT_EQ(Draw->ModifiedHandle, 101u);
    EXPECT_FLOAT_EQ(Draw->Opacity, 0.5f); EXPECT_EQ(Draw->Removals, 0u);
    SysInterface().FrameTime.secs = 11 * 1024;
    Marks->ClassFrameUpdate();
    EXPECT_EQ(Draw->Removals, 1u); EXPECT_EQ(Draw->Removed, 101u);
    EXPECT_EQ(Marks->m_ProjectMarksIds[0], 0u); EXPECT_EQ(Marks->m_ProjectMarksIds[1], 102u);
    EXPECT_EQ(Marks->m_lReadCount, 1u); EXPECT_EQ(Marks->m_lNrRemove, 1u);
    EXPECT_EQ(Marks->m_RemovePrims[0], 0u); EXPECT_EQ(Draw->Callbacks, 0u);
}
