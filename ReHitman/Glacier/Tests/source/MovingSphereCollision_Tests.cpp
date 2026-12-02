#include <Tests/EngineFixture.h>

#include <Glacier/Physics/ZCollisionBox.h>
#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/Physics/SExtendedImpactInfo.h>

#include <cstddef>
#include <cstring>

namespace
{
    using namespace Glacier;

    // Serialized records have float-aligned stride, without the header's tail alignment.
#pragma pack(push, 4)
    struct TriangleRecord
    {
        ZRawStrip Header {};
        float Vertices[3][3] {};
    };
#pragma pack(pop)
    static_assert(alignof(TriangleRecord) == alignof(float));
    static_assert(offsetof(TriangleRecord, Vertices) == sizeof(ZRawStrip));
    static_assert(sizeof(TriangleRecord) == sizeof(ZRawStrip) + 9 * sizeof(float));

    class MovingSphereCollisionTest : public Tests::EngineFixture, public testing::WithParamInterface<bool>
    {
    protected:
        void SetUp() override
        {
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().DeltaFrameTime = 1.0f / 60.0f;
            SysInterface().m_fFramesPerSecond = 60.0f;
            PreviousCollision = ZCollisionBase::s_pCollisionBase;
            ZCollisionBase::s_pCollisionBase = &Collision;
            float identity[9];
            mreset(identity);
            const float origin[3] = { 0.0f, 0.0f, 0.0f };
            const float dimensions[3] = { 2000.0f, 2000.0f, 2000.0f };
            Box.SetBox(identity, origin, dimensions);
            Box.SetMemBuffer(reinterpret_cast<char*>(Records), sizeof(Records));
            Box.m_lNrStrips = 0;
        }

        void TearDown() override
        {
            ZCollisionBase::s_pCollisionBase = PreviousCollision;
            EngineFixture::TearDown();
        }

        TriangleRecord& AddTriangle(const float (&vertices)[3][3])
        {
            auto& record = Records[Box.m_lNrStrips++];
            record.Header.m_lLength = GetParam() ? 0x80000001u : 3u;
            record.Header.m_lTriangleStartNr = 100 + Box.m_lNrStrips;
            // Prim 0 uses the real FindMaterialDescriptor fallback (descriptor 1).
            record.Header.m_HitCache.___u0.__s0.lIdHi = 0;
            record.Header.m_HitCache.___u0.__s0.lIdLo = 20 + Box.m_lNrStrips;
            std::memcpy(record.Vertices, vertices, sizeof(record.Vertices));
            return record;
        }

        void AddFloor()
        {
            const float vertices[3][3] = { {-1000.0f, 0.0f, -1000.0f}, {1000.0f, 0.0f, -1000.0f}, {0.0f, 0.0f, 1000.0f} };
            AddTriangle(vertices);
        }

        void AddWall()
        {
            const float vertices[3][3] = { {0.0f, -1000.0f, -1000.0f}, {0.0f, 1000.0f, -1000.0f}, {0.0f, 0.0f, 1000.0f} };
            AddTriangle(vertices);
        }

        bool Move(const ZVector3& from, ZVector3& to, ZVector3& speed)
        {
            return Box.MovingSphereCollision(&Impact, from, to, Radius, speed);
        }

        ZCollisionWintel Collision {false};
        ZCollisionBase* PreviousCollision = nullptr;
        ZCollisionBox Box;
        TriangleRecord Records[4] {};
        ZSphereImpact Impact {};
        ZVector3 Radius {10.0f, 40.0f, 10.0f};
        static constexpr float Skin = 0.00012207031f;
    };

