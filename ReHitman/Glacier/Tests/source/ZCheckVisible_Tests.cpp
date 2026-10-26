#include <Glacier/GameBase/ZCheckVisible.h>
#include <Glacier/GameBase/ZSeeable.h>
#include <Glacier/GameBase/SSeer.h>
#include <Glacier/GameBase/SSeerObject.h>
#include <Glacier/GameBase/Locator.h>
#include <Glacier/GameBase/ZCellBitmap.h>
#include <Glacier/GameBase/ZCellCoordinate.h>
#include <Glacier/RTP/Base.h>
#include <Glacier/Debug/ZDebugInt.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ExGeomData.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstring>
#include <string>
#include <vector>

using namespace Glacier;

namespace
{
    std::vector<std::string> CollectPropertyNames(const RTP::ZPropertyInfo& info)
    {
        std::vector<std::string> names;
        for (const RTP::cNode* node = info.First; node; node = node->m_Next)
        {
            names.emplace_back(node->m_Name ? node->m_Name : "");
        }
        return names;
    }
}

TEST(ZCheckVisible, PropertyTableMatchesBinary)
{
    const RTP::ZPropertyInfo& info = ZCheckVisible::Info;
    EXPECT_EQ(info.Super, &ZEventBase::Info);
    EXPECT_STREQ(info.Name, "CheckVisible");
    EXPECT_EQ(CollectPropertyNames(info), (std::vector<std::string>{
        "m_fVisionDistMultiplier",
        "m_iNumSeers",
        "m_iNumSeeables",
        "m_iHighestSeeableDecalID",
        "m_fDeltaTimeFraction",
    }));
}

TEST(ZSeeable, TracksExistenceAndDecalState)
{
    ZSeeable seeable;
    EXPECT_FALSE(seeable.Exists());
    EXPECT_FALSE(seeable.IsDecal());

    seeable.pSeeable = reinterpret_cast<ZGEOM*>(0x1234);
    seeable.type = Vision::ITEM;
    EXPECT_TRUE(seeable.Exists());
    EXPECT_FALSE(seeable.IsDecal());

    seeable.type = Vision::GROUNDDECAL;
    EXPECT_TRUE(seeable.IsDecal());
}

TEST(ZSeeable, PcDecalWordsOccupyDistinctHalvesOfThePointerStorage)
{
    EXPECT_EQ(offsetof(ZSeeable, wTime), 0);
    EXPECT_EQ(offsetof(ZSeeable, wDecalType), 2);
    ZSeeable seeable;
    seeable.type = Vision::GROUNDDECAL;
    seeable.wTime = 18000;
    seeable.wDecalType = 2;
    EXPECT_EQ(seeable.wTime, 18000);
    EXPECT_EQ(seeable.wDecalType, 2);
    uint32_t storage = 0;
    std::memcpy(&storage, &seeable, sizeof(storage));
    EXPECT_EQ(storage, 0x00024650u);
    seeable.wTime = 0;
    EXPECT_TRUE(seeable.Exists());
    EXPECT_EQ(seeable.wDecalType, 2);
    const ZSeeable copy(seeable);
    EXPECT_EQ(copy.wTime, 0);
    EXPECT_EQ(copy.wDecalType, 2);
    EXPECT_TRUE(copy.Exists());
}

TEST(SSeerObject, VisibilityAndDeltaTimeSharePackedStorage)
{
    SSeerObject object;
    object.SetVisible(true);
    object.SetDeltaTime(42);

    EXPECT_TRUE(object.GetVisible());
    EXPECT_EQ(object.GetDeltaTime(), 42);

    object.SetVisible(false);
    EXPECT_FALSE(object.GetVisible());
    EXPECT_EQ(object.GetDeltaTime(), 42);
}

TEST(SSeer, CalculateTimeElapsedAccumulatesFractionAndClamps)
{
    SSeer seer;
    seer.ttLastTimeChecked = TIMETYPE(0);

    TIMETYPE fraction(0.016f);
    EXPECT_EQ(seer.CalculateTimeElapsed(fraction), 0);
    EXPECT_GT(seer.fLastTimeFraction, 0.0f);

    TIMETYPE later(0.5f);
    EXPECT_EQ(seer.CalculateTimeElapsed(later), 30);

    TIMETYPE farFuture(3.0f);
    EXPECT_EQ(seer.CalculateTimeElapsed(farFuture), 127);
}

