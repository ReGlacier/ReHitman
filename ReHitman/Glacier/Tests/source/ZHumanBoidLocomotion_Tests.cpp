#include <Tests/EngineFixture.h>
#include <Glacier/GameBase/Boid/ZHumanBoid.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/IK/ZLNKWHANDS.h>
#include <Glacier/Materials/BS_Runtime.h>
#include <Glacier/PF4/ZInterface.h>
#include <Glacier/ZUniMemory.h>
#include <gtest/gtest.h>
#include <cstddef>
#include <limits>

namespace
{
    using namespace Glacier;

    struct BoidLocomotionResult
    {
        float CurrentSpeed = std::numeric_limits<float>::quiet_NaN();
        float CurrentDirection[2] = {CurrentSpeed, CurrentSpeed};
        float WantedDirection[2] = {CurrentSpeed, CurrentSpeed};
        float Distance = CurrentSpeed;
        float NextSpeed = CurrentSpeed;
        float NextDirection[2] = {CurrentSpeed, CurrentSpeed};

        void Query(ZHumanBoid& boid)
        {
            boid.GetLocomotionInfo(CurrentSpeed, CurrentDirection, WantedDirection,
                Distance, NextSpeed, NextDirection);
        }
    };

    void ExpectDirection(const float* direction, float x, float z)
    {
        EXPECT_FLOAT_EQ(direction[0], x);
        EXPECT_FLOAT_EQ(direction[1], z);
    }

    class ZHumanBoidLocomotion : public testing::Test
    {
    protected:
        void SetUp() override
        {
            Boid.m_eState = eFollowPath;
            Boid.m_kPosition = ZVector3(0.0f, 100.0f, 0.0f);
            Boid.m_Tracker = ZVector3(-3.0f, -200.0f, -4.0f);
            Boid.m_Targets[0].m_vPos = ZVector3(0.0f, 999.0f, 12.0f);
            Boid.m_Targets[0].m_fRemaining = 7.0f;
            Boid.m_ActualSpeed = 17.0f;
            Boid.m_fSpeedMultiplier = 1.0f;
            Boid.m_fRemaining = 0.0f;
            Boid.m_fEndSpeed = 30.0f;
            Boid.m_vEndDir.x = 0.8f;
            Boid.m_vEndDir.y = -0.6f;
        }

        ZHumanBoid Boid{1, nullptr, nullptr, nullptr};
    };

    class FollowPathBoid final : public ZHumanBoid
    {
    public:
        using ZHumanBoid::ZHumanBoid;
        using ZHumanBoid::FollowPath;
    };

    class ZHumanBoidFollowPath : public testing::Test
    {
    protected:
        void SetUp() override
        {
            Boid.m_eState = eFollowPath;
            Boid.m_kPosition = ZVector3(0.0f);
            Boid.m_Tracker = ZVector3(0.0f);
            Boid.m_Targets[0].m_vPos = ZVector3(10.0f, 0.0f, 0.0f);
            Boid.m_Targets[0].m_fRemaining = 0.0f;
            Boid.m_TrackerDist = 1.0f;
            Boid.m_fMaxSpeed = 0.5f;
            Boid.m_fSpeedMultiplier = 1.0f;
            Boid.m_fRemaining = 0.0f;
            Boid.m_fSpeed = 0.0f;
            Boid.m_ActualSpeed = 0.0f;
        }

        FollowPathBoid Boid{1, nullptr, nullptr, nullptr};
    };

    void ExpectPosition(const ZVector3& position, float x, float y, float z)
    {
        EXPECT_FLOAT_EQ(position.x, x);
        EXPECT_FLOAT_EQ(position.y, y);
        EXPECT_FLOAT_EQ(position.z, z);
    }

