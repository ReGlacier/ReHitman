#include <gtest/gtest.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Geom/ZROOM.h>
#include <Tests/EngineFixture.h>
#include <cmath>

using namespace Glacier;

// Identity rotation in Glacier storage: rows are Z[0..2], Y[3..5], X[6..8].
static const float kIdentity[9] = {
    0.0f, 0.0f, 1.0f, // Z axis (0,0,1)
    0.0f, 1.0f, 0.0f, // Y axis (0,1,0)
    1.0f, 0.0f, 0.0f  // X axis (1,0,0)
};

static const float kOrigin[3] = { 0.0f, 0.0f, 0.0f };
static const float kUnitExtents[3] = { 1.0f, 1.0f, 1.0f };

// 90 degrees around Z: X -> (0,1,0), Y -> (-1,0,0), Z -> (0,0,1).
static const float kRotZ90[9] = {
    0.0f, 0.0f, 1.0f,  // Z axis (0,0,1)
    -1.0f, 0.0f, 0.0f, // Y axis (-1,0,0)
    0.0f, 1.0f, 0.0f   // X axis (0,1,0)
};

TEST(ZMath, rectBoxColi_IdentityOverlap)
{
    EXPECT_TRUE(rectBoxColi(kIdentity, kOrigin, kUnitExtents, kIdentity, kOrigin, kUnitExtents));
}

TEST(ZMath, rectBoxColi_SeparatedX)
{
    const float pos[3] = { 3.0f, 0.0f, 0.0f };

    EXPECT_FALSE(rectBoxColi(kIdentity, kOrigin, kUnitExtents, kIdentity, pos, kUnitExtents));
}

TEST(ZMath, rectBoxColi_TouchingX)
{
    // 2.0 == 1.0 + 1.0, faces exactly touch.
    const float pos[3] = { 2.0f, 0.0f, 0.0f };

    EXPECT_TRUE(rectBoxColi(kIdentity, kOrigin, kUnitExtents, kIdentity, pos, kUnitExtents));
}

TEST(ZMath, rectBoxColi_SeparatedY)
{
    const float pos[3] = { 0.0f, 3.0f, 0.0f };

    EXPECT_FALSE(rectBoxColi(kIdentity, kOrigin, kUnitExtents, kIdentity, pos, kUnitExtents));
}

TEST(ZMath, rectBoxColi_SeparatedZ)
{
    const float pos[3] = { 0.0f, 0.0f, 3.0f };

    EXPECT_FALSE(rectBoxColi(kIdentity, kOrigin, kUnitExtents, kIdentity, pos, kUnitExtents));
}

TEST(ZMath, rectBoxColi_OverlapAlongDiagonal)
{
    // Overlapping corners: |t| = (0.5, 0.5, 0.5), sum of half extents = (2, 2, 2).
    const float pos[3] = { 0.5f, 0.5f, 0.5f };

    EXPECT_TRUE(rectBoxColi(kIdentity, kOrigin, kUnitExtents, kIdentity, pos, kUnitExtents));
}

TEST(ZMath, rectBoxColi_Rotated90Z_Overlap)
{
    // Same center, any rotation must overlap.
    EXPECT_TRUE(rectBoxColi(kIdentity, kOrigin, kUnitExtents, kRotZ90, kOrigin, kUnitExtents));
}

TEST(ZMath, rectBoxColi_Rotated90Z_SeparatedX)
{
    // Box2 rotated 90 around Z: its world X extent is its local Y extent (1.0).
    // Sum of extents along X is 2.0, so distance 2.5 is a clear miss.
    const float pos[3] = { 2.5f, 0.0f, 0.0f };

    EXPECT_FALSE(rectBoxColi(kIdentity, kOrigin, kUnitExtents, kRotZ90, pos, kUnitExtents));
}

TEST(ZMath, rectBoxColi_Rotated90Z_OverlapX)
{
    // Distance 1.5 < 2.0 must hit even though box2 is rotated.
    const float pos[3] = { 1.5f, 0.0f, 0.0f };

    EXPECT_TRUE(rectBoxColi(kIdentity, kOrigin, kUnitExtents, kRotZ90, pos, kUnitExtents));
}

