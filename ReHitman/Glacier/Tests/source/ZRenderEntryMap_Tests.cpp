#include <Glacier/Render/Draw/ZRenderDraw.h>
#include <Glacier/Render/Entry/ZRenderEntryBones.h>
#include <Glacier/Render/Entry/SRenderEntryNotifyInfo.h>
#include <Glacier/Render/Material/ZRenderMaterialBuffer.h>
#include <Glacier/Render/Material/ZRenderMaterialInstance.h>
#include <Glacier/Render/Object/ZRenderObject.h>
#include <Glacier/Render/Object/ZRenderObjectInstance.h>
#include <Glacier/Render/Prim/EPrimType.h>
#include <Glacier/Render/Prim/SPrimObjectHeader.h>
#include <Glacier/Render/Prim/ZPrimAccessOldMeshD3D.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/Prim/SBoneDefinition.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/Debug/ZMemReadOut.h>
#include <Glacier/System/ZSysMem.h>
#include <Glacier/ZSTL/ZRTStringObject.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

using namespace Glacier;

namespace
{
    using ZRenderEntryMap = ZRenderDraw::ZRenderEntryMap;
    using ZEntry = ZRenderEntryMap::ZEntry;

    static_assert(sizeof(ZEntry) == 0xC);
    static_assert(sizeof(ZRenderEntryMap) == 0x4C04);
    static_assert(offsetof(ZRenderEntryMap, m_HashToFirst) == 0x0);
    static_assert(offsetof(ZRenderEntryMap, m_Entries) == 0x400);

    constexpr uint32_t MakeCollidingIdentifier(uint32_t lBase, uint32_t lBucketStep)
    {
        return lBase + lBucketStep * 0x1000;
    }
}

TEST(ZRenderEntryMap, LayoutMatchesPcInstance)
{
    ZRenderEntryMap map;

    EXPECT_EQ(reinterpret_cast<size_t>(&map.m_Entries.m_lCount) - reinterpret_cast<size_t>(&map), 0x4C00u);
    EXPECT_EQ(reinterpret_cast<size_t>(&map.m_Entries.m_lFirstFreeEntry) - reinterpret_cast<size_t>(&map), 0x4C02u);
    EXPECT_EQ(sizeof(map.m_HashToFirst), 1024u);
    EXPECT_EQ(sizeof(map.m_Entries.m_Array), 0x4800u);
}

TEST(ZRenderEntryMap, ConstructorInitializesEmptyFreeListAndBuckets)
{
    ZRenderEntryMap map;

    EXPECT_EQ(map.m_Entries.Count(), 0u);
    EXPECT_EQ(map.m_Entries.m_lFirstFreeEntry, 0u);
    EXPECT_EQ(map.m_Entries.TotalNrEntries(), 1536u);

    for (const ZEntry* bucket : map.m_HashToFirst)
    {
        EXPECT_EQ(bucket, nullptr);
    }
}

TEST(ZRenderEntryMap, HashOfIdentifierUsesByteTwoOfIdentifier)
{
    EXPECT_EQ(ZRenderEntryMap::HashOfIdentifier(0x00000000u), 0x00u);
    EXPECT_EQ(ZRenderEntryMap::HashOfIdentifier(0x00000010u), 0x01u);
    EXPECT_EQ(ZRenderEntryMap::HashOfIdentifier(0x000000FFu), 0x0Fu);
    EXPECT_EQ(ZRenderEntryMap::HashOfIdentifier(0x12345678u), 0x67u);
    EXPECT_EQ(ZRenderEntryMap::HashOfIdentifier(0xFFFFFFFFu), 0xFFu);

    for (uint32_t lIdentifier = 0; lIdentifier < 0x10000; lIdentifier += 0x37)
    {
        const uint32_t lHash = ZRenderEntryMap::HashOfIdentifier(lIdentifier);
        EXPECT_LT(lHash, 256u);
        EXPECT_EQ(lHash, (lIdentifier >> 4) & 0xFFu);
    }
}

TEST(ZRenderEntryMap, AddInsertsEntryAtBucketHead)
{
    ZRenderEntryMap map;

    ZRenderEntry* pRenderEntryA = reinterpret_cast<ZRenderEntry*>(0x11111110);
    ZRenderEntry* pRenderEntryB = reinterpret_cast<ZRenderEntry*>(0x22222220);

    ZEntry* pEntryA = map.Add(0x12345670u, pRenderEntryA);
    ASSERT_NE(pEntryA, nullptr);
    EXPECT_EQ(pEntryA->m_lIndentifier, 0x12345670u);
    EXPECT_EQ(pEntryA->m_pRenderEntry, pRenderEntryA);
    EXPECT_EQ(pEntryA->m_pNext, nullptr);
    EXPECT_EQ(map.m_HashToFirst[ZRenderEntryMap::HashOfIdentifier(0x12345670u)], pEntryA);
    EXPECT_EQ(map.m_Entries.Count(), 1u);

    const uint32_t lIdentifierB = MakeCollidingIdentifier(0x12345670u, 1);
    ZEntry* pEntryB = map.Add(lIdentifierB, pRenderEntryB);
    ASSERT_NE(pEntryB, nullptr);
    EXPECT_EQ(pEntryB->m_pNext, pEntryA);
    EXPECT_EQ(map.m_HashToFirst[ZRenderEntryMap::HashOfIdentifier(0x12345670u)], pEntryB);
    EXPECT_EQ(map.m_Entries.Count(), 2u);
}

