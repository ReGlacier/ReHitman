#include <Glacier/Render/Light/SUpdateLightData.h>
#include <Glacier/Render/Light/ZRenderSoftwareLight.h>
#include <gtest/gtest.h>

#include <cmath>
#include <initializer_list>

namespace
{
    using namespace Glacier;

    void Broadcast(float (&values)[4], float value)
    {
        for (float& lane : values)
            lane = value;
    }

    SUpdateLightData MakeLight(uint32_t type, uint32_t control = 0)
    {
        SUpdateLightData light{};
        light.lType = type;
        light.lLightControl = control;
        Broadcast(light.SSE.vDirXAX, 1.0f);
        Broadcast(light.SSE.vDirYAY, 1.0f);
        Broadcast(light.SSE.vDirZAZ, 1.0f);
        Broadcast(light.SSE.cRed1, 0.4f);
        Broadcast(light.SSE.cGreen1, 0.3f);
        Broadcast(light.SSE.cBlue1, 0.2f);
        Broadcast(light.SSE.fFarRange, 10.0f);
        Broadcast(light.SSE.fInvFarNear, 0.1f);
        Broadcast(light.SSE.fScaleX, 1.0f);
        Broadcast(light.SSE.fScaleY, 1.0f);
        Broadcast(light.SSE.hotpct, 0.5f);
        Broadcast(light.SSE.ihotpct, 2.0f);
        Broadcast(light.SSE.fCosFallOff, 0.5f);
        Broadcast(light.SSE.fLConst1, 2.0f);
        return light;
    }

    class SoftwareLightingTest : public testing::Test
    {
    protected:
        void SetUp() override
        {
            Previous = ZRenderSoftwareLight::m_SSEArrays;
            ZRenderSoftwareLight::m_SSEArrays = {};
            auto& arrays = ZRenderSoftwareLight::m_SSEArrays;
            for (uint32_t i = 0; i < 32; ++i)
            {
                arrays.aSrcPZ[i] = 2.0f;
                arrays.aSrcNZ[i] = -1.0f;
                arrays.aSrcCR[i] = 0.5f;
                arrays.aSrcCG[i] = 0.25f;
                arrays.aSrcCB[i] = 1.0f;
            }
        }

        void TearDown() override
        {
            ZRenderSoftwareLight::m_SSEArrays = Previous;
        }

        void ExpectColor(uint32_t count, float red, float green, float blue, bool ambient = false)
        {
            const auto& arrays = ZRenderSoftwareLight::m_SSEArrays;
            for (uint32_t i = 0; i < count; ++i)
            {
                EXPECT_NEAR((ambient ? arrays.aAmbCR : arrays.aDstCR)[i], red, 0.001f) << i;
                EXPECT_NEAR((ambient ? arrays.aAmbCG : arrays.aDstCG)[i], green, 0.001f) << i;
                EXPECT_NEAR((ambient ? arrays.aAmbCB : arrays.aDstCB)[i], blue, 0.001f) << i;
            }
        }

        ZRenderSoftwareLight::SSEArrays Previous{};
    };
}

TEST_F(SoftwareLightingTest, HqDiffuseClampKeepsPcNanOperandOrderForCoincidentLane)
{
    for (uint32_t type : {1u, 2u})
    {
        const auto light = MakeLight(type);
        auto& arrays = ZRenderSoftwareLight::m_SSEArrays;
        arrays.aSrcPZ[0] = 0;

        // Other lanes keep the group active; the coincident lane reaches 0 * rsqrt(0).
        ZRenderSoftwareLight::CalcLightHQ(4, &light, 1, 0x80, true);

        EXPECT_FLOAT_EQ(arrays.aDstCR[0], 1);
        EXPECT_FLOAT_EQ(arrays.aDstCG[0], 1);
        EXPECT_FLOAT_EQ(arrays.aDstCB[0], 1);
        for (uint32_t i = 1; i < 4; ++i)
        {
            EXPECT_NEAR(arrays.aDstCR[i], 0.16f, 0.001f);
            EXPECT_NEAR(arrays.aDstCG[i], 0.06f, 0.001f);
            EXPECT_NEAR(arrays.aDstCB[i], 0.16f, 0.001f);
        }
    }
}