TEST(ZMath, rectBoxColi_DifferentExtents)
{
    const float big[3] = { 2.0f, 2.0f, 2.0f };
    const float pos[3] = { 2.5f, 0.0f, 0.0f };

    // 2.5 < 2.0 + 1.0 => hit.
    EXPECT_TRUE(rectBoxColi(kIdentity, kOrigin, big, kIdentity, pos, kUnitExtents));

    const float farPos[3] = { 3.5f, 0.0f, 0.0f };

    // 3.5 > 2.0 + 1.0 => miss.
    EXPECT_FALSE(rectBoxColi(kIdentity, kOrigin, big, kIdentity, farPos, kUnitExtents));
}

TEST(ZMath, rectBoxColi_Symmetric)
{
    const float pos[3] = { 1.5f, 0.25f, -0.5f };

    const bool forward = rectBoxColi(kIdentity, kOrigin, kUnitExtents, kRotZ90, pos, kUnitExtents);
    const bool reverse = rectBoxColi(kRotZ90, pos, kUnitExtents, kIdentity, kOrigin, kUnitExtents);

    EXPECT_EQ(forward, reverse);
}

TEST(ZMath, mmmul_AllowsInPlaceLeftOperand)
{
    float expected[9];
    mmmul(expected, kRotZ90, kRotZ90);

    float inPlace[9];
    std::memcpy(inPlace, kRotZ90, sizeof(inPlace));
    mmmul(inPlace, kRotZ90);

    for (int i = 0; i < 9; ++i)
        EXPECT_FLOAT_EQ(inPlace[i], expected[i]);
}

TEST(ZMath, qmul_MatchesPcComponentOrder)
{
    constexpr float h = 0.70710678118f;
    const float rotateX90[4] = {h, 0.0f, 0.0f, h};
    const float rotateY90[4] = {0.0f, h, 0.0f, h};
    float result[4];

    qmul(result, rotateX90, rotateY90);

    EXPECT_NEAR(result[0], 0.5f, 1.0e-6f);
    EXPECT_NEAR(result[1], 0.5f, 1.0e-6f);
    EXPECT_NEAR(result[2], 0.5f, 1.0e-6f);
    EXPECT_NEAR(result[3], 0.5f, 1.0e-6f);
}

TEST(ZMath, qtran_AllowsInPlaceVector)
{
    float quat[4] = {0.2f, -0.3f, 0.4f, std::sqrt(0.71f)};
    qnorm(quat);
    const float input[3] = {1.25f, -2.5f, 3.75f};
    float expected[3];
    qtran(expected, quat, input);

    float inPlace[3] = {input[0], input[1], input[2]};
    qtran(inPlace, quat, inPlace);

    for (int i = 0; i < 3; ++i)
        EXPECT_FLOAT_EQ(inPlace[i], expected[i]);
}

TEST(ZMath, quattomat_MatchesAxisAngleRotation)
{
    constexpr float kHalfSqrtTwo = 0.70710678118f;
    const float quat[4] = {0.0f, 0.0f, kHalfSqrtTwo, kHalfSqrtTwo};
    float matrix[9];

    quattomat(matrix, quat);

    for (int i = 0; i < 9; ++i)
        EXPECT_NEAR(matrix[i], kRotZ90[i], 1.0e-6f);
}

TEST(ZMath, quattomat_ProducesOrthonormalMatrix)
{
    float quat[4] = {0.2f, 0.3f, 0.4f, std::sqrt(0.71f)};
    float matrix[9];
    quattomat(matrix, quat);

    const float* axes[3] = {matrix + 6, matrix + 3, matrix};
    for (int i = 0; i < 3; ++i)
    {
        EXPECT_NEAR(vdot(axes[i], axes[i]), 1.0f, 1.0e-6f);
        for (int j = i + 1; j < 3; ++j)
            EXPECT_NEAR(vdot(axes[i], axes[j]), 0.0f, 1.0e-6f);
    }
}

// ------------------------------------------------------------------
// Convention audit: pins the rotated-storage contract (rows Z/Y/X at
// data[0..2]/[3..5]/[6..8]) for every core matrix/vector helper.
// ------------------------------------------------------------------

TEST(ZMath, mreset_MatchesRotatedIdentityAndIsIdentityForBothDirections)
{
    float m[9];
    mreset(m);

    for (int i = 0; i < 9; ++i)
        EXPECT_FLOAT_EQ(m[i], kIdentity[i]);

    // Identity must be neutral for the forward (vmtmul) and inverse (vmmul)
    // directions.
    const float v[3] = { 1.5f, -2.0f, 3.25f };
    float out[3];

    vmtmul(out, v, m);
    EXPECT_FLOAT_EQ(out[0], v[0]);
    EXPECT_FLOAT_EQ(out[1], v[1]);
    EXPECT_FLOAT_EQ(out[2], v[2]);

    vmmul(out, v, m);
    EXPECT_FLOAT_EQ(out[0], v[0]);
    EXPECT_FLOAT_EQ(out[1], v[1]);
    EXPECT_FLOAT_EQ(out[2], v[2]);
}