TEST(ZRenderEntryMap, AddHandsOutSequentialSlots)
{
    ZRenderEntryMap map;

    ZEntry* pFirst = map.Add(0x10u, reinterpret_cast<ZRenderEntry*>(1));
    ZEntry* pSecond = map.Add(0x20u, reinterpret_cast<ZRenderEntry*>(2));
    ZEntry* pThird = map.Add(0x30u, reinterpret_cast<ZRenderEntry*>(3));

    EXPECT_EQ(pFirst, map.m_Entries.GetEntry(0));
    EXPECT_EQ(pSecond, map.m_Entries.GetEntry(1));
    EXPECT_EQ(pThird, map.m_Entries.GetEntry(2));
    EXPECT_TRUE(map.m_Entries.Validate(pFirst));
    EXPECT_TRUE(map.m_Entries.Validate(pSecond));
    EXPECT_TRUE(map.m_Entries.Validate(pThird));
}

TEST(ZRenderEntryMap, AddReturnsNullptrWhenPoolExhausted)
{
    ZRenderEntryMap map;

    for (int i = 0; i != ZRenderEntryMap::ENTRIES_NR; ++i)
    {
        ASSERT_NE(map.Add(static_cast<uint32_t>(i) * 0x10u, reinterpret_cast<ZRenderEntry*>(i)), nullptr);
    }
    EXPECT_EQ(map.m_Entries.Count(), 1536u);
    EXPECT_EQ(map.Add(0xDEADBEE0u, reinterpret_cast<ZRenderEntry*>(0xDEAD)), nullptr);
    EXPECT_EQ(map.m_Entries.Count(), 1536u);
}

TEST(ZRenderEntryMap, GetAndRemoveReturnsEntryAndUnlinksHead)
{
    ZRenderEntryMap map;

    ZRenderEntry* pRenderEntryA = reinterpret_cast<ZRenderEntry*>(0xAAAAAAAA);
    ZRenderEntry* pRenderEntryB = reinterpret_cast<ZRenderEntry*>(0xBBBBBBBB);

    const uint32_t lIdentifierA = 0x00000010u;
    const uint32_t lIdentifierB = MakeCollidingIdentifier(lIdentifierA, 1);

    ZEntry* pEntryA = map.Add(lIdentifierA, pRenderEntryA);
    ZEntry* pEntryB = map.Add(lIdentifierB, pRenderEntryB);
    ASSERT_NE(pEntryA, nullptr);
    ASSERT_NE(pEntryB, nullptr);

    EXPECT_EQ(map.GetAndRemove(lIdentifierB), pRenderEntryB);
    EXPECT_EQ(map.m_Entries.Count(), 1u);
    EXPECT_EQ(map.m_HashToFirst[0x1], pEntryA);
    EXPECT_EQ(pEntryA->m_pNext, nullptr);
    EXPECT_FALSE(map.m_Entries.Validate(pEntryB));

    EXPECT_EQ(map.GetAndRemove(lIdentifierA), pRenderEntryA);
    EXPECT_EQ(map.m_Entries.Count(), 0u);
    EXPECT_EQ(map.m_HashToFirst[0x1], nullptr);
}

TEST(ZRenderEntryMap, GetAndRemoveUnlinksMiddleOfChain)
{
    ZRenderEntryMap map;

    ZRenderEntry* pRenderEntryA = reinterpret_cast<ZRenderEntry*>(0x1);
    ZRenderEntry* pRenderEntryB = reinterpret_cast<ZRenderEntry*>(0x2);
    ZRenderEntry* pRenderEntryC = reinterpret_cast<ZRenderEntry*>(0x3);

    const uint32_t lIdentifierA = 0x00000050u;
    const uint32_t lIdentifierB = MakeCollidingIdentifier(lIdentifierA, 1);
    const uint32_t lIdentifierC = MakeCollidingIdentifier(lIdentifierA, 2);

    ZEntry* pEntryA = map.Add(lIdentifierA, pRenderEntryA);
    ZEntry* pEntryB = map.Add(lIdentifierB, pRenderEntryB);
    ZEntry* pEntryC = map.Add(lIdentifierC, pRenderEntryC);
    ASSERT_NE(pEntryA, nullptr);
    ASSERT_NE(pEntryB, nullptr);
    ASSERT_NE(pEntryC, nullptr);

    EXPECT_EQ(map.GetAndRemove(lIdentifierB), pRenderEntryB);
    EXPECT_EQ(map.m_HashToFirst[0x5], pEntryC);
    EXPECT_EQ(pEntryC->m_pNext, pEntryA);

    EXPECT_EQ(map.GetAndRemove(lIdentifierC), pRenderEntryC);
    EXPECT_EQ(map.m_HashToFirst[0x5], pEntryA);

    EXPECT_EQ(map.GetAndRemove(lIdentifierA), pRenderEntryA);
    EXPECT_EQ(map.m_HashToFirst[0x5], nullptr);
    EXPECT_EQ(map.m_Entries.Count(), 0u);
}

