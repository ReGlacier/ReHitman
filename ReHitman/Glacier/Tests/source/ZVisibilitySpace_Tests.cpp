#include <Glacier/GameBase/ZVisibilitySpace.h>
#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/ZUniMemory.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

using namespace Glacier;

namespace
{
    class VisibilityCellTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            Previous = ZCheckVisible::m_pCheckVisible;
            PreviousMask = ZCheckVisible::m_CallbackWantedMask;
            PreviousEvents = ZEventBuffer::m_Instance;
            EngineFixture::SetUp();
            Events = ZUniMemory::New<ZEventBuffer>(0x400);
            Visibility = ZUniMemory::New<ZCheckVisible>();
            Visibility->InitBaseConRout(&ZCheckVisible::ZCheckVisible_Producer.m_Data);
        }
        void TearDown() override
        {
            ZUniMemory::Delete(Visibility);
            ZCheckVisible::m_pCheckVisible = Previous;
            ZCheckVisible::m_CallbackWantedMask = PreviousMask;
            ZUniMemory::Delete(Events);
            EngineFixture::TearDown();
            ZEventBuffer::m_Instance = PreviousEvents;
        }
        ZCheckVisible* Visibility = nullptr;
        ZCheckVisible* Previous = nullptr;
        uint16_t PreviousMask = 0;
        ZEventBuffer* Events = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
    };

    void SetupSpace(ZVisibilitySpace& space)
    {
        space.m_vCellSize = ZVector3(10.0f, 40.0f, 20.0f);
        space.m_vCellSizeInv = ZVector3(0.1f, 0.025f, 0.05f);
        space.m_vLow = ZVector3(-50.0f, -60.0f, -70.0f);
        space.m_vHigh = ZVector3(110.0f, -20.0f, 250.0f);
    }
}

TEST(ZVisibilitySpace, ConvertsBetweenPositionsAndCells)
{
    ZVisibilitySpace space;
    SetupSpace(space);

    const float position[3] = { 5.0f, -40.0f, 100.0f };
    const ZCellCoordinate cell = space.FindCell(position);
    EXPECT_EQ(cell, ZCellCoordinate(5, 0, 8));

    float cellOrigin[3] = {};
    space.GetCellPosition(cellOrigin, cell);
    EXPECT_FLOAT_EQ(cellOrigin[0], 0.0f);
    EXPECT_FLOAT_EQ(cellOrigin[1], -60.0f);
    EXPECT_FLOAT_EQ(cellOrigin[2], 90.0f);
}

TEST(ZVisibilitySpace, ReservesFinalSlotForPlayer)
{
    ZVisibilitySpace space;
    SetupSpace(space);
    const float position[3] = { 0.0f, -55.0f, 50.0f };
    for (uint8_t id = 0; id < 62; ++id)
    {
        const Locator locator = space.AddSeeable(position, id);
        ASSERT_TRUE(locator.IsValid());
        EXPECT_EQ(locator.GetCellIndex(), id);
    }
    const Locator rejected = space.AddSeeable(position, 62);
    EXPECT_FALSE(rejected.IsValid());
    EXPECT_EQ(space.GetCell(rejected).GetNumSeeables(), 62);
    const Locator player = space.AddSeeable(position, 63, true);
    ASSERT_TRUE(player.IsValid());
    EXPECT_EQ(player.GetCellIndex(), 62);
    EXPECT_EQ(space.GetCell(player).GetNumSeeables(), 63);
    EXPECT_FALSE(space.AddSeeable(position, 64, true).IsValid());
}

TEST(ZVisibilitySpace, MovingIntoReservedSlotOnlyAdmitsPlayer)
{
    ZVisibilitySpace space;
    SetupSpace(space);
    float destination[3] = { 0.0f, -55.0f, 50.0f };
    float start[3] = { 10.0f, -55.0f, 50.0f };
    for (uint8_t id = 0; id < 62; ++id)
        ASSERT_TRUE(space.AddSeeable(destination, id).IsValid());
    Locator locator = space.AddSeeable(start, 62);
    ASSERT_TRUE(locator.IsValid());
    Locator rejected = space.UpdateSeeable(62, locator, destination);
    EXPECT_FALSE(rejected.IsValid());
    EXPECT_EQ(space.GetCell(locator).GetNumSeeables(), 0);
    locator = space.AddSeeable(start, 62, true);
    ASSERT_TRUE(locator.IsValid());
    locator = space.UpdateSeeable(62, locator, destination, true);
    ASSERT_TRUE(locator.IsValid());
    EXPECT_EQ(locator.GetCellIndex(), 62);
    EXPECT_EQ(space.GetCell(locator).GetNumSeeables(), 63);
}