TEST(ZMath, Matrix3x3_Reset_MatchesMreset)
{
    Matrix3x3 m;
    m.Reset();

    for (int i = 0; i < 9; ++i)
        EXPECT_FLOAT_EQ(m.data[i], kIdentity[i]);

    EXPECT_FLOAT_EQ(m.XAxis().x, 1.0f);
    EXPECT_FLOAT_EQ(m.YAxis().y, 1.0f);
    EXPECT_FLOAT_EQ(m.ZAxis().z, 1.0f);
}

TEST(ZMath, vmtmul_WithRotZ90_SendsXToMinusY)
{
    // Verified behavior: vmtmul(v, m) = v * L(m) — for kRotZ90 this sends
    // X -> (0,-1,0). vmmul is its inverse (see roundtrip test).
    const float v[3] = { 1.0f, 0.0f, 0.0f };
    float out[3];

    vmtmul(out, v, kRotZ90);
    EXPECT_NEAR(out[0], 0.0f, 1.0e-6f);
    EXPECT_NEAR(out[1], -1.0f, 1.0e-6f);
    EXPECT_NEAR(out[2], 0.0f, 1.0e-6f);
}

TEST(ZMath, vmmul_WithRotZ90_SendsXToY)
{
    const float v[3] = { 1.0f, 0.0f, 0.0f };
    float out[3];

    vmmul(out, v, kRotZ90);
    EXPECT_NEAR(out[0], 0.0f, 1.0e-6f);
    EXPECT_NEAR(out[1], 1.0f, 1.0e-6f);
    EXPECT_NEAR(out[2], 0.0f, 1.0e-6f);
}

TEST(ZMath, tmat_InvolutionAndIdentityFixpoint)
{
    const float original[9] = { 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f };
    float once[9];
    float twice[9];

    tmat(once, original);
    tmat(twice, once);

    for (int i = 0; i < 9; ++i)
    {
        EXPECT_FLOAT_EQ(twice[i], original[i]);
    }

    float id[9];
    mreset(id);
    float idTransposed[9];
    tmat(idTransposed, id);

    for (int i = 0; i < 9; ++i)
        EXPECT_FLOAT_EQ(idTransposed[i], kIdentity[i]);
}

TEST(ZMath, mmmul_IdentityIsNeutralOnBothSides)
{
    float a[9];
    mreset(a);
    // Give 'a' a real rotation so the test is not all zeros.
    for (int i = 0; i < 9; ++i)
        a[i] = kRotZ90[i];

    float out[9];

    mmmul(out, a, kIdentity);
    for (int i = 0; i < 9; ++i)
        EXPECT_FLOAT_EQ(out[i], kRotZ90[i]);

    mmmul(out, kIdentity, a);
    for (int i = 0; i < 9; ++i)
        EXPECT_FLOAT_EQ(out[i], kRotZ90[i]);
}

TEST(ZMath, mrotaxis_ZeroAngle_ProducesRotatedIdentity)
{
    float m[9];
    mrotaxis(m, 0.0f, 0.0f, 0.0f, 1.0f);

    for (int i = 0; i < 9; ++i)
        EXPECT_NEAR(m[i], kIdentity[i], 1.0e-6f);
}

TEST(ZMath, mrotaxis_MatchesInverseQuatRotationForZ90)
{
    // PC 0x435B40 verified byte-equal to the local implementation. The original
    // mrotaxis encodes the opposite rotation sense to quattomat for the same
    // angle: mrotaxis(+90°, z) == tmat(quattomat(z+90°)).
    constexpr float kHalfSqrtTwo = 0.70710678118f;

    float fromAxis[9];
    mrotaxis(fromAxis, 90.0f, 0.0f, 0.0f, 1.0f);

    const float zQuat[4] = { 0.0f, 0.0f, kHalfSqrtTwo, kHalfSqrtTwo };
    float fromQuat[9];
    quattomat(fromQuat, zQuat);

    float inverse[9];
    tmat(inverse, fromQuat);

    for (int i = 0; i < 9; ++i)
        EXPECT_NEAR(fromAxis[i], inverse[i], 1.0e-5f);
}