TEST(ZRenderEntryMap, GetAndRemoveReturnsNullptrForMissingIdentifier)
{
    ZRenderEntryMap map;

    EXPECT_EQ(map.GetAndRemove(0x12345670u), nullptr);

    const uint32_t lIdentifier = 0x00000020u;
    ASSERT_NE(map.Add(lIdentifier, reinterpret_cast<ZRenderEntry*>(0x20)), nullptr);

    EXPECT_EQ(map.GetAndRemove(lIdentifier + 1), nullptr);
    EXPECT_EQ(map.GetAndRemove(MakeCollidingIdentifier(lIdentifier, 5)), nullptr);
    EXPECT_EQ(map.m_Entries.Count(), 1u);
    EXPECT_EQ(map.GetAndRemove(lIdentifier), reinterpret_cast<ZRenderEntry*>(0x20));
}

TEST(ZRenderEntryMap, RemovedSlotIsReusedInLifoOrder)
{
    ZRenderEntryMap map;

    ZEntry* pEntryA = map.Add(0x00000030u, reinterpret_cast<ZRenderEntry*>(0x1));
    ZEntry* pEntryB = map.Add(0x00000040u, reinterpret_cast<ZRenderEntry*>(0x2));
    ASSERT_NE(pEntryA, nullptr);
    ASSERT_NE(pEntryB, nullptr);
    EXPECT_EQ(map.m_Entries.m_lFirstFreeEntry, 2u);

    ASSERT_EQ(map.GetAndRemove(0x00000030u), reinterpret_cast<ZRenderEntry*>(0x1));
    EXPECT_EQ(map.m_Entries.m_lFirstFreeEntry, 0u);

    ZEntry* pEntryC = map.Add(0x00000050u, reinterpret_cast<ZRenderEntry*>(0x3));
    ASSERT_NE(pEntryC, nullptr);
    EXPECT_EQ(pEntryC, pEntryA);
    EXPECT_TRUE(map.m_Entries.Validate(pEntryB));
}

TEST(ZRenderEntryMap, AddGetAndRemoveRoundTripWithManyEntries)
{
    ZRenderEntryMap map;

    constexpr uint32_t COUNT = 512;
    for (uint32_t i = 0; i < COUNT; ++i)
    {
        const uint32_t lIdentifier = i * 0x1000u + (i & 0xFu) * 0x10u + 7u;
        ASSERT_NE(map.Add(lIdentifier, reinterpret_cast<ZRenderEntry*>(0x1000u + i)), nullptr);
    }
    EXPECT_EQ(map.m_Entries.Count(), COUNT);

    for (uint32_t i = 0; i < COUNT; ++i)
    {
        const uint32_t lIdentifier = i * 0x1000u + (i & 0xFu) * 0x10u + 7u;
        ASSERT_EQ(map.GetAndRemove(lIdentifier), reinterpret_cast<ZRenderEntry*>(0x1000u + i));
    }
    EXPECT_EQ(map.m_Entries.Count(), 0u);

    for (const ZEntry* bucket : map.m_HashToFirst)
    {
        EXPECT_EQ(bucket, nullptr);
    }

    // Free-list is LIFO: the last removed slot (COUNT-1) becomes the head again
    EXPECT_EQ(map.Add(0x00000AB0u, reinterpret_cast<ZRenderEntry*>(0xFFFF)), map.m_Entries.GetEntry(COUNT - 1));
}

namespace
{
    class AttachedDrawProbe final : public ZRenderDraw
    {
    public:
        void CalcBoneLightSources(ZRenderEntryBones*, float*) override { ADD_FAILURE(); }
        ZRenderViewBase* NewView(ZRender*, uint32_t, uint32_t) override
        {
            ADD_FAILURE();
            return nullptr;
        }
    };

    class AttachedPrimProbe final : public ZPrimControlWintel
    {
    public:
        AttachedPrimProbe() : ZPrimControlWintel(false)
        {
            Conversion.Reset();
            Definition.lPrevBoneNr = 0xFFu;
        }
        const float* GetConvBones(uint32_t) override { return Conversion; }
        const uint8_t* GetBoneIdToIndexLookup(uint32_t) override { return Lookup; }
        const SBoneDefinition* GetBoneDefinitions(uint32_t) override { return &Definition; }

        ZMat3x3 Conversion;
        uint8_t Lookup[256]{};
        SBoneDefinition Definition{};
    };

    class AttachedEntryProbe final : public ZRenderEntryGeom
    {
    public:
        AttachedEntryProbe() : ZRenderEntryGeom({nullptr, nullptr, 0}) {}
        void Update() override
        {
            ++Updates;
            InstalledAtUpdate = m_ObjectToWorldMatrix;
        }
        int Updates = 0;
        ZMatrix InstalledAtUpdate{};
    };

    class AttachedRootProbe final : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        void CorrectOwnerDrawMatrix(ZMat3x3& mat, ZVector3& pos,
                                    ZBaseGeom* owner, uint32_t boneId) override
        {
            ++RootCalls;
            Owner = owner;
            BoneId = boneId;
            mat.data[6] = 2.0f;
            pos += ZVector3(10.0f, 20.0f, 30.0f);
        }
        void CorrectOwnerDrawPartMatrix(ZMatrix&, ZBaseGeom*, ZBone*) override { ++PartCalls; }

