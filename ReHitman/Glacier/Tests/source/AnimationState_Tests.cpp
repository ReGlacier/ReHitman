#include <Glacier/Animation/EBoneID.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/Animation/ZHumanState.h>
#include <gtest/gtest.h>

#include <cmath>
#include <cstring>

using namespace Glacier;
using namespace Glacier::Animation;

namespace
{
    constexpr float kPositionTolerance = 0.001f;
    constexpr float kAngleTolerance = 0.00001f;
    constexpr float kDegreesToRadians = 3.1415927f / 180.0f;
    constexpr float kHalfSqrtTwo = 0.70710678118f;

    class AnimationStateModel : public testing::Test
    {
    protected:
        static constexpr int kBoneCount = 23;

        void SetUp() override
        {
            // Ground is bone zero; parents precede children. Twist/finger bones are absent.
            constexpr EBoneID boneIds[kBoneCount] = {
                Ground, Pelvis, Spine0, Spine1, Spine2, Neck, Head,
                LULeg, LLLeg, LAnkle, LToe, RULeg, RLLeg, RAnkle, RToe,
                LClavicle, LUArm, LLArm, LHand, RClavicle, RUArm, RLArm, RHand
            };

            std::memset(m_IdToIndex, 0xFF, sizeof(m_IdToIndex));
            for (int i = 0; i < kBoneCount; ++i)
                m_IdToIndex[boneIds[i]] = static_cast<BoneIndex>(i);

            SetBone(Pelvis, Ground, { 0.0f, 0.0f, 0.0f });
            SetBone(Spine0, Pelvis, { 10.0f, 0.0f, 0.0f });
            SetBone(Spine1, Spine0, { 10.0f, 0.0f, 0.0f });
            SetBone(Spine2, Spine1, { 10.0f, 0.0f, 0.0f });
            SetBone(Neck, Spine2, { 5.0f, 0.0f, 0.0f });
            SetBone(Head, Neck, { 5.0f, 0.0f, 0.0f });

            SetBone(LULeg, Pelvis, { 0.0f, 0.0f, 10.0f });
            SetBone(LLLeg, LULeg, { 45.0f, 0.0f, 0.0f });
            SetBone(LAnkle, LLLeg, { 40.0f, 0.0f, 0.0f });
            SetBone(LToe, LAnkle, { 8.0f, 0.0f, 0.0f });
            SetBone(RULeg, Pelvis, { 0.0f, 0.0f, -10.0f });
            SetBone(RLLeg, RULeg, { 45.0f, 0.0f, 0.0f });
            SetBone(RAnkle, RLLeg, { 40.0f, 0.0f, 0.0f });
            SetBone(RToe, RAnkle, { 8.0f, 0.0f, 0.0f });

            SetBone(LClavicle, Spine2, { 5.0f, 0.0f, 8.0f });
            SetBone(LUArm, LClavicle, { 8.0f, 0.0f, 0.0f });
            SetBone(LLArm, LUArm, { 20.0f, 0.0f, 0.0f });
            SetBone(LHand, LLArm, { 18.0f, 0.0f, 0.0f });
            SetBone(RClavicle, Spine2, { 5.0f, 0.0f, -8.0f });
            SetBone(RUArm, RClavicle, { 8.0f, 0.0f, 0.0f });
            SetBone(RLArm, RUArm, { 20.0f, 0.0f, 0.0f });
            SetBone(RHand, RLArm, { 18.0f, 0.0f, 0.0f });

            for (ZQuat& quat : m_State.m_Quats)
                quat = ZQuat{};

            // StateFit also solves arms: keep both targets nonzero, noncollinear and reachable.
            m_State.m_Floats[16] = 0.45f;
            m_State.m_Floats[17] = 0.12f;
            m_State.m_Floats[18] = 0.12f;
            m_State.m_Floats[20] = 0.45f;
            m_State.m_Floats[21] = -0.12f;
            m_State.m_Floats[22] = 0.12f;
            m_State.m_Floats[9] = 0.35f;
            m_State.m_Floats[14] = -0.45f;

            m_Model.m_BoneCount = kBoneCount;
            m_Model.m_BoneIdToIndexLookup = m_IdToIndex;
            m_Model.m_Parent = m_Parents;
            m_Model.m_AngelPose = m_AngelPose;
            m_Model.m_Bones = m_Bones;
            m_Model.m_State = &m_State;
            m_Model.m_ScaleInfo.m_HipScale = 1.0f;
            m_Model.m_PelvisPlacementWeight = 0.0f;
        }

        void SetBone(EBoneID boneId, EBoneID parentId, const ZVector3& position)
        {
            const BoneIndex index = m_IdToIndex[boneId];
            m_Parents[index] = m_IdToIndex[parentId];
            m_AngelPose[index].m_Pos = position;
        }