    // Only the PF seam is substituted; both boid helpers and the actor are real objects.
    class BoidRouteProbe final : public PF4::ZInterface
    {
    public:
        float* MapNodeIdx(PF4::ZDataRef, float*, float*, PF4::EPathWayActions&, unsigned int&) override { ADD_FAILURE(); return nullptr; }
        int GetMetaId() override { ADD_FAILURE(); return 0; }
        void AddNode(PF4::ZMetaNode*, const PF4::ZLocation&) override { ADD_FAILURE(); }
        PF4::ZMetaNode* RemoveNode(PF4::ZMetaNode*) override { ADD_FAILURE(); return nullptr; }
        void MoveNodeConstrained(PF4::ZMetaNode*, const ZVector3&) override { ADD_FAILURE(); }
        bool TeleportNode(PF4::ZMetaNode*, const ZVector3&) override { ADD_FAILURE(); return false; }
        int FindNodes(const PF4::ZLocation&, ZResult*, int, float, int) override { ADD_FAILURE(); return 0; }
        void AddObstacle(PF4::ZDynamicObstacle*, const PF4::ZLocation&) override { ADD_FAILURE(); }
        void RemoveObstacle(PF4::ZDynamicObstacle*) override { ADD_FAILURE(); }
        void MoveObstacle(PF4::ZDynamicObstacle*, const PF4::ZLocation&) override { ADD_FAILURE(); }
        void AddObstacle(PF4::ZDynamicObstacle*, const ZVector3&) override { ADD_FAILURE(); }
        void MoveObstacle(PF4::ZDynamicObstacle*, const ZVector3&) override { ADD_FAILURE(); }
        void PushOutOfObstacles(PF4::ZMetaNode*, int, ZVector3&) override { ADD_FAILURE(); }
        bool HasObstacles() override { ADD_FAILURE(); return false; }
        bool FindPath(PF4::ZPathRequest*) override { ADD_FAILURE(); return false; }
        void FreePath(PF4::ZPath*) override { ADD_FAILURE(); }
        bool AllocateBufferPath(const PF4::ZPath&, PF4::ZPath*) override { ADD_FAILURE(); return false; }
        float FindPathLength(PF4::ZPathRequest*) override { ADD_FAILURE(); return 0.0f; }
        bool PositionInside(const ZVector3&) override { ADD_FAILURE(); return false; }
        bool MapLocation(const ZVector3&, PF4::ZLocation&) override { ADD_FAILURE(); return false; }
        bool MapValidLocation(const ZVector3&, PF4::ZLocation&) override { ADD_FAILURE(); return false; }
        bool MapInside(const PF4::ZLocation&, PF4::ZLocation&, bool) override { ADD_FAILURE(); return false; }
        float ComponentHeight(int, float, float) override { return 0.0f; }
        bool MapOntoComponent(const PF4::ZLocation&, PF4::ZLocation&) override { ADD_FAILURE(); return false; }
        int FindComponents(const PF4::ZLocation&, int*, int, float) override { ADD_FAILURE(); return 0; }
        int CloseExit(float*) override { ADD_FAILURE(); return 0; }
        int CloseLinks(const ZVector3&, const ZVector3&, uint32_t) override { ADD_FAILURE(); return 0; }
        int OpenLinks(const ZVector3&, const ZVector3&, uint32_t) override { ADD_FAILURE(); return 0; }
        int GraphCount() override { ADD_FAILURE(); return 0; }
        void FindCornersInGraph(int, int&, float*) override { ADD_FAILURE(); }
        float FindWallIntersection(const PF4::ZLocation&, const float endpointXZ[2], float maxDistance,
            float wall[2][3], float selectedPoint[3], bool& hitWall, PF4::ZLocation* endLocation,
            bool reportDoorsAsWalls, bool ignoreObstacles) override
        {
            ++Queries;
            EndX = endpointXZ[0];
            EndZ = endpointXZ[1];
            EXPECT_FALSE(reportDoorsAsWalls);
            EXPECT_FALSE(ignoreObstacles);
            for (int i = 0; i < 3; ++i)
                wall[0][i] = wall[1][i] = 0.0f;
            selectedPoint[0] = EndX;
            selectedPoint[1] = 0.0f;
            selectedPoint[2] = EndZ;
            if (endLocation)
                endLocation->Set(ZVector3(EndX, 0.0f, EndZ), 0, 0, true);
            hitWall = Blocked;
            return Blocked ? 0.0f : maxDistance;
        }
        int FindWalls(const PF4::ZLocation&, float, float*) override { ADD_FAILURE(); return 0; }
        int FindObstacles(const PF4::ZLocation&, PF4::ZDynamicObstacle**, int) override { ADD_FAILURE(); return 0; }
        void RemapDoorRefs(ZREF*, uint32_t) override { ADD_FAILURE(); }

        unsigned Queries = 0;
        float EndX = 0.0f;
        float EndZ = 0.0f;
        bool Blocked = false;
    };