        int RootCalls = 0;
        int PartCalls = 0;
        ZBaseGeom* Owner = nullptr;
        uint32_t BoneId = 0;
    };

    class AttachedChildProbe final : public ZSTDOBJ
    {
    public:
        using ZSTDOBJ::ZSTDOBJ;
        void CorrectOwnerDrawMatrix(ZMat3x3&, ZVector3&, ZBaseGeom*, uint32_t) override
        {
            ++RootCalls;
        }
        void CorrectOwnerDrawPartMatrix(ZMatrix& matrix, ZBaseGeom* owner, ZBone* bones) override
        {
            ++PartCalls;
            Owner = owner;
            Bones = bones;
            Incoming = matrix;
            matrix.m0.Reset();
            matrix.m0.data[2] = 5.0f;
            matrix.m0.data[4] = 6.0f;
            matrix.m0.data[6] = 7.0f;
            matrix.p0 = ZVector3(-11.0f, -22.0f, -33.0f);
        }

        int RootCalls = 0;
        int PartCalls = 0;
        ZBaseGeom* Owner = nullptr;
        ZBone* Bones = nullptr;
        ZMatrix Incoming{};
    };

    class ZRenderDrawAttachmentTest : public Tests::EngineFixture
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
            PreviousRender = g_pRenderDll;
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 8, 32768, 4096, 8192);
            Render = ZUniMemory::New<ZRenderBaseDll>();
            Prim = ZUniMemory::New<AttachedPrimProbe>();
            Render->m_pPrimControl = Prim;
            g_pRenderDll = Render;
            Draw = ZUniMemory::New<AttachedDrawProbe>();

            Owner = MakeGeom<ZLNKOBJ>("attachment owner");
            Root = MakeGeom<AttachedRootProbe>("attachment root");
            Root->m_pGroupFirst = Root->m_pGroupLast = nullptr;
            Root->m_NrAttachGeom = 0;
            Child = MakeGeom<AttachedChildProbe>("attachment child");
            Owner->BaseGeom()->m_vPos = ZVector3(100.0f, 200.0f, 300.0f);
            Owner->m_pBoneModify = ZUniMemory::New<ZBoneModifyBase>(1u);

            OwnerEntry = ZUniMemory::New<ZRenderEntryBones>(ZRenderEntryGeomCreateInfo{nullptr, nullptr, 0});
            OwnerEntry->m_pBaseGeom = Owner->BaseGeom();
            OwnerEntry->m_lPrimId = 1;
            OwnerEntry->m_lNumAllocatedBones = 1;
            // Exactly the storage span used by ZRenderEntryBones::GetBones: 144 + 48*N,
            // followed by N real ZBone records. No model/pose layout is fabricated.
            OwnerEntry->m_pBoneData = static_cast<char*>(ZUniMemory::Allocate(144 + 2 * sizeof(ZBone)));
            ASSERT_NE(OwnerEntry->m_pBoneData, nullptr);
            std::memset(OwnerEntry->m_pBoneData, 0, 144 + 2 * sizeof(ZBone));
            auto* bone = const_cast<ZBone*>(OwnerEntry->GetBones());
            bone->_Mat.Reset();
            bone->_Pos = ZVector3(1.0f, 2.0f, 3.0f);

            auto& attached = Owner->m_pBoneModify->m_AttachedGeoms;
            attached.m_lNrEntries = 1;
            attached.m_Array[0].m_rBaseGeom = ZGeomBuffer::Instance().GeomPtrToRef(Root->BaseGeom());
            attached.m_Array[0].m_lBoneId = 7;
            attached.m_Array[0].m_mOffset.Reset();
            attached.m_Array[0].m_vOffset.Reset();

            Root->m_pGroupFirst = Root->m_pGroupLast = Child->BaseGeom();
            Root->m_NrAttachGeom = 1;
            Child->BaseGeom()->m_pParent = Root->BaseGeom();
            Child->BaseGeom()->m_vPos = ZVector3(4.0f, 5.0f, 6.0f);
            Child->BaseGeom()->m_lControl = 0;
            Child->BaseGeom()->m_lPrim = 2;
            Child->BaseGeom()->m_lDrawId = 1;
            Entry = ZUniMemory::New<AttachedEntryProbe>();
            Draw->m_apRenderEntryLookup[1] = Entry;
        }

        void TearDown() override
        {
            ZUniMemory::Delete(Entry);
            ZUniMemory::Delete(OwnerEntry);
            if (Root)
            {
                Root->m_pGroupFirst = Root->m_pGroupLast = nullptr;
                Root->m_NrAttachGeom = 0;
            }
            while (GeomCount)
            {
                auto* geom = Geoms[--GeomCount];
                auto* base = geom->BaseGeom();
                base->m_pParent = nullptr;
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Draw);
            if (Render) Render->m_pPrimControl = nullptr;
            ZUniMemory::Delete(Prim);
            ZUniMemory::Delete(Render);
            g_pRenderDll = PreviousRender;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T>
        T* MakeGeom(const char* name)
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>(name, base);
            Geoms[GeomCount++] = geom;
            return geom;
        }

        ZLNKOBJ* Owner = nullptr;
        AttachedRootProbe* Root = nullptr;
        AttachedChildProbe* Child = nullptr;
        ZRenderEntryBones* OwnerEntry = nullptr;
        AttachedEntryProbe* Entry = nullptr;
        AttachedDrawProbe* Draw = nullptr;
        AttachedPrimProbe* Prim = nullptr;
        ZRenderBaseDll* Render = nullptr;
        ZGEOM* Geoms[8]{};
        uint32_t GeomCount = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZRenderBaseDll* PreviousRender = nullptr;
    };
}

