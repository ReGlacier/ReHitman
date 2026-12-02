#include <Tests/EngineFixture.h>

#include <BloodMoney/Game/Doors/CDoor.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZBaseGeomRoomList.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Geom/ZSPOTLIGHT.h>
#include <Glacier/Physics/STreeGetDynamic.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/Physics/eGlobalTreeType.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/CQuadtree.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZUniMemory.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <initializer_list>
#include <stdexcept>
#include <type_traits>

namespace
{
    using namespace Glacier;

    class DynamicBoxGatherTest : public Tests::EngineFixture
    {
    protected:
        static constexpr uint32_t QueryMask = 0x12u;
        static constexpr uint32_t MaxBases = 1100;

        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            PreviousCollision = ZCollisionBase::s_pCollisionBase;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * MaxBases, 0x40000, 8192, 16384);
            Collision = ZUniMemory::New<ZCollisionWintel>(false);
            ZCollisionBase::s_pCollisionBase = Collision;
            Root = MakeGeom<ZROOM>("dynamic box gather root");
            Root->m_bDynamicContainer = true;
            Root->m_pDynamicTree = ZUniMemory::New<CQuadtree>(16);
            EngineData().m_pRoot = Root;
            Matrix.Reset();
        }

        void TearDown() override
        {
            if (Root)
            {
                // AddCandidate keeps every wrapper at depth zero, including duplicates.
                auto* tree = Root->m_pDynamicTree;
                while (auto* object = tree->m_pRoot->m_tObjectList.GetHead())
                    tree->Delete(static_cast<CQuadtreeObj*>(object));
            }
            for (uint32_t i = 0; i < BaseCount; ++i)
            {
                auto* base = Bases[i];
                if (auto* rooms = base->GetRoomListPtr())
                {
                    rooms->Clear();
                    ZGeomBuffer::Instance().FreeRoomList(rooms);
                    base->SetRoomList(nullptr);
                }
                if (base->IsDerivedFrom<ZGROUP>())
                    InitChildren(static_cast<ZGROUP*>(base->GetGeom()));
                base->SetParent(nullptr);
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lControl = 0;
            }
            EngineData().m_pRoot = nullptr;
            while (BaseCount)
            {
                auto* base = Bases[--BaseCount];
                if (auto* geom = base->GetGeom())
                    geom->Delete();
                else
                    base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Collision);
            ZCollisionBase::s_pCollisionBase = PreviousCollision;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        static void InitChildren(ZGROUP* group)
        {
            group->m_pGroupFirst = group->m_pGroupLast = nullptr;
            group->m_NrAttachGeom = 0;
            group->m_LightList = 0;
        }

        void Track(ZBaseGeom* base, ZGROUP* parent)
        {
            if (!base || BaseCount == MaxBases)
                throw std::runtime_error("DynamicBoxGather fixture allocation failed");
            Bases[BaseCount++] = base;
            base->m_lControl = QueryMask;
            base->m_vCen = ZVector3(0.0f);
            base->m_vPos = ZVector3(0.0f);
            base->m_vSize = ZVector3(1.0f);
            if (parent)
            {
                base->SetParent(parent->BaseGeom());
                base->SetPrev(parent->m_pGroupLast);
                if (parent->m_pGroupLast)
                    parent->m_pGroupLast->SetNext(base);
                else
                    parent->m_pGroupFirst = base;
                parent->m_pGroupLast = base;
                ++parent->m_NrAttachGeom;
            }
        }

        template <typename T>
        T* MakeGeom(const char* name, ZGROUP* parent = nullptr)
        {
            // Exercise the registered engine factory, including the captured spotlight type.
            auto* base = ZGeomBuffer::Instance().AllocGeom(name, T::m_TypeId, nullptr);
            Track(base, parent);
            auto* geom = static_cast<T*>(base->GetGeom());
            if constexpr (std::is_base_of_v<ZGROUP, T>)
                InitChildren(geom);
            return geom;
        }

        ZBaseGeom* MakeLeaf(ZGROUP* parent = nullptr)
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            Track(base, parent);
            return base;
        }

        void AddCandidate(ZBaseGeom* base)
        {
            AddCandidateRef(base->GetRef());
        }

        void AddCandidateRef(uint32_t ref)
        {
            // Deliberately broad bounds: recursive children are not spatially pruned
            // by the callback; only bExact may subsequently reject their OBBs.
            Root->m_pDynamicTree->AddMinMax(16384, 16384, 16384,
                49152, 49152, 49152, ref);
        }

        uint32_t Query(ZBaseGeom** begin, ZBaseGeom** end,
            eGlobalTreeType type = GT_Groups, uint32_t mask = QueryMask, bool exact = false)
        {
            return Collision->GetDynamicGeomsInBox(begin, end, type,
                Matrix, Center, Size, mask, exact);
        }

        uint32_t QueryRooms(ZBaseGeom** begin, ZBaseGeom** end, ZROOM** rooms,
            uint32_t count, eGlobalTreeType type = GT_Groups, bool exact = false)
        {
            return Collision->GetDynamicGeomsInBoxInRooms(begin, end, type,
                rooms, count, Matrix, Center, Size, QueryMask, exact);
        }

        void AssignRooms(ZBaseGeom* base, ZROOM* first, ZROOM* second = nullptr)
        {
            auto* rooms = ZGeomBuffer::Instance().AllocRoomList();
            if (!rooms)
                throw std::runtime_error("DynamicBoxGather room-list allocation failed");
            EXPECT_TRUE(rooms->Add(first));
            if (second)
                EXPECT_TRUE(rooms->Add(second));
            base->m_lControl |= ZCDYNAMIC;
            base->SetRoomList(rooms);
        }

        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        decltype(ZGeomEventList::m_pGeomEventListBuffers) PreviousLists {};
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZCollisionBase* PreviousCollision = nullptr;
        ZCollisionWintel* Collision = nullptr;
        ZROOM* Root = nullptr;
        ZBaseGeom* Bases[MaxBases] {};
        uint32_t BaseCount = 0;
        ZMat3x3 Matrix;
        ZVector3 Center { 0.0f };
        ZVector3 Size { 4.0f };
    };

    TEST_F(DynamicBoxGatherTest, CapturedSpotlightIsNotAGroupAndEachTreeTypeSelectsOnlyItsOwnObjects)
    {
        auto* group = MakeGeom<ZGROUP>("door blocking group");
        auto* light = MakeGeom<ZSPOTLIGHT>("Items!CameraFlash!Camera_Flashlight");
        auto* leaf = MakeLeaf();
        ASSERT_TRUE(light->IsDerivedFrom<ZSPOTLIGHT>());
        ASSERT_FALSE(light->IsDerivedFrom<ZGROUP>());
        EXPECT_STREQ(light->BaseGeom()->Name(), "Items!CameraFlash!Camera_Flashlight");
        AddCandidate(group->BaseGeom());
        AddCandidate(light->BaseGeom());
        AddCandidate(leaf);
        ZBaseGeom* output[4] {};
        ASSERT_EQ(Query(output, output + 4), 1u);
        EXPECT_EQ(output[0], group->BaseGeom());
        ASSERT_EQ(Query(output, output + 4, GT_Lights), 1u);
        EXPECT_EQ(output[0], light->BaseGeom());
        ASSERT_EQ(Query(output, output + 4, GT_StdObjs), 1u);
        EXPECT_EQ(output[0], leaf);
    }

    TEST_F(DynamicBoxGatherTest, MatchingGroupsStillVisitEveryChildInDepthFirstOrder)
    {
        auto* outer = MakeGeom<ZGROUP>("outer");
        auto* first = MakeGeom<ZGROUP>("first", outer);
        auto* nested = MakeGeom<ZGROUP>("nested", first);
        auto* last = MakeGeom<ZGROUP>("last", outer);
        AddCandidate(outer->BaseGeom());
        ZBaseGeom* output[5] {};
        ASSERT_EQ(Query(output, output + 5), 4u);
        EXPECT_EQ(output[0], outer->BaseGeom());
        EXPECT_EQ(output[1], first->BaseGeom());
        EXPECT_EQ(output[2], nested->BaseGeom());
        EXPECT_EQ(output[3], last->BaseGeom());
    }

    TEST_F(DynamicBoxGatherTest, NonmatchingGroupTypesRecurseThroughAllSiblingsToLeavesAndLights)
    {
        auto* outer = MakeGeom<ZGROUP>("outer");
        auto* first = MakeLeaf(outer);
        auto* nested = MakeGeom<ZGROUP>("nested", outer);
        auto* second = MakeLeaf(nested);
        auto* light = MakeGeom<ZSPOTLIGHT>("Items!CameraFlash!Camera_Flashlight", nested);
        auto* third = MakeLeaf(outer);
        AddCandidate(outer->BaseGeom());
        ZBaseGeom* output[4] {};
        ASSERT_EQ(Query(output, output + 4, GT_StdObjs), 3u);
        EXPECT_EQ(output[0], first);
        EXPECT_EQ(output[1], second);
        EXPECT_EQ(output[2], third);
        ASSERT_EQ(Query(output, output + 4, GT_Lights), 1u);
        EXPECT_EQ(output[0], light->BaseGeom());
    }

    TEST_F(DynamicBoxGatherTest, RecursionDoesNotCheckChildBoundsButExactQueryStillPrunes)
    {
        auto* group = MakeGeom<ZGROUP>("broadphase group");
        auto* distantLeaf = MakeLeaf(group);
        distantLeaf->m_vPos = ZVector3(1000.0f, 0.0f, 0.0f);
        auto* nearbyLeaf = MakeLeaf(group);
        AddCandidate(group->BaseGeom());
        ZBaseGeom* output[3] {};
        ASSERT_EQ(Query(output, output + 3, GT_StdObjs), 2u);
        EXPECT_EQ(output[0], distantLeaf);
        EXPECT_EQ(output[1], nearbyLeaf);
        ASSERT_EQ(Query(output, output + 3, GT_StdObjs, QueryMask, true), 1u);
        EXPECT_EQ(output[0], nearbyLeaf);
    }

    TEST_F(DynamicBoxGatherTest, MaskRequiresAnyMatchingBitAndAncestorMaskGatesRecursion)
    {
        auto* outer = MakeGeom<ZGROUP>("outer");
        auto* nested = MakeGeom<ZGROUP>("nested", outer);
        auto* leaf = MakeLeaf(nested);
        AddCandidate(outer->BaseGeom());
        ZBaseGeom* output[2] {};
        EXPECT_EQ(Query(output, output + 2, GT_StdObjs, 0), 0u);
        EXPECT_EQ(Query(output, output + 2, GT_StdObjs, 0x20u), 0u);
        ASSERT_EQ(Query(output, output + 2, GT_StdObjs, 0x2u), 1u);
        EXPECT_EQ(output[0], leaf);
        nested->BaseGeom()->m_lControl = 0x20u;
        EXPECT_EQ(Query(output, output + 2, GT_StdObjs), 0u);
        nested->BaseGeom()->m_lControl = QueryMask;
        outer->BaseGeom()->m_lControl = 0x20u;
        EXPECT_EQ(Query(output, output + 2, GT_StdObjs), 0u);
        outer->BaseGeom()->m_lControl = QueryMask;
        leaf->m_lControl = 0x20u;
        EXPECT_EQ(Query(output, output + 2, GT_StdObjs), 0u);
    }

    TEST_F(DynamicBoxGatherTest, DisabledRootsAncestorsAndLeavesAreRejectedForBothDisabledBits)
    {
        auto* outer = MakeGeom<ZGROUP>("outer");
        auto* nested = MakeGeom<ZGROUP>("nested", outer);
        auto* leaf = MakeLeaf(nested);
        AddCandidate(outer->BaseGeom());
        ZBaseGeom* output[2] {};
        for (uint32_t disabled : { 0x400u, 0x800u })
        {
            for (auto* base : { outer->BaseGeom(), nested->BaseGeom(), leaf })
            {
                base->m_lControl |= disabled;
                EXPECT_EQ(Query(output, output + 2, GT_StdObjs), 0u);
                EXPECT_EQ(base->Control() & ZCTEMPDRAW, 0u);
                base->m_lControl &= ~disabled;
                EXPECT_EQ(Query(output, output + 2, GT_StdObjs), 1u);
            }
        }
    }

    TEST_F(DynamicBoxGatherTest, RepeatedQueriesClearCandidateMarksAndPreserveOtherControlBits)
    {
        auto* group = MakeGeom<ZGROUP>("repeat candidate");
        auto* leaf = MakeLeaf(group);
        group->BaseGeom()->m_lControl |= 0x80u;
        leaf->m_lControl |= 0x100u;
        AddCandidate(group->BaseGeom());
        AddCandidate(group->BaseGeom());
        ZBaseGeom* output[3] {};
        for (int i = 0; i < 3; ++i)
        {
            ASSERT_EQ(Query(output, output + 3, GT_StdObjs), 1u);
            EXPECT_EQ(output[0], leaf);
            EXPECT_EQ(group->BaseGeom()->Control(), QueryMask | 0x80u);
            EXPECT_EQ(leaf->Control(), QueryMask | 0x100u);
        }
    }

    TEST_F(DynamicBoxGatherTest, MissingAndAlreadyMarkedCandidatesAreIgnoredWithoutClearingExternalMarks)
    {
        auto* marked = MakeGeom<ZGROUP>("already marked");
        auto* valid = MakeGeom<ZGROUP>("valid");
        marked->BaseGeom()->m_lControl |= ZCTEMPDRAW;
        AddCandidateRef(0);
        AddCandidate(marked->BaseGeom());
        AddCandidate(valid->BaseGeom());
        ZBaseGeom* output[3] {};
        ASSERT_EQ(Query(output, output + 3), 1u);
        EXPECT_EQ(output[0], valid->BaseGeom());
        EXPECT_NE(marked->BaseGeom()->Control() & ZCTEMPDRAW, 0u);
        EXPECT_EQ(valid->BaseGeom()->Control() & ZCTEMPDRAW, 0u);
    }

    TEST_F(DynamicBoxGatherTest, TemporaryMarkOnRecursiveChildDoesNotRejectOrClearThatChild)
    {
        auto* outer = MakeGeom<ZGROUP>("candidate");
        auto* child = MakeGeom<ZGROUP>("recursive child", outer);
        child->BaseGeom()->m_lControl |= ZCTEMPDRAW;
        AddCandidate(outer->BaseGeom());
        ZBaseGeom* output[3] {};
        ASSERT_EQ(Query(output, output + 3), 2u);
        EXPECT_EQ(output[0], outer->BaseGeom());
        EXPECT_EQ(output[1], child->BaseGeom());
        EXPECT_EQ(outer->BaseGeom()->Control() & ZCTEMPDRAW, 0u);
        EXPECT_NE(child->BaseGeom()->Control() & ZCTEMPDRAW, 0u);
    }

    TEST_F(DynamicBoxGatherTest, CapacityOnePreservesCanariesAndAllCandidateMarksAreCleared)
    {
        auto* outer = MakeGeom<ZGROUP>("candidate");
        auto* first = MakeLeaf(outer);
        MakeLeaf(outer);
        auto* other = MakeGeom<ZGROUP>("other candidate");
        MakeLeaf(other);
        AddCandidate(other->BaseGeom());
        AddCandidate(outer->BaseGeom());
        // Do not depend on the quadtree's candidate order; both output values are valid.
        ZBaseGeom* guarded[] { Root->BaseGeom(), nullptr, Root->BaseGeom() };
        for (int i = 0; i < 2; ++i)
        {
            ASSERT_EQ(Query(guarded + 1, guarded + 2, GT_StdObjs), 1u);
            EXPECT_TRUE(guarded[1] == first || guarded[1] == other->m_pGroupFirst);
            EXPECT_EQ(guarded[0], Root->BaseGeom());
            EXPECT_EQ(guarded[2], Root->BaseGeom());
            EXPECT_EQ(outer->BaseGeom()->Control() & ZCTEMPDRAW, 0u);
            EXPECT_EQ(other->BaseGeom()->Control() & ZCTEMPDRAW, 0u);
        }
    }

    TEST_F(DynamicBoxGatherTest, ZeroCapacityDoesNotWriteEvenWithExactPruningEnabled)
    {
        auto* group = MakeGeom<ZGROUP>("zero capacity candidate");
        MakeGeom<ZGROUP>("recursive child", group);
        AddCandidate(group->BaseGeom());
        ZBaseGeom* guarded[] { Root->BaseGeom(), Root->BaseGeom(), Root->BaseGeom() };
        for (bool exact : { false, true })
        {
            EXPECT_EQ(Query(guarded + 1, guarded + 1, GT_Groups, QueryMask, exact), 0u);

            for (auto* value : guarded)
                EXPECT_EQ(value, Root->BaseGeom());
            EXPECT_EQ(group->BaseGeom()->Control() & ZCTEMPDRAW, 0u);
        }
        ASSERT_EQ(Query(guarded, guarded + 3), 2u);
    }

    TEST_F(DynamicBoxGatherTest, RoomQueriesDeduplicateSharedCandidatesAndClearMarksBetweenQueries)
    {
        auto* first = MakeGeom<ZROOM>("first room");
        auto* second = MakeGeom<ZROOM>("second room");
        auto* group = MakeGeom<ZGROUP>("shared group");
        auto* leaf = MakeLeaf(group);
        AssignRooms(group->BaseGeom(), first, second);
        AddCandidate(group->BaseGeom());
        ZROOM* rooms[] { first, second, first };
        ZBaseGeom* output[4] {};
        for (bool exact : { false, true })
        {
            ASSERT_EQ(QueryRooms(output, output + 4, rooms, 3, GT_StdObjs, exact), 1u);
            EXPECT_EQ(output[0], leaf);
            EXPECT_EQ(group->BaseGeom()->Control() & ZCTEMPDRAW, 0u);
        }
        ASSERT_EQ(Query(output, output + 4, GT_StdObjs), 1u);
        EXPECT_EQ(output[0], leaf);
    }

    TEST_F(DynamicBoxGatherTest, RoomFilterRejectsMissingMembershipAndUsesTheSameRecursiveTypeFilter)
    {
        auto* wanted = MakeGeom<ZROOM>("wanted room");
        auto* other = MakeGeom<ZROOM>("other room");
        auto* accepted = MakeGeom<ZGROUP>("accepted group");
        auto* light = MakeGeom<ZSPOTLIGHT>("Items!CameraFlash!Camera_Flashlight", accepted);
        auto* rejected = MakeGeom<ZGROUP>("wrong room group");
        auto* missing = MakeGeom<ZGROUP>("no membership group");
        AssignRooms(accepted->BaseGeom(), wanted);
        AssignRooms(rejected->BaseGeom(), other);
        missing->BaseGeom()->m_lControl |= ZCDYNAMIC;
        AddCandidate(accepted->BaseGeom());
        AddCandidate(rejected->BaseGeom());
        AddCandidate(missing->BaseGeom());
        ZROOM* rooms[] { wanted };
        ZBaseGeom* output[4] {};
        ASSERT_EQ(QueryRooms(output, output + 4, rooms, 1), 1u);
        EXPECT_EQ(output[0], accepted->BaseGeom());
        ASSERT_EQ(QueryRooms(output, output + 4, rooms, 1, GT_Lights), 1u);
        EXPECT_EQ(output[0], light->BaseGeom());
        EXPECT_EQ(QueryRooms(output, output + 4, rooms, 0), 0u);
        EXPECT_EQ(rejected->BaseGeom()->Control() & ZCTEMPDRAW, 0u);
        EXPECT_EQ(missing->BaseGeom()->Control() & ZCTEMPDRAW, 0u);
    }

    TEST_F(DynamicBoxGatherTest, MoreThan1024CandidatesDoNotLeaveUntrackedTemporaryMarks)
    {
        constexpr uint32_t count = STreeGetDynamic::MAX_MARKED_GEOMS_NR + 1;
        ZBaseGeom* candidates[count] {};
        ZBaseGeom* output[count] {};
        for (uint32_t i = 0; i < count; ++i)
        {
            candidates[i] = MakeLeaf();
            AddCandidate(candidates[i]);
        }
        for (int repeat = 0; repeat < 2; ++repeat)
        {
            ASSERT_EQ(Query(output, output + count, GT_StdObjs), count);
            // Each unique candidate is returned, including the one beyond mark capacity.
            for (auto* candidate : candidates)
            {
                uint32_t occurrences = 0;
                for (auto* value : output)
                    occurrences += value == candidate;
                EXPECT_EQ(occurrences, 1u);
                EXPECT_EQ(candidate->Control(), QueryMask);
            }
        }
    }

    TEST_F(DynamicBoxGatherTest, RealDoorBlockingObjectAndCanCloseIgnoreCapturedSpotlightWithoutActorChildren)
    {
        auto* doorGeom = MakeGeom<ZGROUP>("M01 regression door");
        auto* group = MakeGeom<ZGROUP>("non actor blocking candidate");
        auto* light = MakeGeom<ZSPOTLIGHT>("Items!CameraFlash!Camera_Flashlight");
        AddCandidate(group->BaseGeom());
        AddCandidate(light->BaseGeom());
        Hitman::CDoor door;
        door.m_pBaseGeom = doorGeom;
        EXPECT_EQ(door.BlockingObject(1), nullptr);
        EXPECT_EQ(door.BlockingObject(-1), nullptr);
        EXPECT_TRUE(door.CanClose(nullptr));
        EXPECT_EQ(group->BaseGeom()->Control() & ZCTEMPDRAW, 0u);
        EXPECT_EQ(light->BaseGeom()->Control() & ZCTEMPDRAW, 0u);
        door.m_pBaseGeom = nullptr;
    }
}