    class ZHumanBoidTargetState : public Tests::EngineFixture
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
            PreviousMaterials = BS_Runtime::ZMaterialDescriptionDB::m_Instance;
            PreviousDust = ZIKLNKOBJ::ContactDepris;
            PreviousContact = ZLNKWHANDS::m_MaterialProperty_SoundContact;
            PreviousSoundMaterial = ZLNKWHANDS::m_MaterialProperty_SoundMaterial;
            PreviousCutSequence = ZLNKWHANDS::s_msgCutSequenceEnd;
            PreviousStaticAnims = ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            MaterialStream.Root.m_MaterialDefinition.Offset = offsetof(EmptyMaterials, Materials);
            MaterialStream.Root.m_PropertyDefinition.Offset = offsetof(EmptyMaterials, Properties);
            MaterialStream.Root.m_EnumDefinition.Offset = offsetof(EmptyMaterials, Enums);
            MaterialStream.Root.m_StringDB.Offset = offsetof(EmptyMaterials, Strings);
            MaterialStream.Root.m_MaterialData.Offset = offsetof(EmptyMaterials, Data);
            Materials.Init(reinterpret_cast<uint8_t*>(&MaterialStream));
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = &Materials;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 8, 32768, 4096, 8192);
            Base = znew_placement(EngineData().m_pGeomBuffer->AllocBaseGeom());
            Actor = ZUniMemory::New<ZLNKWHANDS>("boid route actor", Base);
            Base->m_lControl |= ZCINVIEW;
            Node.m_Location.Set(ZVector3(0.0f), 0, 0, true);
            Boid.m_pActor = Actor;
            Boid.m_pMetaNode = &Node;
            Boid.m_pkPathfinder = &Route;
            Boid.m_kPosition = ZVector3(0.0f);
            Boid.m_Tracker = ZVector3(0.0f);
            Boid.m_Targets[0].m_vPos = ZVector3(0.0f, 0.0f, 100.0f);
            Boid.m_Targets[0].m_Loc.Set(Boid.m_Targets[0].m_vPos, 0, 0, true);
            Boid.m_Targets[0].m_bEndPoint = false;
            Boid.m_Targets[1].m_vPos = ZVector3(30.0f, 0.0f, 140.0f);
            Boid.m_Targets[1].m_Loc.Set(Boid.m_Targets[1].m_vPos, 0, 0, true);
            Boid.m_bSkipTargets = true;
            Boid.m_PathEndsInObstacle = true;
        }

        void TearDown() override
        {
            Boid.m_pActor = nullptr;
            Base->m_lControl = 0x80000000u;
            ZUniMemory::Delete(Actor);
            Base->m_pExtraGeom = nullptr;
            Base->~ZBaseGeom();
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
            BS_Runtime::ZMaterialDescriptionDB::m_Instance = PreviousMaterials;
            ZIKLNKOBJ::ContactDepris = PreviousDust;
            ZLNKWHANDS::m_MaterialProperty_SoundContact = PreviousContact;
            ZLNKWHANDS::m_MaterialProperty_SoundMaterial = PreviousSoundMaterial;
            ZLNKWHANDS::s_msgCutSequenceEnd = PreviousCutSequence;
            ZLNKWHANDS::bInitializedStaticAnimsZLNKWHANDS = PreviousStaticAnims;
        }

        struct EmptyMaterials
        {
            BS_Runtime::SRoot Root{};
            BS_Runtime::ZArray<BS_Runtime::SMaterialDef> Materials{};
            BS_Runtime::ZArray<BS_Runtime::SPropertyDef> Properties{};
            BS_Runtime::ZArray<BS_Runtime::SEnumDef> Enums{};
            BS_Runtime::ZStringDB Strings{};
            BS_Runtime::ZStream Data{};
        } MaterialStream;
        BS_Runtime::ZMaterialDescriptionDB Materials;
        BS_Runtime::ZMaterialDescriptionDB* PreviousMaterials = nullptr;
        TScenePropertyID PreviousDust{};
        TAudioPropertyID PreviousContact{}, PreviousSoundMaterial{};
        ZMSGID PreviousCutSequence{};
        bool PreviousStaticAnims = false;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZBaseGeom* Base = nullptr;
        ZLNKWHANDS* Actor = nullptr;
        PF4::ZMetaNode Node;
        BoidRouteProbe Route;
        ZHumanBoid Boid{1, nullptr, nullptr, nullptr};
    };
}

TEST_F(ZHumanBoidLocomotion, ZeroStoredRemainingDoesNotForceStationaryFollowQueryToStand)
{
    // The old E0 gate returned zero here, although the actual route is still 19 units long.
    Boid.m_Tracker = Boid.m_kPosition;
    Boid.m_ActualSpeed = 0.0f;
    BoidLocomotionResult info;
    info.Query(Boid);
    EXPECT_FLOAT_EQ(info.CurrentSpeed, 0.0f);
    ExpectDirection(info.CurrentDirection, 0.0f, 0.0f);
    ExpectDirection(info.WantedDirection, 0.0f, 1.0f);
    EXPECT_FLOAT_EQ(info.Distance, 19.0f);
    EXPECT_FLOAT_EQ(info.NextSpeed, 30.0f);
    ExpectDirection(info.NextDirection, 0.8f, -0.6f);
    EXPECT_FLOAT_EQ(Boid.m_fRemaining, 0.0f);
    EXPECT_EQ(Boid.m_eState, eFollowPath);
}

TEST_F(ZHumanBoidLocomotion, FollowUsesPositionMinusTrackerAndPositionBasedRouteDistance)
{
    Boid.m_fRemaining = 500.0f;
    Boid.m_PathRamaining = 1000.0f;
    BoidLocomotionResult info;
    info.Query(Boid);
    EXPECT_FLOAT_EQ(info.CurrentSpeed, 17.0f);
    ExpectDirection(info.CurrentDirection, 0.6f, 0.8f);
    ExpectDirection(info.WantedDirection, 0.0f, 1.0f);
    EXPECT_FLOAT_EQ(info.Distance, 24.0f);
    EXPECT_NE(info.Distance, Boid.Remaining());
    EXPECT_FLOAT_EQ(info.NextSpeed, 30.0f);
    ExpectDirection(info.NextDirection, 0.8f, -0.6f);
}

TEST_F(ZHumanBoidLocomotion, DetourIncludesBothSubtargetLegsAndTrackerDistance)
{
    Boid.m_fRemaining = 1.0f;
    Boid.m_bFollowSubTarget = true;
    Boid.m_SubTarget = ZVector3(0.0f, -500.0f, 4.0f);
    Boid.m_Targets[0].m_vPos = ZVector3(3.0f, 600.0f, 4.0f);
    BoidLocomotionResult info;
    info.Query(Boid);
    EXPECT_FLOAT_EQ(info.CurrentSpeed, 17.0f);
    ExpectDirection(info.CurrentDirection, 0.6f, 0.8f);
    ExpectDirection(info.WantedDirection, 0.0f, 1.0f);
    EXPECT_FLOAT_EQ(info.Distance, 19.0f); // 5 + 4 + 3 + 7, ignoring height.
    EXPECT_NE(info.Distance, Boid.Remaining());
    EXPECT_FLOAT_EQ(info.NextSpeed, 30.0f);
    ExpectDirection(info.NextDirection, 0.8f, -0.6f);
    EXPECT_TRUE(Boid.m_bFollowSubTarget);
}