TEST_F(ZRenderDrawAttachmentTest, ChildPartHookReceivesComposedMatrixOwnerAndNullPose)
{
    ASSERT_TRUE(Draw->UpdateAttachedBaseGeomsPositions(OwnerEntry, true));

    EXPECT_EQ(Root->RootCalls, 1);
    EXPECT_EQ(Root->PartCalls, 0);
    EXPECT_EQ(Root->Owner, Owner->BaseGeom());
    EXPECT_EQ(Root->BoneId, 7u);
    EXPECT_EQ(Child->RootCalls, 0);
    EXPECT_EQ(Child->PartCalls, 1);
    EXPECT_EQ(Child->Owner, Owner->BaseGeom());
    EXPECT_EQ(Child->Bones, nullptr);
    EXPECT_EQ(Child->Incoming.p0, ZVector3(119.0f, 227.0f, 339.0f));
    ZMat3x3 expected;
    expected.Reset();
    expected.data[6] = 2.0f;
    EXPECT_EQ(Child->Incoming.m0, expected);
    EXPECT_EQ(Entry->Updates, 1);
    EXPECT_EQ(Entry->m_ObjectToWorldMatrix.p0, ZVector3(-11.0f, -22.0f, -33.0f));
    EXPECT_EQ(Entry->m_ObjectToWorldMatrix.m0.data[2], 5.0f);
    EXPECT_EQ(Entry->m_ObjectToWorldMatrix.m0.data[4], 6.0f);
    EXPECT_EQ(Entry->m_ObjectToWorldMatrix.m0.data[6], 7.0f);
    EXPECT_EQ(Entry->InstalledAtUpdate.m0, Entry->m_ObjectToWorldMatrix.m0);
    EXPECT_EQ(Entry->InstalledAtUpdate.p0, Entry->m_ObjectToWorldMatrix.p0);
}

TEST_F(ZRenderDrawAttachmentTest, DirectAttachmentRetainsRootHookAndSkipsPartHook)
{
    auto& attached = Owner->m_pBoneModify->m_AttachedGeoms.m_Array[0];
    attached.m_rBaseGeom = ZGeomBuffer::Instance().GeomPtrToRef(Child->BaseGeom());

    ASSERT_TRUE(Draw->UpdateAttachedBaseGeomsPositions(OwnerEntry, true));

    EXPECT_EQ(Root->RootCalls, 0);
    EXPECT_EQ(Child->RootCalls, 1);
    EXPECT_EQ(Child->PartCalls, 0);
    EXPECT_EQ(Entry->Updates, 1);
    EXPECT_EQ(Entry->m_ObjectToWorldMatrix.p0, ZVector3(101.0f, 202.0f, 303.0f));
}

TEST_F(ZRenderDrawAttachmentTest, HiddenChildDoesNotDispatchPartHookOrUpdateEntry)
{
    Child->BaseGeom()->m_lControl |= ZCHIDDEN;

    ASSERT_TRUE(Draw->UpdateAttachedBaseGeomsPositions(OwnerEntry, true));

    EXPECT_EQ(Root->RootCalls, 1);
    EXPECT_EQ(Child->RootCalls, 0);
    EXPECT_EQ(Child->PartCalls, 0);
    EXPECT_EQ(Entry->Updates, 0);
}

TEST_F(ZRenderDrawAttachmentTest, InheritedPartHookLeavesMatrixUntouchedWithExplicitPose)
{
    ZGEOM* geom = MakeGeom<ZSTDOBJ>("default part hook");
    ZMatrix matrix;
    matrix.m0 = ZMat3x3(1, 2, 3, 4, 5, 6, 7, 8, 9);
    matrix.p0 = ZVector3(10.0f, 20.0f, 30.0f);
    const ZMatrix original = matrix;
    ZBone pose{};

    geom->CorrectOwnerDrawPartMatrix(matrix, Owner->BaseGeom(), &pose);

    EXPECT_EQ(matrix.m0, original.m0);
    EXPECT_EQ(matrix.p0, original.p0);
}

namespace
{
    struct AttachLifecycleCounts
    {
        uint32_t Created = 0;
        uint32_t Destroyed = 0;
        uint32_t Drawn = 0;
    };

    // Only the GPU boundary is replaced. Entry creation, attachment dispatch,
    // object ownership, command payloads and deferred deletion stay production code.
    class AttachLifecycleInstance final : public ZRenderObjectInstance
    {
    public:
        AttachLifecycleInstance(ZRenderObject* object, ZBaseGeom* base, AttachLifecycleCounts& counts)
            : ZRenderObjectInstance(object, base), Counts(counts) { ++Counts.Created; }
        ~AttachLifecycleInstance() override { ++Counts.Destroyed; }
        void Draw(ZRenderContext*) override { ++Counts.Drawn; }
    private:
        AttachLifecycleCounts& Counts;
    };

