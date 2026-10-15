#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/ZSTL/CListUser.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>

namespace
{
    using namespace Glacier;

    class LightAdjacencyTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 16, 512, 512, 512);
            Buffer[0] = StaticWords;
            Buffer[1] = DynamicWords;
            Buffer[2] = RuntimeWords;
            List = ZUniMemory::New<CListUser>(Buffer.data());
        }

        void TearDown() override
        {
            while (NumHeldBlocks)
                List->DeAlloc(HeldBlocks[--NumHeldBlocks]);
            for (uint32_t i = 0; i < NumNodes; ++i)
            {
                if (Nodes[i]->ListId())
                    List->RemoveRuntimeMember(Nodes[i]);
                Nodes[i]->~ZBaseGeom();
            }
            ZUniMemory::Delete(List->m_pGetDynEntryPool);
            ZUniMemory::Free(List->m_pCollidedWith);
            ZUniMemory::Delete(List);
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
        }

        ZBaseGeom* MakeNode()
        {
            auto* node = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            EXPECT_NE(node, nullptr);
            if (!node)
                return nullptr;
            Nodes[NumNodes++] = node;
            node->m_uListID = List->AddRuntimeMember(node);
            node->m_lControl &= ~ZCUPDATELIGHT;
            return node;
        }

        void LeaveFreeBlocks(int freeBlocks)
        {
            while (List->m_iNumAlloc < List->GetNumEntries() - freeBlocks)
            {
                void* block = List->Alloc();
                ASSERT_NE(block, nullptr);
                HeldBlocks[NumHeldBlocks++] = block;
            }
        }

        void Collect(ZBaseGeom* caller, ZBaseGeom* member)
        {
            uint32_t capacity = 0;
            uint32_t* catchBuffer = List->GetCatchBuffer(&capacity);
            ASSERT_EQ(capacity, 512u);
            catchBuffer[0] = reinterpret_cast<uint32_t>(member);
            List->AnalyzeCatch(1, caller);
        }

        bool HasEdge(ZBaseGeom* from, ZBaseGeom* to)
        {
            return List->IsNodeInList(from->ListId(), to);
        }

        static constexpr uint32_t StaticWords = 16;
        static constexpr uint32_t RuntimeWords = 32;
        static constexpr uint32_t DynamicWords = 64;
        std::array<uint32_t, StaticWords + RuntimeWords + DynamicWords> Buffer{};
        CListUser* List = nullptr;
        ZBaseGeom* Nodes[16]{};
        uint32_t NumNodes = 0;
        void* HeldBlocks[DynamicWords / 4]{};
        uint32_t NumHeldBlocks = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
    };
}

TEST_F(LightAdjacencyTest, CatchAndWorkBuffersHavePc512WordSpacing)
{
    uint32_t capacity = 0;
    uint32_t* catchBuffer = List->GetCatchBuffer(&capacity);
    ASSERT_NE(catchBuffer, nullptr);
    EXPECT_EQ(capacity, 512u);
    EXPECT_EQ(List->m_pInternalListUnfold, catchBuffer + 512);
    EXPECT_EQ(List->m_pInternalOutBuf, catchBuffer + 1024);
    catchBuffer[511] = 11;
    List->m_pInternalListUnfold[511] = 22;
    List->m_pInternalOutBuf[511] = 33;
    EXPECT_EQ(catchBuffer[511], 11u);
    EXPECT_EQ(List->m_pInternalListUnfold[511], 22u);
    EXPECT_EQ(List->m_pInternalOutBuf[511], 33u);
}

TEST_F(LightAdjacencyTest, RuntimeRemovalPreservesHighBitsDisconnectsAndReusesExactEntry)
{
    auto* caller = MakeNode();
    auto* member = MakeNode();
    ASSERT_NE(caller, nullptr);
    ASSERT_NE(member, nullptr);
    Collect(caller, member);
    ASSERT_TRUE(HasEdge(member, caller));
    const uint32_t releasedId = caller->ListId();
    caller->m_lPotentialLightListChange = 0x2B;
    caller->m_bFreezeLightList = 1;

    List->RemoveRuntimeMember(caller);

    EXPECT_EQ(caller->ListId(), 0u);
    EXPECT_EQ(caller->m_lPotentialLightListChange, 0x2Bu);
    EXPECT_EQ(caller->m_bFreezeLightList, 1u);
    EXPECT_FALSE(HasEdge(member, caller));
    EXPECT_EQ(List->m_pGetDynEntryPool->m_iNumAlloc, 1);
    auto* replacement = MakeNode();
    ASSERT_NE(replacement, nullptr);
    EXPECT_EQ(replacement->ListId(), releasedId);
    uint32_t count = 99;
    ASSERT_NE(List->UnfoldList(&count, replacement->ListId()), nullptr);
    EXPECT_EQ(count, 0u);
}