TEST_F(ZHumanBoidLocomotion, NonpositiveMultiplierUsesFallbackRegardlessOfStoredRemaining)
{
    for (float multiplier : {0.0f, -1.0f})
    {
        SCOPED_TRACE(multiplier);
        Boid.m_fSpeedMultiplier = multiplier;
        Boid.m_fRemaining = 500.0f;
        BoidLocomotionResult info;
        info.Query(Boid);
        EXPECT_FLOAT_EQ(info.CurrentSpeed, 17.0f);
        ExpectDirection(info.CurrentDirection, 0.6f, 0.8f);
        ExpectDirection(info.WantedDirection, 0.6f, 0.8f);
        EXPECT_FLOAT_EQ(info.Distance, 5.0f);
        EXPECT_FLOAT_EQ(info.NextSpeed, 0.0f);
        ExpectDirection(info.NextDirection, 0.0f, 0.0f);
    }
}

TEST_F(ZHumanBoidLocomotion, EveryNonFollowModeUsesFallbackAndClearsSeededOutputs)
{
    for (EBoidState mode : {eControlled, eSoftObstacle, eHardObstacle, ePassivePushable, eInActive, eHero})
    {
        SCOPED_TRACE(mode);
        Boid.m_eState = mode;
        Boid.m_fRemaining = 500.0f;
        Boid.m_fPauseMovementAtDistanc = 0.0f;
        BoidLocomotionResult info;
        info.Query(Boid);
        EXPECT_FLOAT_EQ(info.CurrentSpeed, 17.0f);
        ExpectDirection(info.CurrentDirection, 0.6f, 0.8f);
        ExpectDirection(info.WantedDirection, 0.6f, 0.8f);
        EXPECT_FLOAT_EQ(info.Distance, 5.0f);
        EXPECT_FLOAT_EQ(info.NextSpeed, 0.0f);
        ExpectDirection(info.NextDirection, 0.0f, 0.0f);
    }
}

TEST_F(ZHumanBoidLocomotion, CoincidentFallbackOverwritesAllOutputsWithZero)
{
    Boid.m_eState = eControlled;
    Boid.m_Tracker = Boid.m_kPosition;
    Boid.m_ActualSpeed = 0.0f;
    BoidLocomotionResult info;
    info.Query(Boid);
    EXPECT_FLOAT_EQ(info.CurrentSpeed, 0.0f);
    ExpectDirection(info.CurrentDirection, 0.0f, 0.0f);
    ExpectDirection(info.WantedDirection, 0.0f, 0.0f);
    EXPECT_FLOAT_EQ(info.Distance, 0.0f);
    EXPECT_FLOAT_EQ(info.NextSpeed, 0.0f);
    ExpectDirection(info.NextDirection, 0.0f, 0.0f);
}

TEST_F(ZHumanBoidLocomotion, FollowWantedDirectionFallsBackAtDistanceOneOrLess)
{
    for (bool subtarget : {false, true})
    {
        Boid.m_bFollowSubTarget = subtarget;
        for (float distance : {0.0f, 0.5f, 1.0f, 1.01f})
        {
            SCOPED_TRACE(subtarget);
            SCOPED_TRACE(distance);
            Boid.m_SubTarget = Boid.m_Targets[0].m_vPos = ZVector3(-distance, 0.0f, 0.0f);
            BoidLocomotionResult info;
            info.Query(Boid);
            ExpectDirection(info.CurrentDirection, 0.6f, 0.8f);
            if (distance <= 1.0f)
                ExpectDirection(info.WantedDirection, 0.6f, 0.8f);
            else
                ExpectDirection(info.WantedDirection, -1.0f, 0.0f);
            EXPECT_FLOAT_EQ(info.Distance, 12.0f + distance);
            EXPECT_FLOAT_EQ(info.NextSpeed, 30.0f);
            ExpectDirection(info.NextDirection, 0.8f, -0.6f);
        }
    }
}

TEST_F(ZHumanBoidLocomotion, CoincidentTrackerAndNearTargetKeepDirectionsZeroButDistancePositive)
{
    Boid.m_Tracker = Boid.m_kPosition;
    Boid.m_Targets[0].m_vPos = ZVector3(0.5f, 0.0f, 0.0f);
    BoidLocomotionResult info;
    info.Query(Boid);
    EXPECT_FLOAT_EQ(info.CurrentSpeed, 17.0f);
    ExpectDirection(info.CurrentDirection, 0.0f, 0.0f);
    ExpectDirection(info.WantedDirection, 0.0f, 0.0f);
    EXPECT_FLOAT_EQ(info.Distance, 7.5f);
    EXPECT_FLOAT_EQ(info.NextSpeed, 30.0f);
    ExpectDirection(info.NextDirection, 0.8f, -0.6f);
}