TEST_F(SoftwareLightingTest, HqAmbientClampKeepsPcNanOperandOrderForCoincidentLane)
{
    for (uint32_t type : {1u, 2u})
    {
        const auto light = MakeLight(type, 4);
        auto& arrays = ZRenderSoftwareLight::m_SSEArrays;
        arrays.aSrcPZ[0] = 0;

        ZRenderSoftwareLight::CalcLightHQ(4, &light, 1, 0x80, true);

        ExpectColor(4, 0, 0, 0);
        EXPECT_FLOAT_EQ(arrays.aAmbCR[0], 1);
        EXPECT_FLOAT_EQ(arrays.aAmbCG[0], 1);
        EXPECT_FLOAT_EQ(arrays.aAmbCB[0], 1);
        for (uint32_t i = 1; i < 4; ++i)
            EXPECT_NEAR(arrays.aAmbCR[i], 0.16f, 0.001f);
    }
}

TEST_F(SoftwareLightingTest, PointLightAttenuationMatchesScalarReferenceAcrossAllLanes)
{
    const auto light = MakeLight(1);
    auto& arrays = ZRenderSoftwareLight::m_SSEArrays;
    for (uint32_t i = 0; i < 32; ++i)
        arrays.aSrcPZ[i] = 0.5f + static_cast<float>(i) * 0.25f;

    ZRenderSoftwareLight::CalcLight(32, &light, 1, 0x80, true);

    for (uint32_t i = 0; i < 32; ++i)
    {
        const float attenuation = (10.0f - arrays.aSrcPZ[i]) * 0.1f;
        EXPECT_NEAR(arrays.aDstCR[i], 0.4f * 0.5f * attenuation, 0.001f);
        EXPECT_NEAR(arrays.aDstCG[i], 0.3f * 0.25f * attenuation, 0.001f);
        EXPECT_NEAR(arrays.aDstCB[i], 0.2f * attenuation, 0.001f);
    }
}

TEST_F(SoftwareLightingTest, PointSpotAndSquareAgreeOnTheirCentralAxis)
{
    for (uint32_t type = 0; type < 3; ++type)
    {
        const auto light = MakeLight(type);
        ZRenderSoftwareLight::CalcLight(4, &light, 1, 0x80, true);
        ExpectColor(4, 0.16f, 0.06f, 0.16f);
    }
}

TEST_F(SoftwareLightingTest, HqPointSpotAndSquareProduceNormalizedDirectionAndDiffuse)
{
    for (uint32_t type = 0; type < 3; ++type)
    {
        const auto light = MakeLight(type);
        ZRenderSoftwareLight::CalcLightHQ(4, &light, 1, 0x80, true);
        ExpectColor(4, 0.16f, 0.06f, 0.16f);
        ExpectColor(4, 0, 0, 0, true);
        const auto& arrays = ZRenderSoftwareLight::m_SSEArrays;
        for (uint32_t i = 0; i < 4; ++i)
        {
            EXPECT_NEAR(arrays.aDirX[i], 0, 0.001f);
            EXPECT_NEAR(arrays.aDirY[i], 0, 0.001f);
            EXPECT_NEAR(arrays.aDirZ[i], -1, 0.001f);
        }
    }
}

TEST_F(SoftwareLightingTest, HqAmbientLightDoesNotContributeToDominantDirection)
{
    const auto light = MakeLight(1, 4);
    ZRenderSoftwareLight::CalcLightHQ(4, &light, 1, 0x80, true);
    ExpectColor(4, 0, 0, 0);
    ExpectColor(4, 0.16f, 0.06f, 0.16f, true);
    const auto& arrays = ZRenderSoftwareLight::m_SSEArrays;
    for (uint32_t i = 0; i < 4; ++i)
        EXPECT_FLOAT_EQ(arrays.aDirZ[i], 0);
}

TEST_F(SoftwareLightingTest, HqLightsAreExcludedOnlyWhenRequested)
{
    const auto light = MakeLight(1, 2);
    for (bool hq : {false, true})
    {
        if (hq)
            ZRenderSoftwareLight::CalcLightHQ(4, &light, 1, 0x80, false);
        else
            ZRenderSoftwareLight::CalcLight(4, &light, 1, 0x80, false);
        ExpectColor(4, 0, 0, 0);
    }
    ZRenderSoftwareLight::CalcLightHQ(4, &light, 1, 0x80, true);
    ExpectColor(4, 0.16f, 0.06f, 0.16f);
}

