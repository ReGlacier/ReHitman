#include <Glacier/Animation/ActiveAnimation.h>
#include <Glacier/Animation/Model.h>
#include <Glacier/Animation/Header.h>
#include <Glacier/Animation/Manager.h>
#include <gtest/gtest.h>

#include <cmath>
#include <cstring>
#include <initializer_list>

using namespace Glacier::Animation;

TEST(Model, GetAimFramesUsesVerticalAngleForPoseBlend)
{
    float circle1 = 0.0f;
    float circle2 = 0.0f;
    float blend = 0.0f;

    Model::GetAimFrames(circle1, circle2, blend, 1.0f, 0.0f);

    EXPECT_NEAR(circle1, 1.0f * 0.15915494f * 64.0f + 130.0f, 1e-5f);
    EXPECT_NEAR(circle2, 1.0f * 0.15915494f * 64.0f + 195.0f, 1e-5f);
    EXPECT_FLOAT_EQ(blend, 0.0f);
}

TEST(Model, GetAimFramesClampsAnglesAndBlend)
{
    float circle1 = 0.0f;
    float circle2 = 0.0f;
    float blend = 0.0f;

    Model::GetAimFrames(circle1, circle2, blend, -1.0f, 4.0f);

    EXPECT_FLOAT_EQ(circle1, 65.0f);
    EXPECT_FLOAT_EQ(circle2, 260.0f);
    EXPECT_FLOAT_EQ(blend, 0.0f);
}

TEST(Model, GetAimFramesSelectsEachVerticalBand)
{
    struct TestCase
    {
        float vertical;
        float circle1Offset;
        float circle2Offset;
        float expectedBlend;
    };

    constexpr TestCase cases[] = {
        { 0.5f, 130.0f, 195.0f, (0.5f - 0.2617994f) * 1.9098593f },
        { 1.0f, 0.0f, 130.0f, (1.0f - 0.78539819f) * 1.2732395f },
        { 2.0f, 0.0f, 65.0f, 1.0f - (2.0f - 1.5707964f) * 1.2732395f },
        { 2.5f, 65.0f, 260.0f, 1.0f - (2.5f - 2.3561945f) * 1.9098593f },
    };

    constexpr float horizontal = 2.0f;
    constexpr float baseCircle = horizontal * 0.15915494f * 64.0f;

    for (const TestCase& testCase : cases)
    {
        float circle1 = 0.0f;
        float circle2 = 0.0f;
        float blend = 0.0f;

        Model::GetAimFrames(circle1, circle2, blend, horizontal, testCase.vertical);

        EXPECT_NEAR(circle1, baseCircle + testCase.circle1Offset, 1e-5f);
        EXPECT_NEAR(circle2, baseCircle + testCase.circle2Offset, 1e-5f);
        EXPECT_NEAR(blend, testCase.expectedBlend, 1e-5f);
    }
}

TEST(Model, GetAimFramesClampsHorizontalAngle)
{
    float circle1 = 0.0f;
    float circle2 = 0.0f;
    float blend = 0.0f;

    Model::GetAimFrames(circle1, circle2, blend, 10.0f, 1.5707964f);

    EXPECT_NEAR(circle1, 64.0f, 1e-4f);
    EXPECT_NEAR(circle2, 194.0f, 1e-4f);
    EXPECT_FLOAT_EQ(blend, 1.0f);
}

TEST(Model, DepackOrderSortsActiveAnimationsByPriority)
{
    Model model;
    model.m_ActiveAnims[0].mode = 1 | 0x10000;
    model.m_ActiveAnims[1].mode = 1 | 0x30000;
    model.m_ActiveAnims[2].mode = 0;
    model.m_ActiveAnims[3].mode = 1 | 0x20000;

    uint8_t order[4] = {};
    EXPECT_EQ(model.DepackOrder(order), 3);
    EXPECT_EQ(order[0], 0);
    EXPECT_EQ(order[1], 3);
    EXPECT_EQ(order[2], 1);
}