TEST_F(ZHumanBoidLocomotion, PauseCapsDistanceIncludingTrackerAndPreservesEndDirectionAndFlags)
{
    Boid.m_fPauseMovementAtDistanc = 3.0f;
    Boid.m_bSkipTargets = true;
    Boid.m_PathEndsInObstacle = true;
    BoidLocomotionResult info;
    info.Query(Boid);
    EXPECT_FLOAT_EQ(info.CurrentSpeed, 17.0f);
    ExpectDirection(info.CurrentDirection, 0.6f, 0.8f);
    ExpectDirection(info.WantedDirection, 0.0f, 1.0f);
    EXPECT_FLOAT_EQ(info.Distance, 8.0f);
    EXPECT_FLOAT_EQ(info.NextSpeed, 0.0f);
    ExpectDirection(info.NextDirection, 0.8f, -0.6f);
    EXPECT_FLOAT_EQ(Boid.m_fPauseMovementAtDistanc, 3.0f);
    EXPECT_TRUE(Boid.IsMovementPausing());
    EXPECT_FALSE(Boid.IsMovementPaused());
    EXPECT_TRUE(Boid.m_bSkipTargets);
    EXPECT_TRUE(Boid.m_PathEndsInObstacle);
}

TEST_F(ZHumanBoidLocomotion, PauseAtRouteBoundaryStopsButBeyondRouteOrDisabledPauseKeepsEndSpeed)
{
    for (float pause : {19.0f, 20.0f, -1.0f})
    {
        SCOPED_TRACE(pause);
        Boid.m_fPauseMovementAtDistanc = pause;
        BoidLocomotionResult info;
        info.Query(Boid);
        EXPECT_FLOAT_EQ(info.Distance, 24.0f);
        EXPECT_FLOAT_EQ(info.NextSpeed, pause == 19.0f ? 0.0f : 30.0f);
        ExpectDirection(info.NextDirection, 0.8f, -0.6f);
    }
}

TEST_F(ZHumanBoidLocomotion, PauseAtZeroRetainsTrackerDistanceAndReportsPausedWithoutMovingState)
{
    Boid.m_ActualSpeed = 0.0f;
    Boid.m_fPauseMovementAtDistanc = 0.0f;
    BoidLocomotionResult info;
    info.Query(Boid);
    EXPECT_FLOAT_EQ(info.CurrentSpeed, 0.0f);
    EXPECT_FLOAT_EQ(info.Distance, 5.0f);
    EXPECT_FLOAT_EQ(info.NextSpeed, 0.0f);
    ExpectDirection(info.NextDirection, 0.8f, -0.6f);
    EXPECT_TRUE(Boid.IsMovementPausing());
    EXPECT_TRUE(Boid.IsMovementPaused());
    EXPECT_EQ(Boid.m_eState, eFollowPath);
    EXPECT_FLOAT_EQ(Boid.m_fSpeedMultiplier, 1.0f);
}

TEST_F(ZHumanBoidLocomotion, EndpointRequiresBothPositionAndTrackerStrictlyWithinOneAndPreservesFlags)
{
    Boid.m_Targets[0].m_bEndPoint = true;
    Boid.m_Targets[0].m_vPos = ZVector3(0.0f);
    Boid.m_kPosition = ZVector3(0.5f, 100.0f, 0.0f);
    Boid.m_bSkipTargets = true;
    Boid.m_bFollowSubTarget = true;
    Boid.m_PathEndsInObstacle = true;
    for (float trackerDistance : {0.5f, 1.0f, 2.0f})
    {
        SCOPED_TRACE(trackerDistance);
        Boid.m_Tracker = ZVector3(trackerDistance, -100.0f, 0.0f);
        EXPECT_EQ(Boid.TargetState(), trackerDistance < 1.0f ? eReached : eInRoute);
        EXPECT_TRUE(Boid.m_bSkipTargets);
        EXPECT_TRUE(Boid.m_bFollowSubTarget);
        EXPECT_TRUE(Boid.m_PathEndsInObstacle);
    }
}

TEST_F(ZHumanBoidLocomotion, FarEndpointNeverChecksActorOrDirectRouteAndPreservesSkipBit)
{
    Boid.m_Targets[0].m_bEndPoint = true;
    Boid.m_bSkipTargets = true;
    Boid.m_bFollowSubTarget = true;
    for (float distance : {1.0f, 100.0f, 200.0f, 201.0f})
    {
        SCOPED_TRACE(distance);
        Boid.m_Targets[0].m_vPos = Boid.m_kPosition + ZVector3(0.0f, 0.0f, distance);
        EXPECT_EQ(Boid.TargetState(), eInRoute);
        EXPECT_TRUE(Boid.m_bSkipTargets);
        EXPECT_TRUE(Boid.m_bFollowSubTarget);
    }
}

