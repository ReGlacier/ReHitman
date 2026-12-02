#include <BloodMoney/Background/ZM02_JacuzziShooter.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace
{
    using namespace Glacier;
    using Hitman::ZM02_JacuzziShooter;

    class JacuzziProbe final : public ZM02_JacuzziShooter
    {
    public:
        void Remove() override { ++Removals; }
        unsigned Removals = 0;
    };

    class JacuzziShooterTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDirectRef = ZEventBase::m_DirectRef;
            PreviousLock = ZEventBase::m_LockCreation;
            PreviousPending = ZM02_JacuzziShooter::m_bRigidBodyPending;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            Events = ZUniMemory::New<ZEventBuffer>(4096);
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            Probe = ZUniMemory::New<JacuzziProbe>();
            Probe->InitBaseConRout(&ZM02_JacuzziShooter::ZM02_JacuzziShooter_Producer.m_Data);
        }
        void TearDown() override
        {
            ZUniMemory::Delete(Probe);
            ZUniMemory::Delete(Events);
            EngineFixture::TearDown();
            ZEventBuffer::m_Instance = PreviousEvents;
            ZEventBase::m_DirectRef = PreviousDirectRef;
            ZEventBase::m_LockCreation = PreviousLock;
            ZM02_JacuzziShooter::m_bRigidBodyPending = PreviousPending;
        }
        JacuzziProbe* Probe = nullptr;
        ZEventBuffer* Events = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDirectRef = 0;
        bool PreviousLock = false;
        bool PreviousPending = false;
    };
}

TEST(JacuzziShooterMetadata, PcRegistrationAndSixPropertyDescriptors)
{
    for (const char* name : {"ZGEOM_M02_JacuzziShooter", "M02_JacuzziShooter"})
    {
        const auto* producer = ZBaseConRout::GetFactory().Find(name);
        ASSERT_NE(producer, nullptr);
        EXPECT_EQ(producer->Size(), 0x78u);
        EXPECT_EQ(producer->RoutCases(), 0x30u);
        EXPECT_EQ(producer->m_lPrio, 0);
    }
    const auto& info = ZM02_JacuzziShooter::Properties();
    EXPECT_EQ(info.Super, &ZEventBase::Info);
    using namespace RTP::VirtualTables;
    struct Property { uintptr_t Offset; unsigned Filter; const void* Type; };
    const Property expected[]{
        {0x30, 2, &Data_float}, {0x34, 2, &Data_REFTAB}, {0x50, 1, &Data_REFTAB},
        {0x6C, 1, &Data_ZGEOMREF}, {0x70, 1, &Data_ZGEOMREF}, {0x74, 2, &Data_bool}
    };
    auto* node = info.First;
    const auto delta = RTP::SerializableSubobjectDelta<ZM02_JacuzziShooter>();
    for (const auto& property : expected)
    {
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Name, nullptr);
        EXPECT_EQ(node->m_Filter, property.Filter);
        const auto* bytes = reinterpret_cast<const unsigned char*>(node);
        const void* type = nullptr;
        uintptr_t offset = 0;
        std::memcpy(&type, bytes + offsetof(RTP::ZDataProperty<int>, m_VirtualTable), sizeof(type));
        std::memcpy(&offset, bytes + offsetof(RTP::ZDataProperty<int>, m_Offset), sizeof(offset));
        EXPECT_EQ(type, property.Type);
        EXPECT_EQ(offset, property.Offset - delta);
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr);
}