    TEST_P(MovingSphereCollisionTest, BoxSegmentHitsNativeFloorFaceAndRejectsBackFace)
    {
        AddFloor();
        SExtendedImpactInfo impact;
        impact.fPercent = 0.1f; // Native queries reset their own segment limit.
        EXPECT_TRUE(Box.CalcLineCollisionLocal(&impact, ZVector3(0.0f, 2.0f, 0.0f),
            ZVector3(0.0f, -4.0f, 0.0f), false));
        EXPECT_FLOAT_EQ(impact.fPercent, 0.5f);
        EXPECT_EQ(impact.vPosition, ZVector3(0.0f));
        EXPECT_EQ(impact.m_iColiMaterialDescId, 1u);
        EXPECT_EQ(impact.lTriangleNr, -1);
        EXPECT_EQ(impact.m_HitCache.___u0.lId, Records[0].Header.m_HitCache.___u0.lId);
        EXPECT_FALSE(Box.CalcLineCollisionLocal(&impact, ZVector3(0.0f, -2.0f, 0.0f),
            ZVector3(0.0f, 4.0f, 0.0f), false));
        EXPECT_FLOAT_EQ(impact.fPercent, 1.0f);
        EXPECT_TRUE(Box.CalcLineCollisionLocal(&impact, ZVector3(0.0f, -2.0f, 0.0f),
            ZVector3(0.0f, 4.0f, 0.0f), true));
        EXPECT_FALSE(Box.CalcLineCollisionLocal(&impact, ZVector3(0.0f, 2.0f, 0.0f),
            ZVector3(0.0f, -2.0f, 0.0f), false)); // PC requires t < 1.
    }

    TEST_P(MovingSphereCollisionTest, BoxSegmentHitsBothTrianglesWithNativeStripParity)
    {
        alignas(float) char geometry[sizeof(ZRawStrip) + 18 * sizeof(float)] {};
        ZRawStrip header {};
        header.m_lLength = GetParam() ? 0x80000002u : 4u;
        const float stripVertices[4][3] = {
            {-10.0f, 0.0f, -10.0f}, {10.0f, 0.0f, -10.0f},
            {-10.0f, 0.0f, 10.0f}, {10.0f, 0.0f, 10.0f}
        };
        const float listVertices[6][3] = {
            {-10.0f, 0.0f, -10.0f}, {10.0f, 0.0f, -10.0f}, {-10.0f, 0.0f, 10.0f},
            {10.0f, 0.0f, 10.0f}, {-10.0f, 0.0f, 10.0f}, {10.0f, 0.0f, -10.0f}
        };
        std::memcpy(geometry, &header, sizeof(header));
        if (GetParam()) std::memcpy(geometry + sizeof(header), listVertices, sizeof(listVertices));
        else std::memcpy(geometry + sizeof(header), stripVertices, sizeof(stripVertices));
        Box.SetMemBuffer(geometry, sizeof(geometry));
        Box.m_lNrStrips = 1;
        for (float x : {-5.0f, 5.0f})
        {
            SExtendedImpactInfo impact;
            EXPECT_TRUE(Box.CalcLineCollisionLocal(&impact, ZVector3(x, 2.0f, x),
                ZVector3(0.0f, -4.0f, 0.0f), false));
            EXPECT_FLOAT_EQ(impact.fPercent, 0.5f);
            EXPECT_FLOAT_EQ(impact.vPosition.y, 0.0f);
        }
    }

    TEST_P(MovingSphereCollisionTest, FallingSphereLandsOnRealFloorAndRecordsImpact)
    {
        AddFloor();
        const ZVector3 from(0.0f, 45.0f, 0.0f);
        ZVector3 to(0.0f, 35.0f, 0.0f);
        ZVector3 speed(0.0f, -10.0f, 0.0f);
        EXPECT_TRUE(Move(from, to, speed));
        EXPECT_NEAR(to.y, 40.0f * (1.0f + Skin), 0.0001f);
        EXPECT_FLOAT_EQ(to.x, 0.0f);
        EXPECT_FLOAT_EQ(to.z, 0.0f);
        EXPECT_GE(speed.y, -10.0f);
        EXPECT_LE(speed.y, 0.0f);
        ASSERT_EQ(Impact.m_lNrActiveImpacts, 1u);
        EXPECT_EQ(Impact.m_ActiveImpacts[0].m_lType, 64u);
        EXPECT_EQ(Impact.m_ActiveImpacts[0].m_lImpactTriangleNr, 101u);
        EXPECT_EQ(Impact.m_ActiveImpacts[0].m_StripId.___u0.lId, Records[0].Header.m_HitCache.___u0.lId);
        EXPECT_FALSE(Impact.m_ActiveImpacts[0].m_bInvalid);
        EXPECT_EQ(Impact.m_iGroundMaterial, 1);
    }