TEST_F(ZHumanBoidLocomotion, CloseNonEndpointSkipsWithoutActorOrTrackerAndPreservesFlags)
{
    Boid.m_Targets[0].m_bEndPoint = false;
    Boid.m_Targets[0].m_vPos = Boid.m_kPosition + ZVector3(0.0f, 999.0f, 0.5f);
    Boid.m_bSkipTargets = true;
    Boid.m_bFollowSubTarget = true;
    Boid.m_PathEndsInObstacle = true;
    EXPECT_EQ(Boid.TargetState(), eSkipped);
    EXPECT_TRUE(Boid.m_bSkipTargets);
    EXPECT_TRUE(Boid.m_bFollowSubTarget);
    EXPECT_TRUE(Boid.m_PathEndsInObstacle);
}

TEST_F(ZHumanBoidTargetState, VisibleNonEndpointChecksNextTargetLocationAndPreservesSkipOnSuccess)
{
    EXPECT_EQ(Boid.TargetState(), eSkipped);
    EXPECT_EQ(Route.Queries, 1u);
    EXPECT_FLOAT_EQ(Route.EndX, 30.0f);
    EXPECT_FLOAT_EQ(Route.EndZ, 140.0f);
    EXPECT_TRUE(Boid.m_bSkipTargets);
    EXPECT_TRUE(Boid.m_PathEndsInObstacle);
}

TEST_F(ZHumanBoidTargetState, FollowSubtargetBitAloneEnablesVisibleSkip)
{
    Boid.m_bSkipTargets = false;
    Boid.m_bFollowSubTarget = true;
    EXPECT_EQ(Boid.TargetState(), eSkipped);
    EXPECT_EQ(Route.Queries, 1u);
    EXPECT_FLOAT_EQ(Route.EndX, 30.0f);
    EXPECT_FLOAT_EQ(Route.EndZ, 140.0f);
    EXPECT_FALSE(Boid.m_bSkipTargets);
    EXPECT_TRUE(Boid.m_bFollowSubTarget);
    EXPECT_TRUE(Boid.m_PathEndsInObstacle);
}

TEST_F(ZHumanBoidTargetState, FarEndpointCannotSkipEvenWithVisibleActorAndClearDirectRoute)
{
    Boid.m_Targets[0].m_bEndPoint = true;
    EXPECT_EQ(Boid.TargetState(), eInRoute);
    EXPECT_EQ(Route.Queries, 0u);
    EXPECT_TRUE(Boid.m_bSkipTargets);
    EXPECT_TRUE(Boid.m_PathEndsInObstacle);
}

TEST_F(ZHumanBoidTargetState, OffscreenNonEndpointClearsOnlySkipBitWithoutRouteQuery)
{
    Base->m_lControl &= ~ZCINVIEW;
    Boid.m_bFollowSubTarget = true;
    EXPECT_EQ(Boid.TargetState(), eInRoute);
    EXPECT_EQ(Route.Queries, 0u);
    EXPECT_FALSE(Boid.m_bSkipTargets);
    EXPECT_TRUE(Boid.m_bFollowSubTarget);
    EXPECT_TRUE(Boid.m_PathEndsInObstacle);
}

TEST_F(ZHumanBoidTargetState, BlockedNextTargetClearsOnlySkipBit)
{
    Route.Blocked = true;
    Boid.m_bFollowSubTarget = true;
    EXPECT_EQ(Boid.TargetState(), eInRoute);
    EXPECT_EQ(Route.Queries, 1u);
    EXPECT_FLOAT_EQ(Route.EndX, 30.0f);
    EXPECT_FLOAT_EQ(Route.EndZ, 140.0f);
    EXPECT_FALSE(Boid.m_bSkipTargets);
    EXPECT_TRUE(Boid.m_bFollowSubTarget);
    EXPECT_TRUE(Boid.m_PathEndsInObstacle);
}

TEST_F(ZHumanBoidTargetState, NoSkipOrSubtargetFlagAvoidsRouteQuery)
{
    Boid.m_bSkipTargets = false;
    EXPECT_EQ(Boid.TargetState(), eInRoute);
    EXPECT_EQ(Route.Queries, 0u);
    EXPECT_FALSE(Boid.m_bSkipTargets);
    EXPECT_TRUE(Boid.m_PathEndsInObstacle);
}

TEST_F(ZHumanBoidTargetState, SkipDistanceIncludesOneAndTwoHundredButExcludesBeyondTwoHundred)
{
    for (float distance : {1.0f, 200.0f, 200.5f})
    {
        SCOPED_TRACE(distance);
        Boid.m_Targets[0].m_vPos = ZVector3(0.0f, 1000.0f, distance);
        Boid.m_bSkipTargets = true;
        Route.Queries = 0;
        EXPECT_EQ(Boid.TargetState(), distance <= 200.0f ? eSkipped : eInRoute);
        EXPECT_EQ(Route.Queries, distance <= 200.0f ? 1u : 0u);
        EXPECT_EQ(static_cast<bool>(Boid.m_bSkipTargets), distance <= 200.0f);
        EXPECT_TRUE(Boid.m_PathEndsInObstacle);
    }
}

TEST_F(ZHumanBoidFollowPath, UnitBudgetMovesPositionAndLeavesTrackerAtOrigin)
{
    // PC 0x58646A: ECX is Position (output), EDX is Tracker (circle center).
    Boid.FollowPath(1.0f);
    ExpectPosition(Boid.m_kPosition, 1.0f, 0.0f, 0.0f);
    ExpectPosition(Boid.m_Tracker, 0.0f, 0.0f, 0.0f);
    EXPECT_FLOAT_EQ(Boid.m_fSpeed, 0.0f);
    EXPECT_FLOAT_EQ(Boid.m_ActualSpeed, 0.0f);
    EXPECT_FLOAT_EQ(Boid.m_fRemaining, 0.0f);
}

