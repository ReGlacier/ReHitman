#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Camera/ZCameraSpace.h>
#include <Glacier/Render/Entry/ZRenderEntryCameraD3D.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Serializer/ISerializerStream.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>

#include <climits>
#include <vector>

namespace
{
    class PostFilterAnimLengthTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = Glacier::ZEventBuffer::m_Instance;
            EngineFixture::SetUp();
            Buffer = ZUniMemory::New<Glacier::ZEventBuffer>(4096);
        }

        void TearDown() override
        {
            ZUniMemory::Delete(Buffer);
            EngineFixture::TearDown();
            Glacier::ZEventBuffer::m_Instance = PreviousBuffer;
        }

        Glacier::ZEventBuffer* Buffer = nullptr;
        Glacier::ZEventBuffer* PreviousBuffer = nullptr;
    };

    class CollectionPostLoadStream final : public Glacier::ISerializerStream
    {
    public:
        CollectionPostLoadStream() : ISerializerStream(TYPE_Tags, CONTENT_LevelFile) {}
        ~CollectionPostLoadStream() override { End(); }
        bool IsSaving() const override { return false; }
        void Skip() override { ADD_FAILURE(); }
        void ExchangeContainer(Glacier::ZToken, unsigned int*) override { ADD_FAILURE(); }
        void ExchangeRaw(Glacier::ZToken, void*, unsigned int) override { ADD_FAILURE(); }
        void ExchangeREF(Glacier::ZToken, IREFConverter*) override { ADD_FAILURE(); }
        void ExchangeReftab(Glacier::ZToken, Glacier::REFTAB*) override { ADD_FAILURE(); }
        Glacier::ZToken GetToken(const char*) override { ADD_FAILURE(); return Glacier::ZToken::Void; }
        void BeginArray(Glacier::ZToken, unsigned int) override { ADD_FAILURE(); }
        void EndArray() override { ADD_FAILURE(); }
        void ExchangeHeader(Glacier::ZToken, EPropertyType) override { ADD_FAILURE(); }
        void ExchangeFooter(EPropertyType) override { ADD_FAILURE(); }
        void ExchangeData(Glacier::ZSerializable*) override { ADD_FAILURE(); }
        void ExchangeData(Glacier::ZBitfieldBase*, const Glacier::ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(void*, const Glacier::ZEnumInfo*) override { ADD_FAILURE(); }
        void ExchangeData(Glacier::zstring&) override { ADD_FAILURE(); }
        void ExchangeData(const char*&) override { ADD_FAILURE(); }
        void ExchangeData(double&) override { ADD_FAILURE(); }
        void ExchangeData(float&) override { ADD_FAILURE(); }
        void ExchangeData(uint8_t&) override { ADD_FAILURE(); }
        void ExchangeData(int8_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint16_t&) override { ADD_FAILURE(); }
        void ExchangeData(int16_t&) override { ADD_FAILURE(); }
        void ExchangeData(uint32_t&) override { ADD_FAILURE(); }
        void ExchangeData(int32_t&) override { ADD_FAILURE(); }
        void ExchangeData(bool&) override { ADD_FAILURE(); }
    };

    class CollectionPrimProbe final : public Glacier::ZPrimControlWintel
    {
    public:
        CollectionPrimProbe() : ZPrimControlWintel(false) {}
        const void* GetPrimData(uint32_t prim) const override
        {
            Requested.push_back(prim);
            return prim == 0x5247u ? Data : WrongHandleData;
        }

        int32_t Data[4]{3, 101, 202, 303};
        // The live M00 wrong payload starts with 0xC664C4BF. Keep reproduction bounded.
        int32_t WrongHandleData[2]{1, 909};
        mutable std::vector<uint32_t> Requested;
    };

    class ScopedCollectionRenderer
    {
    public:
        ScopedCollectionRenderer() : Previous(Glacier::g_pRenderDll)
        {
            Renderer.m_pPrimControl = &Prims;
            Glacier::g_pRenderDll = &Renderer;
        }
        ~ScopedCollectionRenderer()
        {
            Glacier::g_pRenderDll = Previous;
            Renderer.m_pPrimControl = nullptr;
        }

        CollectionPrimProbe Prims;

    private:
        Glacier::ZRenderBaseDll Renderer;
        Glacier::ZRenderBaseDll* Previous;
    };

    class PostFilterCollectionPostLoadTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = Glacier::ZEventBuffer::m_Instance;
            PreviousDirectRef = Glacier::ZEventBase::m_DirectRef;
            PreviousLock = Glacier::ZEventBase::m_LockCreation;
            EngineFixture::SetUp();
            Glacier::g_pSysInterface = &SysInterface();
            Glacier::ZEventBase::m_DirectRef = 0;
            Glacier::ZEventBase::m_LockCreation = false;
            Buffer = ZUniMemory::New<Glacier::ZEventBuffer>(4096);
            Render = ZUniMemory::New<ScopedCollectionRenderer>();
        }
        void TearDown() override
        {
            ZUniMemory::Delete(Render);
            ZUniMemory::Delete(Buffer);
            EngineFixture::TearDown();
            Glacier::ZEventBuffer::m_Instance = PreviousBuffer;
            Glacier::ZEventBase::m_DirectRef = PreviousDirectRef;
            Glacier::ZEventBase::m_LockCreation = PreviousLock;
        }

        ScopedCollectionRenderer* Render = nullptr;

    private:
        Glacier::ZEventBuffer* Buffer = nullptr;
        Glacier::ZEventBuffer* PreviousBuffer = nullptr;
        uint32_t PreviousDirectRef = 0;
        bool PreviousLock = false;
    };

    constexpr float Glacier::ZPostFilterInfo::* BlendChannels[] = {
        &Glacier::ZPostFilterInfo::m_fBuf1Blend,
        &Glacier::ZPostFilterInfo::m_fBuf2Blend,
        &Glacier::ZPostFilterInfo::m_fLastBlend,
        &Glacier::ZPostFilterInfo::m_fFinishBlend,
        &Glacier::ZPostFilterInfo::m_fDepthBlend,
        &Glacier::ZPostFilterInfo::m_fColorOffsetsBlend,
        &Glacier::ZPostFilterInfo::m_fNoiseBlend,
        &Glacier::ZPostFilterInfo::m_fBloomBlend
    };

    void ExpectChannels(const Glacier::ZPostFilterInfo& info, float value)
    {
        for (const auto channel : BlendChannels)
            EXPECT_FLOAT_EQ(info.*channel, value);
    }

    class PostFilterBlendTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousGeomBuffer = Glacier::ZGeomBuffer::m_Instance;
            PreviousEventBuffer = Glacier::ZEventBuffer::m_Instance;
            PreviousLists = Glacier::ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = Glacier::ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = Glacier::g_pGeomName;
            PreviousBase = Glacier::g_pBaseGeom;
            PreviousDirectRef = Glacier::ZEventBase::m_DirectRef;
            PreviousLock = Glacier::ZEventBase::m_LockCreation;
            PreviousLowestPriority = Glacier::ZPostFilterEvent::m_lLowestPriority;
            for (auto& resolver : Glacier::ZMessageResolver::GetResolvers())
            {
                (void)resolver;
                ++ResolverCount;
            }
            ResolverIds = static_cast<SavedResolver*>(ZUniMemory::Allocate(sizeof(SavedResolver) * ResolverCount));
            unsigned index = 0;
            for (auto& resolver : Glacier::ZMessageResolver::GetResolvers())
                ResolverIds[index++] = {&resolver, resolver.m_MessageID};
            Glacier::ZEventBase::m_DirectRef = 0;
            Glacier::ZEventBase::m_LockCreation = false;
            EngineFixture::SetUp();
            Glacier::g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<Glacier::ZGeomBuffer>(
                sizeof(Glacier::ZBaseGeom) * 4, 8192, 4096, 8192);
            Glacier::ZMessageResolver::ResolveAll();
            BlendMessage = EngineData().RegisterZMsg("SetBlendValue", 0, __FILE__, __LINE__);
            PriorityBlendMessage = EngineData().RegisterZMsg("SetPriorityBlendValue", 0, __FILE__, __LINE__);
            ASSERT_NE(BlendMessage, 0);
            ASSERT_NE(PriorityBlendMessage, 0);
            ASSERT_NE(BlendMessage, PriorityBlendMessage);
        }

        void TearDown() override
        {
            if (Camera)
            {
                auto* base = Camera->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Camera);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineFixture::TearDown();
            for (unsigned index = 0; index < ResolverCount; ++index)
                ResolverIds[index].Resolver->m_MessageID = ResolverIds[index].Id;
            ZUniMemory::Free(ResolverIds);
            Glacier::ZGeomBuffer::m_Instance = PreviousGeomBuffer;
            Glacier::ZEventBuffer::m_Instance = PreviousEventBuffer;
            Glacier::ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            Glacier::ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            Glacier::g_pGeomName = PreviousName;
            Glacier::g_pBaseGeom = PreviousBase;
            Glacier::ZEventBase::m_DirectRef = PreviousDirectRef;
            Glacier::ZEventBase::m_LockCreation = PreviousLock;
            Glacier::ZPostFilterEvent::m_lLowestPriority = PreviousLowestPriority;
        }

        static void InitSender(Glacier::ZPostFilterSetEvent& sender)
        {
            sender.InitBaseConRout(&Glacier::ZPostFilterSetEvent::ZPostFilterSetEvent_Producer.m_Data);
        }

        Glacier::ZCAMERA* MakeCamera()
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            base->m_mMat.Reset();
            Camera = ZUniMemory::New<Glacier::ZCAMERA>("PostFilterBlendCamera", base);
            return Camera;
        }

        Glacier::ZMSGID BlendMessage = 0;
        Glacier::ZMSGID PriorityBlendMessage = 0;

    private:
        struct SavedResolver { Glacier::ZMessageResolver* Resolver; uint32_t Id; };
        SavedResolver* ResolverIds = nullptr;
        unsigned ResolverCount = 0;
        Glacier::ZCAMERA* Camera = nullptr;
        Glacier::ZGeomBuffer* PreviousGeomBuffer = nullptr;
        Glacier::ZEventBuffer* PreviousEventBuffer = nullptr;
        Glacier::ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        uint32_t PreviousDirectRef = 0;
        const char* PreviousName = nullptr;
        Glacier::ZBaseGeom* PreviousBase = nullptr;
        bool PreviousLock = false;
        uint16_t PreviousLowestPriority = 0;
    };

    uint32_t CountProperties(const Glacier::RTP::ZPropertyInfo& info)
    {
        uint32_t count = 0;
        for (const Glacier::RTP::cNode* node = info.First; node; node = node->m_Next)
            ++count;
        return count;
    }
}

