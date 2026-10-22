#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>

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

TEST(PostFilterProperties, RemainingPcChainsHaveExpectedLengths)
{
    EXPECT_EQ(CountProperties(Glacier::ZPostFilterBoxEvent::Info), 14u);
    EXPECT_EQ(CountProperties(Glacier::ZPostFilterAnimEvent::Info), 17u);
    EXPECT_EQ(CountProperties(Glacier::ZPostFilterCollectionEvent::Info), 3u);
    EXPECT_EQ(CountProperties(Glacier::ZCutSequencePostFilterCollectionEvent::Info), 1u);
}
