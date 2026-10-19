#include <Glacier/Geom/ZBloodSpray.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/System/ZSysInterface.h>
#include <Tests/EngineFixture.h>
#include <gtest/gtest.h>
#include <cstddef>
#include <cstring>
#include <type_traits>

namespace
{
    using namespace Glacier;

    using SprayUpdate = void (ZBloodSpray::*)(int32_t, ZBaseGeom*, uint32_t, uint32_t,
        const ZMat3x3&, const ZVector3&);
    static_assert(std::is_base_of_v<ZBoneParticle, ZBloodSpray>);
    static_assert(!std::is_abstract_v<ZBloodSpray>);
    static_assert(std::is_same_v<decltype(&ZBloodSpray::UpdateParticles), SprayUpdate>);
    static_assert(sizeof(ZBloodSpray) == 0xEB4);

    ZFactory<ZGEOM>::ProducerData* SprayClassByName()
    {
        auto& factory = ZGEOM::GetFactory();
        for (auto it = factory.Begin(); it != factory.End(); ++it)
            if (it->m_szClassInfoName && std::strcmp(it->m_szClassInfoName, "ZBloodSpray") == 0)
                return *it;
        return nullptr;
    }

    class BloodSprayTest : public Tests::EngineFixture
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
            EngineFixture::SetUp();
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(sizeof(ZBaseGeom) * 8, 32768, 4096, 8192);
            Base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            Spray = ZUniMemory::New<ZBloodSpray>("spray test", Base);
            SysInterface().DeltaFrameTime = 0.0f;
            SysInterface().FrameTime = TIMETYPE(5);
            Matrix.Reset();
        }
        void TearDown() override
        {
            Base->m_pParent = nullptr;
            Base->SetPrev(nullptr);
            Base->SetNext(nullptr);
            Base->m_lDrawId = 0;
            Base->m_lPrim = 0;
            Base->m_lControl = 0x80000000u;
            ZUniMemory::Delete(Spray);
            Base->m_pExtraGeom = nullptr;
            Base->~ZBaseGeom();
            EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }
        void Initialize()
        {
            Spray->ClassInit();
            Spray->m_lNumTracks = ZBloodSpray::MAX_BONE_PARTICLES;
            for (uint32_t i = 0; i < ZBloodSpray::MAX_BONE_PARTICLES; ++i)
            {
                Spray->m_BoneParticleData[i].m_lPendingEmissions = 0;
                Spray->m_fEmissionScale[i] = 1.0f;
                Spray->m_bHalfLife[i] = false;
            }
        }
        void Update(int32_t track = 0)
        {
            // Exercise virtual dispatch through the real base, not a child-only helper.
            ZBoneParticle* base = Spray;
            base->UpdateParticles(track, Base, 0, 0, Matrix, Position);
        }
        void SeedParticle(uint32_t i, float life)
        {
            auto& particle = Spray->m_Particles[0][i];
            particle.m_lResetValue = 0;
            particle.m_fLife = life;
            particle.m_fGrowth = 2.0f;
            particle.m_vVelocity = ZVector3{2.0f, 4.0f, 6.0f};
            particle.m_vPosition = ZVector3{1.0f, 1.0f, 1.0f};
            particle.m_vInitialPosition = particle.m_vPosition;
            auto& sprite = Spray->m_Sprites[0][i];
            sprite.p = particle.m_vPosition;
            sprite.fScale = 10.0f;
            sprite.fAngle = 0.0f;
            sprite.lColor = 0;
        }
        ZBloodSpray* Spray = nullptr;
        ZBaseGeom* Base = nullptr;
        ZMat3x3 Matrix;
        ZVector3 Position{10.0f, 20.0f, 30.0f};

    private:
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
    };
}

