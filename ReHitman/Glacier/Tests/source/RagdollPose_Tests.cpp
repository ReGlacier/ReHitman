#include <Tests/EngineFixture.h>
#include <Glacier/Animation/ZBone.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/EventBase/ZEventBuffer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGeomEventList.h>
#include <Glacier/IK/ZLNKOBJ.h>
#include <Glacier/IK/ZBoneModifyBase.h>
#include <Glacier/Physics/CRagdoll2.h>
#include <Glacier/Physics/Fysix/ConstrainedParticleSystem.h>
#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/Physics/ZRagdollContainer.h>
#include <Glacier/Render/Globals.h>
#include <Glacier/Render/Prim/SBoneDefinition.h>
#include <Glacier/Render/Prim/ZPrimControlWintel.h>
#include <Glacier/Render/ZRenderBaseDll.h>
#include <Glacier/ZUniMemory.h>
#include <cmath>
#include <limits>
#include <cstring>
#include <initializer_list>

namespace
{
    using namespace Glacier;

    constexpr int PoseBoneCount = 11;

    class RagdollPoseGame final : public ZGameData
    {
    public:
        TEnumID GetAmmoEnumId(const char*) override { return TEnumID{}; }
        void AddItemOnGround(ZItem*) override {}
        void RemoveItemOnGround(ZItem*) override {}
    };

    class RagdollPosePrims final : public ZPrimControlWintel
    {
    public:
        RagdollPosePrims() : ZPrimControlWintel(false)
        {
            for (auto& conversion : Conversions)
                conversion.Reset();
            for (auto& definition : Definitions)
                definition.lPrevBoneNr = std::numeric_limits<uint32_t>::max();
        }

        const float* GetConvBones(uint32_t prim) override
        {
            EXPECT_EQ(prim, 0x41u);
            ++ConversionQueries;
            return Conversions[0].Get();
        }

        const SBoneDefinition* GetBoneDefinitions(uint32_t prim) override
        {
            EXPECT_EQ(prim, 0x41u);
            ++DefinitionQueries;
            return Definitions;
        }

        ZMat3x3 Conversions[PoseBoneCount];
        SBoneDefinition Definitions[PoseBoneCount]{};
        int ConversionQueries = 0;
        int DefinitionQueries = 0;
    };

    struct PoseVector
    {
        double x, y, z;
    };