TEST(Model, DepackOrderSkipsSecondHalfOfDualAnimation)
{
    Model model;
    model.m_ActiveAnims[0].mode = 1 | 8 | 0x20000;
    model.m_ActiveAnims[1].mode = 1 | 0x10000;
    model.m_ActiveAnims[2].mode = 1 | 0x30000;
    model.m_ActiveAnims[3].mode = 0;

    uint8_t order[4] = {};
    EXPECT_EQ(model.DepackOrder(order), 2);
    EXPECT_EQ(order[0], 0);
    EXPECT_EQ(order[1], 2);
}

TEST(Model, AnimateStateRecognizesRawFirstPersonAimModeNotFloatTwo)
{
    struct RestoreManager
    {
        Manager* Previous = Glacier::Animation::instance;
        ~RestoreManager() { Glacier::Animation::instance = Previous; }
    } restore;
    {
        Manager manager;
        Header header{};
        header.m_Frames = 2;
        header.m_Mask = Header::ZHM_HAS_STATE;
        // A real empty-channel packed stream: state contents are intentionally unchanged.
        uint8_t packed[32]{};
        manager.m_Headers = &header;
        manager.m_Animcount = 1;
        manager.m_Data = packed;
        Glacier::BoneIndex indices[Glacier::eStaticBoneCount]{};
        Glacier::ZBone bone;
        bone._Mat.Reset();
        bone._Pos.Reset();
        Glacier::ZHumanState state;
        Model model;
        model.m_State = &state;
        model.m_BoneIdToIndexLookup = indices;
        model.m_Bones = &bone;
        model.m_BoneCount = 1;
        model.m_OrderSize = 1;
        model.m_DepackOrder[0] = 0;
        model.m_ActiveAnims[0].header = &header;
        model.m_ActiveAnims[0].mode = 0x10802;
        model.m_ActiveAnims[0].frame = 0.0f;
        model.m_Targets[1].m_Pos2 = Glacier::ZVector3(10.0f, 250.0f, 500.0f);
        const uint32_t firstPerson = 2;
        std::memcpy(&model.m_Targets[1].m_Data[3], &firstPerson, sizeof(firstPerson));
        model.AnimateState(&manager, 0.016f);
        EXPECT_FLOAT_EQ(model.m_Targets[1].m_Weight2, 0.0f);
        model.m_Targets[1].m_Data[3] = 2.0f;
        model.AnimateState(&manager, 0.016f);
        EXPECT_FLOAT_EQ(model.m_Targets[1].m_Weight2, 1.0f);
    }
}