TEST(BloodSprayMetadata, RealNameAndIdLookupResolveSameProducerWithNativeParent)
{
    auto* byName = SprayClassByName();
    auto* byId = ZGEOM::GetFactory().Find(0x2000EDu);
    ASSERT_NE(byName, nullptr);
    ASSERT_NE(byId, nullptr);
    EXPECT_EQ(byName, byId);
    EXPECT_EQ(byName, ZBloodSpray::m_OldClassInfo);
    EXPECT_NE(byName->m_pCreator, nullptr);
    EXPECT_STREQ(byName->ClassInfoName(), "ZBloodSpray");
    EXPECT_STREQ(byName->ParentClass(), "ZSTDOBJ");
    EXPECT_EQ(byName->m_lSize, 0xEB4u);
    EXPECT_EQ(byName->m_lType, ZBloodSpray::m_TypeId);
    EXPECT_EQ(byName->m_lGeomCases, 0u);
    EXPECT_EQ(byName->ClassInfoType(), 0);
    EXPECT_FALSE(byName->m_bResourceLinked);
    EXPECT_EQ(byName->m_pClassId, &ZBloodSpray::m_Id);
    EXPECT_EQ(byName->m_pMaskId, &ZBloodSpray::m_Mask);
    EXPECT_STREQ(ZBloodSpray::FactoryName, "ZBloodSpray");
    unsigned matches = 0;
    for (auto* info : ZGEOM::GetFactory())
        if (info->m_szClassInfoName && std::strcmp(info->m_szClassInfoName, "ZBloodSpray") == 0)
            ++matches;
    EXPECT_EQ(matches, 1u);
}

TEST(BloodSprayMetadata, PcRtpTableIsEmptyAnonymousAndUsesStdObjSuper)
{
    EXPECT_EQ(ZBloodSpray::Info.First, nullptr);
    EXPECT_EQ(ZBloodSpray::Info.Super, &ZSTDOBJ::Info);
    EXPECT_EQ(ZBloodSpray::Info.Name, nullptr);
    EXPECT_EQ(offsetof(ZBloodSpray, m_BoneParticlePointers), 0x20u);
    EXPECT_EQ(offsetof(ZBloodSpray, m_BoneParticleData), 0x30u);
    EXPECT_EQ(offsetof(ZBloodSpray, m_EmissionDirections), 0xC0u);
    EXPECT_EQ(offsetof(ZBloodSpray, m_Sprites), 0x120u);
    EXPECT_EQ(offsetof(ZBloodSpray, m_Particles), 0x5A0u);
    EXPECT_EQ(offsetof(ZBloodSpray, m_fEmissionScale), 0xEA0u);
    EXPECT_EQ(offsetof(ZBloodSpray, m_bHalfLife), 0xEB0u);
}

TEST_F(BloodSprayTest, ConstructorClearsNativeTimersAndOwnIdentityOverrides)
{
    EXPECT_EQ(Spray->m_tUpdateRemainder.secs, 0);
    for (const auto& track : Spray->m_BoneParticleData)
    {
        EXPECT_EQ(track.m_tLastEmission.secs, 0);
        EXPECT_EQ(track.m_tEmissionElapsed.secs, 0);
    }
    EXPECT_EQ(&Spray->GetProperties(), &ZBloodSpray::Info);
    EXPECT_EQ(Spray->GetOldClassInfo(), ZBloodSpray::m_OldClassInfo);
    uint32_t id = 0, mask = 0;
    Spray->GetObjectIdAndMask(id, mask);
    EXPECT_EQ(id, ZBloodSpray::m_Id);
    EXPECT_EQ(id, Spray->GetObjectId());
    EXPECT_EQ(mask, ZBloodSpray::m_Mask);
}

TEST_F(BloodSprayTest, FactoryCreatesAndDeletesConcreteClassUsingNameResolvedType)
{
    const auto* info = SprayClassByName();
    ASSERT_NE(info, nullptr);
    auto* base = EngineData().m_pGeomBuffer->AllocGeom("spray factory", info->m_lType, nullptr);
    ASSERT_NE(base, nullptr);
    auto* object = base->GetGeom();
    ASSERT_NE(object, nullptr);
    EXPECT_EQ(object->GetOldClassInfo(), info);
    EXPECT_EQ(&object->GetProperties(), &ZBloodSpray::Info);
    EXPECT_NE(dynamic_cast<ZBloodSpray*>(object), nullptr);
    EXPECT_EQ(static_cast<ZBloodSpray*>(object)->m_tUpdateRemainder.secs, 0);
    object->Delete();
}

