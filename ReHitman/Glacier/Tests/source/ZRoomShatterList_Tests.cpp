#include <BloodMoney/Game/ZRoomShatterList.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Tests/EngineFixture.h>

#include <gtest/gtest.h>
#include <cstddef>
#include <type_traits>
#include <vector>

namespace
{
    using namespace Glacier;
    using Hitman::ZRoomShatterList;

    static_assert(sizeof(ZRoomShatterList) == 0x4C);
    static_assert(offsetof(ZRoomShatterList, m_List) == 0x30);
    static_assert(std::is_base_of_v<CBaseEvent<ZROOM>, ZRoomShatterList>);
    static_assert(!std::is_abstract_v<ZRoomShatterList>);
    static_assert(std::is_same_v<decltype(&ZRoomShatterList::Init), decltype(&ZEventBase::Init)>);
    static_assert(std::is_same_v<decltype(&ZRoomShatterList::DoEvent), decltype(&ZBaseConRout::DoEvent)>);
    static_assert(std::is_same_v<decltype(&ZRoomShatterList::UnknownCommand), decltype(&ZBaseConRout::UnknownCommand)>);

    template <typename T>
    struct RoomShatterSavedGlobal
    {
        explicit RoomShatterSavedGlobal(T& slot) : Slot(slot), Previous(slot) {}
        ~RoomShatterSavedGlobal() { Slot = Previous; }
        T& Slot;
        T Previous;
    };

    void ExpectRoomShatterMetadata(const ZROUTCLASSINFO& info)
    {
        EXPECT_EQ(info.Size(), 0x4Cu);
        EXPECT_EQ(info.RoutCases(), 0x20u);
        EXPECT_EQ(info.m_lPrio, 0);
        EXPECT_STREQ(info.ClassInfoName(), "ZROOM_RoomShatterList");
        EXPECT_STREQ(info.RoutName(), "RoomShatterList");
        EXPECT_STREQ(info.m_szGeomName, "ZROOM");
    }

    class RoomShatterListTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            for (auto& resolver : ZMessageResolver::GetResolvers())
                Resolvers.push_back({&resolver, resolver.m_MessageID});
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            ZEventBase::m_DefaultStatus = ZEventBase::STATUS_New;
            ZEventBase::m_LockCreation = false;
            ZEventBase::m_DirectRef = 0;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 4, 4096, 1024, 4096);
            ZRoomShatterList::m_msgGetList.m_MessageID = EngineData().RegisterZMsg(
                "GetRoomShatterList", 0, __FILE__, __LINE__);
            BaselineRefs = ZEventBuffer::Instance().m_EventRefs->Count();
            BaselineEvents = EngineData().m_EventList.m_NumberOfEvents;
        }

        void TearDown() override
        {
            for (auto* event : Events)
                event->Delete();
            EXPECT_EQ(ZEventBuffer::Instance().m_EventRefs->Count(), BaselineRefs);
            EXPECT_EQ(EngineData().m_EventList.m_NumberOfEvents, BaselineEvents);
            EngineFixture::TearDown();
            for (const auto& saved : Resolvers)
                saved.Resolver->m_MessageID = saved.Id;
        }

        ZRoomShatterList* Create(const char* alias = "RoomShatterList")
        {
            auto* event = ZBaseConRout::GetFactory().Create(alias);
            if (event)
                Events.push_back(event);
            return dynamic_cast<ZRoomShatterList*>(event);
        }

        ZMSGID GetListMessage() const
        {
            return static_cast<ZMSGID>(ZRoomShatterList::m_msgGetList.m_MessageID);
        }

        std::vector<ZBaseConRout*> Events;

    private:
        RoomShatterSavedGlobal<ZGeomBuffer*> SavedGeomBuffer{ZGeomBuffer::m_Instance};
        RoomShatterSavedGlobal<ZEventBuffer*> SavedEventBuffer{ZEventBuffer::m_Instance};
        RoomShatterSavedGlobal<ZGeomEventListBuffers*> SavedGeomLists{ZGeomEventList::m_pGeomEventListBuffers};
        RoomShatterSavedGlobal<uint32_t> SavedDeleteType{ZGeomBuffer::m_lDeleteGeomType};
        RoomShatterSavedGlobal<const char*> SavedGeomName{g_pGeomName};
        RoomShatterSavedGlobal<ZBaseGeom*> SavedBaseGeom{g_pBaseGeom};
        RoomShatterSavedGlobal<ZEventBase::EStatus> SavedStatus{ZEventBase::m_DefaultStatus};
        RoomShatterSavedGlobal<bool> SavedCreationLock{ZEventBase::m_LockCreation};
        RoomShatterSavedGlobal<uint32_t> SavedDirectRef{ZEventBase::m_DirectRef};
        struct SavedResolver { ZMessageResolver* Resolver; uint32_t Id; };
        std::vector<SavedResolver> Resolvers;
        uint32_t BaselineRefs = 0;
        uint32_t BaselineEvents = 0;
    };
}