TEST_F(LightAdjacencyTest, AnalyzeCatchReplacesBothDirectionsAndMarksChangedNodes)
{
    auto* caller = MakeNode();
    auto* previous = MakeNode();
    auto* next = MakeNode();
    ASSERT_NE(caller, nullptr);
    ASSERT_NE(previous, nullptr);
    ASSERT_NE(next, nullptr);
    Collect(caller, previous);
    caller->m_lControl &= ~ZCUPDATELIGHT;
    previous->m_lControl &= ~ZCUPDATELIGHT;

    Collect(caller, next);

    EXPECT_FALSE(HasEdge(caller, previous));
    EXPECT_FALSE(HasEdge(previous, caller));
    EXPECT_TRUE(HasEdge(caller, next));
    EXPECT_TRUE(HasEdge(next, caller));
    EXPECT_NE(caller->m_lControl & ZCUPDATELIGHT, 0u);
    EXPECT_NE(previous->m_lControl & ZCUPDATELIGHT, 0u);
    EXPECT_NE(next->m_lControl & ZCUPDATELIGHT, 0u);
}

TEST_F(LightAdjacencyTest, CallerAllocationFailureLeavesNoNewEdges)
{
    auto* caller = MakeNode();
    auto* member = MakeNode();
    ASSERT_NE(caller, nullptr);
    ASSERT_NE(member, nullptr);
    LeaveFreeBlocks(0);

    EXPECT_NO_THROW(Collect(caller, member));

    EXPECT_FALSE(HasEdge(caller, member));
    EXPECT_FALSE(HasEdge(member, caller));
    EXPECT_NE(caller->m_lControl & ZCUPDATELIGHT, 0u);
    EXPECT_EQ(member->m_lControl & ZCUPDATELIGHT, 0u);
}

TEST_F(LightAdjacencyTest, ReciprocalAllocationFailureRemovesTheSuccessfulCallerEdge)
{
    auto* caller = MakeNode();
    auto* member = MakeNode();
    ASSERT_NE(caller, nullptr);
    ASSERT_NE(member, nullptr);
    LeaveFreeBlocks(1);
    const int allocatedBefore = List->m_iNumAlloc;

    EXPECT_NO_THROW(Collect(caller, member));

    EXPECT_FALSE(HasEdge(caller, member));
    EXPECT_FALSE(HasEdge(member, caller));
    EXPECT_EQ(List->m_iNumAlloc, allocatedBefore);
    EXPECT_NE(caller->m_lControl & ZCUPDATELIGHT, 0u);
    EXPECT_NE(member->m_lControl & ZCUPDATELIGHT, 0u);
}

TEST_F(LightAdjacencyTest, BatchExhaustionReturnsTheInsertedCountAndKeepsPcReverseOrder)
{
    auto* caller = MakeNode();
    std::array<ZBaseGeom*, 4> members{MakeNode(), MakeNode(), MakeNode(), MakeNode()};
    ASSERT_NE(caller, nullptr);
    std::array<uint32_t, 4> values{};
    for (uint32_t i = 0; i < members.size(); ++i)
    {
        ASSERT_NE(members[i], nullptr);
        values[i] = reinterpret_cast<uint32_t>(members[i]);
    }
    LeaveFreeBlocks(1);

    EXPECT_EQ(List->ConnectBatchToList(caller->ListId(), values.data(), 4), 3u);

    uint32_t count = 0;
    uint32_t* unfolded = List->UnfoldList(&count, caller->ListId());
    ASSERT_NE(unfolded, nullptr);
    ASSERT_EQ(count, 3u);
    EXPECT_EQ(unfolded[0], values[3]);
    EXPECT_EQ(unfolded[1], values[2]);
    EXPECT_EQ(unfolded[2], values[1]);
    EXPECT_FALSE(HasEdge(caller, members[0]));
}

TEST_F(LightAdjacencyTest, PartialBatchRollbackMatchesPcInputPrefixRatherThanInventingSuffixRollback)
{
    auto* caller = MakeNode();
    std::array<ZBaseGeom*, 4> members{MakeNode(), MakeNode(), MakeNode(), MakeNode()};
    ASSERT_NE(caller, nullptr);
    for (auto* member : members)
        ASSERT_NE(member, nullptr);
    std::sort(members.begin(), members.end(), [](const ZBaseGeom* a, const ZBaseGeom* b) {
        return reinterpret_cast<uintptr_t>(a) < reinterpret_cast<uintptr_t>(b);
    });
    LeaveFreeBlocks(1);
    uint32_t capacity = 0;
    uint32_t* catchBuffer = List->GetCatchBuffer(&capacity);
    for (uint32_t i = 0; i < members.size(); ++i)
        catchBuffer[i] = reinterpret_cast<uint32_t>(members[i]);

    EXPECT_NO_THROW(List->AnalyzeCatch(4, caller));

    // PC 0x464C00 walks the first three inputs after a three-of-four batch result.
    // Since insertion runs backward, the highest input remains a one-way edge in PC.
    for (uint32_t i = 0; i < 3; ++i)
    {
        EXPECT_FALSE(HasEdge(caller, members[i]));
        EXPECT_NE(members[i]->m_lControl & ZCUPDATELIGHT, 0u);
    }
    EXPECT_TRUE(HasEdge(caller, members[3]));
    for (auto* member : members)
        EXPECT_FALSE(HasEdge(member, caller));
}