TEST_F(PostFilterAnimLengthTest, TrackLengthStopsAtEveryPcTerminator)
{
    Glacier::ZPostFilterAnimEvent event;
    for (const uint32_t sentinel : {0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu})
    {
        SCOPED_TRACE(sentinel);
        Glacier::PostFilterAnim_BufferData frames[5]{};
        frames[0].m_lFrames = 12;
        frames[1].m_lFrames = 48;
        frames[2].m_lFrames = 24;
        frames[3].m_lFrames = sentinel;
        frames[4].m_lFrames = 0xFFFFFFFFu;
        EXPECT_FLOAT_EQ(event.FindLength(frames, sizeof(frames[0])), 48.0f);
        EXPECT_FLOAT_EQ(event.FindLength(&frames[3], sizeof(frames[0])), 0.0f);
    }
}

TEST_F(PostFilterAnimLengthTest, AggregateLengthUsesAllEightNativeTrackStrides)
{
    Glacier::ZPostFilterAnimEvent event;
    Glacier::PostFilterAnim_BufferData buffer1[3]{}, buffer2[3]{};
    Glacier::PostFilterAnim_LastData last[3]{};
    Glacier::PostFilterAnim_FinishData finish[3]{};
    Glacier::PostFilterAnim_DepthData depth[3]{};
    Glacier::PostFilterAnim_ColorOffsetData color[3]{};
    Glacier::PostFilterAnim_NoiseData noise[3]{};
    Glacier::PostFilterAnim_BloomData bloom[3]{};
    event.m_PostFilterFrames = {buffer1, buffer2, depth, last, finish, color, noise, bloom};
    Glacier::PostFilterAnim_Data* tracks[] = {buffer1, buffer2, last, finish, depth, color, noise, bloom};
    for (const uint32_t sentinel : {0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu})
    {
        SCOPED_TRACE(sentinel);
        buffer1[1].m_lFrames = buffer2[1].m_lFrames = last[1].m_lFrames = finish[1].m_lFrames = sentinel;
        depth[1].m_lFrames = color[1].m_lFrames = noise[1].m_lFrames = bloom[1].m_lFrames = sentinel;
        buffer1[2].m_lFrames = buffer2[2].m_lFrames = last[2].m_lFrames = finish[2].m_lFrames = 0xFFFFFFFFu;
        depth[2].m_lFrames = color[2].m_lFrames = noise[2].m_lFrames = bloom[2].m_lFrames = 0xFFFFFFFFu;
        for (unsigned longest = 0; longest < 8; ++longest)
        {
            SCOPED_TRACE(longest);
            for (unsigned index = 0; index < 8; ++index)
                tracks[index]->m_lFrames = index == longest ? 96 : 12;
            EXPECT_FLOAT_EQ(event.FindLength(), 96.0f);
        }
    }
}