TEST_F(BloodSprayTest, ClassInitPublishesReferenceAndBindsAllFourInlineTracks)
{
    Spray->m_lNumTracks = 3;
    Spray->m_tUpdateRemainder.secs = 17;
    for (uint32_t i = 0; i < ZBloodSpray::MAX_BONE_PARTICLES; ++i)
    {
        Spray->m_BoneParticleData[i].m_lPendingEmissions = i;
        Spray->m_BoneParticleData[i].m_Sprites.lDrawMask = 0xABu;
        Spray->m_fEmissionScale[i] = 2.0f;
        Spray->m_bHalfLife[i] = true;
    }
    Spray->ClassInit();
    int reference = 0;
    EngineData().GetSceneCom()->GetVal("rBloodSpray", &reference);
    EXPECT_EQ(static_cast<ZREF>(reference), Spray->GetRef());
    EXPECT_EQ(Spray->m_ppTracks, Spray->m_BoneParticlePointers);
    EXPECT_EQ(Spray->m_tUpdateRemainder.secs, 0);
    EXPECT_EQ(Spray->m_lNumTracks, 3u);
    for (uint32_t i = 0; i < ZBloodSpray::MAX_BONE_PARTICLES; ++i)
    {
        const auto& track = Spray->m_BoneParticleData[i];
        EXPECT_EQ(Spray->m_ppTracks[i], &track);
        EXPECT_EQ(track.m_pParticleData, Spray->m_Particles[i]);
        EXPECT_EQ(track.m_Sprites.pSprites, Spray->m_Sprites[i]);
        EXPECT_EQ(track.m_Sprites.lNumSprites, 0u);
        EXPECT_EQ(track.m_Sprites.lDrawMask, 0xABu);
        EXPECT_EQ(track.m_lPendingEmissions, i);
        EXPECT_FLOAT_EQ(Spray->m_fEmissionScale[i], 2.0f);
        EXPECT_TRUE(Spray->m_bHalfLife[i]);
    }
}

TEST_F(BloodSprayTest, EmissionConsumesFiveRandomValuesPerParticleInNativeOrder)
{
    Initialize();
    float random[30];
    SysInterface().SRand(17, __FILE__, __LINE__);
    for (float& value : random)
        value = SysInterface().FRand(const_cast<char*>(__FILE__), __LINE__);
    const int next = SysInterface().Rand(const_cast<char*>(__FILE__), __LINE__);
    SysInterface().SRand(17, __FILE__, __LINE__);
    auto& track = Spray->m_BoneParticleData[0];
    track.m_lPendingEmissions = 1;
    track.m_tEmissionElapsed.secs = 123;
    Spray->m_EmissionDirections[0][0] = ZVector3{0.0f, 1.0f, 0.0f};
    Update();
    EXPECT_EQ(track.m_lPendingEmissions, 0u);
    ASSERT_EQ(track.m_Sprites.lNumSprites, 6u);
    EXPECT_EQ(track.m_tLastEmission, SysInterface().FrameTime);
    EXPECT_EQ(track.m_tEmissionElapsed.secs, 0);
    EXPECT_EQ(Spray->m_EmissionDirections[0][0], ZVector3(0, 32, 0));
    for (uint32_t i = 0; i < 6; ++i)
    {
        const auto& particle = Spray->m_Particles[0][i];
        const auto& sprite = Spray->m_Sprites[0][i];
        const float factor = i < 2 ? -0.5f : 1.0f;
        EXPECT_EQ(particle.m_lResetValue, 0u);
        EXPECT_FLOAT_EQ(particle.m_fLife, 15.0f);
        EXPECT_FLOAT_EQ(particle.m_fGrowth, random[i * 5 + 1] * 0.5f + 3.0f);
        EXPECT_EQ(particle.m_vInitialPosition, ZVector3(25, 20, 34));
        EXPECT_EQ(particle.m_vPosition, particle.m_vInitialPosition);
        EXPECT_FLOAT_EQ(particle.m_vVelocity.x, (random[i * 5 + 4] * 4.0f - 2.0f) * factor);
        EXPECT_FLOAT_EQ(particle.m_vVelocity.y, (random[i * 5 + 3] * 4.0f - 2.0f + 32.0f) * factor);
        EXPECT_FLOAT_EQ(particle.m_vVelocity.z, (random[i * 5 + 2] * 4.0f - 2.0f) * factor);
        EXPECT_EQ(sprite.p, particle.m_vInitialPosition);
        EXPECT_FLOAT_EQ(sprite.fScale, random[i * 5] * 4.0f + 12.0f);
        EXPECT_FLOAT_EQ(sprite.fAngle, 0.0f);
        EXPECT_EQ(sprite.lColor, 0xF0FFFFFFu);
    }
    EXPECT_EQ(SysInterface().Rand(const_cast<char*>(__FILE__), __LINE__), next);
}