TEST(RoomShatterList, BothAliasesPreservePcFactoryMetadata)
{
    const auto* qualified = ZBaseConRout::GetFactory().Find("ZROOM_RoomShatterList");
    const auto* plain = ZBaseConRout::GetFactory().Find("RoomShatterList");
    ASSERT_NE(qualified, nullptr);
    ASSERT_NE(plain, nullptr);
    EXPECT_EQ(qualified, &ZRoomShatterList::ZRoomShatterList_Producer.m_Data);
    EXPECT_EQ(plain, &ZRoomShatterList::ZRoomShatterList_Producer2.m_Data);
    EXPECT_NE(qualified, plain);
    ASSERT_NE(qualified->m_pCreator, nullptr);
    EXPECT_EQ(qualified->m_pCreator, plain->m_pCreator);
    EXPECT_STREQ(qualified->m_ProducerId, "ZROOM_RoomShatterList");
    EXPECT_STREQ(plain->m_ProducerId, "RoomShatterList");
    ExpectRoomShatterMetadata(*qualified);
    ExpectRoomShatterMetadata(*plain);
    EXPECT_STREQ(ZRoomShatterList::m_msgGetList.m_MessageName, "GetRoomShatterList");
}

TEST(RoomShatterList, AnonymousPropertiesInheritOnlyTheEventMetadataChain)
{
    EXPECT_EQ(ZRoomShatterList::Info.First, nullptr);
    EXPECT_EQ(ZRoomShatterList::Info.Name, nullptr);
    EXPECT_EQ(ZRoomShatterList::Info.Super, &ZEventBase::Info);
    EXPECT_EQ(ZEventBase::Info.Super, &RTP::cBase::Info);
    EXPECT_EQ(RTP::cBase::Info.Super, nullptr);
    EXPECT_EQ(RTP::cBase::Info.First, nullptr);
    const auto* node = ZRoomShatterList::Info.Super->First;
    for (int i = 0; i < 4; ++i)
    {
        ASSERT_NE(node, nullptr);
        EXPECT_EQ(node->m_Filter, 2u);
        node = node->m_Next;
    }
    EXPECT_EQ(node, nullptr);
}

TEST_F(RoomShatterListTest, BothAliasesConstructTheCompletePcEvent)
{
    for (const char* alias : {"RoomShatterList", "ZROOM_RoomShatterList"})
    {
        SCOPED_TRACE(alias);
        auto* event = Create(alias);
        ASSERT_NE(event, nullptr);
        EXPECT_EQ(event->GetRoutClassInfo(), ZBaseConRout::GetFactory().Find(alias));
        ExpectRoomShatterMetadata(*event->GetRoutClassInfo());
        EXPECT_STREQ(event->EventName(), "RoomShatterList");
        EXPECT_EQ(&event->GetProperties(), &ZRoomShatterList::Info);
        EXPECT_EQ(event->m_lRoutCases, 0x20u);
        EXPECT_EQ(event->m_pBaseGeom, nullptr);
        EXPECT_EQ(event->m_pScheduleEvent, nullptr);
        EXPECT_NE(event->GetRef(), 0u);
        EXPECT_EQ(ZEventBase::RefToPtr(event->GetRef()), event);
        EXPECT_EQ(event->m_List.Count(), 0);
        EXPECT_EQ(event->m_List.PoolSize(), 8u);
        EXPECT_EQ(event->m_List.GetEleSize(), 1u);
        EXPECT_EQ(event->m_List.TabFirstPtr, nullptr);
        EXPECT_EQ(event->m_List.TabBlockPtr, nullptr);
    }
}