    TEST_P(MovingSphereCollisionTest, LandingBeyondOldPositionCleanupToleranceStillSetsGroundContact)
    {
        AddFloor();
        const ZVector3 from(0.0f, 50.0f, 0.0f);
        ZVector3 to(0.0f, 35.0f, 0.0f);
        ZVector3 speed(0.0f, -15.0f, 0.0f);
        EXPECT_TRUE(Move(from, to, speed));
        EXPECT_NEAR(to.y, 40.0f * (1.0f + Skin), 0.0001f);
        // Native cleanup uses the old center: 50/40 exceeds 1 + |inverse radii|.
        EXPECT_EQ(Impact.m_lNrActiveImpacts, 0u);
        EXPECT_TRUE(Impact.m_bGroundContact);
    }

    TEST_P(MovingSphereCollisionTest, GroundedNextStepStopsFallingAndSlidesAlongFloor)
    {
        AddFloor();
        ZVector3 from(0.0f, 50.0f, 0.0f);
        ZVector3 to(0.0f, 35.0f, 0.0f);
        ZVector3 speed(0.0f, -15.0f, 0.0f);
        ASSERT_TRUE(Move(from, to, speed));
        from = to;
        to = ZVector3(5.0f, from.y - 2.0f, 3.0f);
        speed = ZVector3(5.0f, -2.0f, 3.0f);
        EXPECT_TRUE(Move(from, to, speed));
        EXPECT_NEAR(to.y, from.y, 0.0001f);
        EXPECT_NEAR(speed.y, 0.0f, 0.0001f);
        EXPECT_NEAR(speed.x, 5.0f, 0.0001f);
        EXPECT_NEAR(speed.z, 3.0f, 0.0001f);
    }

    TEST_P(MovingSphereCollisionTest, WallPushoutPreservesTangentialSlidingWithoutGroundContact)
    {
        AddWall();
        const ZVector3 from(11.0f, 50.0f, -5.0f);
        ZVector3 to(8.0f, 50.0f, 0.0f);
        ZVector3 speed(-3.0f, 0.0f, 5.0f);
        EXPECT_FALSE(Move(from, to, speed));
        EXPECT_NEAR(to.x, 10.0f * (1.0f + Skin), 0.0001f);
        EXPECT_FLOAT_EQ(to.y, 50.0f);
        EXPECT_FLOAT_EQ(to.z, 0.0f);
        EXPECT_NEAR(speed.z, 5.0f, 0.0001f);
        EXPECT_FALSE(Impact.m_bGroundContact);
        EXPECT_EQ(Impact.m_lNrActiveImpacts, 1u);
    }

    TEST_P(MovingSphereCollisionTest, FloorWallCornerResolvesBothPlanesOverSuccessiveIterations)
    {
        AddFloor();
        AddWall();
        const ZVector3 from(11.0f, 45.0f, -5.0f);
        ZVector3 to(8.0f, 35.0f, 0.0f);
        ZVector3 speed(-3.0f, -10.0f, 5.0f);
        EXPECT_TRUE(Move(from, to, speed));
        EXPECT_NEAR(to.x, 10.0f * (1.0f + Skin), 0.0001f);
        EXPECT_NEAR(to.y, 40.0f * (1.0f + Skin), 0.0001f);
        EXPECT_FLOAT_EQ(to.z, 0.0f);
        EXPECT_NEAR(speed.z, 5.0f, 0.0001f);
        EXPECT_EQ(Impact.m_lNrActiveImpacts, GetParam() ? 3u : 2u);
    }