TEST(ZCellCoordinate, ValidatesShiftsAndInclusiveRanges)
{
    EXPECT_TRUE(ZCellCoordinate(0, 0, 0).IsValid());
    EXPECT_TRUE(ZCellCoordinate(15, 0, 15).IsValid());
    EXPECT_FALSE(ZCellCoordinate(-1, 0, 0).IsValid());
    EXPECT_FALSE(ZCellCoordinate(0, -1, 0).IsValid());
    EXPECT_FALSE(ZCellCoordinate(0, 0, -1).IsValid());
    EXPECT_FALSE(ZCellCoordinate(16, 0, 0).IsValid());

    EXPECT_EQ(ZCellCoordinate(0, 0, 15).Shift(-1, 1, 1), ZCellCoordinate(0, 0, 15));
    EXPECT_TRUE(ZCellCoordinate(3, 0, 4).IsWithin(ZCellCoordinate(3, 0, 4), ZCellCoordinate(3, 0, 4)));
}

TEST(Locator, AssignmentCopiesCoordinateAndIndex)
{
    Locator destination(ZCellCoordinate(1, 0, 2), 3);
    const Locator source(ZCellCoordinate(12, 0, 14), 62);
    destination = source;

    EXPECT_EQ(destination.m_X, 12);
    EXPECT_EQ(destination.m_Y, 0);
    EXPECT_EQ(destination.m_Z, 14);
    EXPECT_EQ(destination.GetCellIndex(), 62);
    EXPECT_TRUE(destination.IsValid());
    EXPECT_FALSE(Locator::Invalid.IsValid());
}

TEST(ZCellBitmap, MapsBoundaryBitsAndCopiesState)
{
    ZCellBitmap bitmap;
    ZCellCoordinate low(0, 0, 0);
    ZCellCoordinate wordBoundary(15, 0, 1);
    ZCellCoordinate high(15, 0, 15);

    bitmap.Set(low);
    bitmap.Set(wordBoundary);
    bitmap.Set(high);
    EXPECT_EQ(bitmap.m_SeerCells[0], 0x80000001u);
    EXPECT_EQ(bitmap.m_SeerCells[7], 0x80000000u);

    ZCellBitmap copy(bitmap);
    copy.Clear(wordBoundary);
    EXPECT_TRUE(copy.IsSet(low));
    EXPECT_FALSE(copy.IsSet(wordBoundary));
    EXPECT_TRUE(copy.IsSet(high));
    EXPECT_TRUE(bitmap.IsSet(wordBoundary));
}

TEST(ZSeeable, DecrementsValidLocatorIndex)
{
    ZSeeable seeable;
    seeable.locator = Locator(ZCellCoordinate(5, 0, 6), 2);
    seeable.DecrementLocatorIndex();
    EXPECT_EQ(seeable.locator.GetCellIndex(), 1);
}

namespace
{
    class VisibilityRoom final : public ZROOM
    {
    public:
        using ZROOM::ZROOM;
        bool ChkLineColi(COLI*, eGlobalTreeType tree, int32_t mask, int32_t type,
            bool checkStatic, bool checkDynamic) override
        {
            EXPECT_EQ(tree, GT_StdObjs);
            EXPECT_EQ(mask, 16);
            EXPECT_EQ(type, -1);
            EXPECT_TRUE(checkStatic);
            EXPECT_TRUE(checkDynamic);
            ++LineChecks;
            return Blocked;
        }
        bool Blocked = false;
        unsigned LineChecks = 0;
    };

    class VisibilitySeer final : public ZGROUP
    {
    public:
        using ZGROUP::ZGROUP;
        void SendCommand(ZMSGID message, void*, ZGEOM*) override
        {
            if (message == 2056) ++VisibleMessages;
            else if (message == 2057) ++InvisibleMessages;
            else ADD_FAILURE() << "Unexpected visibility message " << message;
        }
        void Face(const ZVector3& direction)
        {
            const ZVector3 backwards(-direction.x, -direction.y, -direction.z);
            createmat(BaseGeom()->m_mMat.data, backwards, nullptr);
        }
        unsigned VisibleMessages = 0;
        unsigned InvisibleMessages = 0;
    };

    class ZCheckVisibleFrameTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousVisibility = ZCheckVisible::m_pCheckVisible;
            PreviousMask = ZCheckVisible::m_CallbackWantedMask;
            PreviousInvisible = g_lInvisible.m_iValue;
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousLists = ZGeomEventList::m_pGeomEventListBuffers;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 8, 32768, 4096, 8192);
            Room = Make<VisibilityRoom>();
            EngineData().m_pRoot = Room;
            Check = ZUniMemory::New<ZCheckVisible>();
            Check->InitBaseConRout(&ZCheckVisible::ZCheckVisible_Producer.m_Data);
            Room->AttachEvent(*Check);
            ASSERT_NE(Room->m_pExData, nullptr);
            ASSERT_EQ(Room->m_pExData->_Events.Count(), 1u);
            EXPECT_EQ(Room->m_pExData->_Events.GetValueNr(0), Check->GetRef());
            Check->m_fDeltaTimeFraction = 0.0f;
            // Fixed cells isolate cone selection from scene bounds and collision collection.
            Check->m_Space.m_vLow = ZVector3(-8000, -4000, -8000);
            Check->m_Space.m_vHigh = ZVector3(8000, 4000, 8000);
            Check->m_Space.m_vCellSize = ZVector3(1000, 8000, 1000);
            Check->m_Space.m_vCellSizeInv = ZVector3(0.001f, 0.000125f, 0.001f);
            g_lInvisible.m_iValue = 0;
            SysInterface().m_fRealTime = TIMETYPE(0);
            SysInterface().m_lFrameCount = 1;
            Seer = AddSeer(ZVector3(0, 0, -1));
            Target = Make<ZGROUP>();
        }

        void TearDown() override
        {
            ZUniMemory::Delete(Check);
            ZCheckVisible::m_pCheckVisible = PreviousVisibility;
            ZCheckVisible::m_CallbackWantedMask = PreviousMask;
            g_lInvisible.m_iValue = PreviousInvisible;
            EngineData().m_pRoot = nullptr;
            while (Count)
            {
                auto* geom = Objects[--Count];
                auto* base = geom->BaseGeom();
                base->m_pParent = nullptr;
                base->SetPrev(nullptr);
                base->SetNext(nullptr);
                base->m_lDrawId = 0;
                base->m_lPrim = 0;
                base->m_lControl = 0x80000000u;
                ZUniMemory::Delete(geom);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        template <typename T> T* Make()
        {
            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            auto* geom = ZUniMemory::New<T>("visibility test", base);
            base->m_mMat.Reset();
            base->m_vPos = ZVector3(500, 0, 500);
            Objects[Count++] = geom;
            return geom;
        }

        VisibilitySeer* AddSeer(const ZVector3& direction)
        {
            auto* seer = Make<VisibilitySeer>();
            seer->Face(direction);
            // Keep AddSeer's native zeroed previous-scan bounds, not a fabricated fringe.
            Check->AddSeer(seer, Vision::PLAYER);
            return seer;
        }

        void PlaceTarget(const ZVector3& offset)
        {
            ZVector3 position = Seer->BaseGeom()->m_vPos + offset;
            if (!Check->m_iNumSeeables)
                TargetId = Check->AddSeeable(Target, position, Vision::PLAYER);
            else
                Check->UpdateSeeable(TargetId, position);
            auto& seer = Check->m_Seers[0];
            seer.Objects[TargetId].SetVisible(false);
            seer.Objects[TargetId].SetDeltaTime(0);
            Seer->VisibleMessages = Seer->InvisibleMessages = 0;
            Room->LineChecks = 0;
        }

        void Tick()
        {
            SysInterface().m_fRealTime = TIMETYPE(static_cast<float>(++Ticks));
            ++SysInterface().m_lFrameCount;
            Check->FrameUpdate();
        }

        void ExpectDetection(bool visible)
        {
            Tick();
            EXPECT_EQ(Check->m_Seers[0].Objects[TargetId].GetVisible(), visible);
            EXPECT_EQ(Room->LineChecks, visible ? 1u : 0u);
            EXPECT_EQ(Seer->VisibleMessages, visible ? 1u : 0u);
            if (visible)
                EXPECT_EQ(Seer->InvisibleMessages, 0u);
        }

        ZCheckVisible* Check = nullptr;
        VisibilityRoom* Room = nullptr;
        VisibilitySeer* Seer = nullptr;
        ZGROUP* Target = nullptr;
        uint8_t TargetId = 0xFF;
        unsigned Ticks = 0;
        ZGEOM* Objects[8]{};
        unsigned Count = 0;
        ZCheckVisible* PreviousVisibility = nullptr;
        uint16_t PreviousMask = 0;
        int32_t PreviousInvisible = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };
}