TEST_F(SoftwareLightingTest, DirectionalBackColorRemainsInAmbientOnBackFacingVertices)
{
    auto light = MakeLight(4);
    Broadcast(light.SSE.cRed2, 0.2f);
    Broadcast(light.SSE.cGreen2, 0.2f);
    Broadcast(light.SSE.cBlue2, 0.2f);
    auto& arrays = ZRenderSoftwareLight::m_SSEArrays;
    for (uint32_t i = 0; i < 4; ++i)
        arrays.aSrcNZ[i] = 1;

    ZRenderSoftwareLight::CalcLightHQ(4, &light, 1, 0x80, false);

    ExpectColor(4, 0, 0, 0);
    ExpectColor(4, 0.2f, 0.075f, 0.2f, true);
}

TEST_F(SoftwareLightingTest, RejectedProjectorAtVertexDoesNotEraseAnotherLightsContribution)
{
    SUpdateLightData lights[] = {MakeLight(3), MakeLight(2)};
    auto& arrays = ZRenderSoftwareLight::m_SSEArrays;
    for (uint32_t i = 0; i < 4; ++i)
        arrays.aSrcPZ[i] = 0;

    // PC 0x47F110 rejects a square-light group with no negative local Z lanes
    // before rsqrt(0) and rcp(0) can poison the accumulated light/direction.
    ZRenderSoftwareLight::CalcLightHQ(4, lights, 2, 0x80, true);

    ExpectColor(4, 0.2f, 0.075f, 0.2f);
    for (uint32_t i = 0; i < 4; ++i)
    {
        EXPECT_TRUE(std::isfinite(arrays.aDirZ[i]));
        EXPECT_NEAR(arrays.aDirZ[i], -1, 0.001f);
    }
}

TEST_F(SoftwareLightingTest, SquareLightMixedFrontAndBackLanesAreMaskedIndividually)
{
    const auto light = MakeLight(2);
    auto& arrays = ZRenderSoftwareLight::m_SSEArrays;
    for (uint32_t i = 0; i < 4; ++i)
    {
        arrays.aSrcPZ[i] = (i & 1) ? -2.0f : 2.0f;
        arrays.aSrcNZ[i] = (i & 1) ? 1.0f : -1.0f;
    }

    ZRenderSoftwareLight::CalcLightHQ(4, &light, 1, 0x80, true);

    for (uint32_t i = 0; i < 4; ++i)
        EXPECT_NEAR(arrays.aDstCR[i], (i & 1) ? 0 : 0.16f, 0.001f);
}

TEST_F(SoftwareLightingTest, SquareLightOutsideProjectionDoesNotAffectExistingLight)
{
    SUpdateLightData lights[] = {MakeLight(3), MakeLight(2)};
    auto& arrays = ZRenderSoftwareLight::m_SSEArrays;
    for (uint32_t i = 0; i < 4; ++i)
        arrays.aSrcPX[i] = 4;

    ZRenderSoftwareLight::CalcLightHQ(4, lights, 2, 0x80, true);

    ExpectColor(4, 0.2f, 0.075f, 0.2f);
}

TEST_F(SoftwareLightingTest, PartialSimdGroupProducesTheSameResultAsFullGroup)
{
    const auto light = MakeLight(1);
    for (uint32_t count : {1u, 3u, 4u, 5u, 31u, 32u})
    {
        ZRenderSoftwareLight::CalcLightHQ(count, &light, 1, 0x80, true);
        ExpectColor(count, 0.16f, 0.06f, 0.16f);
    }
}

TEST_F(SoftwareLightingTest, NoLightsClearPreviousDiffuseAndAmbient)
{
    const auto light = MakeLight(1);
    ZRenderSoftwareLight::CalcLightHQ(4, &light, 1, 0x80, true);
    ZRenderSoftwareLight::CalcLightHQ(4, nullptr, 0, 0x80, true);
    ExpectColor(4, 0, 0, 0);
    ExpectColor(4, 0, 0, 0, true);
}