    TEST_P(MovingSphereCollisionTest, CeilingPushoutDoesNotSetGroundContact)
    {
        AddFloor();
        const ZVector3 from(0.0f, -50.0f, 0.0f);
        ZVector3 to(0.0f, -35.0f, 0.0f);
        ZVector3 speed(0.0f, 15.0f, 0.0f);
        EXPECT_FALSE(Move(from, to, speed));
        EXPECT_NEAR(to.y, -40.0f * (1.0f + Skin), 0.0001f);
        EXPECT_GE(speed.y, 0.0f);
        EXPECT_LE(speed.y, 15.0f);
        EXPECT_FALSE(Impact.m_bGroundContact);
    }

    TEST_P(MovingSphereCollisionTest, PushoutDoesNotInjectUnrequestedHorizontalSpeed)
    {
        AddWall();
        const ZVector3 from(8.0f, 50.0f, 0.0f);
        ZVector3 to(8.0f, 45.0f, 0.0f);
        ZVector3 speed(0.0f, -5.0f, 0.0f);
        EXPECT_FALSE(Move(from, to, speed));
        EXPECT_NEAR(to.x, 10.0f * (1.0f + Skin), 0.0001f);
        EXPECT_FLOAT_EQ(speed.x, 0.0f);
        EXPECT_FLOAT_EQ(speed.z, 0.0f);
        EXPECT_FLOAT_EQ(speed.y, -5.0f);
    }

    TEST_P(MovingSphereCollisionTest, StairThresholdClassifiesAndFlattensPushDirection)
    {
        float triangle[3][3] = { {-10.0f, -10.0f, -10.0f}, {10.0f, 10.0f, -10.0f}, {0.0f, 0.0f, 10.0f} };
        const float diagonal = std::sqrt(0.5f);
        float center[3] = {-0.75f * diagonal, 0.75f * diagonal, 0.0f};
        SPushWork work {};
        EXPECT_EQ(Box.PushSphereOutOfTriangle(&Impact, triangle, center, 1.0f, &work, 0, 0.7f), 64u);
        EXPECT_TRUE(Impact.m_bGroundContact);
        EXPECT_EQ(Impact.m_iGroundMaterial, 1);
        EXPECT_FLOAT_EQ(work.vDir.x, 0.0f);
        EXPECT_FLOAT_EQ(work.vDir.y, -1.0f);
        // Projection subtracts corners at +/-10 in float before recovering the penetration.
        EXPECT_NEAR(work.fScaledDist, 0.25f / diagonal, 0.000002f);

        Impact = {};
        work = {};
        triangle[0][1] = -20.0f;
        triangle[1][1] = 20.0f;
        const float inverseLength = 1.0f / std::sqrt(5.0f);
        vset(center, -1.5f * inverseLength, 0.75f * inverseLength, 0.0f);
        EXPECT_EQ(Box.PushSphereOutOfTriangle(&Impact, triangle, center, 1.0f, &work, 0, 0.7f), 64u);
        EXPECT_FALSE(Impact.m_bGroundContact);
        EXPECT_NEAR(work.vDir.x, 1.0f, 0.000001f);
        EXPECT_FLOAT_EQ(work.vDir.y, 0.0f);
        EXPECT_NEAR(work.fScaledDist, 0.25f / (2.0f * inverseLength), 0.000001f);
    }