TEST(Model, AnimateStateAimRotatesArmChannelsInXZYOrder)
{
    struct RestoreAimState
    {
        Manager* PreviousManager = Glacier::Animation::instance;
        int UseNewAim = Model::g_UseNewAim;
        float IkFactor = Model::g_AimIkFac;
        float ArmFactor = Model::_g_AimArmFac;
        ~RestoreAimState()
        {
            Glacier::Animation::instance = PreviousManager;
            Model::g_UseNewAim = UseNewAim;
            Model::g_AimIkFac = IkFactor;
            Model::_g_AimArmFac = ArmFactor;
        }
    } restore;
    Model::g_UseNewAim = 1;
    Model::g_AimIkFac = 1.0f;
    Model::_g_AimArmFac = 1.0f;
    Manager manager;
    Header header{};
    header.m_Frames = 2;
    header.m_Mask = Header::ZHM_HAS_STATE;
    uint8_t packed[32]{}; // Empty-channel stream retains the independent seed pose.
    manager.m_Headers = &header;
    manager.m_Animcount = 1;
    manager.m_Data = packed;
    Glacier::BoneIndex indices[Glacier::eStaticBoneCount]{};
    Glacier::ZBone bone;
    bone._Mat.Reset();
    bone._Pos.Reset();

    for (const int armMask : {0x20, 0x40, 0x60})
    {
        for (const float pitch : {-0.4f, 0.0f, 0.4f})
        {
            for (const uint32_t excluded : {0u, 0x800000u, 0x1000000u})
            {
                SCOPED_TRACE(armMask);
                SCOPED_TRACE(pitch);
                SCOPED_TRACE(excluded);
                Glacier::ZHumanState state;
                state.m_Quats[1] = Glacier::ZQuat{0.0f, 0.0f, 0.0f, 1.0f};
                for (int arm = 0; arm < 2; ++arm)
                {
                    const int offset = 16 + arm * 4;
                    state.m_Floats[offset] = 0.6f;
                    state.m_Floats[offset + 1] = 0.9f; // Z, not Y.
                    state.m_Floats[offset + 2] = 0.3f; // Y, not Z.
                    state.m_Floats[offset + 3] = 0.7f;
                }
                ZStateBlending blending[9]{};
                Model model;
                model.m_State = &state;
                model.m_StateBlending = blending;
                model.m_BoneIdToIndexLookup = indices;
                model.m_Bones = &bone;
                model.m_BoneCount = 1;
                model.m_OrderSize = 1;
                model.m_DepackOrder[0] = 0;
                header.m_States = armMask;
                model.m_ActiveAnims[0].header = &header;
                model.m_ActiveAnims[0].mode = 0x10802 | excluded;
                model.m_ActiveAnims[0].frame = 0.0f;
                model.m_ActiveAnims[0].blend = 0.0f;
                model.m_Targets[1].m_Pos2 = Glacier::ZVector3(10.0f, 250.0f, 500.0f);
                model.m_Targets[1].m_Data[3] = 0.0f;
                model.m_Targets[1].m_Weight2 = 1.0f;
                model.m_Targets[1].m_Data[0] = 3.1415927f;
                model.m_Targets[1].m_Data[1] = 1.5707964f + pitch;
                // Zero dt preserves the prescribed native aim angles, isolating the
                // channel rotation from directional tracking and temporal blending.
                model.AnimateState(&manager, 0.0f);

                for (int arm = 0; arm < 2; ++arm)
                {
                    const int offset = 16 + arm * 4;
                    const bool rotate = (armMask & (0x20 << arm)) != 0
                        && (excluded & (0x800000u << arm)) == 0;
                    const float angle = rotate ? pitch : 0.0f;
                    // Independent Y-axis rotation about PC pivot (0.2, -0.2, 0.05).
                    const float x = 0.2f + std::cos(angle) * 0.4f - std::sin(angle) * 0.85f;
                    const float z = 0.05f + std::sin(angle) * 0.4f + std::cos(angle) * 0.85f;
                    EXPECT_NEAR(state.m_Floats[offset], x, 0.00001f);
                    EXPECT_NEAR(state.m_Floats[offset + 1], z, 0.00001f);
                    EXPECT_NEAR(state.m_Floats[offset + 2], 0.3f, 0.00001f);
                    EXPECT_NEAR(state.m_Floats[offset + 3], 0.7f - angle, 0.00001f);
                }
            }
        }
    }
}

TEST(ActiveAnimation, ConstructorAndCreateResetRuntimeState)
{
    ActiveAnimation animation;
    EXPECT_EQ(animation.mode, 0x4000);
    EXPECT_FLOAT_EQ(animation.m_fRemCallBackFrame, -1.0f);
    EXPECT_EQ(animation.m_prtCallBacks, nullptr);
    EXPECT_EQ(animation.m_pLnkObj, nullptr);
    EXPECT_EQ(animation.sequenceId, 0);

    animation.SetCurrentFrame(12.5f);
    EXPECT_FLOAT_EQ(animation.frame, 12.5f);
    EXPECT_FLOAT_EQ(animation.m_fRemCallBackFrame, -1.0f);

    animation.Create(nullptr);
    EXPECT_FLOAT_EQ(animation.m_fRemCallBackFrame, -1.0f);
    EXPECT_FLOAT_EQ(animation.frame, 12.5f);
    EXPECT_EQ(animation.sequenceId, 0);
}