    class AttachLifecycleObject final : public ZRenderObject
    {
    public:
        AttachLifecycleObject(const ZPrimHandle& prim, ZRenderMaterialInstance* material,
                              AttachLifecycleCounts& counts)
            : ZRenderObject(prim, material), Counts(counts) {}
        ZRenderObjectInstance* CreateInstance(ZBaseGeom* base) override
        {
            return ZUniMemory::New<AttachLifecycleInstance>(this, base, Counts);
        }
    private:
        AttachLifecycleCounts& Counts;
    };

    class AttachLifecycleMaterial final : public ZRenderMaterialInstance
    {
    public:
        explicit AttachLifecycleMaterial(AttachLifecycleCounts& counts)
            : ZRenderMaterialInstance("attach lifecycle", nullptr, nullptr, 37u), Counts(counts)
        {
            m_lLayerMask = 1;
        }
        void Begin(ZRenderContext*) override {}
        void Draw(ZRenderObjectInstance** objects, uint32_t count, ZRenderContext* context) override
        {
            for (uint32_t i = 0; i < count; ++i) objects[i]->Draw(context);
        }
        void End() override {}
        ZRenderObject* CreateRenderObject(const ZPrimHandle& prim) override
        {
            return ZUniMemory::New<AttachLifecycleObject>(prim, this, Counts);
        }
        void FreeRenderObject(ZRenderObject* object) override { ZUniMemory::Delete(object); }
    private:
        AttachLifecycleCounts& Counts;
    };

    class AttachLifecycleMaterialBuffer final : public ZRenderMaterialBuffer
    {
    public:
        ZRenderMaterialInstance* GetMaterialInstance(uint32_t id) override
        {
            return Material && id == Material->m_lMaterialId ? Material : nullptr;
        }
        uint32_t CreateMaterialInstanceSprite(uint32_t, uint32_t, uint32_t) override { return 0; }
        uint32_t GetTextureFromMaterial(uint32_t, const char*) override { return 0; }
        uint32_t GetAllTexturesFromMaterial(uint32_t, uint32_t*, uint32_t) override { return 0; }
        uint32_t GetTextureAnimData(uint32_t) override { return 0; }
        AttachLifecycleMaterial* Material = nullptr;
    };

    class AttachLifecycleWindow final : public ZRender
    {
    public:
        AttachLifecycleWindow() : ZRender(0, nullptr) {}
        void Flip() override { ADD_FAILURE(); }
        void DrawMouse(int) override { ADD_FAILURE(); }
    };

    struct AttachLifecycleMemory
    {
        ZSysMem SysMem;
        // The real readout registers itself but leaves its bookkeeping uninitialized.
        alignas(ZMemReadOut) unsigned char ReadoutStorage[sizeof(ZMemReadOut)]{};
        ZMemReadOut* Readout{znew_placement(reinterpret_cast<ZMemReadOut*>(ReadoutStorage))};

        ~AttachLifecycleMemory()
        {
            SysMem.RemoveDebugHandler(Readout);
            Readout->~ZMemReadOut();
        }
    };