    TEST_P(MovingSphereCollisionTest, EmptyGeometryDoesNotFabricateFloorOrChangeSpeed)
    {
        const ZVector3 from(0.0f, -540.0f, 0.0f);
        ZVector3 to(4.0f, -550.0f, 2.0f);
        ZVector3 speed(4.0f, -10.0f, 2.0f);
        EXPECT_FALSE(Move(from, to, speed));
        EXPECT_FLOAT_EQ(to.x, 4.0f);
        EXPECT_FLOAT_EQ(to.y, -550.0f);
        EXPECT_FLOAT_EQ(to.z, 2.0f);
        EXPECT_FLOAT_EQ(speed.x, 4.0f);
        EXPECT_FLOAT_EQ(speed.y, -10.0f);
        EXPECT_FLOAT_EQ(speed.z, 2.0f);
        EXPECT_EQ(Impact.m_lNrActiveImpacts, 0u);
    }

    TEST_P(MovingSphereCollisionTest, NonzeroVerticalSpeedResetsStaleGroundContact)
    {
        Impact.m_bGroundContact = true;
        Impact.m_lNrActiveImpacts = 3;
        const ZVector3 from(0.0f, 50.0f, 0.0f);
        ZVector3 to(0.0f, 55.0f, 0.0f);
        ZVector3 speed(0.0f, 5.0f, 0.0f);
        EXPECT_FALSE(Move(from, to, speed));
        EXPECT_FALSE(Impact.m_bGroundContact);
        EXPECT_EQ(Impact.m_lNrActiveImpacts, 0u);
    }

    TEST_P(MovingSphereCollisionTest, ZeroVerticalSpeedPreservesPreviousGroundContact)
    {
        Impact.m_bGroundContact = true;
        const ZVector3 from(0.0f, 50.0f, 0.0f);
        ZVector3 to(5.0f, 50.0f, 0.0f);
        ZVector3 speed(5.0f, 0.0f, 0.0f);
        EXPECT_TRUE(Move(from, to, speed));
        EXPECT_TRUE(Impact.m_bGroundContact);
        EXPECT_FLOAT_EQ(speed.x, 5.0f);
    }

    TEST_P(MovingSphereCollisionTest, TranslatedQueryBoxConvertsResolvedPositionBackToRoot)
    {
        AddFloor();
        Box.m_vBoxPosition = ZVector3(100.0f, -600.0f, 200.0f);
        const ZVector3 from(100.0f, -550.0f, 200.0f);
        ZVector3 to(100.0f, -565.0f, 200.0f);
        ZVector3 speed(0.0f, -15.0f, 0.0f);
        EXPECT_TRUE(Move(from, to, speed));
        EXPECT_NEAR(to.y, -600.0f + 40.0f * (1.0f + Skin), 0.0001f);
        EXPECT_FLOAT_EQ(to.x, 100.0f);
        EXPECT_FLOAT_EQ(to.z, 200.0f);
    }

    TEST_P(MovingSphereCollisionTest, CollisionSpeedUsesFrameTimeAndFramesPerSecond)
    {
        AddWall();
        Box.OverrideFrameTime(TIMETYPE(0), 1.0f / 30.0f);
        SysInterface().m_fTimeMultiplier = 7.0f;
        const ZVector3 from(15.0f, 50.0f, -5.0f);
        ZVector3 to(8.0f, 50.0f, 0.0f);
        ZVector3 speed(-7.0f, 0.0f, 5.0f);
        EXPECT_FALSE(Move(from, to, speed));
        EXPECT_NEAR(speed.x, (to.x - from.x) / 2.0f, 0.0001f);
        EXPECT_NEAR(speed.z, 2.5f, 0.0001f);
    }

    TEST_P(MovingSphereCollisionTest, ZeroFrameScaleProducesZeroRecoveredSpeed)
    {
        AddWall();
        SysInterface().DeltaFrameTime = 0.0f;
        const ZVector3 from(15.0f, 50.0f, -5.0f);
        ZVector3 to(8.0f, 50.0f, 0.0f);
        ZVector3 speed(-7.0f, 0.0f, 5.0f);
        EXPECT_FALSE(Move(from, to, speed));
        EXPECT_FLOAT_EQ(speed.x, 0.0f);
        EXPECT_FLOAT_EQ(speed.y, 0.0f);
        EXPECT_FLOAT_EQ(speed.z, 0.0f);
    }

