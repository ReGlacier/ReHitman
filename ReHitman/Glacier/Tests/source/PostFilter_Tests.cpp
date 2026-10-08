#include <Glacier/EventBase/PostFilter.h>
#include <Glacier/RTP/VirtualTables.h>

#include <gtest/gtest.h>

namespace
{
    uint32_t CountProperties(const Glacier::RTP::ZPropertyInfo& info)
    {
        uint32_t count = 0;
        for (const Glacier::RTP::cNode* node = info.First; node; node = node->m_Next)
            ++count;
        return count;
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

TEST(PostFilterProperties, RemainingPcChainsHaveExpectedLengths)
{
    EXPECT_EQ(CountProperties(Glacier::ZPostFilterBoxEvent::Info), 14u);
    EXPECT_EQ(CountProperties(Glacier::ZPostFilterAnimEvent::Info), 17u);
    EXPECT_EQ(CountProperties(Glacier::ZPostFilterCollectionEvent::Info), 3u);
    EXPECT_EQ(CountProperties(Glacier::ZCutSequencePostFilterCollectionEvent::Info), 1u);
}
