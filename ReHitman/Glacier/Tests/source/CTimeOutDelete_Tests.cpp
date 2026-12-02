#include <Glacier/EventBase/CTimeOutDelete.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;

    static_assert(sizeof(CTimeOutDelete) == 0x40);
    static_assert(offsetof(CTimeOutDelete, m_fTimeOut) == 0x30);
    static_assert(offsetof(CTimeOutDelete, m_msgTimeOut) == 0x34);
    static_assert(offsetof(CTimeOutDelete, m_bActive) == 0x36);
    static_assert(offsetof(CTimeOutDelete, m_eOperation) == 0x38);
    static_assert(offsetof(CTimeOutDelete, m_fTimeOutEnd) == 0x3C);
    static_assert(std::is_base_of_v<CBaseEvent<ZGEOM>, CTimeOutDelete>);
    static_assert(std::is_same_v<decltype(&CTimeOutDelete::DoEvent), decltype(&ZBaseConRout::DoEvent)>);
    static_assert(std::is_same_v<decltype(&CTimeOutDelete::LoadObject), decltype(&ZBaseConRout::LoadObject)>);
    static_assert(std::is_same_v<decltype(&CTimeOutDelete::SaveObject), decltype(&ZBaseConRout::SaveObject)>);

    class TimeOutHost final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;
        void MakeInactive() override
        {
            ++InactiveCalls;
            ZSTDOBJ::MakeInactive();
        }
        int InactiveCalls = 0;
    };

    class TimeOutDeleteTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousEventLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousDirectRef = ZEventBase::m_DirectRef;
            PreviousLock = ZEventBase::m_LockCreation;
            PreviousStatus = ZEventBase::m_DefaultStatus;
            ZEventBase::m_DirectRef = 0;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 16384, 4096, 8192);
            Root = MakeGeom<ZROOM>("timeout root");
            Root->m_pGroupFirst = nullptr;
            Root->m_pGroupLast = nullptr;
            Root->m_LightList = 0;
            Root->m_NrAttachGeom = 0;
            Host = MakeGeom<TimeOutHost>("timeout host");
            Link(Root, Host);
        }
        void TearDown() override
        {
            EngineData().m_pRoot = nullptr;
            for (auto* event : Events)
                event->Delete();
            for (auto it = Geoms.rbegin(); it != Geoms.rend(); ++it)
            {
                auto* geom = *it;
                auto* base = geom->BaseGeom();
                if (auto* parent = base->ParentGroup())
                {
                    if (base->GetPrev()) base->GetPrev()->SetNext(base->Next());
                    else parent->m_pGroupFirst = base->Next();
                    if (base->Next()) base->Next()->SetPrev(base->GetPrev());
                    else parent->m_pGroupLast = base->GetPrev();
                    --parent->m_NrAttachGeom;
                }
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousEventLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            ZEventBase::m_DirectRef = PreviousDirectRef;
            ZEventBase::m_LockCreation = PreviousLock;
            ZEventBase::m_DefaultStatus = PreviousStatus;
        }
        template <typename T> T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            base->m_mMat.Reset();
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms.push_back(geom);
            return geom;
        }
        static void Link(ZGROUP* parent, ZGEOM* child)
        {
            auto* base = child->BaseGeom();
            base->SetParent(parent->BaseGeom());
            base->SetPrev(parent->m_pGroupLast);
            base->SetNext(nullptr);
            if (parent->m_pGroupLast) parent->m_pGroupLast->SetNext(base);
            else parent->m_pGroupFirst = base;
            parent->m_pGroupLast = base;
            ++parent->m_NrAttachGeom;
        }
        CTimeOutDelete* CreateTimeOut(const char* name = "TimeOutDelete")
        {
            auto* event = ZBaseConRout::GetFactory().Create(name);
            if (!event) return nullptr;
            Events.push_back(event);
            return dynamic_cast<CTimeOutDelete*>(event);
        }
        ZROOM* Root = nullptr;
        TimeOutHost* Host = nullptr;

    private:
        std::vector<ZBaseConRout*> Events;
        std::vector<ZGEOM*> Geoms;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousEventLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        uint32_t PreviousDirectRef = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        bool PreviousLock = false;
        ZEventBase::EStatus PreviousStatus{};
    };

    TEST_F(TimeOutDeleteTest, BothFactoryAliasesHaveNativeRegistrationAndZeroDefaults)
    {
        for (const char* alias : {"TimeOutDelete", "ZGEOM_TimeOutDelete"})
        {
            auto* event = CreateTimeOut(alias);
            ASSERT_NE(event, nullptr);
            EXPECT_FLOAT_EQ(event->m_fTimeOut, 0.0f);
            EXPECT_EQ(event->m_msgTimeOut.m_Value, 0u);
            EXPECT_FALSE(event->m_bActive);
            EXPECT_EQ(event->m_eOperation, CTimeOutDelete::TO_DEACTIVATE);
            EXPECT_EQ(event->m_fTimeOutEnd.secs, 0);
            EXPECT_EQ(event->m_lEventAllocSize, 0x40u / 4);
            EXPECT_EQ(event->m_lRoutCases, 32u);
            EXPECT_STREQ(event->EventName(), "TimeOutDelete");
            EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
            const auto* info = event->GetRoutClassInfo();
            ASSERT_NE(info, nullptr);
            EXPECT_STREQ(info->ClassInfoName(), "ZGEOM_TimeOutDelete");
            EXPECT_EQ(info->m_lSize, 0x40u);
            EXPECT_STREQ(info->m_szGeomName, "ZGEOM");
            EXPECT_EQ(info->m_lPrio, 100);
        }
    }

    TEST_F(TimeOutDeleteTest, PropertiesPreserveAnonymousPcChainAndSerializableRelativeOffsets)
    {
        auto* event = CreateTimeOut();
        ASSERT_NE(event, nullptr);
        const auto& info = event->GetProperties();
        EXPECT_EQ(&info, &CTimeOutDelete::Info);
        EXPECT_EQ(info.Name, nullptr);
        EXPECT_EQ(info.Super, &ZEventBase::Info);

        auto* timeOut = reinterpret_cast<RTP::ZDataProperty<float>*>(info.First);
        ASSERT_NE(timeOut, nullptr);
        EXPECT_EQ(timeOut->m_Node.m_Name, nullptr);
        EXPECT_EQ(timeOut->m_Node.m_Filter, 1u);
        EXPECT_EQ(timeOut->m_VirtualTable, &RTP::VirtualTables::Data_float);
        EXPECT_EQ(timeOut->m_Offset, CLASS_PROPERTY(CTimeOutDelete, m_fTimeOut));

        auto* message = reinterpret_cast<RTP::ZDataProperty<ZMsg>*>(timeOut->m_Node.m_Next);
        ASSERT_NE(message, nullptr);
        EXPECT_EQ(message->m_Node.m_Name, nullptr);
        EXPECT_EQ(message->m_Node.m_Filter, 1u);
        EXPECT_EQ(message->m_VirtualTable, &RTP::VirtualTables::Data_ZMsg);
        EXPECT_EQ(message->m_Offset, reinterpret_cast<ZMsg*>(CLASS_PROPERTY(CTimeOutDelete, m_msgTimeOut)));

        auto* active = reinterpret_cast<RTP::ZDataProperty<bool>*>(message->m_Node.m_Next);
        ASSERT_NE(active, nullptr);
        EXPECT_EQ(active->m_Node.m_Name, nullptr);
        EXPECT_EQ(active->m_Node.m_Filter, 3u);
        EXPECT_EQ(active->m_VirtualTable, &RTP::VirtualTables::Data_bool);
        EXPECT_EQ(active->m_Offset, CLASS_PROPERTY(CTimeOutDelete, m_bActive));

        auto* operation = reinterpret_cast<RTP::ZEnumProperty*>(active->m_Node.m_Next);
        ASSERT_NE(operation, nullptr);
        EXPECT_EQ(operation->m_Node.m_Name, nullptr);
        EXPECT_EQ(operation->m_Node.m_Filter, 1u);
        EXPECT_EQ(operation->m_VirtualTable, &RTP::VirtualTables::Enum);
        EXPECT_EQ(operation->m_Offset, CLASS_PROPERTY(CTimeOutDelete, m_eOperation));
        ASSERT_NE(operation->m_Info, nullptr);
        EXPECT_STREQ(operation->m_Info->m_Name, "EOperation");
        EXPECT_EQ(operation->m_Info->GetSize(), 4u);
        EXPECT_EQ(operation->m_Info->FindItem("TO_DEACTIVATE"), CTimeOutDelete::TO_DEACTIVATE);
        EXPECT_EQ(operation->m_Info->FindItem("TO_DELETE"), CTimeOutDelete::TO_DELETE);

        auto* timeOutEnd = reinterpret_cast<RTP::ZDataProperty<int>*>(operation->m_Node.m_Next);
        ASSERT_NE(timeOutEnd, nullptr);
        EXPECT_EQ(timeOutEnd->m_Node.m_Name, nullptr);
        EXPECT_EQ(timeOutEnd->m_Node.m_Filter, 2u);
        EXPECT_EQ(timeOutEnd->m_VirtualTable, &RTP::VirtualTables::Data_int);
        EXPECT_EQ(timeOutEnd->m_Offset, reinterpret_cast<int*>(CLASS_PROPERTY(CTimeOutDelete, m_fTimeOutEnd)));
        EXPECT_EQ(timeOutEnd->m_Node.m_Next, nullptr);

        auto* serializable = reinterpret_cast<unsigned char*>(static_cast<ZSerializableBase*>(event));
        EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(timeOut->m_Offset),
            reinterpret_cast<unsigned char*>(&event->m_fTimeOut));
        EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(message->m_Offset),
            reinterpret_cast<unsigned char*>(&event->m_msgTimeOut));
        EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(active->m_Offset),
            reinterpret_cast<unsigned char*>(&event->m_bActive));
        EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(operation->m_Offset),
            reinterpret_cast<unsigned char*>(&event->m_eOperation));
        EXPECT_EQ(serializable + reinterpret_cast<uintptr_t>(timeOutEnd->m_Offset),
            reinterpret_cast<unsigned char*>(&event->m_fTimeOutEnd));
    }

    TEST_F(TimeOutDeleteTest, EventPriorityIsVeryHigh)
    {
        auto* event = CreateTimeOut();
        ASSERT_NE(event, nullptr);
        EXPECT_EQ(event->GetEventPriority(), ZEventBase::PRIORITY_VeryHigh);
    }

    TEST_F(TimeOutDeleteTest, InitIgnoresInactiveAndArmsActiveHost)
    {
        auto* event = CreateTimeOut();
        ASSERT_NE(event, nullptr);
        Host->AttachEvent(*event);

        event->m_bActive = false;
        event->m_fTimeOut = 2.0f;
        event->m_fTimeOutEnd.secs = 0;
        event->Init();
        EXPECT_EQ(event->m_fTimeOutEnd.secs, 0);

        event->m_bActive = true;
        Host->BaseGeom()->m_lControl &= ~ZCINACTIVE;
        event->Init();
        EXPECT_EQ(event->m_fTimeOutEnd.secs,
            g_pSysInterface->FrameTime.secs + static_cast<int>(2.0f * TIMETYPE::kTicksPerSecond));
        EXPECT_NE(event->m_lRoutCases & 0x10u, 0u);

        event->m_fTimeOutEnd.secs = 0;
        Host->BaseGeom()->m_lControl |= ZCINACTIVE;
        event->Init();
        EXPECT_EQ(event->m_fTimeOutEnd.secs, 0);
    }

    TEST_F(TimeOutDeleteTest, CommandMatchingMessageRearmsTimeout)
    {
        auto* event = CreateTimeOut();
        ASSERT_NE(event, nullptr);
        Host->AttachEvent(*event);
        event->m_fTimeOut = 1.5f;
        event->m_msgTimeOut.m_Value = 0x1234;

        EXPECT_EQ(event->Command(0x4321, nullptr), 0);
        EXPECT_EQ(event->m_fTimeOutEnd.secs, 0);

        EXPECT_EQ(event->Command(0x1234, nullptr), 0);
        EXPECT_EQ(event->m_fTimeOutEnd.secs,
            g_pSysInterface->FrameTime.secs + static_cast<int>(1.5f * TIMETYPE::kTicksPerSecond));
        EXPECT_NE(event->m_lRoutCases & 0x10u, 0u);
    }

    TEST_F(TimeOutDeleteTest, FrameUpdateDeactivatesHostAfterTimeout)
    {
        auto* event = CreateTimeOut();
        ASSERT_NE(event, nullptr);
        Host->AttachEvent(*event);
        event->m_eOperation = CTimeOutDelete::TO_DEACTIVATE;
        event->m_fTimeOutEnd.secs = g_pSysInterface->FrameTime.secs - 1;

        event->FrameUpdate();
        EXPECT_EQ(Host->InactiveCalls, 1);
        EXPECT_EQ(event->m_lRoutCases & 0x10u, 0u);
    }

    TEST_F(TimeOutDeleteTest, FrameUpdateWaitsUntilTimeoutExpires)
    {
        auto* event = CreateTimeOut();
        ASSERT_NE(event, nullptr);
        Host->AttachEvent(*event);
        event->m_eOperation = CTimeOutDelete::TO_DEACTIVATE;
        event->m_fTimeOutEnd.secs = g_pSysInterface->FrameTime.secs + 1000;

        event->FrameUpdate();
        EXPECT_EQ(Host->InactiveCalls, 0);
    }
}