    TEST_P(MovingSphereCollisionTest, DegenerateTriangleIsSkippedBeforeNextRecord)
    {
        const float degenerate[3][3] = { {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f} };
        AddTriangle(degenerate);
        AddFloor();
        const ZVector3 from(0.0f, 45.0f, 0.0f);
        ZVector3 to(0.0f, 35.0f, 0.0f);
        ZVector3 speed(0.0f, -10.0f, 0.0f);
        EXPECT_TRUE(Move(from, to, speed));
        ASSERT_EQ(Impact.m_lNrActiveImpacts, 1u);
        EXPECT_EQ(Impact.m_ActiveImpacts[0].m_lImpactTriangleNr, 102u);
    }

    TEST_P(MovingSphereCollisionTest, PushoutKeepsDeepestWorkButRecordsNativeEncodingPolicy)
    {
        AddFloor();
        AddWall();
        ZVector3 center(8.0f, 35.0f, 0.0f);
        SPushWork work {};
        EXPECT_TRUE(Box.PushSphereOutOfMesh(&Impact, center, Radius, &work));
        EXPECT_NEAR(work.fScaledDist, 0.2f, 0.000001f);
        EXPECT_FLOAT_EQ(work.vDir.x, -1.0f);
        EXPECT_FLOAT_EQ(work.vDir.y, 0.0f);
        EXPECT_TRUE(Impact.m_bGroundContact);
        EXPECT_EQ(Impact.m_lNrActiveImpacts, GetParam() ? 2u : 1u);
        EXPECT_EQ(Impact.m_ActiveImpacts[Impact.m_lNrActiveImpacts - 1].m_lImpactTriangleNr, 102u);
        // Gathering a push does not itself displace the center.
        EXPECT_FLOAT_EQ(center.x, 8.0f);
        EXPECT_FLOAT_EQ(center.y, 35.0f);
    }

    TEST_P(MovingSphereCollisionTest, SecondTriangleUsesNativeVertexStrideAndTriangleNumber)
    {
        struct TwoTriangleRecord
        {
            ZRawStrip Header {};
            float Vertices[6][3] {};
        } record;
        static_assert(offsetof(TwoTriangleRecord, Vertices) == sizeof(ZRawStrip));
        record.Header.m_lLength = GetParam() ? 0x80000002u : 4u;
        record.Header.m_lTriangleStartNr = 200;
        const float vertices[4][3] = {
            {0.0f, 0.0f, 0.0f}, {1000.0f, 0.0f, 0.0f},
            {0.0f, 0.0f, 1000.0f}, {1000.0f, 0.0f, 1000.0f}
        };
        if (GetParam())
        {
            const uint32_t corners[6] = {0, 1, 2, 1, 2, 3};
            for (uint32_t i = 0; i < 6; ++i)
                vcpy(record.Vertices[i], vertices[corners[i]]);
        }
        else
        {
            std::memcpy(record.Vertices, vertices, sizeof(vertices));
        }
        Box.SetMemBuffer(reinterpret_cast<char*>(&record), sizeof(record));
        Box.m_lNrStrips = 1;
        const ZVector3 from(750.0f, 45.0f, 750.0f);
        ZVector3 to(750.0f, 35.0f, 750.0f);
        ZVector3 speed(0.0f, -10.0f, 0.0f);
        EXPECT_TRUE(Move(from, to, speed));
        EXPECT_NEAR(to.y, 40.0f * (1.0f + Skin), 0.0001f);
        ASSERT_EQ(Impact.m_lNrActiveImpacts, 1u);
        EXPECT_EQ(Impact.m_ActiveImpacts[0].m_lImpactTriangleNr, 201u);
        EXPECT_FLOAT_EQ(Impact.m_ActiveImpacts[0].m_vCorner1.x, 1000.0f);
        EXPECT_FLOAT_EQ(Impact.m_ActiveImpacts[0].m_vCorner2.z, 1000.0f);
        EXPECT_FLOAT_EQ(Impact.m_ActiveImpacts[0].m_vCorner3.x, 1000.0f);
    }