TEST_F(ZCheckVisibleFrameTest, NegativeXFacingSeesTargetInPositiveZNeighborCell)
{
    Seer->Face(ZVector3(-1, 0, 0));
    PlaceTarget(ZVector3(-1000, 0, 500));
    EXPECT_EQ(Check->m_Seeables[TargetId].locator.m_Z, 9);
    ExpectDetection(true);
}

TEST_F(ZCheckVisibleFrameTest, NegativeZFacingSeesTargetInPositiveXNeighborCell)
{
    PlaceTarget(ZVector3(500, 0, -1000));
    EXPECT_EQ(Check->m_Seeables[TargetId].locator.m_X, 9);
    ExpectDetection(true);
}

TEST_F(ZCheckVisibleFrameTest, XAxisNegativeSignPersistsAcrossSeersButResetsNextFrame)
{
    Seer->Face(ZVector3(-1, 0, 0));
    AddSeer(ZVector3(1, 0, 0));
    Tick();
    EXPECT_EQ(Check->m_Seers[0].m_cHighCell.m_Z, 11);
    EXPECT_EQ(Check->m_Seers[1].m_cHighCell.m_Z, 8);
    Check->m_Seers[0].bDisabled = true;
    Tick();
    EXPECT_EQ(Check->m_Seers[1].m_cHighCell.m_Z, 11);
}

TEST_F(ZCheckVisibleFrameTest, ZAxisNegativeSignPersistsAcrossSeersButResetsNextFrame)
{
    AddSeer(ZVector3(0, 0, 1));
    Tick();
    EXPECT_EQ(Check->m_Seers[0].m_cHighCell.m_X, 11);
    EXPECT_EQ(Check->m_Seers[1].m_cHighCell.m_X, 8);
    Check->m_Seers[0].bDisabled = true;
    Tick();
    EXPECT_EQ(Check->m_Seers[1].m_cHighCell.m_X, 11);
}

TEST_F(ZCheckVisibleFrameTest, ZeroVerticalConeAllowsElevatedHorizontallyVisibleTarget)
{
    for (float height : {-2000.0f, 2000.0f})
    {
        SCOPED_TRACE(height);
        PlaceTarget(ZVector3(0, height, -1000));
        ExpectDetection(true);
    }
}

TEST_F(ZCheckVisibleFrameTest, ZeroVerticalConeStillRejectsOutsideHorizontalCone)
{
    PlaceTarget(ZVector3(400, 0, -100));
    auto& state = Check->m_Seers[0].Objects[TargetId];
    state.SetVisible(true);
    ExpectDetection(false);
    EXPECT_EQ(Seer->InvisibleMessages, 1u);
    EXPECT_EQ(state.GetDeltaTime(), 0);
}

TEST_F(ZCheckVisibleFrameTest, IndependentVerticalConeRejectsAboveAndBelowButAllowsInside)
{
    Check->m_Seers[0].fVerticalVisionCone = 0.75f;
    for (float height : {-2000.0f, 2000.0f, 500.0f})
    {
        SCOPED_TRACE(height);
        PlaceTarget(ZVector3(0, height, -1000));
        ExpectDetection(height == 500.0f);
    }
}

TEST_F(ZCheckVisibleFrameTest, NearOneVerticalConeUses3dDotIncludingEpsilonBoundary)
{
    constexpr float epsilon = 0.0001220703125f;
    for (float cone : {1.0f - epsilon, 1.0f, 1.0f + epsilon})
    {
        SCOPED_TRACE(cone);
        Check->m_Seers[0].fVerticalVisionCone = cone;
        PlaceTarget(ZVector3(0, 500, -1000));
        ExpectDetection(true);
        PlaceTarget(ZVector3(0, 2000, -1000));
        ExpectDetection(false);
    }
}