TEST_F(RoomShatterListTest, CommandReturnsTheLiveEmbeddedTableAndZero)
{
    auto* event = Create();
    ASSERT_NE(event, nullptr);
    REFTAB* list = nullptr;
    EXPECT_EQ(event->Command(GetListMessage(), &list), 0);
    ASSERT_EQ(list, &event->m_List);
    list->Add(0x1234u);
    EXPECT_EQ(event->m_List.Count(), 1);
    EXPECT_EQ(event->m_List.GetRefNr(0), 0x1234u);
    REFTAB* again = nullptr;
    EXPECT_EQ(event->Command(GetListMessage(), &again), 0);
    EXPECT_EQ(again, list);
}

TEST_F(RoomShatterListTest, InheritedCommandDispatchReturnsTheSameTable)
{
    auto* event = Create();
    ASSERT_NE(event, nullptr);
    REFTAB* list = nullptr;
    EXPECT_EQ(event->DoEvent(0x20, GetListMessage(), &list), 0);
    EXPECT_EQ(list, &event->m_List);
}

TEST_F(RoomShatterListTest, UnknownCommandsLeaveTheOutputAndListUntouched)
{
    auto* event = Create();
    ASSERT_NE(event, nullptr);
    event->m_List.Add(71);
    REFTAB unrelated(1, 0);
    REFTAB* output = &unrelated;
    EXPECT_NE(GetListMessage(), 0);
    EXPECT_EQ(event->Command(0, &output), 0);
    EXPECT_EQ(output, &unrelated);
    EXPECT_EQ(event->Command(0, nullptr), 0);
    EXPECT_EQ(event->m_List.Count(), 1);
    EXPECT_EQ(event->m_List.GetRefNr(0), 71u);
}

TEST_F(RoomShatterListTest, SharedTableSupportsGrowthUniquenessRemovalAndClear)
{
    auto* event = Create();
    ASSERT_NE(event, nullptr);
    REFTAB* list = nullptr;
    event->Command(GetListMessage(), &list);
    ASSERT_NE(list, nullptr);
    for (uint32_t ref = 1; ref <= 19; ++ref)
        list->AddUnique(ref);
    list->AddUnique(7);
    EXPECT_EQ(list->Count(), 19);
    for (uint32_t ref = 1; ref <= 19; ++ref)
        EXPECT_TRUE(list->Exists(ref));
    EXPECT_TRUE(list->RemoveIfExists(7));
    EXPECT_FALSE(list->Exists(7u));
    EXPECT_EQ(event->m_List.Count(), 18);
    list->Clear();
    EXPECT_EQ(event->m_List.Count(), 0);
    EXPECT_EQ(event->m_List.PoolSize(), 8u);
}

TEST_F(RoomShatterListTest, EachInstanceOwnsAnIndependentTable)
{
    auto* first = Create();
    auto* second = Create("ZROOM_RoomShatterList");
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    REFTAB* firstList = nullptr;
    REFTAB* secondList = nullptr;
    first->Command(GetListMessage(), &firstList);
    second->Command(GetListMessage(), &secondList);
    ASSERT_NE(firstList, secondList);
    firstList->Add(101);
    secondList->Add(202);
    EXPECT_FALSE(firstList->Exists(202u));
    EXPECT_FALSE(secondList->Exists(101u));
    firstList->Clear();
    EXPECT_EQ(secondList->Count(), 1);
}

TEST_F(RoomShatterListTest, DestructionReleasesTheEventReferenceAndOwnedTable)
{
    auto* event = Create();
    ASSERT_NE(event, nullptr);
    for (uint32_t ref = 1; ref <= 19; ++ref)
        event->m_List.Add(ref);
    EXPECT_NE(event->m_List.TabFirstPtr, nullptr);
    EXPECT_EQ(ZEventBuffer::Instance().m_EventRefs->Count(), 1u);
    EXPECT_EQ(EngineData().m_EventList.m_NumberOfEvents, 1u);
    event->Delete();
    Events.clear();
    EXPECT_EQ(ZEventBuffer::Instance().m_EventRefs->Count(), 0u);
    EXPECT_EQ(EngineData().m_EventList.m_NumberOfEvents, 0u);
}
