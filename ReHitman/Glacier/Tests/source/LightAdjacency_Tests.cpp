#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZOMNILIGHT.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/Prim/ELightType.h>
#include <Glacier/Render/Prim/EPrimType.h>
#include <Glacier/Render/Prim/SPrimLightOmni.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/ZSTL/CListUser.h>
#include <Glacier/ZSTL/REFTAB32.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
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

    class LightEntityAdjacencyTest : public LightAdjacencyTest
    {
    protected:
        void SetUp() override
        {
            PreviousRender = g_pRenderDll;
            PreviousPrim = g_apPrimHandleToPointerTable[1];
            LightAdjacencyTest::SetUp();
            EngineData().m_pListUser = List;
            Render = ZUniMemory::New<ZRenderBaseDll>();
            Render->m_pPrimControl = ZUniMemory::New<ZPrimControlWintel>(false);
            Prim.lType = PTLIGHT;
            Prim.lLightType = LTOMNI;
            Prim.fFarRange = 8.0f;
            Render->m_pPrimBuffer = reinterpret_cast<char*>(&Prim);
            g_pRenderDll = Render;
            g_apPrimHandleToPointerTable[1] = &Prim;
        }

        void TearDown() override
        {
            for (uint32_t i = 0; i < NumLights; ++i)
            {
                auto* base = Lights[i]->BaseGeom();
                // The parent fixture owns and destroys the pooled base geoms.
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Lights[i]);
                base->m_pExtraGeom = nullptr;
            }
            EngineData().m_pListUser = nullptr;
            ZUniMemory::Delete(Render->m_pPrimControl);
            Render->m_pPrimControl = nullptr;
            Render->m_pPrimBuffer = nullptr;
            ZUniMemory::Delete(Render);
            g_pRenderDll = PreviousRender;
            g_apPrimHandleToPointerTable[1] = PreviousPrim;
            LightAdjacencyTest::TearDown();
        }

        ZOMNILIGHT* MakeLight()
        {
            auto* base = MakeNode();
            if (!base)
                return nullptr;
            auto* light = ZUniMemory::New<ZOMNILIGHT>("adjacency_light", base);
            Lights[NumLights++] = light;
            return light;
        }

        ZRenderBaseDll* PreviousRender = nullptr;
        void* PreviousPrim = nullptr;
        ZRenderBaseDll* Render = nullptr;
        SPrimLightOmni Prim{};
        ZOMNILIGHT* Lights[16]{};
        uint32_t NumLights = 0;
    };
}

TEST_F(LightEntityAdjacencyTest, OmniCalcCenSizeStoresPrimBoundsAndPaddedRadius)
{
    auto* light = MakeLight();
    ASSERT_NE(light, nullptr);
    auto* base = light->BaseGeom();
    base->m_lPrim = 1;
    base->m_vCen = ZVector3(10.0f, 20.0f, 30.0f);
    base->m_vSize = ZVector3(1.0f, 2.0f, 3.0f);
    base->m_fRadius = 99.0f;

    light->CalcCenSize();

    EXPECT_FLOAT_EQ(base->m_vCen.x, 0.0f);
    EXPECT_FLOAT_EQ(base->m_vCen.y, 0.0f);
    EXPECT_FLOAT_EQ(base->m_vCen.z, 0.0f);
    EXPECT_FLOAT_EQ(base->m_vSize.x, 8.0f);
    EXPECT_FLOAT_EQ(base->m_vSize.y, 8.0f);
    EXPECT_FLOAT_EQ(base->m_vSize.z, 8.0f);
    EXPECT_FLOAT_EQ(base->m_fRadius, std::sqrt(192.0f) + 1.0f);

    Prim.fFarRange = 16.0f;
    light->CalcCenSize();
    EXPECT_FLOAT_EQ(base->m_vSize.x, 16.0f);
    EXPECT_FLOAT_EQ(base->m_vSize.y, 16.0f);
    EXPECT_FLOAT_EQ(base->m_vSize.z, 16.0f);
    EXPECT_FLOAT_EQ(base->m_fRadius, std::sqrt(768.0f) + 1.0f);
}