TEST_F(PostFilterBlendTest, PriorityBlendGetterAndSetterUseOverallValueOnly)
{
    Glacier::ZPostFilterSetEvent sender;
    InitSender(sender);
    Glacier::ZPostFilterData borrowed{};
    sender.m_PostFilterInfo.m_pData = &borrowed;
    sender.m_PostFilterInfo.m_Priority = Glacier::CAMERAEFFECT;
    sender.m_PostFilterInfo.m_fValue = 0.25f;
    float channelValue = 0.125f;
    for (const auto channel : BlendChannels)
    {
        sender.m_PostFilterInfo.*channel = channelValue;
        channelValue += 0.125f;
    }
    float value = -1.0f;
    sender.GetfPriorityBlend(value);
    EXPECT_FLOAT_EQ(value, 0.25f);
    sender.SetfPriorityBlend(0.75f);
    sender.GetfPriorityBlend(value);
    EXPECT_FLOAT_EQ(value, 0.75f);
    EXPECT_FLOAT_EQ(sender.m_PostFilterInfo.m_fValue, 0.75f);
    channelValue = 0.125f;
    for (const auto channel : BlendChannels)
    {
        EXPECT_FLOAT_EQ(sender.m_PostFilterInfo.*channel, channelValue);
        channelValue += 0.125f;
    }
    sender.GetfBlend(value);
    EXPECT_FLOAT_EQ(value, 0.125f);
    EXPECT_EQ(sender.m_PostFilterInfo.m_pData, &borrowed);
    EXPECT_EQ(sender.m_PostFilterInfo.m_Priority, Glacier::CAMERAEFFECT);
}

