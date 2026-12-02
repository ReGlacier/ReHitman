#include <Glacier/EventBase/ZActivateOnSpaceDebug.h>
#include <Glacier/EventBase/ZShotPenetrate.h>
#include <Glacier/EventBase/ZDiscoMove.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/ZMessageResolver.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;

    static_assert(sizeof(ZActivateOnSpaceDebug) == 0x30);
    static_assert(std::is_base_of_v<CBaseEvent<ZGEOM>, ZActivateOnSpaceDebug>);
    static_assert(std::is_same_v<decltype(&ZActivateOnSpaceDebug::FrameUpdate), decltype(&ZEventBase::FrameUpdate)>);
    static_assert(std::is_same_v<decltype(&ZActivateOnSpaceDebug::TimeUpdate), decltype(&ZEventBase::TimeUpdate)>);
    static_assert(std::is_same_v<decltype(&ZActivateOnSpaceDebug::CopyData), decltype(&ZEventBase::CopyData)>);
    static_assert(std::is_same_v<decltype(&ZActivateOnSpaceDebug::LoadObject), decltype(&ZBaseConRout::LoadObject)>);
    static_assert(std::is_same_v<decltype(&ZActivateOnSpaceDebug::SaveObject), decltype(&ZBaseConRout::SaveObject)>);
    static_assert(std::is_same_v<decltype(&ZActivateOnSpaceDebug::Command), decltype(&ZBaseConRout::Command)>);

    class ActivateOnSpaceDebugTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDirectRef = ZEventBase::m_DirectRef;
            PreviousLock = ZEventBase::m_LockCreation;
            PreviousStatus = ZEventBase::m_DefaultStatus;
            PreviousPenetrationMessage = ZShotPenetrate::m_msgCanPenetrate;
            for (auto& resolver : ZMessageResolver::GetResolvers())
                ResolverIds.push_back({&resolver, resolver.m_MessageID});
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            Buffer = ZUniMemory::New<ZEventBuffer>(1024);
        }

        void TearDown() override
        {
            for (auto* event : Events)
                if (event) event->Delete();
            ZUniMemory::Delete(Buffer);
            EngineFixture::TearDown();
            for (const auto& saved : ResolverIds)
                saved.Resolver->m_MessageID = saved.Id;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZEventBase::m_DirectRef = PreviousDirectRef;
            ZEventBase::m_LockCreation = PreviousLock;
            ZEventBase::m_DefaultStatus = PreviousStatus;
            ZShotPenetrate::m_msgCanPenetrate = PreviousPenetrationMessage;
        }

        ZActivateOnSpaceDebug* Create(const char* alias = "ActivateOnSpaceDebug")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (event) Events.push_back(event);
            return dynamic_cast<ZActivateOnSpaceDebug*>(event);
        }

        std::vector<ZBaseConRout*> Events;

    private:
        ZEventBuffer* Buffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDirectRef = 0;
        bool PreviousLock = false;
        ZEventBase::EStatus PreviousStatus{};
        ZMSGID PreviousPenetrationMessage = 0;
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> ResolverIds;
    };

    TEST_F(ActivateOnSpaceDebugTest, DiscoMoveFactoriesAndPropertyChainMatchPc)
    {
        for (const char* alias : {"DiscoMove", "ZGEOM_DiscoMove"})
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            ASSERT_NE(event, nullptr);
            Events.push_back(event);
            auto* disco = dynamic_cast<ZDiscoMove*>(event);
            ASSERT_NE(disco, nullptr);
            EXPECT_EQ(sizeof(*disco), 0xA4u);
            EXPECT_STREQ(event->EventName(), "DiscoMove");
            EXPECT_EQ(event->GetRoutClassInfo()->Size(), 164u);
            EXPECT_EQ(event->GetRoutClassInfo()->RoutCases(), 32u);
            EXPECT_EQ(event->GetRoutClassInfo()->m_lPrio, 0);
            const auto& info = disco->GetProperties();
            EXPECT_EQ(info.Name, nullptr);
            EXPECT_EQ(info.Super, &ZEventBase::Info);
            auto* node = info.First;
            for (unsigned i = 0; i < 11; ++i)
            {
                ASSERT_NE(node, nullptr);
                EXPECT_EQ(node->m_Name, nullptr);
                EXPECT_EQ(node->m_Filter, 3u);
                if (i < 9)
                {
                    const auto* property = reinterpret_cast<RTP::ZVirtualProperty<float>*>(node);
                    EXPECT_EQ(property->m_VirtualTable, &RTP::VirtualTables::Virtual_float);
                    EXPECT_NE(property->m_Get.__pfn, nullptr);
                    EXPECT_NE(property->m_Set.__pfn, nullptr);
                }
                else if (i == 9)
                    EXPECT_EQ(reinterpret_cast<RTP::ZDataProperty<bool>*>(node)->m_VirtualTable,
                        &RTP::VirtualTables::Data_bool);
                else
                    EXPECT_EQ(reinterpret_cast<RTP::ZDataProperty<ZGEOMREF>*>(node)->m_VirtualTable,
                        &RTP::VirtualTables::Data_ZGEOMREF);
                node = node->m_Next;
            }
            EXPECT_EQ(node, nullptr);
            disco->SetXSpeed1(2.5f);
            disco->SetYSpeed2(-3.0f);
            disco->SetZMax(12.0f);
            EXPECT_FLOAT_EQ(disco->m_Speeds[0][0], 2.5f);
            EXPECT_FLOAT_EQ(disco->m_Speeds[1][1], -3.0f);
            EXPECT_FLOAT_EQ(disco->m_vMax.z, 12.0f);
            EXPECT_EQ(disco->Command(0x1234, nullptr), 0);
        }
    }

    TEST_F(ActivateOnSpaceDebugTest, ShotPenetrateFactoriesAndCommandMatchPc)
    {
        static_assert(sizeof(ZShotPenetrate) == 0x30);
        static_assert(std::is_base_of_v<CBaseEvent<ZSTDOBJ>, ZShotPenetrate>);
        const auto message = EngineData().RegisterZMsg("CanPenetrate", 0, __FILE__, __LINE__);
        const auto unknown = EngineData().RegisterZMsg("ShotPenetrateTest.Unknown", 0, __FILE__, __LINE__);
        for (const char* alias : {"ShotPenetrate", "ZSTDOBJ_ShotPenetrate"})
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            ASSERT_NE(event, nullptr);
            Events.push_back(event);
            auto* penetrate = dynamic_cast<ZShotPenetrate*>(event);
            ASSERT_NE(penetrate, nullptr);
            EXPECT_EQ(ZShotPenetrate::m_msgCanPenetrate, message);
            EXPECT_STREQ(event->EventName(), "ShotPenetrate");
            EXPECT_STREQ(event->GetRoutClassInfo()->m_szGeomName, "ZSTDOBJ");
            EXPECT_EQ(event->GetRoutClassInfo()->Size(), 48u);
            EXPECT_EQ(event->GetRoutClassInfo()->RoutCases(), 0u);
            EXPECT_EQ(event->GetRoutClassInfo()->m_lPrio, 0);
            EXPECT_EQ(event->GetProperties().First, nullptr);
            EXPECT_EQ(event->GetProperties().Name, nullptr);
            EXPECT_EQ(event->GetProperties().Super, &ZEventBase::Info);
            uint8_t payload[20];
            for (auto& byte : payload) byte = 0xA5;
            EXPECT_EQ(event->Command(unknown, nullptr), 0);
            EXPECT_EQ(event->Command(unknown, payload), 0);
            for (auto byte : payload) EXPECT_EQ(byte, 0xA5);
            EXPECT_EQ(event->Command(message, payload), 0);
            for (unsigned i = 0; i < sizeof(payload); ++i)
                EXPECT_EQ(payload[i], i == 8 ? 1 : 0xA5);
        }
    }

    TEST_F(ActivateOnSpaceDebugTest, BothAliasesUseNativeMetadataAndEventBufferLifecycle)
    {
        for (const char* alias : {"ActivateOnSpaceDebug", "ZGEOM_ActivateOnSpaceDebug"})
        {
            SCOPED_TRACE(alias);
            const auto* info = ZBaseConRout::GetFactory().Find(alias);
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_ActivateOnSpaceDebug");
            EXPECT_STREQ(info->RoutName(), "ActivateOnSpaceDebug");
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
            EXPECT_EQ(info->Size(), 48u);
            EXPECT_EQ(info->RoutCases(), 16u);
            EXPECT_EQ(info->m_lPrio, 0);
            auto* event = Create(alias);
            ASSERT_NE(event, nullptr);
            EXPECT_STREQ(event->EventName(), "ActivateOnSpaceDebug");
            EXPECT_EQ(event->GetRoutClassInfo(), info);
            EXPECT_EQ(event->GetEventPriority(), ZEventBase::PRIORITY_Normal);
            EXPECT_EQ(event->m_lRoutCases, 16u);
            EXPECT_EQ(event->m_lEventAllocSize, 12u);
            EXPECT_EQ(event->m_pBaseGeom, nullptr);
            const auto reference = event->GetRef();
            EXPECT_EQ(ZEventBase::RefToPtr(reference), event);
            event->Delete();
            Events.back() = nullptr;
            EXPECT_EQ(ZEventBase::RefToPtr(reference), nullptr);
        }
    }

    TEST_F(ActivateOnSpaceDebugTest, AnonymousPropertiesHaveNoOwnNodesAndInheritEventBase)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        const auto& info = event->GetProperties();
        EXPECT_EQ(&info, &ZActivateOnSpaceDebug::Info);
        EXPECT_EQ(info.First, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);
        EXPECT_EQ(info.Name, nullptr);
    }

    TEST_F(ActivateOnSpaceDebugTest, PcUpdatesAreNoOpsWithoutOwnerOrInput)
    {
        auto* event = Create();
        ASSERT_NE(event, nullptr);
        const auto reference = event->GetRef();
        const auto lists = event->m_lEventLists;
        event->m_TimerInterval = 0.75f;
        event->m_fTimePassed.secs = 123;
        ZEventBase* base = event;
        base->Init();
        base->FrameUpdate();
        base->TimeUpdate();
        EXPECT_EQ(event->m_pBaseGeom, nullptr);
        EXPECT_EQ(event->GetRef(), reference);
        EXPECT_EQ(event->m_lRoutCases, 16u);
        EXPECT_EQ(event->m_lEventLists, lists);
        EXPECT_FLOAT_EQ(event->m_TimerInterval, 0.75f);
        EXPECT_EQ(event->m_fTimePassed.secs, 123);
    }

    TEST_F(ActivateOnSpaceDebugTest, CopyDataDoesNotCopyBaseStateIncludingSelfCopy)
    {
        auto* source = Create();
        auto* target = Create();
        ASSERT_NE(source, nullptr);
        ASSERT_NE(target, nullptr);
        source->m_TimerInterval = 5.0f;
        source->m_fTimePassed.secs = 456;
        target->m_TimerInterval = 0.75f;
        target->m_fTimePassed.secs = 123;
        const auto reference = target->GetRef();
        ZEventBase* base = target;
        base->CopyData(source);
        base->CopyData(target);
        EXPECT_FLOAT_EQ(target->m_TimerInterval, 0.75f);
        EXPECT_EQ(target->m_fTimePassed.secs, 123);
        EXPECT_EQ(target->GetRef(), reference);
        EXPECT_EQ(target->m_lRoutCases, 16u);
    }
}