TEST_F(LightEntityAdjacencyTest, CalcCenSizeWithoutPrimLeavesStoredBoundsUnchanged)
{
    auto* light = MakeLight();
    ASSERT_NE(light, nullptr);
    auto* base = light->BaseGeom();
    base->m_vCen = ZVector3(10.0f, 20.0f, 30.0f);
    base->m_vSize = ZVector3(1.0f, 2.0f, 3.0f);
    base->m_fRadius = 99.0f;

    light->CalcCenSize();

    EXPECT_FLOAT_EQ(base->m_vCen.x, 10.0f);
    EXPECT_FLOAT_EQ(base->m_vCen.y, 20.0f);
    EXPECT_FLOAT_EQ(base->m_vCen.z, 30.0f);
    EXPECT_FLOAT_EQ(base->m_vSize.x, 1.0f);
    EXPECT_FLOAT_EQ(base->m_vSize.y, 2.0f);
    EXPECT_FLOAT_EQ(base->m_vSize.z, 3.0f);
    EXPECT_FLOAT_EQ(base->m_fRadius, 99.0f);
}

TEST_F(LightEntityAdjacencyTest, ActivationClearsInactivePreservesInViewAndNotifiesReceivers)
{
    auto* light = MakeLight();
    auto* receiver = MakeNode();
    ASSERT_NE(light, nullptr);
    ASSERT_NE(receiver, nullptr);
    auto* base = light->BaseGeom();
    Collect(base, receiver);
    receiver->m_lControl &= ~ZCUPDATELIGHT;
    // Owner-drawn prevents room attachment in this headless fixture.
    base->m_lControl |= ZCOWNERDRAW | ZCINACTIVE | ZCINVIEW;
    light->SetLightAttributeChanged(false);

    light->Activate(true);

    EXPECT_EQ(base->Control() & ZCINACTIVE, 0u);
    EXPECT_NE(base->Control() & ZCINVIEW, 0u);
    EXPECT_NE(base->Control() & ZCUPDATELIGHT, 0u);
    EXPECT_NE(base->Control() & ZCLIGHTCHANGED, 0u);
    EXPECT_TRUE(light->LightAttributeChanged());
    EXPECT_NE(receiver->Control() & ZCUPDATELIGHT, 0u);
    EXPECT_TRUE(HasEdge(base, receiver));
    EXPECT_TRUE(HasEdge(receiver, base));
}

TEST_F(LightEntityAdjacencyTest, DeactivationBalancesPendingDetachmentBeforeNotifyingReceivers)
{
    auto* light = MakeLight();
    auto* receiver = MakeNode();
    ASSERT_NE(light, nullptr);
    ASSERT_NE(receiver, nullptr);
    auto* base = light->BaseGeom();
    // Enter after SetControl has already applied inactivity, as its callback does.
    base->m_lControl |= ZCINACTIVE;
    Collect(base, receiver);
    receiver->m_lPotentialLightListChange = 2;
    base->LightNotifyPotentialDetachment(true);
    ASSERT_EQ(base->m_lPotentialLightListChange, 1u);
    ASSERT_EQ(receiver->m_lPotentialLightListChange, 3u);
    receiver->m_lControl &= ~ZCUPDATELIGHT;
    light->SetLightAttributeChanged(false);

    light->Activate(false);

    EXPECT_EQ(base->m_lPotentialLightListChange, 0u);
    EXPECT_EQ(receiver->m_lPotentialLightListChange, 2u);
    EXPECT_NE(base->Control() & ZCINACTIVE, 0u);
    EXPECT_TRUE(light->LightAttributeChanged());
    EXPECT_NE(receiver->Control() & ZCUPDATELIGHT, 0u);
    light->Activate(false);
    EXPECT_EQ(receiver->m_lPotentialLightListChange, 2u);
}

TEST_F(LightEntityAdjacencyTest, ExcludeListStoresCountAndEverySortedReference)
{
    auto* light = MakeLight();
    auto* first = MakeLight();
    auto* second = MakeLight();
    auto* third = MakeLight();
    ASSERT_NE(light, nullptr);
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    ASSERT_NE(third, nullptr);
    std::array<ZREF, 3> refs{first->GetRef(), second->GetRef(), third->GetRef()};
    std::sort(refs.begin(), refs.end());
    REFTAB32 excluded;
    for (auto it = refs.rbegin(); it != refs.rend(); ++it)
        excluded.Add(*it);

    // Exercises the final word beyond the old 4 * Count() + 1 byte allocation.
    light->SetExcludeList(excluded);

    ASSERT_NE(light->m_pExcludeList, nullptr);
    ASSERT_EQ(light->m_pExcludeList[0], refs.size());
    for (uint32_t i = 0; i < refs.size(); ++i)
    {
        EXPECT_EQ(light->m_pExcludeList[i + 1], refs[i]);
        EXPECT_TRUE(light->IsGeomExcluded(refs[i]));
    }
    EXPECT_FALSE(light->IsGeomExcluded(light->GetRef()));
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
