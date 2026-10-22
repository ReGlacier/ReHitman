#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/GeomControlMasks.h>
#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZBaseGeomRoomList.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>

namespace
{
    using namespace Glacier;

    class AssignmentRoom final : public ZROOM
    {
    public:
        using ZROOM::ZROOM;

        bool AddDynamicGeomToRoom(ZBaseGeom* geom) override
        {
            ++Adds;
            Added = geom;
            return true;
        }

        void RemoveDynamicGeomFromRoom(ZBaseGeom* geom) override
        {
            ++Removes;
            Removed = geom;
        }

        uint32_t Adds = 0;
        uint32_t Removes = 0;
        ZBaseGeom* Added = nullptr;
        ZBaseGeom* Removed = nullptr;
    };

    class AssignmentCollision final : public ZCollisionWintel
    {
    public:
        AssignmentCollision() : ZCollisionWintel(false) {}

        uint32_t GetInnerRoomsLst(ZROOM** begin, ZROOM** end,
            const float* matrix, const float* center, const float* size,
            bool includeBackdrop) override
        {
            ++Queries;
            EXPECT_EQ(end - begin, 128);
            EXPECT_FALSE(includeBackdrop);
            Matrix = ZMat3x3(matrix);
            Center = ZVector3(center);
            Size = ZVector3(size);
            // No collision result: exercise auto dispatch without exits or draw trees.
            return 0;
        }

        uint32_t Queries = 0;
        ZMat3x3 Matrix = ZMat3x3().Reset();
        ZVector3 Center{0.0f};
        ZVector3 Size{0.0f};
    };

    class ZBaseGeomAssignToRoomsTest : public Tests::EngineFixture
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
            PreviousCollision = ZCollisionBase::s_pCollisionBase;
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 32768, 4096, 8192);
            Collision = ZUniMemory::New<AssignmentCollision>();
            ZCollisionBase::s_pCollisionBase = Collision;

            ASSERT_NE(ZGROUP::m_Id, 0u);
            ASSERT_NE(ZROOM::m_Id, 0u);
            Subject = MakeGroup<ZGROUP>("assignment geometry");
            ASSERT_NE(Subject, nullptr);
            Base = Subject->BaseGeom();
            Base->m_lControl = ZCDYNAMIC;
            Base->m_vCen = ZVector3(1.0f, 2.0f, 3.0f);
            Base->m_vSize = ZVector3(4.0f, 5.0f, 6.0f);
        }

        void TearDown() override
        {
            // Keep every room alive until all dynamic room lists have been released.
            for (uint32_t i = 0; i < NumGeoms; ++i)
            {
                auto* base = Geoms[i]->BaseGeom();
                if (base->m_lControl & ZCDYNAMIC)
                    base->FreeRoomList();
                base->m_lControl &= ~ZCDYNAMIC;
                base->m_pParent = nullptr;
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
            }
            while (NumGeoms)
            {
                auto* geom = Geoms[--NumGeoms];
                auto* base = geom->BaseGeom();
                // These extras use ZUniMemory, not the buffer's extra-geometry pool.
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Collision);
            ZCollisionBase::s_pCollisionBase = PreviousCollision;
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousEventLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T>
        T* MakeGroup(const char* name)
        {
            auto* base = znew_placement(Buffer().AllocBaseGeom());
            EXPECT_NE(base, nullptr);
            if (!base)
                return nullptr;
            auto* geom = ZUniMemory::New<T>(name, base);
            // ZGROUP's constructor does not initialize its child-list fields.
            geom->m_pGroupFirst = geom->m_pGroupLast = nullptr;
            geom->m_NrAttachGeom = 0;
            geom->m_LightList = 0;
            base->m_lControl = 0;
            base->m_vPos = ZVector3(0.0f);
            Geoms[NumGeoms++] = geom;
            return geom;
        }

        void ExpectOnlyRoom(AssignmentRoom* room)
        {
            auto* rooms = Base->GetRoomListPtr();
            ASSERT_NE(rooms, nullptr);
            ASSERT_EQ(rooms->Count(), 1u);
            EXPECT_EQ(rooms->GetRoomNr(0), room);
            EXPECT_EQ(room->Adds, 1u);
            EXPECT_EQ(room->Added, Base);
            EXPECT_EQ(Collision->Queries, 0u);
        }

        ZGeomBuffer& Buffer() { return *EngineData().m_pGeomBuffer; }

        ZGROUP* Subject = nullptr;
        ZBaseGeom* Base = nullptr;
        AssignmentCollision* Collision = nullptr;
        ZGROUP* Geoms[16]{};
        uint32_t NumGeoms = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousEventLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZCollisionBase* PreviousCollision = nullptr;
    };
}