    class ZRenderEntryGeomAttachLifecycleTest : public Tests::EngineFixture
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
            PreviousMaterialBuffer = ZRenderMaterialBuffer::g_pMaterialBufferInstance;
            for (uint32_t i = 0; i < 3; ++i) PreviousHandles[i] = g_apPrimHandleToPointerTable[i + 1];
            ASSERT_FALSE(ISysMem::Exists());
            ASSERT_FALSE(ZMemReadOut::Exists());
            // The process-wide string pool must retain its fallback-allocator ownership.
            (void)ZStringMemoryManager::Instance();
            // More than four entry instances use AllocateMemory's real memory-color path.
            // Keep its services installed for every allocation and matching teardown.
            Memory = znew_placement(reinterpret_cast<AttachLifecycleMemory*>(MemoryStorage));
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 8, 32768, 4096, 8192);
            Window = ZUniMemory::New<AttachLifecycleWindow>();
            Draw = ZUniMemory::New<AttachedDrawProbe>();
            Window->m_pRenderDraw = Draw;
            Material = ZUniMemory::New<AttachLifecycleMaterial>(Counts);
            Buffer = ZUniMemory::New<AttachLifecycleMaterialBuffer>();
            Buffer->Material = Material;

            Header.lType = EPrimType::PTOBJECTHEADER;
            Header.lNumObjects = 1;
            Header.lObjectTable = 2;
            Mesh.lType = EPrimType::PTMESH;
            Mesh.lSubType = SPrimObject::SUBTYPE_STANDARD;
            Mesh.lMaterialId = Material->m_lMaterialId;
            Mesh.lLODMask = 1;
            Mesh.lDrawDestination = 1;
            g_apPrimHandleToPointerTable[1] = &Header;
            g_apPrimHandleToPointerTable[2] = Objects;
            g_apPrimHandleToPointerTable[3] = &Mesh;
            Receiver = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            Receiver->m_lPrim = 1;
            Entry = ZUniMemory::New<ZRenderEntryGeom>(ZRenderEntryGeomCreateInfo{nullptr, nullptr, 1});
            Entry->m_pBaseGeom = Receiver;
            Receiver->m_lDrawId = 1;
            Draw->m_apRenderEntryLookup[1] = Entry;
            Normal.lLODMask = Mirror.lLODMask = 1;
            Normal.vObserver[2] = 5.0f;
            Mirror.vObserver[0] = 10.0f;
            Mirror.bMirror = true;
            Commands.m_Buffer = Commands.m_pCurrent = CommandStorage;
            Commands.m_pBufferEnd = CommandStorage + sizeof(CommandStorage);
        }

        void TearDown() override
        {
            if (!Memory) return;
            ZUniMemory::Delete(Entry);
            Receiver->m_lDrawId = 0;
            Draw->m_apRenderEntryLookup[1] = nullptr;
            Draw->m_DecalMarks.RemoveAllDecals();
            Draw->CleanupUnused();
            EXPECT_EQ(Counts.Destroyed, Counts.Created);
            EXPECT_EQ(Draw->m_RenderEntryInstances.Count(), 0u);
            EXPECT_EQ(Draw->m_lToBeDeletedCount, 0u);
            Window->m_pRenderDraw = nullptr;
            ZUniMemory::Delete(Draw);
            ZUniMemory::Delete(Window);
            Receiver->~ZBaseGeom();
            ZUniMemory::Delete(Buffer);
            ZUniMemory::Delete(Material);
            ZRenderMaterialBuffer::g_pMaterialBufferInstance = PreviousMaterialBuffer;
            for (uint32_t i = 0; i < 3; ++i) g_apPrimHandleToPointerTable[i + 1] = PreviousHandles[i];
            EngineFixture::TearDown();
            Memory->~AttachLifecycleMemory();
            Memory = nullptr;
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        void AttachDecals(uint32_t count)
        {
            const float position[3] = {0, 0, 0};
            const float direction[3] = {0, 0, 1};
            const float textureSize[4] = {1, 1, 1, 1};
            auto* mark = Draw->m_DecalMarks.Add(position, direction, 1, 1, 1, textureSize, false, 0);
            ASSERT_NE(mark, nullptr);
            // Start at the already-clipped mesh boundary; no collision query or GPU is needed.
            for (uint32_t i = 0; i < count; ++i)
            {
                auto* mesh = ZUniMemory::New<ZPrimAccessOldMeshD3D>(ZPrimHandle{3});
                mesh->Allocate(1, 3);
                if (!Draw->m_DecalMarks.RegisterDecalMesh(mark, Receiver, mesh))
                {
                    mesh->Destroy();
                    FAIL() << "Could not register decal " << i;
                }
            }
            ASSERT_NE(Entry->m_lControl & ZRenderEntry::RE_ATTACH_UPDATE, 0u);
        }

        ZCmdList::ZCmd* QueueView()
        {
            auto* command = Commands.Current();
            *command = {};
            command->m_lType = ZCmdList::CMD_OBJECT_DRAW;
            command->m_pCmdList = &Commands;
            command->m_pRenderEntryGeom = Entry;
            Commands.NextCommand();
            Entry->AddToDrawChain(command, 1, 1, 1, 1, false);
            return command;
        }

        ZRenderObjectInstance** Payload(ZCmdList::ZCmd* command)
        {
            return reinterpret_cast<ZRenderObjectInstance**>(command + 1);
        }

        alignas(AttachLifecycleMemory) unsigned char MemoryStorage[sizeof(AttachLifecycleMemory)]{};
        AttachLifecycleMemory* Memory = nullptr;
        AttachLifecycleCounts Counts;
        AttachedDrawProbe* Draw = nullptr;
        AttachLifecycleWindow* Window = nullptr;
        AttachLifecycleMaterial* Material = nullptr;
        AttachLifecycleMaterialBuffer* Buffer = nullptr;
        ZRenderEntryGeom* Entry = nullptr;
        ZBaseGeom* Receiver = nullptr;
        SPrimObjectHeader Header{};
        SPrimMesh Mesh{};
        uint32_t Objects[1]{3};
        SRenderEntryNotifyInfo Normal{}, Mirror{};
        ZCmdList Commands{};
        alignas(ZCmdList::ZCmd) char CommandStorage[4096]{};
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZRenderMaterialBuffer* PreviousMaterialBuffer = nullptr;
        void* PreviousHandles[3]{};
    };
}

TEST_F(ZRenderEntryGeomAttachLifecycleTest, NotifyConsumesAttachUpdateAndPreservesReuseAndOtherFlags)
{
    ASSERT_NO_FATAL_FAILURE(AttachDecals(1));
    const uint16_t preserved = ZRenderEntry::RE_ADDTOREUSE | ZRenderEntry::RE_NOTIFIED |
                               ZRenderEntry::RE_HASMOVED;
    Entry->m_lControl |= preserved;

    Entry->Notify(&Normal);

    EXPECT_EQ(Entry->m_lControl, preserved | ZRenderEntry::RE_NEEDUPDATE);
    ASSERT_EQ(Entry->m_lNumRenderEntryInstances, 2u);
    EXPECT_EQ(Entry->m_pRenderEntryInstances[0]->lTransparencyMask & 1, 0u);
    EXPECT_EQ(Entry->m_pRenderEntryInstances[1]->lTransparencyMask & 1, 1u);
    EXPECT_EQ(Counts.Created, 2u);
    EXPECT_EQ(Draw->m_lToBeDeletedCount, 0u);
}