TEST_F(PostFilterBlendTest, BlendGetterAndSetterUseAllEightChannelsNotOverallValue)
{
    Glacier::ZPostFilterSetEvent sender;
    InitSender(sender);
    Glacier::ZPostFilterData borrowed{};
    sender.m_PostFilterInfo.m_pData = &borrowed;
    sender.m_PostFilterInfo.m_Priority = Glacier::CAMERA;
    sender.m_PostFilterInfo.m_fValue = 0.625f;
    sender.m_PostFilterInfo.m_fBuf1Blend = 0.125f;
    sender.m_PostFilterInfo.m_fBloomBlend = 0.875f;
    float value = -1.0f;
    sender.GetfBlend(value);
    EXPECT_FLOAT_EQ(value, 0.125f);
    for (const float blend : {0.75f, 0.0f, 1.0f})
    {
        sender.SetfBlend(blend);
        sender.GetfBlend(value);
        EXPECT_FLOAT_EQ(value, blend);
        ExpectChannels(sender.m_PostFilterInfo, blend);
        sender.GetfPriorityBlend(value);
        EXPECT_FLOAT_EQ(value, 0.625f);
        EXPECT_EQ(sender.m_PostFilterInfo.m_pData, &borrowed);
        EXPECT_EQ(sender.m_PostFilterInfo.m_Priority, Glacier::CAMERA);
    }
}