TEST_F(ZBaseGeomAssignToRoomsTest, AscendsOrdinaryGroupsToFirstActualRoom)
{
    auto* room = MakeGroup<AssignmentRoom>("ancestor room");
    auto* outer = MakeGroup<ZGROUP>("outer ordinary group");
    auto* inner = MakeGroup<ZGROUP>("inner ordinary group");
    ASSERT_NE(room, nullptr);
    ASSERT_NE(outer, nullptr);
    ASSERT_NE(inner, nullptr);
    ASSERT_TRUE(room->BaseGeom()->IsDerivedFrom<ZROOM>());
    ASSERT_FALSE(inner->BaseGeom()->IsDerivedFrom<ZROOM>());
    Base->m_pParent = inner->BaseGeom();
    inner->BaseGeom()->m_pParent = outer->BaseGeom();
    outer->BaseGeom()->m_pParent = room->BaseGeom();

    Base->AssignToRooms();

    ExpectOnlyRoom(room);
}

TEST_F(ZBaseGeomAssignToRoomsTest, AssignsImmediateRoom)
{
    auto* room = MakeGroup<AssignmentRoom>("immediate room");
    ASSERT_NE(room, nullptr);
    Base->m_pParent = room->BaseGeom();

    Base->AssignToRooms();

    ExpectOnlyRoom(room);
}

TEST_F(ZBaseGeomAssignToRoomsTest, StopsAtNearestNestedRoom)
{
    auto* outer = MakeGroup<AssignmentRoom>("outer room");
    auto* nearest = MakeGroup<AssignmentRoom>("nearest room");
    auto* group = MakeGroup<ZGROUP>("ordinary group below nested room");
    ASSERT_NE(outer, nullptr);
    ASSERT_NE(nearest, nullptr);
    ASSERT_NE(group, nullptr);
    Base->m_pParent = group->BaseGeom();
    group->BaseGeom()->m_pParent = nearest->BaseGeom();
    nearest->BaseGeom()->m_pParent = outer->BaseGeom();

    Base->AssignToRooms();

    ExpectOnlyRoom(nearest);
    EXPECT_EQ(outer->Adds, 0u);
}

TEST_F(ZBaseGeomAssignToRoomsTest, RoomlessParentChainDoesNotAllocateRoomListOrWarn)
{
    auto* outer = MakeGroup<ZGROUP>("roomless root group");
    auto* inner = MakeGroup<ZGROUP>("roomless inner group");
    ASSERT_NE(outer, nullptr);
    ASSERT_NE(inner, nullptr);
    Base->m_pParent = inner->BaseGeom();
    inner->BaseGeom()->m_pParent = outer->BaseGeom();

    testing::internal::CaptureStdout();
    EXPECT_NO_THROW(Base->AssignToRooms());
    EXPECT_TRUE(testing::internal::GetCapturedStdout().empty());

    EXPECT_EQ(Base->GetRoomListPtr(), nullptr);
    EXPECT_EQ(Buffer().m_lNrRoomLists, 0u);
    EXPECT_EQ(Collision->Queries, 0u);
}

TEST_F(ZBaseGeomAssignToRoomsTest, ParentlessGeometryDoesNotAllocateRoomListOrWarn)
{
    testing::internal::CaptureStdout();
    EXPECT_NO_THROW(Base->AssignToRooms());
    EXPECT_TRUE(testing::internal::GetCapturedStdout().empty());

    EXPECT_EQ(Base->GetRoomListPtr(), nullptr);
    EXPECT_EQ(Buffer().m_lNrRoomLists, 0u);
    EXPECT_EQ(Collision->Queries, 0u);
}

TEST_F(ZBaseGeomAssignToRoomsTest, AutomaticBitQueriesCollisionWithoutAParent)
{
    Base->m_lControl = ZCDYNAMIC | ZCROOMASSIGN;

    Base->AssignToRooms();

    EXPECT_EQ(Collision->Queries, 1u);
    EXPECT_EQ(Collision->Matrix, ZMat3x3().Reset());
    EXPECT_EQ(Collision->Center, Base->m_vCen);
    EXPECT_EQ(Collision->Size, Base->m_vSize);
    EXPECT_EQ(Base->GetRoomListPtr(), nullptr);
    EXPECT_EQ(Buffer().m_lNrRoomLists, 0u);
}

TEST_F(ZBaseGeomAssignToRoomsTest, LiveTrashCanControlQueriesCollisionInsteadOfCastingOrdinaryParent)
{
    auto* room = MakeGroup<AssignmentRoom>("ancestor room not selected automatically");
    auto* group = MakeGroup<ZGROUP>("ordinary trash can parent");
    ASSERT_NE(room, nullptr);
    ASSERT_NE(group, nullptr);
    Base->SetName("Fun!So06A_TrashCanA_00");
    Base->m_lControl = 0x0904C082u;
    ASSERT_NE(Base->Control() & ZCDYNAMIC, 0u);
    ASSERT_NE(Base->Control() & ZCROOMASSIGN, 0u);
    ASSERT_EQ(Base->Control() & ZCINACTIVE, 0u);
    Base->m_pParent = group->BaseGeom();
    group->BaseGeom()->m_pParent = room->BaseGeom();
    Base->m_vPos = ZVector3(10.0f, 20.0f, 30.0f);
    group->BaseGeom()->m_vPos = ZVector3(100.0f, 200.0f, 300.0f);

    Base->AssignToRooms();

    EXPECT_EQ(Collision->Queries, 1u);
    EXPECT_EQ(Collision->Center, ZVector3(111.0f, 222.0f, 333.0f));
    EXPECT_EQ(Collision->Size, Base->m_vSize);
    EXPECT_EQ(room->Adds, 0u);
    EXPECT_EQ(Base->GetRoomListPtr(), nullptr);
    EXPECT_EQ(Buffer().m_lNrRoomLists, 0u);
}