TEST(ZMath, mattoquat_RoundTripsQuattomat)
{
    const float quat[4] = { 0.1f, 0.2f, 0.3f, std::sqrt(1.0f - 0.14f) };
    float matrix[9];
    quattomat(matrix, quat);

    float back[4];
    mattoquat(back, matrix);

    EXPECT_NEAR(back[0], quat[0], 1.0e-5f);
    EXPECT_NEAR(back[1], quat[1], 1.0e-5f);
    EXPECT_NEAR(back[2], quat[2], 1.0e-5f);
    EXPECT_NEAR(back[3], quat[3], 1.0e-5f);
}

TEST(ZMath, TransformRootVector_IsTransposeOfTransformLocalVector)
{
    const float v[3] = { 0.3f, -1.2f, 2.5f };

    float local[3] = { v[0], v[1], v[2] };
    vmtmul(local, kRotZ90);

    float back[3] = { local[0], local[1], local[2] };
    vmmul(back, kRotZ90);

    EXPECT_NEAR(back[0], v[0], 1.0e-5f);
    EXPECT_NEAR(back[1], v[1], 1.0e-5f);
    EXPECT_NEAR(back[2], v[2], 1.0e-5f);
}

// PC 0x436DC0 transforms each axis of the first operand through the second.
// Different rotation axes distinguish this from reversed-order multiplication.
TEST(ZMath, MmmulMatchesPcNonCommutingComposition)
{
    const float rotateX90[9] = {0, -1, 0, 0, 0, 1, 1, 0, 0};
    const float expected[9] = {1, 0, 0, 0, 0, 1, 0, 1, 0};
    float result[9];
    mmmul(result, rotateX90, kRotZ90);
    for (int i = 0; i < 9; ++i)
        EXPECT_FLOAT_EQ(result[i], expected[i]);

    ZMat3x3 inPlace(rotateX90);
    inPlace *= ZMat3x3(kRotZ90);
    for (int i = 0; i < 9; ++i)
        EXPECT_FLOAT_EQ(inPlace.data[i], expected[i]);
}

namespace
{
    class CreationPlacementTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            PreviousBuffer = ZGeomBuffer::m_Instance;
            PreviousEvents = ZEventBuffer::m_Instance;
            PreviousDeleteType = ZGeomBuffer::m_lDeleteGeomType;
            PreviousName = g_pGeomName;
            PreviousBase = g_pBaseGeom;
            EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 8, 4096, 256, 256);
            BaseCountBeforeTree = EngineData().m_pGeomBuffer->m_BaseGeomMemoryManager->Count();
            auto* base = ZGeomBuffer::Instance().AllocGeom("ROOT", ZROOM::m_TypeId, nullptr);
            ASSERT_NE(base, nullptr);
            Root = static_cast<ZROOM*>(base->GetGeom());
            EngineData().m_pRoot = Root;
        }

        void TearDown() override
        {
            // EngineFixture clears the global engine binding before destroying EngineData.
            // Delete the real pooled tree while its engine/list/ref services are still alive.
            EngineData().m_pRoot = nullptr;
            if (Root)
            {
                Root->Delete();
                Root = nullptr;
            }
            EXPECT_EQ(EngineData().m_pGeomBuffer->m_BaseGeomMemoryManager->Count(), BaseCountBeforeTree);
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        ZGROUP* AddGroup(ZGROUP* parent, const char* name)
        {
            return static_cast<ZGROUP*>(parent->CreateGeom(name, ZGROUP::m_TypeId, false));
        }

        ZROOM* Root = nullptr;
        uint32_t BaseCountBeforeTree = 0;
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };
}

// Actual PRP object #1446, stream offset 0x41802. PC GetRootTM 0x433540
// and GetRootMat 0x4325E0 preserve this matrix through identity ancestors.
TEST_F(CreationPlacementTest, MainMenuWheelchairPrpPlacementIsNotTransposed)
{
    const float matrix[9] = {0.128529f, 0, 0.991706f, 0, 1, 0, 0.991706f, 0, -0.128529f};
    const float position[3] = {858.1255f, 40, 1210.325f};
    auto* characters = AddGroup(Root, "Characters!M13");
    ASSERT_NE(characters, nullptr);
    auto* chair = AddGroup(characters, "Wheelchair");
    ASSERT_NE(chair, nullptr);
    auto* ground = AddGroup(chair, "Ground");
    ASSERT_NE(ground, nullptr);
    chair->SetMatrix(matrix);
    chair->SetPosition(position);

    ZMat3x3 world;
    ZVector3 worldPosition;
    ground->GetRootTM(world, worldPosition);
    for (int i = 0; i < 9; ++i)
        EXPECT_FLOAT_EQ(world.data[i], matrix[i]);
    for (int i = 0; i < 3; ++i)
        EXPECT_FLOAT_EQ(worldPosition.Get()[i], position[i]);

    ZVector3 point(10, 20, 30);
    ground->GetRootPoint(point);
    EXPECT_NEAR(point.x, 871.89843f, 0.001f);
    EXPECT_FLOAT_EQ(point.y, 60);
    EXPECT_NEAR(point.z, 1238.79089f, 0.001f);
}