TEST_F(BloodSprayTest, TwoQueuedEmissionsUseLifoDirectionsThenFullTrackDiscardsQueue)
{
    Initialize();
    SysInterface().SRand(1, __FILE__, __LINE__);
    auto& track = Spray->m_BoneParticleData[0];
    track.m_lPendingEmissions = 2;
    Spray->m_EmissionDirections[0][0] = ZVector3{0, 1, 0};
    Spray->m_EmissionDirections[0][1] = ZVector3{1, 0, 0};
    Update();
    ASSERT_EQ(track.m_Sprites.lNumSprites, 12u);
    EXPECT_GT(Spray->m_Particles[0][2].m_vVelocity.x, 30.0f);
    EXPECT_GT(Spray->m_Particles[0][8].m_vVelocity.y, 30.0f);
    track.m_lPendingEmissions = 2;
    Spray->m_EmissionDirections[0][0] = ZVector3{99, 99, 99};
    Spray->m_EmissionDirections[0][1] = ZVector3{99, 99, 99};
    const auto seed = SysInterface().m_lRandSeed;
    Update();
    EXPECT_EQ(track.m_lPendingEmissions, 0u);
    EXPECT_EQ(track.m_Sprites.lNumSprites, 12u);
    EXPECT_EQ(SysInterface().m_lRandSeed, seed);
    EXPECT_EQ(Spray->m_EmissionDirections[0][0], ZVector3(99, 99, 99));
}

TEST_F(BloodSprayTest, HalfLifeAndMinimumLifeApplyWithoutChangingGrowthScale)
{
    Initialize();
    SysInterface().SRand(1, __FILE__, __LINE__);
    for (int32_t i = 0; i < 2; ++i)
    {
        Spray->m_fEmissionScale[i] = i == 0 ? 2.0f : 0.1f;
        Spray->m_bHalfLife[i] = true;
        Spray->m_BoneParticleData[i].m_lPendingEmissions = 1;
        Spray->m_EmissionDirections[i][0] = ZVector3{0, 0, 0};
        Update(i);
    }
    EXPECT_FLOAT_EQ(Spray->m_Particles[0][0].m_fLife, 15.0f);
    EXPECT_GE(Spray->m_Particles[0][0].m_fGrowth, 6.0f);
    EXPECT_LT(Spray->m_Particles[0][0].m_fGrowth, 7.0f);
    EXPECT_FLOAT_EQ(Spray->m_Particles[1][0].m_fLife, 4.0f);
    EXPECT_GE(Spray->m_Particles[1][0].m_fGrowth, 0.3f);
    EXPECT_LT(Spray->m_Particles[1][0].m_fGrowth, 0.35f);
}

TEST_F(BloodSprayTest, SwappedLastParticleIsProcessedAndNewlyExpiredParticleSurvivesUntilNextCall)
{
    Initialize();
    auto& sprites = Spray->m_BoneParticleData[0].m_Sprites;
    sprites.lNumSprites = 2;
    SeedParticle(0, 0.0f);
    SeedParticle(1, 0.5f);
    SysInterface().DeltaFrameTime = 1.0f / 30.0f;
    Update();
    ASSERT_EQ(sprites.lNumSprites, 1u);
    const auto& particle = Spray->m_Particles[0][0];
    EXPECT_EQ(particle.m_vPosition, ZVector3(3, 5, 7));
    EXPECT_FLOAT_EQ(particle.m_vVelocity.x, 1.7f);
    EXPECT_FLOAT_EQ(particle.m_vVelocity.y, 3.4f);
    EXPECT_FLOAT_EQ(particle.m_vVelocity.z, 5.1f);
    EXPECT_FLOAT_EQ(particle.m_fLife, -0.5f);
    EXPECT_EQ(sprites.pSprites[0].p, particle.m_vPosition);
    EXPECT_FLOAT_EQ(sprites.pSprites[0].fScale, 12.0f);
    EXPECT_EQ(sprites.pSprites[0].lColor, 0x00FFFFFFu);
    Update();
    EXPECT_EQ(sprites.lNumSprites, 0u);
}