    TEST_P(MovingSphereCollisionTest, QueryBoundsClampEvenWithoutGeometry)
    {
        Box.m_vBoxDimensions = ZVector3(100.0f, 100.0f, 100.0f);
        const ZVector3 from(80.0f, 50.0f, 0.0f);
        ZVector3 to(200.0f, 50.0f, 0.0f);
        ZVector3 speed(120.0f, 0.0f, 0.0f);
        EXPECT_FALSE(Move(from, to, speed));
        EXPECT_FLOAT_EQ(to.x, 90.0f);
        EXPECT_FLOAT_EQ(speed.x, 120.0f);
    }

    TEST_P(MovingSphereCollisionTest, OptionalPushBoxResolvesWithoutTriangleGeometry)
    {
        float identity[9];
        mreset(identity);
        const float origin[3] = {0.0f, 0.0f, 0.0f};
        const float dimensions[3] = {5.0f, 5.0f, 5.0f};
        Box.SetPushBox(identity, origin, dimensions);
        const ZVector3 from(20.0f, 0.0f, 0.0f);
        ZVector3 to(12.0f, 0.0f, 0.0f);
        ZVector3 speed(-8.0f, 0.0f, 0.0f);
        EXPECT_FALSE(Move(from, to, speed));
        EXPECT_NEAR(to.x, 15.01f, 0.0001f);
        EXPECT_FLOAT_EQ(to.y, 0.0f);
        EXPECT_FLOAT_EQ(to.z, 0.0f);
        EXPECT_EQ(Impact.m_lNrActiveImpacts, 0u);
    }

    INSTANTIATE_TEST_SUITE_P(RealPackedGeometry, MovingSphereCollisionTest,
        testing::Bool(), [](const testing::TestParamInfo<bool>& info) {
            return info.param ? "TriangleList" : "TriangleStrip";
        });

    TEST(MovingSphereTriangleTest, FaceContactWorksFromBothSides)
    {
        ZCollisionBox box;
        float triangle[3][3] = { {-10.0f, 0.0f, -10.0f}, {10.0f, 0.0f, -10.0f}, {0.0f, 0.0f, 10.0f} };
        float center[3] = {0.0f, 0.75f, 0.0f};
        float direction[3];
        float distance;
        EXPECT_EQ(box.CollideSphereAndTriangle(triangle, center, 1.0f, direction, distance), 64u);
        EXPECT_FLOAT_EQ(direction[1], -1.0f);
        EXPECT_NEAR(distance, 0.25f, 0.000001f);
        center[1] = -0.75f;
        EXPECT_EQ(box.CollideSphereAndTriangle(triangle, center, 1.0f, direction, distance), 64u);
        EXPECT_FLOAT_EQ(direction[1], 1.0f);
        EXPECT_NEAR(distance, 0.25f, 0.000001f);
    }

    TEST(MovingSphereTriangleTest, EdgeAndVertexContactsUseNearestFeature)
    {
        ZCollisionBox box;
        float triangle[3][3] = { {0.0f, 0.0f, 0.0f}, {10.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 10.0f} };
        float center[3] = {5.0f, 0.0f, -0.5f};
        float direction[3];
        float distance;
        EXPECT_EQ(box.CollideSphereAndTriangle(triangle, center, 1.0f, direction, distance), 1u);
        EXPECT_FLOAT_EQ(direction[2], 1.0f);
        EXPECT_NEAR(distance, 0.5f, 0.000001f);
        vset(center, -0.3f, 0.0f, -0.4f);
        EXPECT_EQ(box.CollideSphereAndTriangle(triangle, center, 1.0f, direction, distance), 8u);
        EXPECT_NEAR(distance, 0.5f, 0.000001f);
        EXPECT_NEAR(direction[0], 0.6f, 0.000001f);
        EXPECT_NEAR(direction[2], 0.8f, 0.000001f);
    }