TEST_F(JacuzziShooterTest, ConstructorUsesPcPoolsAndResetsSharedPendingState)
{
    EXPECT_FLOAT_EQ(Probe->m_fTimeRemaining, 0.0f);
    EXPECT_FALSE(Probe->m_bWaterBoxRemoved);
    EXPECT_EQ(Probe->m_rtActorsToRagdoll.PoolSize(), 1u);
    EXPECT_EQ(Probe->m_rtWaterGeoms.PoolSize(), 2u);
    EXPECT_EQ(Probe->GetEventPriority(), ZEventBase::PRIORITY_High);
    EXPECT_EQ(&Probe->GetProperties(), &ZM02_JacuzziShooter::Info);
    ZM02_JacuzziShooter::m_bRigidBodyPending = true;
    auto* second = ZUniMemory::New<ZM02_JacuzziShooter>();
    second->InitBaseConRout(&ZM02_JacuzziShooter::ZM02_JacuzziShooter_Producer.m_Data);
    EXPECT_FALSE(ZM02_JacuzziShooter::m_bRigidBodyPending);
    ZUniMemory::Delete(second);
}

TEST_F(JacuzziShooterTest, IdleFrameDoesNotRemoveOrAccessSceneServices)
{
    Probe->FrameUpdate();
    EXPECT_EQ(Probe->Removals, 0u);
    EXPECT_FLOAT_EQ(Probe->m_fTimeRemaining, 0.0f);
}

TEST_F(JacuzziShooterTest, InitialDelayUsesFrameDeltaNotActualDelta)
{
    Probe->m_fTimeRemaining = 0.5f;
    SysInterface().DeltaFrameTime = 0.125f;
    SysInterface().m_fActualTimeDelta = 10.0f;
    Probe->FrameUpdate();
    EXPECT_FLOAT_EQ(Probe->m_fTimeRemaining, 0.375f);
    EXPECT_EQ(Probe->Removals, 0u);
}

TEST_F(JacuzziShooterTest, PendingDelayUsesActualDeltaNotFrameDelta)
{
    Probe->m_rtActorsToRagdoll.Add(0);
    ZM02_JacuzziShooter::m_bRigidBodyPending = true;
    Probe->m_fTimeRemaining = 0.1f;
    SysInterface().DeltaFrameTime = 10.0f;
    SysInterface().m_fActualTimeDelta = 0.025f;
    Probe->FrameUpdate();
    EXPECT_FLOAT_EQ(Probe->m_fTimeRemaining, 0.075f);
    EXPECT_EQ(Probe->m_rtActorsToRagdoll.Count(), 1);
    EXPECT_EQ(Probe->Removals, 0u);
}

TEST_F(JacuzziShooterTest, EmptyPendingQueueDispatchesVirtualRemoveWithoutResettingGlobal)
{
    ZM02_JacuzziShooter::m_bRigidBodyPending = true;
    Probe->m_fTimeRemaining = 0.1f;
    Probe->FrameUpdate();
    EXPECT_EQ(Probe->Removals, 1u);
    EXPECT_FLOAT_EQ(Probe->m_fTimeRemaining, 0.1f);
    EXPECT_TRUE(ZM02_JacuzziShooter::m_bRigidBodyPending);
}

TEST_F(JacuzziShooterTest, CopyDataLeavesAllInstancePayloadUntouched)
{
    auto* source = ZUniMemory::New<JacuzziProbe>();
    source->InitBaseConRout(&ZM02_JacuzziShooter::ZM02_JacuzziShooter_Producer.m_Data);
    source->m_fTimeRemaining = 9.0f;
    source->m_rBox = 31;
    source->m_bWaterBoxRemoved = true;
    Probe->m_fTimeRemaining = 0.25f;
    Probe->m_rBox = 7;
    Probe->m_rEffectGroup = 19;
    Probe->m_rtWaterGeoms.Add(43);
    Probe->CopyData(source);
    EXPECT_FLOAT_EQ(Probe->m_fTimeRemaining, 0.25f);
    EXPECT_EQ(Probe->m_rBox, 7u);
    EXPECT_EQ(Probe->m_rEffectGroup, 19u);
    EXPECT_EQ(Probe->m_rtWaterGeoms.Count(), 1);
    EXPECT_FALSE(Probe->m_bWaterBoxRemoved);
    ZUniMemory::Delete(source);
}