TEST_F(ZHumanBoidFollowPath, OffsetTrackerIsFixedCircleCenterAndHeightsArePreserved)
{
    Boid.m_kPosition = ZVector3(0.0f, 7.0f, 0.0f);
    Boid.m_Tracker = ZVector3(0.0f, -9.0f, 3.0f);
    Boid.m_Targets[0].m_vPos = ZVector3(10.0f, 500.0f, 0.0f);
    Boid.m_TrackerDist = 5.0f;
    Boid.m_fMaxSpeed = 5.0f;
    Boid.FollowPath(1.0f);
    // The forward circle intersection is (4,0): 4^2 + (0-3)^2 = 5^2.
    ExpectPosition(Boid.m_kPosition, 4.0f, 7.0f, 0.0f);
    ExpectPosition(Boid.m_Tracker, 0.0f, -9.0f, 3.0f);
}

TEST_F(ZHumanBoidFollowPath, SubtargetHandoffSpendsRemainingBudgetOnPositionAndBothLegsOnPause)
{
    Boid.m_Tracker = ZVector3(-2.0f, 17.0f, 0.0f);
    Boid.m_TrackerDist = 10.0f;
    Boid.m_bFollowSubTarget = true;
    Boid.m_SubTarget = ZVector3(1.0f, 100.0f, 0.0f);
    Boid.m_fMaxSpeed = 1.5f;
    Boid.m_fPauseMovementAtDistanc = 5.0f;
    Boid.m_bSkipTargets = true;
    Boid.m_PathEndsInObstacle = true;
    Boid.FollowPath(1.0f);
    ExpectPosition(Boid.m_kPosition, 3.0f, 0.0f, 0.0f);
    ExpectPosition(Boid.m_Tracker, -2.0f, 17.0f, 0.0f);
    EXPECT_FALSE(Boid.m_bFollowSubTarget);
    EXPECT_FLOAT_EQ(Boid.m_fPauseMovementAtDistanc, 2.0f);
    EXPECT_TRUE(Boid.m_bSkipTargets);
    EXPECT_TRUE(Boid.m_PathEndsInObstacle);
}

TEST_F(ZHumanBoidFollowPath, TrackerNearSubtargetDoesNotHandoffWhilePositionIsFar)
{
    Boid.m_Tracker = ZVector3(4.0f, 0.0f, 0.0f);
    Boid.m_TrackerDist = 10.0f;
    Boid.m_bFollowSubTarget = true;
    Boid.m_SubTarget = ZVector3(4.05f, 0.0f, 0.0f);
    Boid.FollowPath(1.0f);
    EXPECT_NEAR(Boid.m_kPosition.x, 1.0f, 0.00001f);
    EXPECT_FLOAT_EQ(Boid.m_kPosition.z, 0.0f);
    ExpectPosition(Boid.m_Tracker, 4.0f, 0.0f, 0.0f);
    EXPECT_TRUE(Boid.m_bFollowSubTarget);
}

TEST_F(ZHumanBoidFollowPath, PositionWithinSubtargetToleranceHandsOffEvenWhenBudgetIsExhausted)
{
    Boid.m_TrackerDist = 10.0f;
    Boid.m_bFollowSubTarget = true;
    Boid.m_SubTarget = ZVector3(1.05f, 0.0f, 0.0f);
    Boid.FollowPath(1.0f);
    ExpectPosition(Boid.m_kPosition, 1.0f, 0.0f, 0.0f);
    ExpectPosition(Boid.m_Tracker, 0.0f, 0.0f, 0.0f);
    EXPECT_FALSE(Boid.m_bFollowSubTarget);
}

TEST_F(ZHumanBoidFollowPath, CircleLimitedMoveConsumesOnlyActualDistanceFromPauseBudget)
{
    Boid.m_fMaxSpeed = 2.0f;
    Boid.m_fPauseMovementAtDistanc = 3.0f;
    Boid.FollowPath(1.0f);
    ExpectPosition(Boid.m_kPosition, 1.0f, 0.0f, 0.0f);
    ExpectPosition(Boid.m_Tracker, 0.0f, 0.0f, 0.0f);
    EXPECT_FLOAT_EQ(Boid.m_fPauseMovementAtDistanc, 2.0f);
    EXPECT_FLOAT_EQ(Boid.m_fSpeedMultiplier, 1.0f);
}

TEST_F(ZHumanBoidFollowPath, PauseBudgetCapsMovementAndReachesZero)
{
    Boid.m_fPauseMovementAtDistanc = 0.25f;
    Boid.FollowPath(1.0f);
    ExpectPosition(Boid.m_kPosition, 0.25f, 0.0f, 0.0f);
    ExpectPosition(Boid.m_Tracker, 0.0f, 0.0f, 0.0f);
    EXPECT_FLOAT_EQ(Boid.m_fPauseMovementAtDistanc, 0.0f);
    EXPECT_FLOAT_EQ(Boid.m_fSpeedMultiplier, 1.0f);
}