    TEST(MovingSphereTriangleTest, DegenerateAndDistantTrianglesDoNotCollide)
    {
        ZCollisionBox box;
        float triangle[3][3] = { {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {2.0f, 0.0f, 0.0f} };
        float center[3] = {0.0f, 0.5f, 0.0f};
        float direction[3];
        float distance;
        EXPECT_EQ(box.CollideSphereAndTriangle(triangle, center, 1.0f, direction, distance), 0u);
        triangle[2][2] = 2.0f;
        center[1] = 3.0f;
        EXPECT_EQ(box.CollideSphereAndTriangle(triangle, center, 1.0f, direction, distance), 0u);
    }

    TEST(MovingSphereTriangleTest, TiltedFaceUsesNormalAndBarycentricMatrixColumns)
    {
        ZCollisionBox box;
        float triangle[3][3] = { {-10.0f, -10.0f, -10.0f}, {10.0f, 10.0f, -10.0f}, {0.0f, 0.0f, 10.0f} };
        const float diagonal = std::sqrt(0.5f);
        float center[3] = {-0.75f * diagonal, 0.75f * diagonal, 0.0f};
        float direction[3];
        float distance;
        EXPECT_EQ(box.CollideSphereAndTriangle(triangle, center, 1.0f, direction, distance), 64u);
        EXPECT_NEAR(distance, 0.25f, 0.000001f);
        EXPECT_NEAR(direction[0], diagonal, 0.000001f);
        EXPECT_NEAR(direction[1], -diagonal, 0.000001f);
        EXPECT_NEAR(direction[2], 0.0f, 0.000001f);
    }

    TEST(MovingSphereTriangleTest, SegmentBeforeStartUsesStartVertexRatherThanInfiniteLine)
    {
        ZCollisionBox box;
        const float point[3] = {-0.5f, 0.0f, 0.0f};
        const float a[3] = {0.0f, 0.0f, 0.0f};
        const float b[3] = {1.0f, 0.0f, 0.0f};
        float t;
        float minDistance = 1.0f;
        float distance;
        float direction[3];
        EXPECT_EQ(box.DistPointLineVar2(point, a, b, &t, &minDistance, &distance, direction, 8, 16, 1), 8u);
        EXPECT_FLOAT_EQ(t, 0.0f);
        EXPECT_FLOAT_EQ(distance, 0.5f);
        EXPECT_FLOAT_EQ(direction[0], -1.0f);
    }

    TEST(MovingSphereTriangleTest, CleanupCompactsAcrossConsecutiveRejectedImpacts)
    {
        ZCollisionBox box;
        ZSphereImpact impact {};
        impact.m_lNrActiveImpacts = 3;
        const float center[3] = {0.0f, 0.0f, 0.0f};
        const float radius[3] = {1.0f, 1.0f, 1.0f};
        for (uint32_t i = 0; i < 3; ++i)
        {
            impact.m_ActiveImpacts[i].m_lType = 8;
            impact.m_ActiveImpacts[i].m_lImpactTriangleNr = 10 + i;
            impact.m_ActiveImpacts[i].m_vCorner1 = ZVector3(i == 2 ? 0.0f : 100.0f, 0.0f, 0.0f);
        }
        box.CleanupActiveImpacts(center, radius, &impact);
        ASSERT_EQ(impact.m_lNrActiveImpacts, 1u);
        EXPECT_EQ(impact.m_ActiveImpacts[0].m_lImpactTriangleNr, 12u);
    }
}