TEST_F(CreationPlacementTest, RootPlacementUsesPcParentCompositionAndInverse)
{
    auto* parent = AddGroup(Root, "parent");
    ASSERT_NE(parent, nullptr);
    auto* child = AddGroup(parent, "child");
    ASSERT_NE(child, nullptr);
    const ZMat3x3 rotateX90(0, -1, 0, 0, 0, 1, 1, 0, 0);
    parent->SetMatPos(ZMat3x3(kRotZ90), ZVector3(10, 20, 30));
    child->SetMatPos(rotateX90, ZVector3(1, 2, 3));

    const float expected[9] = {1, 0, 0, 0, 0, 1, 0, 1, 0};
    ZMat3x3 world;
    ZVector3 position;
    child->GetRootTM(world, position);
    for (int i = 0; i < 9; ++i)
        EXPECT_FLOAT_EQ(world.data[i], expected[i]);
    EXPECT_FLOAT_EQ(position.x, 8);
    EXPECT_FLOAT_EQ(position.y, 21);
    EXPECT_FLOAT_EQ(position.z, 33);

    child->SetRootTM(world, position);
    ZMat3x3 local;
    ZVector3 localPosition;
    child->GetMatPos(local, localPosition);
    for (int i = 0; i < 9; ++i)
        EXPECT_FLOAT_EQ(local.data[i], rotateX90.data[i]);
    EXPECT_FLOAT_EQ(localPosition.x, 1);
    EXPECT_FLOAT_EQ(localPosition.y, 2);
    EXPECT_FLOAT_EQ(localPosition.z, 3);
}

TEST_F(CreationPlacementTest, MoveToCreationBoundsExclusionDoesNotRotateChildren)
{
    auto* group = AddGroup(Root, "group");
    ASSERT_NE(group, nullptr);
    auto* child = AddGroup(group, "chair");
    ASSERT_NE(child, nullptr);
    auto* excluded = AddGroup(group, "MOVETOCREATION");
    ASSERT_NE(excluded, nullptr);
    child->SetMatPos(ZMat3x3(kRotZ90), ZVector3(10, 20, 30));
    child->BaseGeom()->SetCen(ZVector3(1, 2, 3));
    child->BaseGeom()->SetSize(ZVector3(4, 5, 6));
    child->BaseGeom()->SetRadius(9);
    excluded->SetPos(ZVector3(1000, 2000, 3000));
    excluded->BaseGeom()->SetSize(ZVector3(100, 100, 100));
    excluded->BaseGeom()->SetRadius(200);

    group->CalcCenSize();
    EXPECT_FLOAT_EQ(group->Cen()[0], 8);
    EXPECT_FLOAT_EQ(group->Cen()[1], 21);
    EXPECT_FLOAT_EQ(group->Cen()[2], 33);
    EXPECT_FLOAT_EQ(group->Size()[0], 5);
    EXPECT_FLOAT_EQ(group->Size()[1], 4);
    EXPECT_FLOAT_EQ(group->Size()[2], 6);
    EXPECT_NEAR(group->Radius(), std::sqrt(77.0f) + 1.0f, 0.00001f);
    for (int i = 0; i < 9; ++i)
        EXPECT_FLOAT_EQ(child->Mat()[i], kRotZ90[i]);
}

TEST(ZMath, Matrix3x3_InPlaceMultiply_MatchesMmmul)
{
    Matrix3x3 a;
    a.Reset();
    a = kRotZ90;

    Matrix3x3 b;
    b.Reset();
    b = kRotZ90;

    Matrix3x3 inPlace(a);
    inPlace *= b;

    float viaFunction[9];
    mmmul(viaFunction, a.data, b.data);

    for (int i = 0; i < 9; ++i)
        EXPECT_FLOAT_EQ(inPlace.data[i], viaFunction[i]);
}