TEST_F(ZRenderEntryGeomAttachLifecycleTest, RepeatedViewsKeep61DecalsAndQueuedInstancesAlive)
{
    ASSERT_NO_FATAL_FAILURE(AttachDecals(61));
    Entry->Notify(&Normal);
    ASSERT_EQ(Entry->m_lNumRenderEntryInstances, 62u);
    SRenderEntryInstance* original[62];
    for (uint32_t i = 0; i < 62; ++i) original[i] = Entry->m_pRenderEntryInstances[i];
    auto* normalCommand = QueueView();
    ASSERT_EQ(normalCommand->m_lNrObjects, 62u);

    // The old pending bit rebuilt 61 instances per notification. Eighteen more
    // views exceed the 512 deferred-deletion slots while the first command waits.
    for (uint32_t view = 0; view < 18; ++view)
        Entry->Notify(view & 1 ? &Normal : &Mirror);
    auto* mirrorCommand = QueueView();

    EXPECT_EQ(Counts.Created, 62u);
    EXPECT_EQ(Draw->m_lToBeDeletedCount, 0u);
    ASSERT_EQ(Counts.Destroyed, 0u); // Do not dereference freed command payloads on regression.
    ASSERT_EQ(Entry->m_lNumRenderEntryInstances, 62u);
    ASSERT_EQ(mirrorCommand->m_lNrObjects, 62u);
    EXPECT_EQ(Draw->m_RenderEntryInstances.Count(), 62u);
    for (uint32_t i = 0; i < 62; ++i)
    {
        EXPECT_EQ(Entry->m_pRenderEntryInstances[i], original[i]);
        EXPECT_EQ(Payload(normalCommand)[i], original[i]->pRenderObjectInstance);
        EXPECT_EQ(Payload(mirrorCommand)[i], Payload(normalCommand)[i]);
        EXPECT_EQ(Payload(normalCommand)[i]->m_pRenderEntry, Entry);
        EXPECT_EQ(Payload(normalCommand)[i]->m_pBaseGeom, Receiver);
    }
    Material->Draw(Payload(normalCommand), normalCommand->m_lNrObjects, nullptr);
    Material->Draw(Payload(mirrorCommand), mirrorCommand->m_lNrObjects, nullptr);
    EXPECT_EQ(Counts.Drawn, 124u);
}

TEST_F(ZRenderEntryGeomAttachLifecycleTest, NewDirtyNotificationRearmsOnceAndDefersQueuedInstanceDeletion)
{
    ASSERT_NO_FATAL_FAILURE(AttachDecals(1));
    Entry->Notify(&Normal);
    auto* queued = QueueView();
    ASSERT_EQ(queued->m_lNrObjects, 2u);
    auto* base = Payload(queued)[0];
    auto* attached = Payload(queued)[1];

    Draw->m_DecalMarks.RecreateObjects(Receiver);
    Draw->m_DecalMarks.RecreateObjects(Receiver); // Coalesce dirty notifications before a view.
    ASSERT_NE(Entry->m_lControl & ZRenderEntry::RE_ATTACH_UPDATE, 0u);
    Entry->Notify(&Mirror);

    EXPECT_EQ(Entry->m_lControl & ZRenderEntry::RE_ATTACH_UPDATE, 0u);
    ASSERT_EQ(Entry->m_lNumRenderEntryInstances, 2u);
    auto* replacement = Entry->m_pRenderEntryInstances[1]->pRenderObjectInstance;
    EXPECT_NE(replacement, attached);
    EXPECT_EQ(Entry->m_pRenderEntryInstances[0]->pRenderObjectInstance, base);
    ASSERT_EQ(Draw->m_lToBeDeletedCount, 1u);
    EXPECT_EQ(Draw->m_apToBeDeleted[0], attached);
    EXPECT_EQ(Counts.Created, 3u);
    ASSERT_EQ(Counts.Destroyed, 0u);

    for (uint32_t view = 0; view < 18; ++view)
        Entry->Notify(view & 1 ? &Normal : &Mirror);
    EXPECT_EQ(Counts.Created, 3u);
    EXPECT_EQ(Draw->m_lToBeDeletedCount, 1u);
    EXPECT_EQ(Entry->m_pRenderEntryInstances[1]->pRenderObjectInstance, replacement);
    ASSERT_EQ(Counts.Destroyed, 0u);
    Material->Draw(Payload(queued), queued->m_lNrObjects, nullptr);
    EXPECT_EQ(Counts.Drawn, 2u);

    // Only after the queued command has been consumed may deferred cleanup run.
    Draw->CleanupUnused();
    ASSERT_EQ(Counts.Destroyed, 1u);
    EXPECT_EQ(Draw->m_lToBeDeletedCount, 0u);
    EXPECT_EQ(Draw->m_RenderEntryInstances.Count(), 2u);
    EXPECT_EQ(replacement->m_pRenderEntry, Entry);
    EXPECT_EQ(base->m_pRenderEntry, Entry);
}