    PoseVector ReadPose(const ZVector3& v) { return {v.x, v.y, v.z}; }
    PoseVector AddPose(PoseVector a, PoseVector b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    PoseVector SubPose(PoseVector a, PoseVector b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    PoseVector ScalePose(PoseVector v, double scale) { return {v.x * scale, v.y * scale, v.z * scale}; }
    double DotPose(PoseVector a, PoseVector b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    PoseVector CrossPose(PoseVector a, PoseVector b)
    {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    }
    PoseVector UnitPose(PoseVector v) { return ScalePose(v, 1.0 / std::sqrt(DotPose(v, v))); }

    void ExpectPoseVector(const ZVector3& actual, PoseVector expected, double tolerance = 0.0001)
    {
        EXPECT_TRUE(std::isfinite(actual.x));
        EXPECT_TRUE(std::isfinite(actual.y));
        EXPECT_TRUE(std::isfinite(actual.z));
        EXPECT_NEAR(actual.x, expected.x, tolerance);
        EXPECT_NEAR(actual.y, expected.y, tolerance);
        EXPECT_NEAR(actual.z, expected.z, tolerance);
    }

    void ExpectPoseMatrix(const ZMat3x3& actual, const ZMat3x3& expected)
    {
        for (int i = 0; i < 9; ++i)
        {
            EXPECT_TRUE(std::isfinite(actual.data[i]));
            EXPECT_NEAR(actual.data[i], expected.data[i], 0.0001f) << "matrix element " << i;
        }
    }

    void ExpectOrthonormalPose(const ZMat3x3& matrix)
    {
        for (int row = 0; row < 3; ++row)
        {
            const PoseVector axis = ReadPose(matrix.Row(row));
            EXPECT_NEAR(DotPose(axis, axis), 1.0, 0.0001);
            for (int other = row + 1; other < 3; ++other)
                EXPECT_NEAR(DotPose(axis, ReadPose(matrix.Row(other))), 0.0, 0.0001);
        }
    }

    class RagdollMoveEmptyCollision final : public ZCollisionWintel
    {
    public:
        RagdollMoveEmptyCollision() : ZCollisionWintel(false), Previous(ZCollisionBase::s_pCollisionBase)
        {
            ZCollisionBase::s_pCollisionBase = this;
        }
        ~RagdollMoveEmptyCollision() override { ZCollisionBase::s_pCollisionBase = Previous; }
        bool GetStripsInsideBox(uint32_t* count, char*, uint32_t, const float*, const float*,
            const float*, uint32_t, bool, bool, bool, eGlobalTreeType) override
        {
            *count = 0;
            return true;
        }
    private:
        ZCollisionBase* Previous;
    };

    class RagdollPoseTest : public Tests::EngineFixture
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
            PreviousRender = g_pRenderDll;
            PreviousGame = g_pGameData;
            PreviousWaterManager = ConstrainedParticleSystem::m_pWaterBoxManager;
            Tests::EngineFixture::SetUp();
            g_pSysInterface = &SysInterface();
            SysInterface().FrameTime.secs = 0;
            EngineData().m_pGeomBuffer = ZUniMemory::New<ZGeomBuffer>(
                sizeof(ZBaseGeom) * 16, 0x40000, 4096, 0x10000);
            Game = ZUniMemory::New<RagdollPoseGame>();
            g_pGameData = Game;
            Render = ZUniMemory::New<ZRenderBaseDll>();
            Prims = ZUniMemory::New<RagdollPosePrims>();
            Render->m_pPrimControl = Prims;
            g_pRenderDll = Render;

            auto* base = znew_placement(ZGeomBuffer::Instance().AllocBaseGeom());
            Owner = ZUniMemory::New<ZLNKOBJ>("ragdoll pose owner", base);
            base->m_lControl = 0;
            base->m_lPrim = 0x41;
            base->m_lDrawId = 0;
            base->m_mMat.Reset();
            base->m_vPos.Reset();
            base->m_pParent = nullptr;
            base->SetPrev(nullptr);
            base->SetNext(nullptr);
            Ragdoll = ZUniMemory::New<CRagdoll2>(true);
            Ragdoll->m_pLnkObj = Owner;
            Ragdoll->m_pJesusLocalBones = LocalBones;

            // Use distinct in-range indices for all ten explicitly written bones.
            // The remaining bone zero is not linked in the non-quaternion path.
            Ragdoll->m_nPelvisIx = 1;
            Ragdoll->m_nSpineIx = 2;
            Ragdoll->m_nLUpperArmIx = 3;
            Ragdoll->m_nLLowerArmIx = 4;
            Ragdoll->m_nRUpperArmIx = 5;
            Ragdoll->m_nRLowerArmIx = 6;
            Ragdoll->m_nLThighIx = 7;
            Ragdoll->m_nLCalfIx = 8;
            Ragdoll->m_nRThighIx = 9;
            Ragdoll->m_nRCalfIx = 10;
            Ragdoll->m_nSpine1Ix = Ragdoll->m_nNeckIx = Ragdoll->m_nHeadIx = 0xFFFF;
            Ragdoll->m_nLClavicleIx = Ragdoll->m_nLHandIx = Ragdoll->m_nLFootIx = 0xFFFF;
            Ragdoll->m_nRClavicleIx = Ragdoll->m_nRHandIx = Ragdoll->m_nRFootIx = 0xFFFF;
            Ragdoll->m_nLForeTwistIx = Ragdoll->m_nRForeTwistIx = 0xFFFF;
            for (int i = 0; i < PoseBoneCount; ++i)
            {
                LocalBones[i]._Mat.Reset();
                LocalBones[i]._Pos.Reset();
                Bones[i]._Mat.Reset();
                Bones[i]._Pos.Reset();
            }
        }

        void TearDown() override
        {
            ZUniMemory::Delete(Ragdoll);
            ConstrainedParticleSystem::m_pWaterBoxManager = PreviousWaterManager;
            if (Owner)
            {
                auto* base = Owner->BaseGeom();
                base->m_lControl |= 0x80000000u;
                ZUniMemory::Delete(Owner);
                base->m_pExtraGeom = nullptr;
                base->~ZBaseGeom();
            }
            ZUniMemory::Delete(Game);
            g_pGameData = PreviousGame;
            ZUniMemory::Delete(Render->m_pRagdollContainer);
            Render->m_pRagdollContainer = nullptr;
            Render->m_pPrimControl = nullptr;
            ZUniMemory::Delete(Prims);
            ZUniMemory::Delete(Render);
            g_pRenderDll = PreviousRender;
            Tests::EngineFixture::TearDown();
            ZGeomBuffer::m_Instance = PreviousBuffer;
            ZEventBuffer::m_Instance = PreviousEvents;
            ZGeomEventList::m_pGeomEventListBuffers = PreviousLists;
            ZGeomBuffer::m_lDeleteGeomType = PreviousDeleteType;
            g_pGeomName = PreviousName;
            g_pBaseGeom = PreviousBase;
        }

        void SetParticlePose(PoseVector translation = {0.0, 0.0, 0.0})
        {
            Ragdoll->CreateParticles();
            const PoseVector positions[16] = {
                {0, 260, 10}, {0, 230, 5}, {-50, 210, 0}, {50, 210, 0},
                {-55, 160, 20}, {-20, 150, 0}, {20, 150, 0}, {55, 160, -15},
                {-30, 120, 0}, {30, 120, 0}, {-40, 110, 35}, {40, 110, 20},
                {-35, 65, 20}, {35, 65, -15}, {-25, 10, 35}, {25, 10, 5}
            };
            const float poison = std::numeric_limits<float>::quiet_NaN();
            for (int i = 0; i < 16; ++i)
            {
                Particle& particle = Ragdoll->m_pParticles->m_pParticles[i];
                const PoseVector position = AddPose(positions[i], translation);
                particle.x = ZVector3(static_cast<float>(position.x), static_cast<float>(position.y), static_cast<float>(position.z));
                particle.ok_x = particle.x;
                // Pose reconstruction must read x only, never interpret x as nine
                // matrix floats and consume adjacent oldx / velocity storage.
                particle.oldx = ZVector3(poison);
                particle.v = ZVector3(poison);
            }
        }

        void PrepareDryMovement()
        {
            if (!Render->m_pRagdollContainer)
                Render->InitBoneModifier();
            Ragdoll->CreateParticles();
            auto& particles = *Ragdoll->m_pParticles;
            ZUniMemory::DeleteArray(particles.m_pConstraints, particles.m_iNumConstraints);
            ZUniMemory::DeleteArray(particles.m_pSpecialConstraints, particles.m_iNumSpecialConstraints);
            particles.m_pConstraints = nullptr;
            particles.m_pSpecialConstraints = nullptr;
            particles.m_iNumConstraints = particles.m_iNumSpecialConstraints = 0;
            particles.m_bFollow = false;
            for (int i = 0; i < 16; ++i)
            {
                particles.InitParticle(i, ZVector3(static_cast<float>(i), 300.0f + i, 2.0f * i), ZVector3(0.0f), 1.0f);
                particles.SetParticleOldPos(i, particles.m_pParticles[i].x);
                particles.m_pParticles[i].ok_x = particles.m_pParticles[i].x;
                Ragdoll->m_aParticleProperty[i].fixed = false;
            }
            ConstrainedParticleSystem::m_pWaterBoxManager = nullptr;
            Ragdoll->m_ColiInfo = {};
            Ragdoll->m_bActive = true;
            Ragdoll->m_bDragdoll = false;
            Ragdoll->m_nFixedPars = 0;
            Ragdoll->m_lNumBones = 0;
            Ragdoll->m_nTimeOut = 1000;
            Ragdoll->m_nNoMove = 0;
            Ragdoll->m_fThreshold = 50;
            Ragdoll->m_fWeightedSpeed = 2500;
            Ragdoll->m_vGroundToPelvis.Reset();
            Ragdoll->m_fStartTime = SysInterface().FrameTime;
            SysInterface().m_fTimeMultiplier = 1.0f;
            SysInterface().DeltaFrameTime = 0.02f;
        }

        PoseVector ParticlePosition(int index) const
        {
            return ReadPose(Ragdoll->m_pParticles->m_pParticles[index].x);
        }

        void CheckCalf(bool left)
        {
            SetParticlePose();
            Ragdoll->HandleCalcMatsMsg(Bones, false, PoseBoneCount);
            // PC names the particle-9/13/15 chain left, and 8/12/14 right.
            const int hip = left ? 9 : 8;
            const int knee = left ? 13 : 12;
            const int foot = left ? 15 : 14;
            const ZBone& thigh = Bones[left ? Ragdoll->m_nLThighIx : Ragdoll->m_nRThighIx];
            const ZBone& calf = Bones[left ? Ragdoll->m_nLCalfIx : Ragdoll->m_nRCalfIx];
            const PoseVector footDirection = UnitPose(SubPose(ParticlePosition(foot), ParticlePosition(knee)));
            const PoseVector thighRow0 = ReadPose(thigh._Mat.Row(0));
            const PoseVector thighRow2 = ReadPose(thigh._Mat.Row(2));
            const double footProjection = DotPose(footDirection, thighRow0);
            double blend;
            if (left)
            {
                const PoseVector spineMid = ScalePose(AddPose(ParticlePosition(5), ParticlePosition(6)), 0.5);
                const PoseVector pelvisMid = ScalePose(AddPose(ParticlePosition(8), ParticlePosition(9)), 0.5);
                const PoseVector down = UnitPose(SubPose(pelvisMid, spineMid));
                const double thighCosine = DotPose(UnitPose(SubPose(ParticlePosition(knee), ParticlePosition(hip))), down);
                blend = footProjection * thighCosine;
            }
            else
            {
                blend = footProjection * footProjection;
            }
            const PoseVector blendedUp = AddPose(ScalePose(thighRow2, blend), ScalePose(thighRow0, 1.0 - blend));
            const PoseVector crossed = CrossPose(footDirection, blendedUp);
            ASSERT_GT(DotPose(crossed, crossed), 0.0001);
            const PoseVector row1 = UnitPose(crossed);
            const PoseVector row2 = CrossPose(row1, footDirection);

            // PC 0x5716C0 stores the normalized cross at data[3..5],
            // not data[6..8]. Both rows are checked, including their signs.
            ExpectPoseVector(calf._Pos, ParticlePosition(knee));
            ExpectPoseVector(calf._Mat.Row(0), footDirection);
            ExpectPoseVector(calf._Mat.Row(1), row1);
            ExpectPoseVector(calf._Mat.Row(2), row2);
            ExpectOrthonormalPose(calf._Mat);
        }

        CRagdoll2* Ragdoll = nullptr;
        RagdollPosePrims* Prims = nullptr;
        ZBone Bones[PoseBoneCount];
        ZBone LocalBones[PoseBoneCount];
        ZLNKOBJ* Owner = nullptr;

    private:
        ZGeomBuffer* PreviousBuffer = nullptr;
        ZEventBuffer* PreviousEvents = nullptr;
        ZGeomEventListBuffers* PreviousLists = nullptr;
        uint32_t PreviousDeleteType = 0;
        const char* PreviousName = nullptr;
        ZBaseGeom* PreviousBase = nullptr;
        ZRenderBaseDll* PreviousRender = nullptr;
        ZGameData* PreviousGame = nullptr;
        ZWaterBoxManager* PreviousWaterManager = nullptr;
        RagdollPoseGame* Game = nullptr;
        ZRenderBaseDll* Render = nullptr;
    };

    TEST_F(RagdollPoseTest, ExistingActiveRagdollSelectsPCOrdinaryAndDragDamping)
    {
        PrepareDryMovement();
        const int32_t previousDecalLookup = lDecalLookup;
        ZBoneModifyBase modifier(PoseBoneCount);
        // This standalone ragdoll belongs to the fixture, not a container slot.
        // Detach before the modifier destructor, including assertion exits.
        struct BindingScope
        {
            ZBoneModifyBase& Modifier;
            int32_t PreviousDecalLookup;
            ~BindingScope()
            {
                Modifier.m_pRagdoll = nullptr;
                lDecalLookup = PreviousDecalLookup;
            }
        } binding {modifier, previousDecalLookup};
        modifier.m_pRagdoll = Ragdoll;
        Particle before[16];
        std::memcpy(before, Ragdoll->m_pParticles->m_pParticles, sizeof(before));
        // PC 0x46F860: both callsites select .01 (ordinary) or .15 (drag).
        // Exercise repeated mode switches through the real existing-active path.
        for (bool useDamping : {false, true, false})
        {
            SCOPED_TRACE(useDamping);
            Ragdoll->SetDamping(0.75f);
            ASSERT_TRUE(modifier.ActivateRagdoll(Owner, true, true, useDamping));
            EXPECT_FLOAT_EQ(Ragdoll->m_pParticles->m_fDamping, useDamping ? 0.15f : 0.01f);
            EXPECT_TRUE(Ragdoll->IsActive());
            EXPECT_EQ(std::memcmp(before, Ragdoll->m_pParticles->m_pParticles, sizeof(before)), 0);
        }
    }

    TEST_F(RagdollPoseTest, OrdinaryHorizontalHitUsesPCUpwardBiasAndDirectedImpulse)
    {
        PrepareDryMovement();
        const auto* container = g_pRenderDll->GetRagdollContainer();
        ASSERT_FLOAT_EQ(container->GetNailGunValue(), 0.0f);
        ASSERT_FLOAT_EQ(container->GetForceMultValue(), 0.3f);
        const ZVector3 hit(32, -16, 64);
        constexpr float force = 0.25f;
        // PC 0x570DA0 biases Y by |direction|*.3 before 0x56C690 normalizes it.
        // Changing the ray length must not change the resulting shot impulse.
        for (float rayLength : {4.0f, 40.0f})
        {
            SCOPED_TRACE(rayLength);
            double sumWeights = 0;
            for (int i = 0; i < 16; ++i)
            {
                const PoseVector delta = SubPose(ParticlePosition(i), ReadPose(hit));
                sumWeights += 1.0 / (std::sqrt(DotPose(delta, delta)) + 1.0);
                Ragdoll->m_pParticles->m_pParticles[i].v.Reset();
            }
            const ZVector3 direction(rayLength, 0, 0);
            Ragdoll->Hit(hit.Get(), direction.Get(), force);
            const PoseVector unitDirection = UnitPose({1, 0.3, 0});
            PoseVector sum {};
            for (int i = 0; i < 16; ++i)
            {
                SCOPED_TRACE(i);
                const auto& particle = Ragdoll->m_pParticles->m_pParticles[i];
                const PoseVector delta = SubPose(ParticlePosition(i), ReadPose(hit));
                const double impulse = 37.5 / (std::sqrt(DotPose(delta, delta)) + 1.0) / sumWeights;
                ExpectPoseVector(particle.v, ScalePose(unitDirection, impulse));
                EXPECT_EQ(particle.oldx, particle.x);
                sum = AddPose(sum, ReadPose(particle.v));
            }
            ExpectPoseVector(ZVector3(static_cast<float>(sum.x), static_cast<float>(sum.y), static_cast<float>(sum.z)),
                ScalePose(unitDirection, 37.5));
        }
    }

    TEST_F(RagdollPoseTest, ZeroDirectionHitUsesRadialImpulseAndChangesHistory)
    {
        PrepareDryMovement();
        ASSERT_FLOAT_EQ(g_pRenderDll->GetRagdollContainer()->GetNailGunValue(), 0.0f);
        ASSERT_FLOAT_EQ(g_pRenderDll->GetRagdollContainer()->GetForceMultValue(), 0.3f);
        const ZVector3 hit(0, 290, 0), direction(0.0f);
        Ragdoll->Hit(hit.Get(), direction.Get(), 0.25f);
        // PC 0x570DA0 -> 0x56C690 -> 0x56C5C0: only the degenerate direction
        // takes this radial path, unlike an ordinary nonzero projectile ray.
        for (int i = 0; i < 16; ++i)
        {
            const auto& particle = Ragdoll->m_pParticles->m_pParticles[i];
            const PoseVector position = ParticlePosition(i);
            const PoseVector delta = SubPose(position, ReadPose(hit));
            const double distanceSquared = DotPose(delta, delta);
            const PoseVector impulse = ScalePose(delta, 37.5 / (distanceSquared < 100.0 ? 100.0 : distanceSquared));
            ExpectPoseVector(particle.v, impulse);
            ExpectPoseVector(particle.oldx, SubPose(position, impulse));
        }
    }

    TEST_F(RagdollPoseTest, MoveUsesPCMinimumMaximumTimeStepAndHighFrameRateSkipping)
    {
        RagdollMoveEmptyCollision collision;
        for (float frameDt : {1.0f / 120.0f, 1.0f / 60.0f, 0.025f, 0.05f, 0.2f})
        {
            SCOPED_TRACE(frameDt);
            PrepareDryMovement();
            SysInterface().DeltaFrameTime = frameDt;
            ZMat3x3 matrix;
            matrix.Reset();
            ZVector3 offset;
            int expectedCounter = 0;
            int simulated = 0, skipped = 0;
            for (int frame = 0; frame < 6; ++frame)
            {
                SCOPED_TRACE(frame);
                Particle before[16];
                std::memcpy(before, Ragdoll->m_pParticles->m_pParticles, sizeof(before));
                const float previousDt = Ragdoll->m_pParticles->m_fPrevTimeStep;
                const bool skip = expectedCounter >= 100;
                if (skip)
                    expectedCounter -= 100;
                else
                {
                    const double pending = static_cast<double>(0.025f) / frameDt - 1.0;
                    if (pending > 0)
                        expectedCounter -= static_cast<int>(pending * -100.0);
                }
                ASSERT_TRUE(Ragdoll->Move(matrix, offset, frameDt));
                EXPECT_EQ(Ragdoll->m_lNumBones, expectedCounter);
                if (skip)
                {
                    ++skipped;
                    EXPECT_EQ(std::memcmp(before, Ragdoll->m_pParticles->m_pParticles, sizeof(before)), 0);
                    EXPECT_FLOAT_EQ(Ragdoll->m_pParticles->m_fPrevTimeStep, previousDt);
                }
                else
                {
                    ++simulated;
                    const float expectedDt = frameDt < 0.025f ? 0.025f : frameDt > 0.1f ? 0.1f : frameDt;
                    EXPECT_FLOAT_EQ(Ragdoll->m_pParticles->m_fPrevTimeStep, expectedDt);
                    EXPECT_FLOAT_EQ(Ragdoll->m_fLastDeltaTime, expectedDt);
                    EXPECT_LT(Ragdoll->m_pParticles->m_pParticles[0].x.y, before[0].x.y);
                }
            }
            EXPECT_GT(simulated, 0);
            EXPECT_EQ(skipped > 0, frameDt < 0.025f);
        }
    }

    TEST_F(RagdollPoseTest, MoveAtSixtyHzUsesPC49TickIncrementBeforeIntegerConversion)
    {
        RagdollMoveEmptyCollision collision;
        PrepareDryMovement();
        constexpr float dt = 1.0f / 60.0f;
        SysInterface().DeltaFrameTime = dt;
        ZMat3x3 matrix;
        matrix.Reset();
        ZVector3 offset;
        // PC loads float .025 at 0x781CEC, divides by float dt, subtracts 1,
        // multiplies by -100, then converts directly from x87. No float spill.
        // Independently fixed expected counters: simulate, simulate, simulate, skip.
        const uint16_t counters[] = {49, 98, 147, 47};
        for (uint16_t expected : counters)
        {
            ASSERT_TRUE(Ragdoll->Move(matrix, offset, dt));
            EXPECT_EQ(Ragdoll->m_lNumBones, expected);
        }
    }

    TEST_F(RagdollPoseTest, MoveUsesPCSmallMinimumForSlowTimeOrFixedParticles)
    {
        RagdollMoveEmptyCollision collision;
        for (bool fixed : {false, true})
        {
            SCOPED_TRACE(fixed);
            PrepareDryMovement();
            SysInterface().m_fTimeMultiplier = fixed ? 1.0f : 0.5f;
            SysInterface().DeltaFrameTime = 0.005f;
            if (fixed)
            {
                Ragdoll->m_nFixedPars = 1;
                auto& property = Ragdoll->m_aParticleProperty[5];
                property.fixed = true;
                const auto& position = Ragdoll->m_pParticles->m_pParticles[5].x;
                std::memcpy(property.fixed_pos, position.Get(), sizeof(property.fixed_pos));
            }
            ZMat3x3 matrix;
            matrix.Reset();
            ZVector3 offset;
            for (int frame = 0; frame < 4; ++frame)
            {
                ASSERT_TRUE(Ragdoll->Move(matrix, offset, 0.005f));
                EXPECT_FLOAT_EQ(Ragdoll->m_fLastDeltaTime, 0.01f);
                EXPECT_FLOAT_EQ(Ragdoll->m_pParticles->m_fPrevTimeStep, 0.01f);
                EXPECT_EQ(Ragdoll->m_lNumBones, 0);
                EXPECT_EQ(Ragdoll->m_pParticles->m_pParticles[5].mass, fixed ? 10000.0f : 1.0f);
            }
        }
    }

    TEST_F(RagdollPoseTest, CreateParticlesBindsOwnerAfterCreationAndReplacement)
    {
        // PC 0x570C80: particle-system collision/elevator ownership survives New.
        EXPECT_EQ(Ragdoll->m_pParticles, nullptr);
        Ragdoll->CreateParticles();
        ASSERT_NE(Ragdoll->m_pParticles, nullptr);
        EXPECT_EQ(Ragdoll->m_pParticles->m_pLnkObj, Owner);
        Ragdoll->CreateParticles();
        ASSERT_NE(Ragdoll->m_pParticles, nullptr);
        EXPECT_EQ(Ragdoll->m_pParticles->m_pLnkObj, Owner);
    }

    TEST_F(RagdollPoseTest, LinkMatsUsesAbsoluteNonzeroParentIndex)
    {
        // PC 0x571640: child=3,parent=2 must use Bones[2], not Bones[5].
        // Keep the wrong relative target in-bounds and give it a distinct pose.
        Prims->Definitions[3].lPrevBoneNr = 2;
        Bones[2]._Mat = ZMat3x3{0, 0, 1, -1, 0, 0, 0, 1, 0};
        Bones[2]._Pos = ZVector3(10, 20, 30);
        Bones[5]._Pos = ZVector3(-400, -500, -600);
        LocalBones[3]._Pos = ZVector3(3, 5, 7);
        const ZBone parentBefore = Bones[2];
        const ZBone decoyBefore = Bones[5];

        Ragdoll->LinkMats(3, Bones);

        EXPECT_EQ(Prims->DefinitionQueries, 1);
        ExpectPoseVector(Bones[3]._Pos, {5, 23, 37});
        ExpectPoseMatrix(Bones[3]._Mat, parentBefore._Mat);
        ExpectPoseVector(Bones[2]._Pos, ReadPose(parentBefore._Pos));
        ExpectPoseMatrix(Bones[2]._Mat, parentBefore._Mat);
        ExpectPoseVector(Bones[5]._Pos, ReadPose(decoyBefore._Pos));
        ExpectPoseMatrix(Bones[5]._Mat, decoyBefore._Mat);
        ExpectPoseVector(LocalBones[3]._Pos, {3, 5, 7});
    }

    TEST_F(RagdollPoseTest, HandleCalcMatsBuildsFiniteCorrectPelvisAndSpineFromPositionMidpoints)
    {
        const PoseVector translations[] = {{0, 0, 0}, {1000, 2000, -3000}};
        for (const PoseVector translation : translations)
        {
            SCOPED_TRACE(testing::Message() << "translation " << translation.x << "," << translation.y << "," << translation.z);
            SetParticlePose(translation);
            const PoseVector spineMid = ScalePose(AddPose(ParticlePosition(5), ParticlePosition(6)), 0.5);
            const PoseVector pelvisMid = ScalePose(AddPose(ParticlePosition(8), ParticlePosition(9)), 0.5);
            const PoseVector pelvisDir = UnitPose(SubPose(spineMid, pelvisMid));
            const PoseVector pelvisAcross = UnitPose(SubPose(ParticlePosition(8), ParticlePosition(9)));
            const PoseVector pelvisUp = UnitPose(CrossPose(pelvisAcross, pelvisDir));
            const PoseVector pelvisRight = CrossPose(pelvisDir, pelvisUp);
            const PoseVector spineDir = UnitPose(SubPose(ParticlePosition(1), spineMid));
            const PoseVector spineAcross = UnitPose(SubPose(ParticlePosition(5), ParticlePosition(6)));
            const PoseVector spineUp = UnitPose(CrossPose(spineAcross, spineDir));
            const PoseVector spineRight = CrossPose(spineDir, spineUp);

            const int conversionsBefore = Prims->ConversionQueries;
            Ragdoll->HandleCalcMatsMsg(Bones, false, PoseBoneCount);

            EXPECT_EQ(Prims->ConversionQueries - conversionsBefore, 10);
            EXPECT_EQ(Prims->DefinitionQueries, 0);
            const ZBone& pelvis = Bones[Ragdoll->m_nPelvisIx];
            const ZBone& spine = Bones[Ragdoll->m_nSpineIx];
            ExpectPoseVector(pelvis._Pos, pelvisMid);
            ExpectPoseVector(pelvis._Mat.Row(0), pelvisDir);
            ExpectPoseVector(pelvis._Mat.Row(1), pelvisRight);
            ExpectPoseVector(pelvis._Mat.Row(2), pelvisUp);
            ExpectPoseVector(spine._Pos, spineMid);
            ExpectPoseVector(spine._Mat.Row(0), spineDir);
            ExpectPoseVector(spine._Mat.Row(1), spineRight);
            ExpectPoseVector(spine._Mat.Row(2), spineUp);
            ExpectOrthonormalPose(pelvis._Mat);
            ExpectOrthonormalPose(spine._Mat);
            for (int i = 1; i < PoseBoneCount; ++i)
            {
                SCOPED_TRACE(i);
                for (const float component : Bones[i]._Mat.data)
                    EXPECT_TRUE(std::isfinite(component));
                EXPECT_TRUE(std::isfinite(Bones[i]._Pos.x));
                EXPECT_TRUE(std::isfinite(Bones[i]._Pos.y));
                EXPECT_TRUE(std::isfinite(Bones[i]._Pos.z));
            }
        }
    }

    TEST_F(RagdollPoseTest, HandleCalcMatsLeftCalfStoresNormalizedCrossInRowOne)
    {
        CheckCalf(true);
    }

    TEST_F(RagdollPoseTest, HandleCalcMatsRightCalfStoresNormalizedCrossInRowOne)
    {
        CheckCalf(false);
    }
}