TEST_F(PostFilterBlendTest, NamedBlendCommandsMatchTheirCorrespondingSetters)
{
    Glacier::ZPostFilterSetEvent direct, commanded;
    InitSender(direct);
    InitSender(commanded);
    Glacier::ZPostFilterData borrowed{};
    for (auto* sender : {&direct, &commanded})
    {
        sender->m_PostFilterInfo.m_pData = &borrowed;
        sender->m_PostFilterInfo.m_Priority = Glacier::CAMERAEFFECT;
        sender->m_PostFilterInfo.m_fValue = 0.625f;
        sender->m_PostFilterInfo.SetBlendValue(0.875f);
    }
    for (float value : {0.25f, 0.0f, 1.0f})
    {
        SCOPED_TRACE(value);
        direct.SetfBlend(value);
        EXPECT_EQ(commanded.Command(BlendMessage, &value), 0);
        ExpectChannels(commanded.m_PostFilterInfo, value);
        EXPECT_FLOAT_EQ(commanded.m_PostFilterInfo.m_fValue, 0.625f);
        for (const auto channel : BlendChannels)
            EXPECT_FLOAT_EQ(commanded.m_PostFilterInfo.*channel, direct.m_PostFilterInfo.*channel);
    }
    for (float value : {0.75f, 0.0f, 0.5f})
    {
        SCOPED_TRACE(value);
        direct.SetfPriorityBlend(value);
        EXPECT_EQ(commanded.Command(PriorityBlendMessage, &value), 0);
        EXPECT_FLOAT_EQ(commanded.m_PostFilterInfo.m_fValue, value);
        EXPECT_FLOAT_EQ(commanded.m_PostFilterInfo.m_fValue, direct.m_PostFilterInfo.m_fValue);
        ExpectChannels(commanded.m_PostFilterInfo, 1.0f);
        EXPECT_EQ(commanded.m_PostFilterInfo.m_pData, &borrowed);
        EXPECT_EQ(commanded.m_PostFilterInfo.m_Priority, Glacier::CAMERAEFFECT);
    }
}

TEST_F(PostFilterBlendTest, PrimitiveZeroRetainsBorrowedDataAndBlendState)
{
    Glacier::ZPostFilterSetEvent sender;
    InitSender(sender);
    Glacier::ZPostFilterData borrowed{};
    sender.m_iPrim = 123;
    sender.m_PostFilterInfo.m_pData = &borrowed;
    sender.m_PostFilterInfo.m_fValue = 0.625f;
    sender.m_PostFilterInfo.SetBlendValue(0.375f);
    sender.m_PostFilterInfo.m_Priority = Glacier::CAMERAEFFECT;
    sender.SetiPrim(0);
    int32_t primitive = -1;
    sender.GetiPrim(primitive);
    EXPECT_EQ(primitive, 0);
    EXPECT_EQ(sender.m_iPrim, 0);
    EXPECT_EQ(sender.m_PostFilterInfo.m_pData, &borrowed);
    EXPECT_FLOAT_EQ(sender.m_PostFilterInfo.m_fValue, 0.625f);
    ExpectChannels(sender.m_PostFilterInfo, 0.375f);
    EXPECT_EQ(sender.m_PostFilterInfo.m_Priority, Glacier::CAMERAEFFECT);
    EXPECT_FALSE(sender.IsPendingForRemoval());
}

TEST_F(PostFilterBlendTest, RealCameraAdmitsRetainedDataAndRemovesOnlyAtZeroPriorityBlend)
{
    auto* camera = MakeCamera();
    ASSERT_NE(camera, nullptr);
    Glacier::ZPostFilterEvent receiver;
    receiver.InitBaseConRout(&Glacier::ZPostFilterEvent::ZPostFilterEvent_Producer.m_Data);
    camera->AttachEvent(receiver);
    // Commands need a working event, not renderer/palette PostInit side effects.
    receiver.ChangeStatus(Glacier::ZEventBase::STATUS_Init, false);
    ASSERT_TRUE(receiver.IsWorking());
    Glacier::ZPostFilterSetEvent sender;
    InitSender(sender);
    Glacier::ZPostFilterData borrowed{};
    sender.m_rPostFilter = camera->GetRef();
    sender.m_iPrim = 123;
    sender.m_PostFilterInfo.m_pData = &borrowed;
    sender.m_PostFilterInfo.m_Priority = Glacier::CAMERAEFFECT;
    ASSERT_EQ(Glacier::ZGEOM::RefToPtr(sender.m_rPostFilter), camera);

    sender.SetfBlend(0.5f);
    EXPECT_EQ(receiver.m_PostFiltersToMix.Count(), 0u);
    sender.SetiPrim(0);
    ASSERT_EQ(sender.m_PostFilterInfo.m_pData, &borrowed);
    sender.SetfPriorityBlend(0.75f);
    ASSERT_EQ(receiver.m_PostFiltersToMix.Count(), 1u);
    EXPECT_EQ(*receiver.m_PostFiltersToMix.Get(0), &sender.m_PostFilterInfo);
    EXPECT_EQ(Glacier::ZPostFilterEvent::m_lLowestPriority, Glacier::CAMERAEFFECT);
    sender.SetfPriorityBlend(0.25f);
    EXPECT_EQ(receiver.m_PostFiltersToMix.Count(), 1u);
    float blend = 0.0f;
    sender.Command(BlendMessage, &blend);
    EXPECT_EQ(receiver.m_PostFiltersToMix.Count(), 1u);
    EXPECT_FLOAT_EQ(sender.m_PostFilterInfo.m_fValue, 0.25f);
    ExpectChannels(sender.m_PostFilterInfo, 0.0f);
    sender.SetfPriorityBlend(0.0f);
    EXPECT_EQ(receiver.m_PostFiltersToMix.Count(), 0u);
    EXPECT_EQ(Glacier::ZPostFilterEvent::m_lLowestPriority, 0xFFFFu);
    EXPECT_EQ(sender.m_PostFilterInfo.m_pData, &borrowed);
    blend = 0.5f;
    sender.Command(PriorityBlendMessage, &blend);
    ASSERT_EQ(receiver.m_PostFiltersToMix.Count(), 1u);
    EXPECT_EQ(*receiver.m_PostFiltersToMix.Get(0), &sender.m_PostFilterInfo);
    blend = 0.0f;
    sender.Command(PriorityBlendMessage, &blend);
    EXPECT_EQ(receiver.m_PostFiltersToMix.Count(), 0u);
    EXPECT_EQ(sender.m_PostFilterInfo.m_pData, &borrowed);
}