TEST_F(ZCheckVisibleFrameTest, OutsideNearOneEpsilonUsesIndependentVerticalCone)
{
    constexpr float epsilon = 0.0001220703125f;
    for (float cone : {std::nextafter(1.0f - epsilon, 0.0f), std::nextafter(1.0f + epsilon, 2.0f)})
    {
        SCOPED_TRACE(cone);
        Check->m_Seers[0].fVerticalVisionCone = cone;
        PlaceTarget(ZVector3(0, 500, -1000));
        ExpectDetection(false);
    }
}

TEST_F(ZCheckVisibleFrameTest, SixthSenseStillBypassesConeRejection)
{
    Check->m_Seers[0].fSixthSenseRange = 500.0f;
    PlaceTarget(ZVector3(400, 0, -100));
    ExpectDetection(true);
}

TEST_F(ZCheckVisibleFrameTest, ResumedCellDoesNotSkipPlayerAfterEarlierSeeableRemoval)
{
    ZVector3 position = Seer->BaseGeom()->m_vPos + ZVector3(0, 0, -100);
    Check->m_Seers[0].lVisibleTypes = Vision::PLAYER | Vision::ITEM;
    uint8_t items[5];
    for (auto& id : items)
        id = Check->AddSeeable(Make<ZGROUP>(), position, Vision::ITEM);
    TargetId = Check->AddSeeable(Target, position, Vision::PLAYER);
    ASSERT_EQ(Check->m_Seeables[TargetId].locator.GetCellIndex(), 5);

    Tick();
    ASSERT_EQ(Room->LineChecks, 5u);
    ASSERT_TRUE(Check->m_bResumeSeer);
    ASSERT_EQ(Check->m_iCurrentIndex, 5);
    ASSERT_FALSE(Check->m_Seers[0].Objects[TargetId].GetVisible());
    for (uint8_t id : items)
        Check->m_Seers[0].Objects[id].SetDeltaTime(127);

    Check->RemoveSeeable(items[0]);
    ASSERT_EQ(Check->m_Seeables[TargetId].locator.GetCellIndex(), 4);
    Seer->VisibleMessages = Seer->InvisibleMessages = 0;
    Room->LineChecks = 0;
    Tick();
    EXPECT_TRUE(Check->m_Seers[0].Objects[TargetId].GetVisible());
    EXPECT_EQ(Room->LineChecks, 1u);
    EXPECT_EQ(Seer->VisibleMessages, 1u);
    EXPECT_EQ(Seer->InvisibleMessages, 0u);
}

TEST_F(ZCheckVisibleFrameTest, BlockedRetryDelayHasNativeDiscontinuityAtOneThousandUnits)
{
    Room->Blocked = true;
    struct Case { float Distance; uint16_t Type; int Delay; };
    const Case cases[] = {
        {500.0f, Vision::PLAYER, 3},
        {999.0f, Vision::PLAYER, 7},
        {1000.0f, Vision::PLAYER, 15},
        {1500.0f, Vision::PLAYER, 15},
        {999.0f, Vision::ITEM, 29},
        {1000.0f, Vision::ITEM, 60},
        {1500.0f, Vision::ITEM, 60},
    };
    Check->m_Seers[0].lVisibleTypes = Vision::PLAYER | Vision::ITEM;
    for (const auto& test : cases)
    {
        SCOPED_TRACE(test.Distance);
        SCOPED_TRACE(test.Type);
        PlaceTarget(ZVector3(0, 0, -test.Distance));
        Check->m_Seeables[TargetId].type = test.Type;
        Tick();
        EXPECT_FALSE(Check->m_Seers[0].Objects[TargetId].GetVisible());
        EXPECT_EQ(Check->m_Seers[0].Objects[TargetId].GetDeltaTime(), test.Delay);
        EXPECT_EQ(Room->LineChecks, 1u);
        EXPECT_EQ(Seer->VisibleMessages, 0u);
    }
}

TEST(SSeerObject, SupportsPackedBoundaryValues)
{
    SSeerObject object;
    object.lValue = 0x2A;
    object.SetVisible(true);
    EXPECT_EQ(object.lValue, 0xAA);
    object.SetDeltaTime(127);
    EXPECT_EQ(object.lValue, 0xFF);
    object.SetVisible(false);
    EXPECT_EQ(object.lValue, 0x7F);

    const SSeerObject& constObject = object;
    EXPECT_EQ(constObject.GetDeltaTime(), 127);
}
