#include <Tests/EngineFixture.h>
#include <Glacier/ZParamAnim.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZCAMERA.h>
#include <Glacier/Geom/ZLIGHT.h>
#include <Glacier/ZUniMemory.h>

namespace
{
    using namespace Glacier;

    class ParamLight final : public ZLIGHT
    {
    public:
        using ZLIGHT::ZLIGHT;
        void Enable() override { ++Enables; }
        void Disable() override { ++Disables; }
        void SetMultiplier(float value) override { Multiplier = value; ++Writes; }
        int Enables = 0, Disables = 0, Writes = 0;
        float Multiplier = 0.0f;
    };

    class ParamCamera final : public ZCAMERA
    {
    public:
        using ZCAMERA::ZCAMERA;
        void SetFOV(float value) override { Value = value; ++Writes; }
        void SetTargetLen(float) override { ++TargetWrites; }
        int Writes = 0, TargetWrites = 0;
        float Value = 0.0f;
    };

    class ParamAnimDispatchTest : public Tests::EngineFixture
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
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 8, 0x10000, 4096, 0x4000);
            SysInterface().FrameTime.secs = 1024;
        }

        void TearDown() override
        {
            if (Event)
            {
                if (EventAttached)
                    Geom->RemoveEventFromList(Event);
                // Events are heap-owned here, not event-arena-owned.
                Event->m_pBaseGeom = nullptr;
            }
            ZUniMemory::Delete(Event);
            if (Geom)
            {
                auto* base = Geom->BaseGeom();
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Geom);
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
        }

        template <typename T> T* Prepare(int32_t key, float first, float last)
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>("ParamAnim dispatch", base);
            Geom = geom;
            Event = ZUniMemory::New<ZParamAnim>();
            Event->InitBaseConRout(&ZParamAnim::ZParamAnim_Producer.m_Data);
            Event->m_pBaseGeom = geom;
            Event->m_dStartTime.secs = 512;
            Event->m_RunParamAnim.m_lStartFrameNo = 0;
            Event->m_RunParamAnim.m_lEndFrameNo = 25;
            Event->m_RunParamAnim.m_fFps = 25.0f;
            Event->m_RunParamAnim.m_bLoop = true;
            Keys[0].lFrameNo = 0;
            Keys[0].fVal = first;
            Keys[1].lFrameNo = 25;
            Keys[1].fVal = last;
            auto* channel = static_cast<SParamAnimFloat*>(ZUniMemory::Allocate(sizeof(SParamAnimFloat)));
            channel->m_lId = key;
            channel->m_lKeySize = sizeof(SFloatKey);
            channel->m_pFirstKey = &Keys[0];
            channel->m_pLastKey = &Keys[1];
            channel->m_pZero = &Keys[0];
            channel->m_pOne = &Keys[1];
            channel->fValue = 0.0f;
            Event->m_RunParamAnim.m_rtParamTab.Add(reinterpret_cast<uint32_t>(channel));
            return geom;
        }

        void AttachPreparedEvent()
        {
            Geom->BaseGeom()->m_lControl = 0;
            Geom->m_eStatus = ZGEOM::STATUS_PostInit2;
            // Prepare supplies the runner directly; skip chunk-loading initialization.
            Event->m_Status = ZEventBase::STATUS_OK;
            Geom->AttachEvent(*Event);
            EventAttached = true;
            // ParamAnim metadata is 0x64; runtime activation adds frame bit 0x10
            // (0x74 in the muzzle-light dump). AttachEvent alone leaves it inactive.
            Event->ActivateFrameUpdate(false);
            ASSERT_TRUE(Geom->Active());
            ASSERT_TRUE(Geom->IsInitialized());
            ASSERT_EQ(Event->m_Status, ZEventBase::STATUS_OK);
            ASSERT_NE(Event->m_lRoutCases & 0x10u, 0u);
            ASSERT_EQ(Event->m_lEventLists & 0x18u, 0x10u);
            ASSERT_EQ(EngineData().m_EventList.m_EventLists[Event->GetEventPriority()].Count(), 1);
        }

        bool EventAttached = false;
        ZParamAnim* Event = nullptr;
        ZGEOM* Geom = nullptr;
        SFloatKey Keys[2]{};
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };

    TEST_F(ParamAnimDispatchTest, ExpiredMuzzleLightLeavesActiveEventListBeforeNextFrame)
    {
        auto* light = Prepare<ParamLight>(0x100002, 0.5f, 2.5f);
        Event->m_fEndFrameTime = 0.2f;
        AttachPreparedEvent();
        auto& list = EngineData().m_EventList;
        const auto priority = Event->GetEventPriority();
        ASSERT_TRUE(light->Active());
        ASSERT_EQ(list.m_EventLists[priority].Count(), 1);
        ASSERT_NE(Event->m_lEventLists & 0x10u, 0u);

        // Real ParamAnim completion calls MakeInactive while this event is current.
        EXPECT_NO_THROW(list.FrameUpdate());

        EXPECT_FALSE(light->Active());
        EXPECT_EQ(Event->m_lEventLists & 0x18u, 0u);
        EXPECT_NE(Event->m_lRoutCases & 0x10u, 0u);
        EXPECT_EQ(list.m_EventLists[priority].Count(), 0);
        EXPECT_EQ(list.m_EventLists[ZEventBase::INACTIVE_LIST].Count(), 1);
        EXPECT_EQ(list.m_pCurrentEvent, nullptr);
        EXPECT_EQ(light->Writes, 0);
        EXPECT_NO_THROW(list.FrameUpdate());
        EXPECT_EQ(light->Writes, 0);
    }

    TEST_F(ParamAnimDispatchTest, LightReactivationRestoresRequestedParamAnimFrameUpdates)
    {
        auto* light = Prepare<ParamLight>(0x100002, 0.5f, 2.5f);
        AttachPreparedEvent();
        auto& list = EngineData().m_EventList;
        const auto priority = Event->GetEventPriority();
        EXPECT_NO_THROW(list.FrameUpdate());
        ASSERT_EQ(light->Writes, 1);

        light->MakeInactive();
        EXPECT_EQ(Event->m_lEventLists & 0x18u, 0u);
        EXPECT_NE(Event->m_lRoutCases & 0x10u, 0u);
        EXPECT_EQ(list.m_EventLists[priority].Count(), 0);
        EXPECT_NO_THROW(list.FrameUpdate());
        EXPECT_EQ(light->Writes, 1);

        light->MakeActive();
        EXPECT_TRUE(light->Active());
        EXPECT_NE(Event->m_lEventLists & 0x10u, 0u);
        EXPECT_EQ(list.m_EventLists[priority].Count(), 1);
        EXPECT_EQ(list.m_EventLists[ZEventBase::INACTIVE_LIST].Count(), 0);
        EXPECT_NO_THROW(list.FrameUpdate());
        EXPECT_EQ(light->Writes, 2);
        EXPECT_FLOAT_EQ(light->Multiplier, 1.5f);
    }

    TEST_F(ParamAnimDispatchTest, BrightnessUsesTypedLightSetterWithoutCallingDisableOrUnbalancingEsp)
    {
        auto* light = Prepare<ParamLight>(0x100002, 0.5f, 2.5f);
        for (int i = 0; i != 100; ++i)
            Event->FrameUpdate();
        EXPECT_EQ(light->Writes, 100);
        EXPECT_FLOAT_EQ(light->Multiplier, 1.5f);
        EXPECT_EQ(light->Disables, 0);
        EXPECT_EQ(light->Enables, 0);
    }

    TEST_F(ParamAnimDispatchTest, CameraFieldOfViewUsesTypedSetterAndConvertsRadiansToDegrees)
    {
        auto* camera = Prepare<ParamCamera>(0x100001, 0.0f, 3.14159265f);
        for (int i = 0; i != 100; ++i)
            Event->FrameUpdate();
        EXPECT_EQ(camera->Writes, 100);
        EXPECT_NEAR(camera->Value, 90.0f, 0.0001f);
        EXPECT_EQ(camera->TargetWrites, 0);
    }

    TEST_F(ParamAnimDispatchTest, MissingChannelsDoNotDispatchAnySetter)
    {
        auto* light = Prepare<ParamLight>(0x100002, 0.5f, 2.5f);
        // Keep the real animation runner and ownership, but remove the recognized key.
        auto* channel = Event->m_RunParamAnim.m_rtParamTab.As<SParamAnim*>().begin().operator*();
        channel->m_lId = 0x123456;
        Event->FrameUpdate();
        EXPECT_EQ(light->Writes, 0);
        EXPECT_EQ(light->Disables, 0);
        EXPECT_EQ(light->Enables, 0);
    }
}