TEST_F(PostFilterCollectionPostLoadTest, M00UsesPrimitive5247NotGeometryRef65)
{
    Glacier::ZPostFilterCollectionEvent event;
    CollectionPostLoadStream stream;
    event.m_rPostFilter = 0x65;
    event.m_PrimIndex = 0x5247;

    EXPECT_TRUE(event.PostLoad(stream));
    ASSERT_EQ(Render->Prims.Requested.size(), 1u);
    EXPECT_EQ(Render->Prims.Requested[0], 0x5247u);
    ASSERT_EQ(event.m_PostfilterIndices.Count(), 3u);
    EXPECT_EQ(event.m_PostfilterIndices[0], 101u);
    EXPECT_EQ(event.m_PostfilterIndices[1], 202u);
    EXPECT_EQ(event.m_PostfilterIndices[2], 303u);
}

TEST_F(PostFilterCollectionPostLoadTest, ZeroGeometryRefStillLoadsValidPrimitive)
{
    Glacier::ZPostFilterCollectionEvent event;
    CollectionPostLoadStream stream;
    event.m_rPostFilter = 0;
    event.m_PrimIndex = 0x5247;

    EXPECT_TRUE(event.PostLoad(stream));
    ASSERT_EQ(Render->Prims.Requested.size(), 1u);
    EXPECT_EQ(Render->Prims.Requested[0], 0x5247u);
    ASSERT_EQ(event.m_PostfilterIndices.Count(), 3u);
    EXPECT_EQ(event.m_PostfilterIndices[0], 101u);
    EXPECT_EQ(event.m_PostfilterIndices[1], 202u);
    EXPECT_EQ(event.m_PostfilterIndices[2], 303u);
}

TEST_F(PostFilterCollectionPostLoadTest, NonzeroGeometryRefWithZeroPrimitiveSkipsLookup)
{
    Glacier::ZPostFilterCollectionEvent event;
    CollectionPostLoadStream stream;
    event.m_rPostFilter = 0x65;
    event.m_PrimIndex = 0;
    event.m_PostfilterIndices.Add(707);

    EXPECT_TRUE(event.PostLoad(stream));
    EXPECT_TRUE(Render->Prims.Requested.empty());
    ASSERT_EQ(event.m_PostfilterIndices.Count(), 1u);
    EXPECT_EQ(event.m_PostfilterIndices[0], 707u);
}

TEST_F(PostFilterCollectionPostLoadTest, RepeatedLoadAppendsWithoutClearingExistingIndices)
{
    Glacier::ZPostFilterCollectionEvent event;
    CollectionPostLoadStream stream;
    event.m_rPostFilter = 0x65;
    event.m_PrimIndex = 0x5247;
    event.m_PostfilterIndices.Add(707);

    EXPECT_TRUE(event.PostLoad(stream));
    EXPECT_TRUE(event.PostLoad(stream));
    ASSERT_EQ(Render->Prims.Requested.size(), 2u);
    EXPECT_EQ(Render->Prims.Requested[0], 0x5247u);
    EXPECT_EQ(Render->Prims.Requested[1], 0x5247u);
    ASSERT_EQ(event.m_PostfilterIndices.Count(), 7u);
    EXPECT_EQ(event.m_PostfilterIndices[0], 707u);
    for (unsigned index = 0; index < 6; ++index)
        EXPECT_EQ(event.m_PostfilterIndices[index + 1],
            static_cast<uint32_t>(Render->Prims.Data[index % 3 + 1]));
}