TEST_F(BloodSprayTest, FractionalTicksGrowAndFadeWithoutMotionUntilAnIntegerStepAccumulates)
{
    Initialize();
    auto& sprites = Spray->m_BoneParticleData[0].m_Sprites;
    sprites.lNumSprites = 1;
    SeedParticle(0, 5.0f);
    SysInterface().DeltaFrameTime = 1.0f / 60.0f;
    Update();
    EXPECT_EQ(Spray->m_tUpdateRemainder.secs, 512);
    EXPECT_EQ(Spray->m_Particles[0][0].m_vPosition, ZVector3(1, 1, 1));
    EXPECT_FLOAT_EQ(Spray->m_Particles[0][0].m_fLife, 4.5f);
    EXPECT_FLOAT_EQ(sprites.pSprites[0].fScale, 11.0f);
    EXPECT_EQ(sprites.pSprites[0].lColor, 0x50FFFFFFu);
    Update();
    EXPECT_EQ(Spray->m_tUpdateRemainder.secs, 0);
    EXPECT_EQ(Spray->m_Particles[0][0].m_vPosition, ZVector3(3, 5, 7));
    EXPECT_FLOAT_EQ(Spray->m_Particles[0][0].m_fLife, 3.5f);
    EXPECT_FLOAT_EQ(sprites.pSprites[0].fScale, 13.0f);
    EXPECT_EQ(sprites.pSprites[0].lColor, 0x40FFFFFFu);
}

TEST_F(BloodSprayTest, EmptyTrackDoesNotAdvanceSharedFractionalAccumulator)
{
    Initialize();
    Spray->m_tUpdateRemainder.secs = 321;
    SysInterface().DeltaFrameTime = 1.0f;
    Update();
    EXPECT_EQ(Spray->m_tUpdateRemainder.secs, 321);
}

TEST_F(BloodSprayTest, ActualBaseOwnerBoneDispatchSelectsTrackAndTransformsEmissionOrigin)
{
    Initialize();
    SysInterface().SRand(1, __FILE__, __LINE__);
    Spray->m_lNumTracks = 2;
    Spray->m_BoneParticleData[0].m_rOwner = Base->GetRef();
    Spray->m_BoneParticleData[0].m_lBoneId = 1;
    Spray->m_BoneParticleData[1].m_rOwner = Base->GetRef();
    Spray->m_BoneParticleData[1].m_lBoneId = 7;
    Spray->m_BoneParticleData[1].m_lPendingEmissions = 1;
    Spray->m_EmissionDirections[1][0] = ZVector3{0, 1, 0};
    Matrix.data[6] = 0.0f;
    Matrix.data[7] = 1.0f;
    Matrix.data[3] = -1.0f;
    Matrix.data[4] = 0.0f;
    ZBoneParticle* base = Spray;
    base->CorrectOwnerDrawMatrix(Matrix, Position, Base, 7);
    EXPECT_EQ(Spray->m_BoneParticleData[0].m_Sprites.lNumSprites, 0u);
    ASSERT_EQ(Spray->m_BoneParticleData[1].m_Sprites.lNumSprites, 6u);
    EXPECT_EQ(Spray->m_Particles[1][0].m_vInitialPosition, ZVector3(10, 35, 34));
    EXPECT_EQ(Spray->m_Sprites[1][0].p, ZVector3(10, 35, 34));
    EXPECT_EQ(Spray->m_EmissionDirections[1][0], ZVector3(0, 32, 0));
}
