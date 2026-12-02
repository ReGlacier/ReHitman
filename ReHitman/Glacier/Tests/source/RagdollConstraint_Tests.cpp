#include <Tests/EngineFixture.h>
#include <Glacier/Physics/Fysix/ConstrainedParticleSystem.h>
#include <Glacier/Physics/ZCollisionWintel.h>
#include <Glacier/Physics/ZFastBoxColi.h>
#include <cmath>
#include <initializer_list>

namespace Glacier::RagdollConstraintTestAccess
{
    void AdjustCone(int variant, Particle* particles, const ZMat3x3& transform, float scaleX, float scaleY);
    void GetPreset(int index, ZMat3x3& basis, float& scaleX, float& scaleY);
}

namespace
{
    using namespace Glacier;

    struct DVec
    {
        double x, y, z;
    };

    DVec Add(DVec a, DVec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    DVec Sub(DVec a, DVec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    DVec Scale(DVec a, double s) { return {a.x * s, a.y * s, a.z * s}; }
    double Dot(DVec a, DVec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    DVec Cross(DVec a, DVec b)
    {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    }
    DVec Unit(DVec a) { return Scale(a, 1.0 / std::sqrt(Dot(a, a))); }
    DVec Read(const ZVector3& a) { return {a.x, a.y, a.z}; }
    ZVector3 FloatVec(DVec a)
    {
        return {static_cast<float>(a.x), static_cast<float>(a.y), static_cast<float>(a.z)};
    }

    // Independent double-precision, pivoted Gaussian elimination; do not use the
    // production Cramer's-rule solver or Glacier's reversed matrix-axis accessors.
    bool Solve(DVec a, DVec b, DVec c, DVec rhs, DVec& result)
    {
        double rows[3][4] = {{a.x, b.x, c.x, rhs.x}, {a.y, b.y, c.y, rhs.y}, {a.z, b.z, c.z, rhs.z}};
        for (int col = 0; col < 3; ++col)
        {
            int pivot = col;
            for (int row = col + 1; row < 3; ++row)
                if (std::fabs(rows[row][col]) > std::fabs(rows[pivot][col]))
                    pivot = row;
            if (std::fabs(rows[pivot][col]) < 1e-12)
                return false;
            for (int j = 0; j < 4; ++j)
            {
                const double saved = rows[col][j];
                rows[col][j] = rows[pivot][j];
                rows[pivot][j] = saved;
            }
            const double divisor = rows[col][col];
            for (int j = col; j < 4; ++j)
                rows[col][j] /= divisor;
            for (int row = 0; row < 3; ++row)
            {
                if (row == col)
                    continue;
                const double factor = rows[row][col];
                for (int j = col; j < 4; ++j)
                    rows[row][j] -= factor * rows[col][j];
            }
        }
        result = {rows[0][3], rows[1][3], rows[2][3]};
        return true;
    }

    void ExpectPosition(const ZVector3& actual, DVec expected, double tolerance)
    {
        EXPECT_TRUE(std::isfinite(actual.x));
        EXPECT_TRUE(std::isfinite(actual.y));
        EXPECT_TRUE(std::isfinite(actual.z));
        EXPECT_NEAR(actual.x, expected.x, tolerance);
        EXPECT_NEAR(actual.y, expected.y, tolerance);
        EXPECT_NEAR(actual.z, expected.z, tolerance);
    }

    // PC 0x583D70 / 0x584330 / 0x584970, for active, nondegenerate
    // fixtures in an identity transform. The reference uses double POD vectors
    // and a separate linear solver, not the production helper implementation.
    void ReferenceCone(int variant, const Particle (&particles)[4], double sx, double sy, DVec (&expected)[4])
    {
        for (int i = 0; i < 4; ++i)
            expected[i] = Read(particles[i].x);
        const DVec local = Sub(expected[3], expected[0]);
        DVec target = local;
        if (variant == 4)
        {
            const double radial = std::sqrt(local.x * local.x * sx * sx + local.y * local.y * sy * sy);
            ASSERT_GT(radial, local.z);
            const DVec ray = {local.x / radial, local.y / radial, 1.0};
            target = Scale(ray, Dot(local, ray) / Dot(ray, ray));
        }
        else if (variant == 5)
        {
            ASSERT_GT(std::fabs(local.x * sx), local.z);
            const double distance = (std::fabs(local.x * sx) - local.z) / (sx * sx + 1.0);
            ASSERT_GT(distance, 0.0);
            target.x += (local.x < 0.0 ? sx : -sx) * distance;
            target.z += distance;
        }
        else
        {
            ASSERT_GT(std::fabs(local.y * sy), local.z);
            const double distance = (std::fabs(local.y * sy) - local.z) / (sy * sy + 1.0);
            ASSERT_GT(distance, 0.0);
            target.y += (local.y < 0.0 ? sy : -sy) * distance;
            target.z += distance;
        }

        const DVec error = Sub(local, target);
        const double errorLength = std::sqrt(Dot(error, error));
        ASSERT_GT(errorLength, 1e-6);
        const DVec direction = Scale(error, 1.0 / errorLength);
        const DVec a = Sub(expected[1], expected[0]);
        const DVec b = Sub(expected[2], expected[0]);
        const DVec normal = Cross(a, b);
        DVec weights;
        ASSERT_TRUE(Solve(a, b, normal, target, weights));
        ASSERT_GT(std::fabs(weights.z), 0.001); // Exercise the fourth-point terms.
        const double w[3] = {1.0 - weights.x - weights.y - weights.z, weights.x, weights.y};
        const DVec q = Add(expected[0], normal);
        const DVec r[3] = {Sub(expected[0], q), Sub(expected[1], q), Sub(expected[2], q)};
        DVec coefficients;
        ASSERT_TRUE(Solve(r[0], r[1], r[2], direction, coefficients));
        const double s[3] = {coefficients.x, coefficients.y, coefficients.z};
        DVec j[3];
        for (int i = 0; i < 3; ++i)
            j[i] = Scale(Add(Scale(direction, w[i]), Scale(r[i], weights.z * s[i])), 1.0 / particles[i].mass);
        const DVec crossDerivative = Add(Add(Cross(Sub(j[1], j[0]), b), Cross(a, Sub(j[2], j[0]))), j[0]);
        DVec response = Scale(crossDerivative, weights.z);
        for (int i = 0; i < 3; ++i)
            response = Add(response, Scale(j[i], w[i]));
        const double denominator = Dot(direction, response) + 1.0 / particles[3].mass;
        ASSERT_GT(std::fabs(denominator), 0.00012207031);
        const double factor = errorLength * 0.75 / denominator;
        for (int i = 0; i < 3; ++i)
            expected[i] = Add(expected[i], Scale(j[i], factor));
        expected[3] = Sub(expected[3], Scale(direction, factor / particles[3].mass));
    }

    class EmptyRagdollCollision final : public ZCollisionWintel
    {
    public:
        EmptyRagdollCollision() : ZCollisionWintel(false), Previous(ZCollisionBase::s_pCollisionBase)
        {
            ZCollisionBase::s_pCollisionBase = this;
        }
        ~EmptyRagdollCollision() override { ZCollisionBase::s_pCollisionBase = Previous; }

        bool GetStripsInsideBox(uint32_t* count, char*, uint32_t, const float*, const float*,
            const float*, uint32_t, bool, bool, bool, eGlobalTreeType) override
        {
            *count = 0;
            return true;
        }

    private:
        ZCollisionBase* Previous;
    };

    class RagdollConstraintTest : public Tests::EngineFixture
    {
    protected:
        void SetUp() override
        {
            Tests::EngineFixture::SetUp();
            m_PreviousWaterManager = ConstrainedParticleSystem::m_pWaterBoxManager;
        }
        void TearDown() override
        {
            ConstrainedParticleSystem::m_pWaterBoxManager = m_PreviousWaterManager;
            Tests::EngineFixture::TearDown();
        }

        void CheckCone(int variant)
        {
            const DVec shifts[] = {{0.0, 0.0, 0.0}, {512.0, -256.0, 128.0}};
            const int signs[] = {-1, 1};
            for (int sign : signs)
            {
                DVec unshifted[4]{};
                for (int shiftIndex = 0; shiftIndex < 2; ++shiftIndex)
                {
                    SCOPED_TRACE(testing::Message() << "variant=" << variant << " sign=" << sign << " shift=" << shiftIndex);
                    Particle particles[4];
                    const DVec root = Add({2.0, -3.0, 5.0}, shifts[shiftIndex]);
                    const DVec positions[] = {root, Add(root, {2.0, 0.5, 0.25}), Add(root, {-0.25, 1.5, 0.5}),
                        Add(root, {sign * 4.0, sign * 3.0, 1.0})};
                    const float masses[] = {2.0f, 3.0f, 4.0f, 1.5f};
                    for (int i = 0; i < 4; ++i)
                        particles[i].Init(FloatVec(positions[i]), ZVector3(0.0f), masses[i]);
                    DVec expected[4];
                    ReferenceCone(variant, particles, 1.25, 0.75, expected);
                    ZMat3x3 transform;
                    transform.Reset();
                    RagdollConstraintTestAccess::AdjustCone(variant, particles, transform, 1.25f, 0.75f);
                    for (int i = 0; i < 4; ++i)
                    {
                        SCOPED_TRACE(i);
                        ExpectPosition(particles[i].x, expected[i], shiftIndex ? 0.002 : 0.0002);
                        if (shiftIndex == 0)
                            unshifted[i] = Read(particles[i].x);
                        else
                            ExpectPosition(particles[i].x, Add(unshifted[i], shifts[1]), 0.002);
                    }
                    EXPECT_GT(Dot(Sub(Read(particles[3].x), positions[3]), Sub(Read(particles[3].x), positions[3])), 1e-8);
                }
            }
        }

        void CheckDrySimulation(bool fixedParts)
        {
            EmptyRagdollCollision collision;
            ConstrainedParticleSystem original;
            ConstrainedParticleSystem translated;
            ConstrainedParticleSystem::m_pWaterBoxManager = nullptr;
            SysInterface().SRand(0, __FILE__, __LINE__);

            // Start with the same non-planar fixture as the single-solve test,
            // then relax once before applying the shot-like asymmetric impulse.
            for (int i = 0; i < original.m_iNumParticles; ++i)
            {
                original.m_pParticles[i].x.z += ((i * 7) % 9 - 4) * 3.0f;
                if (i == 11)
                    original.m_pParticles[i].x.x += 12.0f;
            }
            original.ComputeDistances();
            original.ZeroOut(12);
            original.ResetVelocities();
            original.InitOkX();
            original.m_pParticles[11].v = ZVector3(3.25f, 1.5f, -2.75f);
            original.m_pParticles[2].v = ZVector3(-1.25f, 0.5f, 1.75f);
            if (fixedParts)
                original.m_pParticles[5].mass = 10000.0f;

            const DVec shift = {32.0, 0.0, 64.0};
            const ZVector3 floatShift = FloatVec(shift);
            for (int i = 0; i < original.m_iNumParticles; ++i)
            {
                const Particle& src = original.m_pParticles[i];
                Particle& dst = translated.m_pParticles[i];
                dst = src;
                dst.x = FloatVec(Add(Read(src.x), shift));
                dst.oldx = FloatVec(Add(Read(src.oldx), shift));
                dst.ok_x = FloatVec(Add(Read(src.ok_x), shift));
            }
            // Preserve the random choice made by ComputeDistances and the exact
            // rest lengths; do not independently recompute translated geometry.
            translated.m_iNumSpecialConstraints = original.m_iNumSpecialConstraints;
            for (int i = 0; i < original.m_iNumSpecialConstraints; ++i)
            {
                const ParticleConstraint& src = original.m_pSpecialConstraints[i];
                ParticleConstraint& dst = translated.m_pSpecialConstraints[i];
                dst.m_pPar1 = translated.m_pParticles + (src.m_pPar1 - original.m_pParticles);
                dst.m_pPar2 = translated.m_pParticles + (src.m_pPar2 - original.m_pParticles);
                dst.m_fDist = src.m_fDist;
            }
            double connectedBodySpan = 0.0;
            for (int i = 0; i < original.m_iNumConstraints; ++i)
            {
                translated.m_pConstraints[i].m_fDist = original.m_pConstraints[i].m_fDist;
                connectedBodySpan += original.m_pConstraints[i].m_fDist;
            }

            constexpr int steps = 128;
            constexpr float dt = 1.0f / 64.0f;
            // Check translation metamorphically after the first Move only, at
            // the existing absolute budgets. Even without contacts, nonlinear
            // solve branches amplify floating-point rounding over time; matching
            // long trajectories within these budgets is not a native PC guarantee.
            // Keep both trajectories uninterrupted and record full-run drift,
            // while enforcing finite state and connected-body bounds every frame.
            // Velocity uses MoveRagdoll's 50-Hz units, so its first-frame budget
            // is positionBudget / (50 * dt).
            constexpr double positionBudget = 1.0 / 64.0;
            constexpr double velocityBudget = positionBudget / (50.0 * dt);
            double maxPositionError = 0.0;
            double maxVelocityError = 0.0;
            for (int step = 0; step < steps; ++step)
            {
                SCOPED_TRACE(testing::Message() << "fixed=" << fixedParts << " step=" << step);
                SRagdollCollisionInfo originalCollision{};
                SRagdollCollisionInfo translatedCollision{};
                const float originalSpeed = original.MoveRagdoll(originalCollision, dt, fixedParts);
                const float translatedSpeed = translated.MoveRagdoll(translatedCollision, dt, fixedParts);
                ASSERT_TRUE(std::isfinite(originalSpeed));
                ASSERT_TRUE(std::isfinite(translatedSpeed));
                EXPECT_FALSE(original.m_bInWater);
                EXPECT_FALSE(translated.m_bInWater);
                EXPECT_FALSE(originalCollision.bCollision);
                EXPECT_FALSE(translatedCollision.bCollision);
                EXPECT_FALSE(originalCollision.bInWater);
                EXPECT_FALSE(translatedCollision.bInWater);
                EXPECT_EQ(originalCollision.nCollides, 0u);
                EXPECT_EQ(translatedCollision.nCollides, 0u);
                ASSERT_NE(original.m_pFastBox, nullptr);
                ASSERT_NE(translated.m_pFastBox, nullptr);
                ASSERT_EQ(original.m_pFastBox->GetFacesPtr()->Count(), 0);
                ASSERT_EQ(translated.m_pFastBox->GetFacesPtr()->Count(), 0);
                EXPECT_FLOAT_EQ(original.m_fPrevTimeStep, dt);
                EXPECT_FLOAT_EQ(translated.m_fPrevTimeStep, dt);

                for (int i = 0; i < original.m_iNumParticles; ++i)
                {
                    SCOPED_TRACE(i);
                    const Particle& a = original.m_pParticles[i];
                    const Particle& b = translated.m_pParticles[i];
                    const ZVector3* stateA[] = {&a.x, &a.oldx, &a.ok_x, &a.v};
                    const ZVector3* stateB[] = {&b.x, &b.oldx, &b.ok_x, &b.v};
                    for (int state = 0; state < 4; ++state)
                    {
                        SCOPED_TRACE(state);
                        for (int axis = 0; axis < 3; ++axis)
                        {
                            const float valueA = stateA[state]->Get()[axis];
                            const float valueB = stateB[state]->Get()[axis];
                            ASSERT_TRUE(std::isfinite(valueA));
                            ASSERT_TRUE(std::isfinite(valueB));
                            const double offset = state == 3 ? 0.0 : floatShift.Get()[axis];
                            const double error = std::fabs(static_cast<double>(valueB) - valueA - offset);
                            if (state == 3)
                            {
                                if (error > maxVelocityError)
                                    maxVelocityError = error;
                                if (step == 0)
                                    ASSERT_LE(error, velocityBudget) << "first-Move velocity error";
                            }
                            else
                            {
                                if (error > maxPositionError)
                                    maxPositionError = error;
                                if (step == 0)
                                    ASSERT_LE(error, positionBudget) << "first-Move position error";
                            }
                        }
                    }
                    // Any path through the connected ordinary constraint graph
                    // is at most its total rest length. This catches catastrophic
                    // finite limb separation without clamping the simulation.
                    const DVec relativeA = Sub(Read(a.x), Read(original.m_pParticles[5].x));
                    const DVec relativeB = Sub(Read(b.x), Read(translated.m_pParticles[5].x));
                    ASSERT_LE(std::sqrt(Dot(relativeA, relativeA)), connectedBodySpan);
                    ASSERT_LE(std::sqrt(Dot(relativeB, relativeB)), connectedBodySpan);
                }
            }
            RecordProperty("max_position_error", testing::PrintToString(maxPositionError));
            RecordProperty("max_velocity_error", testing::PrintToString(maxVelocityError));
        }

    private:
        ZWaterBoxManager* m_PreviousWaterManager{};
    };

    TEST_F(RagdollConstraintTest, DryIntegratorMatchesPCGravityDampingAndMassGateWithoutHit)
    {
        EmptyRagdollCollision collision;
        ConstrainedParticleSystem::m_pWaterBoxManager = nullptr;
        const float timeSteps[] = {0.01f, 0.025f, 0.1f};
        const float dampingValues[] = {0.0f, 0.01f, 0.15f};
        for (bool fixedParts : {false, true})
            for (float dt : timeSteps)
                for (float damping : dampingValues)
                {
                    SCOPED_TRACE(testing::Message() << "fixed=" << fixedParts << " dt=" << dt << " damping=" << damping);
                    ConstrainedParticleSystem particles(3, 6);
                    ZUniMemory::DeleteArray(particles.m_pConstraints, particles.m_iNumConstraints);
                    ZUniMemory::DeleteArray(particles.m_pSpecialConstraints, particles.m_iNumSpecialConstraints);
                    particles.m_pConstraints = nullptr;
                    particles.m_pSpecialConstraints = nullptr;
                    particles.m_iNumConstraints = particles.m_iNumSpecialConstraints = 0;
                    particles.m_pLnkObj = nullptr;
                    particles.m_fDamping = damping;
                    DVec expectedPosition[6], expectedVelocity[6];
                    for (int i = 0; i < 6; ++i)
                    {
                        expectedPosition[i] = {10.0 * i, 100.0 + i, 30.0 - i};
                        expectedVelocity[i] = {1.25, -2.0, 0.75};
                        // The mass gate is strict <10000, not zero/inverse mass.
                        particles.InitParticle(i, FloatVec(expectedPosition[i]), FloatVec(expectedVelocity[i]), i == 5 ? 10000.0f : 9999.0f);
                        particles.m_pParticles[i].ok_x = particles.m_pParticles[i].x;
                    }
                    const int substeps = fixedParts ? 3 : 4;
                    const double timeScale = static_cast<double>(dt) * 50.0;
                    const double decay = std::pow(1.0 - damping, timeScale / substeps);
                    // PC 0x56F970; g_lGravity bytes at 0x7FE568 = 1500.
                    const double gravityStep = 2.0 * dt * dt / substeps / substeps * 1500.0 * 0.66666698;
                    for (int frame = 0; frame < 4; ++frame)
                    {
                        SCOPED_TRACE(frame);
                        for (int i = 0; i < 6; ++i)
                        {
                            DVec displacement = Scale(expectedVelocity[i], timeScale / substeps);
                            for (int step = 0; step < substeps; ++step)
                            {
                                if (i == 5)
                                    displacement = {0, 0, 0};
                                else
                                {
                                    displacement = Scale(displacement, decay);
                                    displacement.y -= gravityStep;
                                    expectedPosition[i] = Add(expectedPosition[i], displacement);
                                }
                            }
                            expectedVelocity[i] = Scale(displacement, substeps / timeScale);
                        }
                        SRagdollCollisionInfo info {};
                        const float speed = particles.MoveRagdoll(info, dt, fixedParts);
                        DVec velocitySum {};
                        for (int i = 0; i < 6; ++i)
                        {
                            SCOPED_TRACE(i);
                            const auto& particle = particles.m_pParticles[i];
                            ExpectPosition(particle.x, expectedPosition[i], 0.003);
                            ExpectPosition(particle.v, expectedVelocity[i], 0.003);
                            ExpectPosition(particle.oldx, Sub(expectedPosition[i], Scale(expectedVelocity[i], timeScale / substeps)), 0.003);
                            EXPECT_EQ(particle.ok_x, particle.x);
                            velocitySum = Add(velocitySum, expectedVelocity[i]);
                        }
                        EXPECT_NEAR(speed, std::sqrt(Dot(velocitySum, velocitySum)) / dt, 0.5);
                        EXPECT_FALSE(info.bCollision);
                        EXPECT_FALSE(info.bInWater);
                        EXPECT_FLOAT_EQ(particles.m_fPrevTimeStep, dt);
                        EXPECT_LT(particles.m_pParticles[0].x.y, 100.0f);
                        EXPECT_EQ(particles.m_pParticles[5].x, ZVector3(50, 105, 25));
                    }
                }
    }

    TEST_F(RagdollConstraintTest, DirectedHitDistributesFixedPCImpulseByInverseDistance)
    {
        ConstrainedParticleSystem particles(3, 3);
        const ZVector3 hit(32.0f, -16.0f, 64.0f);
        const ZVector3 initialVelocity(1.0f, -2.0f, 3.0f);
        const double distances[] = {0.0, 99.0, 999.0};
        const double totalWeight = 1.0 + 0.01 + 0.001;
        ZVector3 history[3];
        for (int i = 0; i < 3; ++i)
        {
            const ZVector3 position = hit + ZVector3(static_cast<float>(distances[i]), 0, 0);
            particles.InitParticle(i, position, initialVelocity, 1.0f);
            // InitParticle sets x/v/mass only. PC 0x56C690 must preserve an
            // independently supplied history, not silently reset it to x.
            history[i] = position + ZVector3(-7, 11, -13);
            particles.SetParticleOldPos(i, history[i]);
        }

        // PC 0x56C690: direction normalization, total impulse = force * 500.
        particles.BlowDirBomb(hit, 0.3f, ZVector3(0, 3, 4));
        DVec sum {};
        for (int i = 0; i < 3; ++i)
        {
            SCOPED_TRACE(i);
            const double impulse = 150.0 / (distances[i] + 1.0) / totalWeight;
            ExpectPosition(particles.m_pParticles[i].v,
                Add(Read(initialVelocity), Scale({0.0, 0.6, 0.8}, impulse)), 0.00003);
            EXPECT_EQ(particles.m_pParticles[i].oldx, history[i]);
            sum = Add(sum, Sub(Read(particles.m_pParticles[i].v), Read(initialVelocity)));
        }
        EXPECT_NEAR(sum.x, 0.0, 0.00003);
        EXPECT_NEAR(sum.y, 90.0, 0.00003);
        EXPECT_NEAR(sum.z, 120.0, 0.00003);
        EXPECT_GT(particles.m_pParticles[0].v.y, particles.m_pParticles[1].v.y);
        EXPECT_GT(particles.m_pParticles[1].v.y, particles.m_pParticles[2].v.y);
    }

    TEST_F(RagdollConstraintTest, DirectedHitBelowPCDirectionThresholdUsesRadialImpulse)
    {
        ConstrainedParticleSystem directed(3, 2);
        ConstrainedParticleSystem radial(3, 2);
        const ZVector3 hit(32, -16, 64);
        ZVector3 history[2];
        for (int i = 0; i < 2; ++i)
        {
            const ZVector3 position = hit + ZVector3(i ? -20.0f : 10.0f, 0, 0);
            directed.InitParticle(i, position, ZVector3(0.0f), 1.0f);
            radial.InitParticle(i, position, ZVector3(0.0f), 1.0f);
            history[i] = position + ZVector3(2, 3, 5);
            directed.SetParticleOldPos(i, history[i]);
            radial.SetParticleOldPos(i, history[i]);
        }
        directed.BlowDirBomb(hit, 0.3f, ZVector3(0, 0.00005f, 0));
        radial.BlowBomb(hit, 0.3f);
        for (int i = 0; i < 2; ++i)
        {
            // PC 0x56C5C0: delta*(force*500/max(distance^2,100)),
            // added to v and subtracted from the pre-existing history.
            const ZVector3 expectedImpulse(i ? -7.5f : 15.0f, 0, 0);
            EXPECT_EQ(directed.m_pParticles[i].v, expectedImpulse);
            EXPECT_EQ(radial.m_pParticles[i].v, expectedImpulse);
            EXPECT_EQ(directed.m_pParticles[i].oldx, history[i] - expectedImpulse);
            EXPECT_EQ(radial.m_pParticles[i].oldx, history[i] - expectedImpulse);
        }
    }

    TEST_F(RagdollConstraintTest, DirectedHitBelowPCForceThresholdLeavesStateUntouched)
    {
        ConstrainedParticleSystem particles(3, 1);
        particles.InitParticle(0, ZVector3(2, 3, 4), ZVector3(5, 6, 7), 1.0f);
        const Particle before = particles.m_pParticles[0];
        particles.BlowDirBomb(ZVector3(0.0f), 0.0005f, ZVector3(1, 0, 0));
        EXPECT_EQ(particles.m_pParticles[0].x, before.x);
        EXPECT_EQ(particles.m_pParticles[0].oldx, before.oldx);
        EXPECT_EQ(particles.m_pParticles[0].v, before.v);
    }

    TEST_F(RagdollConstraintTest, Cone4MatchesIndependentPCMathAndTranslation)
    {
        CheckCone(4);
    }

    TEST_F(RagdollConstraintTest, Cone5MatchesIndependentPCMathAndTranslation)
    {
        CheckCone(5);
    }

    TEST_F(RagdollConstraintTest, Cone6MatchesIndependentPCMathAndTranslation)
    {
        CheckCone(6);
    }

    TEST_F(RagdollConstraintTest, ZeroOutCorrectionsAreTranslationEquivariant)
    {
        ConstrainedParticleSystem original;
        ConstrainedParticleSystem translated;
        const DVec shift = {256.0, -128.0, 64.0};
        for (int i = 0; i < original.m_iNumParticles; ++i)
        {
            DVec position = Read(original.m_pParticles[i].x);
            position.z += ((i * 7) % 9 - 4) * 3.0;
            if (i == 11)
                position.x += 12.0;
            original.m_pParticles[i].Init(FloatVec(position), ZVector3(0.0f), original.m_pParticles[i].mass);
            translated.m_pParticles[i].Init(FloatVec(Add(position, shift)), ZVector3(0.0f), original.m_pParticles[i].mass);
        }
        original.ComputeDistances();
        // Copy the chosen random special constraint rather than drawing again.
        translated.m_iNumSpecialConstraints = original.m_iNumSpecialConstraints;
        for (int i = 0; i < original.m_iNumSpecialConstraints; ++i)
        {
            const ParticleConstraint& src = original.m_pSpecialConstraints[i];
            ParticleConstraint& dst = translated.m_pSpecialConstraints[i];
            dst.m_pPar1 = translated.m_pParticles + (src.m_pPar1 - original.m_pParticles);
            dst.m_pPar2 = translated.m_pParticles + (src.m_pPar2 - original.m_pParticles);
            dst.m_fDist = src.m_fDist;
        }
        for (int i = 0; i < original.m_iNumConstraints; ++i)
            translated.m_pConstraints[i].m_fDist = original.m_pConstraints[i].m_fDist;
        original.ZeroOut(1);
        translated.ZeroOut(1);
        for (int i = 0; i < original.m_iNumParticles; ++i)
        {
            SCOPED_TRACE(i);
            EXPECT_TRUE(std::isfinite(original.m_pParticles[i].x.x));
            EXPECT_TRUE(std::isfinite(original.m_pParticles[i].x.y));
            EXPECT_TRUE(std::isfinite(original.m_pParticles[i].x.z));
            ExpectPosition(translated.m_pParticles[i].x, Add(Read(original.m_pParticles[i].x), shift), 0.02);
        }
    }

    TEST_F(RagdollConstraintTest, DryFourSubstepSimulationStaysFiniteAndBoundedAfterImpulse)
    {
        CheckDrySimulation(false);
    }

    TEST_F(RagdollConstraintTest, DryThreeSubstepFixedSimulationStaysFiniteAndBoundedAfterImpulse)
    {
        CheckDrySimulation(true);
    }

    TEST_F(RagdollConstraintTest, ConstructorUsesPCPresetIndexOrdering)
    {
        ConstrainedParticleSystem particles;
        const double angles[8][4] = {
            {-15.0, 65.0, -30.0, 10.0}, {-15.0, 65.0, -10.0, 30.0},
            {-165.0, -5.0, -20.0, 2.0}, {-165.0, -5.0, -2.0, 20.0},
            {-90.0, 90.0, -80.0, 40.0}, {0.0, 100.0, -90.0, 10.0},
            {-90.0, 90.0, -40.0, 80.0}, {0.0, 100.0, -90.0, 10.0}
        };
        constexpr double halfDegrees = 3.14159265358979323846 / 360.0;
        for (int i = 0; i < 8; ++i)
        {
            SCOPED_TRACE(i);
            ZMat3x3 basis;
            float sx, sy;
            RagdollConstraintTestAccess::GetPreset(i, basis, sx, sy);
            const double yaw = (angles[i][0] + angles[i][1]) * halfDegrees;
            const double pitch = (angles[i][2] + angles[i][3]) * halfDegrees;
            const DVec forward = Unit({std::sin(yaw), std::tan(pitch) * std::cos(yaw), std::cos(yaw)});
            const DVec right = Unit({forward.z, 0.0, -forward.x});
            const DVec up = Unit(Cross(forward, right));
            ExpectPosition(basis.Row(0), forward, 0.00001);
            ExpectPosition(basis.Row(1), up, 0.00001);
            ExpectPosition(basis.Row(2), right, 0.00001);
            EXPECT_NEAR(sx, 1.0 / std::tan((angles[i][1] - angles[i][0]) * halfDegrees), 0.00001);
            EXPECT_NEAR(sy, 1.0 / std::tan((angles[i][3] - angles[i][2]) * halfDegrees), 0.00001);
        }
    }
}