// Run only after the signed-count fix: the old unsigned loop would read past Data.
TEST_F(PostFilterCollectionPostLoadTest, AfterFixNonpositiveSignedCountsDoNotAppend)
{
    Glacier::ZPostFilterCollectionEvent event;
    CollectionPostLoadStream stream;
    event.m_rPostFilter = 0x5247;
    event.m_PrimIndex = 0x5247;
    event.m_PostfilterIndices.Add(707);

    for (const int32_t count : {0, -1, INT_MIN})
    {
        SCOPED_TRACE(count);
        Render->Prims.Data[0] = count;
        Render->Prims.Requested.clear();
        EXPECT_TRUE(event.PostLoad(stream));
        ASSERT_EQ(Render->Prims.Requested.size(), 1u);
        EXPECT_EQ(Render->Prims.Requested[0], 0x5247u);
        ASSERT_EQ(event.m_PostfilterIndices.Count(), 1u);
        EXPECT_EQ(event.m_PostfilterIndices[0], 707u);
    }
}

TEST(PostFilterProperties, CameraPostFilterHasVirtualPrimProperty)
{
    const Glacier::RTP::ZPropertyInfo& info = Glacier::ZPostFilterEvent::Info;
    ASSERT_NE(info.First, nullptr);
    EXPECT_EQ(info.Super, &Glacier::ZEventBase::Info);
    EXPECT_STREQ(info.Name, "PostFilter");
    EXPECT_EQ(CountProperties(info), 1u);
    EXPECT_STREQ(info.First->m_Name, "iPrim");
    EXPECT_EQ(info.First->m_Filter, 1u);

    const auto* property = reinterpret_cast<const Glacier::RTP::ZVirtualProperty<uint32_t>*>(info.First);
    EXPECT_EQ(property->m_VirtualTable, &Glacier::RTP::VirtualTables::Virtual_uint);
    EXPECT_NE(property->m_Get.__pfn, nullptr);
    EXPECT_NE(property->m_Set.__pfn, nullptr);
}

TEST(PostFilterProperties, SetMatchesPcPropertyChain)
{
    const Glacier::RTP::ZPropertyInfo& info = Glacier::ZPostFilterSetEvent::Info;
    ASSERT_NE(info.First, nullptr);
    EXPECT_EQ(info.Super, &Glacier::ZEventBase::Info);
    EXPECT_STREQ(info.Name, "PostFilterSet");
    EXPECT_EQ(CountProperties(info), 5u);

    const auto* target = reinterpret_cast<const Glacier::RTP::ZDataProperty<Glacier::ZGEOMREF>*>(info.First);
    EXPECT_STREQ(target->m_Node.m_Name, "m_rPostFilter");
    EXPECT_EQ(target->m_Node.m_Filter, 1u);
    EXPECT_EQ(target->m_VirtualTable, &Glacier::RTP::VirtualTables::Data_ZGEOMREF);
    EXPECT_EQ(target->m_Offset,
        reinterpret_cast<Glacier::ZGEOMREF*>(CLASS_PROPERTY(Glacier::ZPostFilterSetEvent, m_rPostFilter)));

    static constexpr const char* ExpectedTail[]{"Priority", "fBlend", "fPriorityBlend", "iPrim"};
    const Glacier::RTP::cNode* node = target->m_Node.m_Next;
    for (const char* name : ExpectedTail)
    {
        ASSERT_NE(node, nullptr);
        EXPECT_STREQ(node->m_Name, name);
        EXPECT_EQ(node->m_Filter, 1u);
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr);
}