TEST_F(ZHumanBoidFollowPath, PauseRemainderWithinToleranceSnapsToZero)
{
    Boid.m_fPauseMovementAtDistanc = 1.05f;
    Boid.FollowPath(1.0f);
    ExpectPosition(Boid.m_kPosition, 1.0f, 0.0f, 0.0f);
    ExpectPosition(Boid.m_Tracker, 0.0f, 0.0f, 0.0f);
    EXPECT_FLOAT_EQ(Boid.m_fPauseMovementAtDistanc, 0.0f);
}

TEST_F(ZHumanBoidFollowPath, ZeroPauseBudgetDoesNotMoveEitherPoint)
{
    Boid.m_fPauseMovementAtDistanc = 0.0f;
    Boid.FollowPath(1.0f);
    ExpectPosition(Boid.m_kPosition, 0.0f, 0.0f, 0.0f);
    ExpectPosition(Boid.m_Tracker, 0.0f, 0.0f, 0.0f);
    EXPECT_FLOAT_EQ(Boid.m_fPauseMovementAtDistanc, 0.0f);
}

TEST_F(ZHumanBoidFollowPath, ZeroTimeOrMultiplierDoesNotMoveOrConsumePositivePauseBudget)
{
    for (bool zeroTime : {false, true})
    {
        SCOPED_TRACE(zeroTime);
        Boid.m_fSpeedMultiplier = zeroTime ? 1.0f : 0.0f;
        Boid.m_fPauseMovementAtDistanc = 2.0f;
        Boid.FollowPath(zeroTime ? 0.0f : 1.0f);
        ExpectPosition(Boid.m_kPosition, 0.0f, 0.0f, 0.0f);
        ExpectPosition(Boid.m_Tracker, 0.0f, 0.0f, 0.0f);
        EXPECT_FLOAT_EQ(Boid.m_fPauseMovementAtDistanc, 2.0f);
    }
}

TEST_F(ZHumanBoidFollowPath, MoveTrackerFollowsAdvancedPositionRatherThanPullingItBack)
{
    Boid.FollowPath(1.0f);
    Boid.MoveTracker(1.0f, 1000.0f, -1000.0f, 0.25f);
    ExpectPosition(Boid.m_kPosition, 1.0f, 0.0f, 0.0f);
    ExpectPosition(Boid.m_Tracker, 0.25f, 0.0f, 0.0f);
    EXPECT_FLOAT_EQ(Boid.m_fSpeed, 1.0f);
    EXPECT_FLOAT_EQ(Boid.m_ActualSpeed, 1.0f);
}

TEST_F(ZHumanBoidFollowPath, FollowQueryAndDistanceBasedTrackerStepProgressBeyondLookaheadRadius)
{
    Boid.m_fMaxSpeed = 2.0f;
    Boid.m_Targets[0].m_vPos = ZVector3(30.0f, 0.0f, 0.0f);
    for (int tick = 0; tick < 24; ++tick)
    {
        SCOPED_TRACE(tick);
        const float trackerBefore = tick * 0.25f;
        Boid.FollowPath(0.25f);
        ExpectPosition(Boid.m_kPosition, trackerBefore + 1.0f, 0.0f, 0.0f);
        ExpectPosition(Boid.m_Tracker, trackerBefore, 0.0f, 0.0f);

        BoidLocomotionResult info;
        info.Query(Boid);
        EXPECT_FLOAT_EQ(info.CurrentSpeed, tick == 0 ? 0.0f : 1.0f);
        ExpectDirection(info.CurrentDirection, 1.0f, 0.0f);
        ExpectDirection(info.WantedDirection, 1.0f, 0.0f);
        EXPECT_FLOAT_EQ(info.Distance, 30.0f - trackerBefore);
        EXPECT_FLOAT_EQ(info.NextSpeed, 0.0f);
        ExpectDirection(info.NextDirection, 0.0f, 0.0f);

        // Current public API takes speed first, distance second, then elapsed time.
        Boid.MoveTrackerAndSetSpeed(1.0f, 0.25f, 0.25f);
        ExpectPosition(Boid.m_kPosition, trackerBefore + 1.0f, 0.0f, 0.0f);
        ExpectPosition(Boid.m_Tracker, trackerBefore + 0.25f, 0.0f, 0.0f);
        EXPECT_FLOAT_EQ(Boid.m_fSpeed, 1.0f);
        EXPECT_FLOAT_EQ(Boid.m_ActualSpeed, 1.0f);
        EXPECT_FLOAT_EQ(Boid.TrackerDistance(), 0.75f);
        EXPECT_FLOAT_EQ(Boid.m_fRemaining, 0.0f);
        EXPECT_FLOAT_EQ(Boid.m_fPauseMovementAtDistanc, -1.0f);
    }
    EXPECT_FLOAT_EQ(Boid.m_kPosition.x, 6.75f);
    EXPECT_FLOAT_EQ(Boid.m_Tracker.x, 6.0f);
    EXPECT_GT(Boid.m_kPosition.x, 5.0f * Boid.m_TrackerDist);
    EXPECT_GT(Boid.m_Tracker.x, 5.0f * Boid.m_TrackerDist);
}