TEST_F(VisibilityCellTest, RemovalCompactsLocatorsBeforeSlotReuseAndMovement)
{
    SetupSpace(Visibility->m_Space);
    float start[3] = { 0.0f, -55.0f, 50.0f };
    float moved[3] = { 10.0f, -55.0f, 50.0f };
    for (uintptr_t i = 1; i <= 4; ++i)
        ASSERT_EQ(Visibility->AddSeeable(reinterpret_cast<ZGEOM*>(i * 16), start, Vision::BODY), i - 1);
    Visibility->RemoveSeeable(uint8_t{1});
    EXPECT_EQ(Visibility->GetSeeable(2).locator.GetCellIndex(), 1);
    EXPECT_EQ(Visibility->GetSeeable(3).locator.GetCellIndex(), 2);
    EXPECT_EQ(Visibility->AddSeeable(reinterpret_cast<ZGEOM*>(80), start, Vision::BODY), 1);
    EXPECT_EQ(Visibility->GetSeeable(1).locator.GetCellIndex(), 3);
    for (int step = 0; step < 10; ++step)
    {
        for (uint8_t id = 0; id < 4; ++id)
            Visibility->UpdateSeeable(id, step % 2 ? start : moved);
        const auto& cell = Visibility->m_Space.GetCell(Visibility->GetSeeable(0).locator);
        ASSERT_EQ(cell.GetNumSeeables(), 4);
        for (uint8_t index = 0; index < 4; ++index)
        {
            const uint8_t id = cell.GetSeeableID(index);
            EXPECT_EQ(Visibility->GetSeeable(id).locator.GetCellIndex(), index);
            for (uint8_t other = index + 1; other < 4; ++other)
                EXPECT_NE(id, cell.GetSeeableID(other));
        }
    }
}

TEST_F(VisibilityCellTest, DecalAtZeroTicksRemainsAllocatedUntilRemovedFromItsCell)
{
    SetupSpace(Visibility->m_Space);
    Visibility->m_fDeltaTimeFraction = 0;
    Visibility->m_iHighestSeeableDecalID = 1;
    SysInterface().DeltaFrameTime = 1.0f / 60.0f;
    float position[3] = { 0.0f, -55.0f, 50.0f };
    ASSERT_EQ(Visibility->AddSeeable(reinterpret_cast<ZGEOM*>(16), position, Vision::PLAYER), 0);
    ASSERT_EQ(Visibility->AddSeeable(reinterpret_cast<ZGEOM*>(32), position, Vision::GROUNDDECAL), 1);
    auto& decal = Visibility->GetSeeable(1);
    decal.pSeeable = nullptr;
    decal.wTime = 2;
    decal.wDecalType = 2;
    for (int remaining : { 1, 0 })
    {
        Visibility->PruneSeeableDecals();
        EXPECT_EQ(decal.wTime, remaining);
        ASSERT_TRUE(decal.Exists());
        EXPECT_EQ(decal.wDecalType, 2);
        EXPECT_EQ(Visibility->m_Space.GetCell(decal.locator).GetNumSeeables(), 2);
    }
    // Live PID 30384 had ID 1 in the cell but its overlapping words read as zero.
    // A new blood decal reused 1 and hit AddSeeable's duplicate assertion.
    ASSERT_EQ(Visibility->AddSeeable(reinterpret_cast<ZGEOM*>(48), position, Vision::BODY), 2);
    Visibility->PruneSeeableDecals();
    EXPECT_FALSE(decal.Exists());
    const auto& cell = Visibility->m_Space.GetCell(Visibility->GetSeeable(0).locator);
    ASSERT_EQ(cell.GetNumSeeables(), 2);
    EXPECT_EQ(cell.GetSeeableID(0), 0);
    EXPECT_EQ(cell.GetSeeableID(1), 2);
    EXPECT_EQ(Visibility->GetSeeable(2).locator.GetCellIndex(), 1);
    EXPECT_EQ(Visibility->AddSeeable(reinterpret_cast<ZGEOM*>(64), position, Vision::BODY), 1);
    ASSERT_EQ(cell.GetNumSeeables(), 3);
    EXPECT_EQ(cell.GetSeeableID(2), 1);
}

TEST_F(VisibilityCellTest, CheckVisiblePassesExactPlayerTypeToReservedSlot)
{
    SetupSpace(Visibility->m_Space);
    float position[3] = { 0.0f, -55.0f, 50.0f };
    for (uintptr_t i = 1; i <= 62; ++i)
        ASSERT_EQ(Visibility->AddSeeable(reinterpret_cast<ZGEOM*>(i * 16), position, Vision::BODY), i - 1);
    const uint8_t ordinary = Visibility->AddSeeable(reinterpret_cast<ZGEOM*>(1008), position, Vision::BODY);
    ASSERT_NE(ordinary, 0xFF);
    EXPECT_FALSE(Visibility->GetSeeable(ordinary).locator.IsValid());
    const uint8_t player = Visibility->AddSeeable(reinterpret_cast<ZGEOM*>(1024), position, Vision::PLAYER);
    ASSERT_NE(player, 0xFF);
    EXPECT_TRUE(Visibility->GetSeeable(player).locator.IsValid());
    EXPECT_EQ(Visibility->GetSeeable(player).locator.GetCellIndex(), 62);
}

TEST(ZVisibilitySpace, ManagesSeeableLifecycle)
{
    ZVisibilitySpace space;
    SetupSpace(space);

    float start[3] = { 0.0f, -55.0f, 50.0f };
    const Locator original = space.AddSeeable(start, 42);
    ASSERT_TRUE(original.IsValid());
    EXPECT_EQ(space.GetCell(original).GetSeeableID(0), 42);

    float moved[3] = { 10.0f, -55.0f, 50.0f };
    const Locator updated = space.UpdateSeeable(42, original, moved);
    ASSERT_TRUE(updated.IsValid());
    EXPECT_EQ(space.GetCell(original).GetNumSeeables(), 0);
    EXPECT_EQ(space.GetCell(updated).GetSeeableID(0), 42);

    float outside[3] = { 500.0f, -55.0f, 50.0f };
    const Locator removed = space.UpdateSeeable(42, updated, outside);
    EXPECT_FALSE(removed.IsValid());
    EXPECT_EQ(space.GetCell(updated).GetNumSeeables(), 0);
}