TEST_F(ZBaseGeomAssignToRoomsTest, InactiveAloneDoesNotDispatchToAutomaticAssignment)
{
    auto* room = MakeGroup<AssignmentRoom>("inactive geometry parent room");
    ASSERT_NE(room, nullptr);
    Base->m_pParent = room->BaseGeom();
    Base->m_lControl = ZCDYNAMIC | ZCINACTIVE;

    EXPECT_NO_THROW(Base->AssignToRooms());

    EXPECT_EQ(Collision->Queries, 0u);
    // AddToRoomList suppresses inactive geometry even on the parent-room path.
    EXPECT_EQ(room->Adds, 0u);
    EXPECT_EQ(Base->GetRoomListPtr(), nullptr);
    EXPECT_EQ(Buffer().m_lNrRoomLists, 0u);
}

TEST_F(ZBaseGeomAssignToRoomsTest, AutomaticInactiveSkipsCollisionAndFreesExistingRoomList)
{
    auto* room = MakeGroup<AssignmentRoom>("previously assigned room");
    ASSERT_NE(room, nullptr);
    Base->m_pParent = room->BaseGeom();
    Base->AddToRoomList(room);
    ASSERT_NE(Base->GetRoomListPtr(), nullptr);
    ASSERT_EQ(room->Adds, 1u);
    Base->m_lControl = ZCDYNAMIC | ZCROOMASSIGN | ZCINACTIVE;

    Base->AssignToRooms();

    EXPECT_EQ(Collision->Queries, 0u);
    EXPECT_EQ(room->Adds, 1u);
    EXPECT_EQ(room->Removes, 1u);
    EXPECT_EQ(room->Removed, Base);
    EXPECT_EQ(Base->GetRoomListPtr(), nullptr);
    EXPECT_EQ(Buffer().m_lNrRoomLists, 0u);
}

TEST_F(ZBaseGeomAssignToRoomsTest, WeaponFlashRejectsCorruptParentPositionBeforeRoomQuery)
{
    auto* flash = MakeGroup<ZGROUP>("WeaponFlash_Default_01");
    auto* room = MakeGroup<AssignmentRoom>("Hitman_HideOut_large");
    ASSERT_NE(flash, nullptr);
    ASSERT_NE(room, nullptr);
    Base->SetName("Omni01");
    Base->m_lControl = 0x0904C080u;
    Base->m_vCen.Reset();
    Base->m_vPos.Reset();
    Base->m_pParent = flash->BaseGeom();
    flash->BaseGeom()->m_pParent = room->BaseGeom();

    // PID17400 dump: the clone already received this position from FireRound.
    // A valid local center must not hide a corrupt ancestor placement.
    flash->BaseGeom()->m_vPos = ZVector3(5930225664.0f, -5930222592.0f, -5930227200.0f);
    EXPECT_THROW(Base->AutoAssignToRooms(), std::runtime_error);
    EXPECT_EQ(Collision->Queries, 0u);
    EXPECT_EQ(Base->GetRoomListPtr(), nullptr);

    // With a valid placement the same child/control reaches the collision query.
    flash->BaseGeom()->m_vPos = ZVector3(10.0f, 20.0f, 30.0f);
    EXPECT_NO_THROW(Base->AutoAssignToRooms());
    EXPECT_EQ(Collision->Queries, 1u);
    EXPECT_EQ(Collision->Center, ZVector3(10.0f, 20.0f, 30.0f));
    EXPECT_EQ(Base->m_vCen, ZVector3(0.0f));
    EXPECT_EQ(Buffer().m_lNrRoomLists, 0u);
}

TEST_F(ZBaseGeomAssignToRoomsTest, RequiresDynamicBeforeEitherDispatchPath)
{
    auto* room = MakeGroup<AssignmentRoom>("non-dynamic geometry parent room");
    ASSERT_NE(room, nullptr);
    Base->m_pParent = room->BaseGeom();
    Base->m_lControl = 0;
    EXPECT_THROW(Base->AssignToRooms(), std::runtime_error);

    Base->m_lControl = ZCROOMASSIGN;
    EXPECT_THROW(Base->AssignToRooms(), std::runtime_error);

    EXPECT_EQ(Collision->Queries, 0u);
    EXPECT_EQ(room->Adds, 0u);
    EXPECT_EQ(Base->GetRoomListPtr(), nullptr);
    EXPECT_EQ(Buffer().m_lNrRoomLists, 0u);
}