TEST(PostFilterProperties, BoxMatchesPcPropertyChain)
{
    using namespace Glacier;
    const auto& info = ZPostFilterBoxEvent::Info;
    EXPECT_EQ(info.Super, &ZEventBase::Info);
    EXPECT_STREQ(info.Name, "PostFilterBox");

    // PC 0x80D96C -> 0x80D828, relative to ZSerializableBase at +4.
    const uintptr_t offsets[]{0xF4, 0xF8, 0xFC, 0x108, 0x10C,
        0x110, 0x111, 0x112, 0x113, 0x114, 0x115, 0x116, 0x117, 0x118};
    const void* tables[]{&RTP::VirtualTables::Data_ZGEOMREF, &RTP::VirtualTables::Data_ZGEOMREF,
        &RTP::VirtualTables::Data_float_3, &RTP::VirtualTables::Data_ZRTString,
        &RTP::VirtualTables::Enum, &RTP::VirtualTables::Data_bool, &RTP::VirtualTables::Data_bool,
        &RTP::VirtualTables::Data_bool, &RTP::VirtualTables::Data_bool, &RTP::VirtualTables::Data_bool,
        &RTP::VirtualTables::Data_bool, &RTP::VirtualTables::Data_bool, &RTP::VirtualTables::Data_bool,
        &RTP::VirtualTables::Data_int};
    const auto* node = info.First;
    for (unsigned i = 0; i < 14; ++i)
    {
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, 1u);
        const auto* property = reinterpret_cast<const RTP::ZDataProperty<int>*>(node);
        EXPECT_EQ(static_cast<const void*>(property->m_VirtualTable), tables[i]);
        EXPECT_EQ(reinterpret_cast<uintptr_t>(property->m_Offset),
            offsets[i] + 4 - RTP::SerializableSubobjectDelta<ZPostFilterBoxEvent>());
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr);
}

TEST(PostFilterProperties, RemainingPcChainsHaveExpectedLengths)
{
    EXPECT_EQ(CountProperties(Glacier::ZPostFilterBoxEvent::Info), 14u);
    EXPECT_EQ(CountProperties(Glacier::ZPostFilterAnimEvent::Info), 17u);
    EXPECT_EQ(CountProperties(Glacier::ZPostFilterCollectionEvent::Info), 3u);
    EXPECT_EQ(CountProperties(Glacier::ZCutSequencePostFilterCollectionEvent::Info), 1u);
}

TEST(PostFilterDepth, UsesCameraFarRatherThanNearClip)
{
    Glacier::ZCameraSpace camera{};
    camera.m_fNear = 5.0f;
    camera.m_fFar = 20000.0f;
    float scale = 0.5f;
    EXPECT_FLOAT_EQ(Glacier::ZRenderEntryCameraD3D::CalculatePostFilterDepthFar(camera, scale), 10000.0f);
    EXPECT_FLOAT_EQ(scale, 0.5f);

    camera.m_fNear = 500.0f;
    EXPECT_FLOAT_EQ(Glacier::ZRenderEntryCameraD3D::CalculatePostFilterDepthFar(camera, scale), 10000.0f);
    camera.m_fFar = 4000.0f;
    EXPECT_FLOAT_EQ(Glacier::ZRenderEntryCameraD3D::CalculatePostFilterDepthFar(camera, scale), 2000.0f);
}

TEST(PostFilterDepth, ClampsAndStoresPcFarScale)
{
    Glacier::ZCameraSpace camera{};
    camera.m_fNear = 5.0f;
    camera.m_fFar = 20000.0f;
    const float inputs[]{-1.0f, 0.0f, 0.1f, 0.5f, 1.0f, 2.0f};
    const float expectedScales[]{0.1f, 0.1f, 0.1f, 0.5f, 1.0f, 1.0f};
    const float expectedDepthFar[]{2000.0f, 2000.0f, 2000.0f, 10000.0f, 20000.0f, 20000.0f};
    for (unsigned i = 0; i < 6; ++i)
    {
        float scale = inputs[i];
        EXPECT_FLOAT_EQ(Glacier::ZRenderEntryCameraD3D::CalculatePostFilterDepthFar(camera, scale), expectedDepthFar[i]);
        EXPECT_FLOAT_EQ(scale, expectedScales[i]);
    }
}

TEST(PostFilterDepth, DoesNotSubstituteProjectionNearMinimumForFar)
{
    Glacier::ZCameraSpace camera{};
    camera.m_fNear = 5.0f;
    camera.m_fFar = 2.0f;
    float scale = 0.5f;
    EXPECT_FLOAT_EQ(Glacier::ZRenderEntryCameraD3D::CalculatePostFilterDepthFar(camera, scale), 1.0f);
    EXPECT_FLOAT_EQ(camera.GetNear(), 5.0f);
    EXPECT_FLOAT_EQ(camera.GetFar(), 2.0f);
}