        void ExpectAnklesAtTargets(const ZVector3& pelvisPosition, const ZQuat& pelvisRotation,
            const ZVector3& leftTarget, const ZVector3& rightTarget)
        {
            mreset(m_Bones[0]._Mat.data);
            m_Bones[0]._Pos.Reset();
            for (int i = 1; i < kBoneCount; ++i)
            {
                m_Bones[i]._Quat = m_AngelPose[i].m_Quat;
                m_Bones[i]._Pos = m_AngelPose[i].m_Pos;
            }

            m_State.m_Quats[0] = pelvisRotation;
            m_State.m_Floats[0] = pelvisPosition.x;
            m_State.m_Floats[1] = pelvisPosition.y;
            m_State.m_Floats[2] = pelvisPosition.z;

            const ZVector3 targets[2] = { leftTarget, rightTarget };
            constexpr EBoneID upperIds[2] = { LULeg, RULeg };
            constexpr EBoneID ankleIds[2] = { LAnkle, RAnkle };
            for (int side = 0; side < 2; ++side)
            {
                SCOPED_TRACE(side == 0 ? "left leg" : "right leg");
                const ZVector3& target = targets[side];
                const int offset = 6 + 5 * side;

                // PC StateFit (0x58E150) reads serialized foot channels as X, Z, Y.
                m_State.m_Floats[offset] = target.x;
                m_State.m_Floats[offset + 1] = target.z;
                m_State.m_Floats[offset + 2] = target.y;

                ZVector3 hipPosition;
                qtran(hipPosition, pelvisRotation, m_AngelPose[m_IdToIndex[upperIds[side]]].m_Pos);
                vadd(hipPosition, pelvisPosition);
                const float distance = vdist(hipPosition, target);
                ASSERT_GT(distance, 5.0f);
                ASSERT_LT(distance, 85.0f);
            }

            ZAngelBone spinePlacement;
            m_Model.StateFit(&spinePlacement);
            m_Model.ModelSpaceBones();

            // Ground is identity, so model-space positions are the original world XYZ targets.
            for (int side = 0; side < 2; ++side)
            {
                SCOPED_TRACE(side == 0 ? "left ankle" : "right ankle");
                const ZVector3& actual = m_Bones[m_IdToIndex[ankleIds[side]]]._Pos;
                EXPECT_NEAR(actual.x, targets[side].x, kPositionTolerance);
                EXPECT_NEAR(actual.y, targets[side].y, kPositionTolerance);
                EXPECT_NEAR(actual.z, targets[side].z, kPositionTolerance);
            }
        }

        // Model has no owning destructor. Declaring it last also keeps all borrowed data alive.
        ZBone m_Bones[kBoneCount];
        ZAngelBone m_AngelPose[kBoneCount]{};
        BoneIndex m_IdToIndex[eStaticBoneCount]{};
        BoneIndex m_Parents[kBoneCount]{};
        ZHumanState m_State;
        Model m_Model;
    };

    void ExpectWrappedLegBlend(float destinationWeight, float expectedLeftDegrees, float expectedRightDegrees)
    {
        SCOPED_TRACE(destinationWeight);
        ZHumanState destination;
        ZHumanState source;
        destination.m_Floats[9] = 170.0f * kDegreesToRadians;
        source.m_Floats[9] = -160.0f * kDegreesToRadians;
        destination.m_Floats[14] = -170.0f * kDegreesToRadians;
        source.m_Floats[14] = 160.0f * kDegreesToRadians;
        destination.m_Floats[19] = 0.37f;
        source.m_Floats[19] = -0.9f;

        destination.Blend(&source, destinationWeight, ZHumanState::kMirrorLegs);

        EXPECT_NEAR(destination.m_Floats[9], expectedLeftDegrees * kDegreesToRadians, kAngleTolerance);
        EXPECT_NEAR(destination.m_Floats[14], expectedRightDegrees * kDegreesToRadians, kAngleTolerance);
        EXPECT_FLOAT_EQ(destination.m_Floats[19], 0.37f);
        EXPECT_FLOAT_EQ(source.m_Floats[9], -160.0f * kDegreesToRadians);
        EXPECT_FLOAT_EQ(source.m_Floats[14], 160.0f * kDegreesToRadians);
    }
}

TEST_F(AnimationStateModel, StandingAnklesReachOriginalWorldXYZTargets)
{
    ExpectAnklesAtTargets({ 3.0f, 80.0f, -4.0f }, { 0.0f, 0.0f, kHalfSqrtTwo, kHalfSqrtTwo },
        { -7.0f, 8.0f, 12.0f }, { 14.0f, 6.0f, -11.0f });
}

TEST_F(AnimationStateModel, SeatedAnklesReachOriginalWorldXYZTargets)
{
    ExpectAnklesAtTargets({ 3.0f, 45.0f, -4.0f }, { 0.0f, 0.0f, kHalfSqrtTwo, kHalfSqrtTwo },
        { -8.0f, 6.0f, 45.0f }, { 15.0f, 8.0f, 40.0f });
}

TEST_F(AnimationStateModel, LyingAnklesReachOriginalWorldXYZTargets)
{
    ExpectAnklesAtTargets({ 3.0f, 12.0f, -4.0f }, ZQuat{},
        { -60.0f, 8.0f, 14.0f }, { -58.0f, 5.0f, -13.0f });
}

TEST_F(AnimationStateModel, RotatedPelvisDoesNotRotateWorldFootTargetsAgain)
{
    const ZQuat pelvisRotation{ 0.2f, -0.3f, 0.4f, std::sqrt(0.71f) };
    ExpectAnklesAtTargets({ 7.0f, 32.0f, -11.0f }, pelvisRotation,
        { 29.0f, 8.0f, 21.0f }, { -23.0f, 12.0f, 28.0f });
}

TEST(AnimationStateBlend, WrappedAnglesRespectDestinationWeightEndpoints)
{
    ExpectWrappedLegBlend(0.0f, -160.0f, 160.0f);
    ExpectWrappedLegBlend(1.0f, 170.0f, -170.0f);
}

TEST(AnimationStateBlend, WrappedAnglesRespectAsymmetricDestinationWeights)
{
    // PC untimed Blend (0x58AAB0): destination * blend + source * (1 - blend).
    ExpectWrappedLegBlend(0.25f, -167.5f, 167.5f);
    ExpectWrappedLegBlend(0.75f, 177.5f, -177.5f);
}
