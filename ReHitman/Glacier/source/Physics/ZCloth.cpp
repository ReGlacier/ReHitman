#include <Glacier/Physics/ZCloth.h>
#include <BloodMoney/Game/ZTie.h>
#include <Glacier/Data/ZGameData.h>
#include <Glacier/GameBase/ZPlayer.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Geom/ZGROUP.h>
#include <Glacier/Render/Prim/ZPrimControlBase.h>
#include <Glacier/Render/ZRender.h>
#include <Glacier/Physics/ZCollisionBase.h>
#include <Glacier/RTP/VirtualTables.h>
#include <Glacier/System/ZSysInterface.h>
#include <Glacier/ZSTL/REFTAB32.h>
#include <Glacier/ZUniMemory.h>
#include <bit>
#include <cmath>
#include <cstdlib>

namespace Glacier
{
    namespace
    {
        // PC 0x57F640: fixed header followed by variable-length, shared resource arrays.
        struct ClothDataHeader
        {
            uint8_t State;
            uint8_t Padding[3];
            float GroupActiveTime;
            uint32_t PrimCount;
            uint32_t ParticleCount;
            uint32_t ConstraintCount;
            uint32_t CopyListLength;
            uint32_t TriangleCount;
        };
        static_assert(sizeof(ClothDataHeader) == 0x1C);

        // PC 0x580650 allocates 60 bytes per plane; 0x57FFE0 fills these three members.
        struct ClothCollisionPlane
        {
            ZMat3x3 Matrix;
            ZVector3 Position;
            ZVector3 Size;
        };
        static_assert(sizeof(ClothCollisionPlane) == 60);

        int32_t FloatBits(float value) { return std::bit_cast<int32_t>(value); }
        int32_t TimeTicks(float value)
        {
            return static_cast<int32_t>(static_cast<uint64_t>(static_cast<double>(value) * 1024.0));
        }
        float FrameSeconds()
        {
            return static_cast<float>(static_cast<double>(g_pSysInterface->FrameTime.secs) * 0.0009765625);
        }
        ZVector3* RestPositions(ZCloth& cloth)
        {
            return reinterpret_cast<ZVector3*>(cloth.m_pParticles);
        }
        ZVector3* CurrentPositions(ZCloth& cloth)
        {
            return reinterpret_cast<ZVector3*>(cloth.m_pCurClothPositionPtr->m_pPositions);
        }
        ZVector3 RandomClothDirection()
        {
            // PC 0x436840 uses FRand1, one sample per component, with a +X fallback.
            ZVector3 direction;
            direction.x = g_pSysInterface->FRand1(const_cast<char*>(__FILE__), __LINE__);
            direction.y = g_pSysInterface->FRand1(const_cast<char*>(__FILE__), __LINE__);
            direction.z = g_pSysInterface->FRand1(const_cast<char*>(__FILE__), __LINE__);
            if (vnorm(direction.Get()) < 0.00012207031f)
                direction = ZVector3(1, 0, 0);
            return direction;
        }

        ZVector3 RandomCapsuleDirection()
        {
            // PC 0x581DB0: centered FRand samples in Z/Y/X order, retrying near zero.
            ZVector3 direction;
            double length;
            do
            {
                direction.z = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) - 0.5f;
                direction.y = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__) - 0.5f;
                const double x = static_cast<double>(
                    g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__)) - 0.5;
                direction.x = static_cast<float>(x);
                length = std::sqrt(x * x + static_cast<double>(direction.y) * direction.y
                    + static_cast<double>(direction.z) * direction.z);
            } while (length < 0.000001);
            vscalar(direction.Get(), static_cast<float>(1.0 / length));
            return direction;
        }

        uint32_t* NoisePermutation = nullptr;
        ZVector3* NoiseGradients = nullptr;
        bool NoiseInitialized = false;

        void InitializeNoise()
        {
            // PC 0x57FB30: 514 entries, including the two wrap entries at the end.
            NoisePermutation = static_cast<uint32_t*>(ZUniMemory::Allocate(2056));
            NoiseGradients = static_cast<ZVector3*>(ZUniMemory::Allocate(6168));
            for (uint32_t i = 0; i < 256; ++i)
            {
                NoisePermutation[i] = i;
                NoiseGradients[i].x = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
                NoiseGradients[i].y = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
                NoiseGradients[i].z = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
                vnorm(NoiseGradients[i].Get());
            }
            for (uint32_t i = 0; i < 256; ++i)
            {
                const uint32_t other = static_cast<uint8_t>(std::rand());
                const auto saved = NoisePermutation[i];
                NoisePermutation[i] = NoisePermutation[other];
                NoisePermutation[other] = saved;
            }
            for (uint32_t i = 0; i < 258; ++i)
            {
                NoisePermutation[256 + i] = NoisePermutation[i];
                NoiseGradients[256 + i] = NoiseGradients[i];
            }
            NoiseInitialized = true;
        }

        double ClothNoise(const ZVector3& point)
        {
            // PC 0x57FC60, cubic (not quintic) interpolation and byte-wrapped lattice indices.
            if (!NoiseInitialized)
                InitializeNoise();
            const double x = static_cast<double>(point.x) + 4096.0;
            const double y = static_cast<double>(point.y) + 4096.0;
            const double z = static_cast<double>(point.z) + 4096.0;
            const auto ix = static_cast<uint64_t>(x);
            const auto iy = static_cast<uint64_t>(y);
            const auto iz = static_cast<uint64_t>(z);
            const double dx = x - static_cast<int32_t>(ix);
            const double dy = y - static_cast<int32_t>(iy);
            const float dz = static_cast<float>(z - static_cast<int32_t>(iz));
            const float nx = static_cast<float>(dx - 1.0);
            const float ny = static_cast<float>(dy - 1.0);
            const float nz = dz - 1.0f;
            const float sx = static_cast<float>((3.0 - (dx + dx)) * dx * dx);
            const float sy = static_cast<float>((3.0 - (dy + dy)) * dy * dy);
            const auto px = NoisePermutation[static_cast<uint8_t>(ix)];
            const auto qx = NoisePermutation[static_cast<uint8_t>(ix + 1)];
            const uint32_t corners[]{
                NoisePermutation[px + static_cast<uint8_t>(iy)],
                NoisePermutation[qx + static_cast<uint8_t>(iy)],
                NoisePermutation[px + static_cast<uint8_t>(iy + 1)],
                NoisePermutation[qx + static_cast<uint8_t>(iy + 1)]};
            const auto dot = [](const ZVector3& gradient, double a, double b, double c)
            {
                return c * gradient.z + b * gradient.y + a * gradient.x;
            };
            const auto layer = [&](uint32_t zi, double ziDistance, bool roundFirst)
            {
                const double a = dot(NoiseGradients[corners[0] + zi], dx, dy, ziDistance);
                const double b = dot(NoiseGradients[corners[1] + zi], nx, dy, ziDistance);
                const double c = dot(NoiseGradients[corners[2] + zi], dx, ny, ziDistance);
                const double d = dot(NoiseGradients[corners[3] + zi], nx, ny, ziDistance);
                double first = a + (b - a) * sx;
                if (roundFirst)
                    first = static_cast<float>(first);
                return first + (c + (d - c) * sx - first) * sy;
            };
            const float lower = static_cast<float>(layer(static_cast<uint8_t>(iz), dz, false));
            const double upper = layer(static_cast<uint8_t>(iz + 1), nz, true);
            return lower + (upper - lower) * ((3.0 - (dz + dz)) * dz * dz);
        }

        void Integrate(ZCloth& cloth, ZVector3* positions, const ZVector3& gravity,
            const ZVector3* movement, float timeStep)
        {
            // PC 0x57F800: Verlet integration; the second half is previous positions.
            ZVector3 acceleration;
            vscalar(acceleration.Get(), gravity.Get(), timeStep * cloth.m_fGravity * timeStep);
            if (movement)
                vsub(acceleration.Get(), movement->Get());
            const float velocityScale = 1.0f - cloth.m_fDamping;
            auto* previous = positions + cloth.m_lNrParticles;
            for (uint32_t i = 0; i < cloth.m_lNrParticles; ++i)
            {
                if (FloatBits(cloth.m_pParticlesInvMass[i]))
                {
                    const double velocityX = static_cast<double>(positions[i].x) - previous[i].x;
                    const double velocityY = static_cast<double>(positions[i].y) - previous[i].y;
                    const float velocityZ = positions[i].z - previous[i].z;
                    previous[i] = positions[i];
                    positions[i].x = static_cast<float>(velocityX * velocityScale + positions[i].x + acceleration.x);
                    positions[i].y = static_cast<float>(velocityY * velocityScale + acceleration.y + positions[i].y);
                    positions[i].z = static_cast<float>(static_cast<double>(velocityZ) * velocityScale
                        + positions[i].z + acceleration.z);
                }
            }
        }

        void ApplyWind(ZCloth& cloth, ZVector3* positions, float timeStep)
        {
            // PC 0x580B70: STATIC and MOVEMENTBASED share the random attenuation path.
            if (cloth.m_iUseWind == ZCloth::NO)
                return;
            // Authorized defect repair, not a recovered PC store: start with authored wind.
            // Unknown nonzero modes retain this value as a compatibility fallback.
            float wind[3]{cloth.m_WindSpeed.x, cloth.m_WindSpeed.y, cloth.m_WindSpeed.z};
            if (cloth.m_iUseWind == ZCloth::STATIC || cloth.m_iUseWind == ZCloth::MOVEMENTBASED)
            {
                const double random = g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__);
                const float stepScale = timeStep * 50.0f;
                const float strength = static_cast<float>((1.0 - random * random) * stepScale);
                vscalar(wind, cloth.m_WindSpeed.Get(), strength);
            }
            else if (cloth.m_iUseWind == ZCloth::PERLIN)
            {
                ZVector3 point;
                cloth.GetRootPoint(point);
                vscalar(point.Get(), 0.000099999997f);
                const double noise = ClothNoise(point);
                point.x += 1000.0f;
                point.y += 1000.0f;
                point.z += 1000.0f;
                const float angle = static_cast<float>(std::fabs(noise) * 12.566371f);
                // PC 0x580C89 rotates in place; initializing its input above is an intentional repair.
                const ZVector3 rotation(0.0f, angle, 0.0f);
                vrot(wind, rotation.Get());
                wind[1] = cloth.m_WindSpeed.y;
                vscalar(wind, 0.25f);
            }
            ZVector3 localWind(wind[0], wind[1], wind[2]);
            cloth.BaseGeom()->GetLocalVect(localWind);
            for (uint32_t triangle = 0; triangle < cloth.m_lNrTriangles; ++triangle)
            {
                const auto* indices = cloth.m_pTriangles + triangle * 3;
                auto& a = positions[indices[0]];
                auto& b = positions[indices[1]];
                auto& c = positions[indices[2]];
                ZVector3 ab;
                ZVector3 bc;
                ZVector3 normal;
                vsub(ab.Get(), a.Get(), b.Get());
                vsub(bc.Get(), b.Get(), c.Get());
                vcross(normal.Get(), ab.Get(), bc.Get());
                vnorm(normal.Get());
                const double dot = static_cast<double>(localWind.z) * normal.z
                    + static_cast<double>(localWind.x) * normal.x + static_cast<double>(normal.y) * localWind.y;
                vscalar(normal.Get(), static_cast<float>(dot + dot));
                for (unsigned corner = 0; corner < 3; ++corner)
                {
                    if (FloatBits(cloth.m_pParticlesInvMass[indices[corner]]))
                        vsub(positions[indices[corner]].Get(), normal.Get());
                }
            }
        }

        void RelaxConstraints(ZCloth& cloth, ZVector3* positions, bool warmup)
        {
            for (uint32_t iteration = 0; iteration < cloth.m_iIterations; ++iteration)
            {
                for (uint32_t i = 0; i < cloth.m_lNrConstraints; ++i)
                {
                    // PC 0x57F750: cached mass ratio, rest-length square and double square.
                    const auto& constraint = cloth.m_pConstraints[i];
                    auto& first = positions[constraint.ix1];
                    auto& second = positions[constraint.ix2];
                    ZVector3 difference;
                    vsub(difference.Get(), second.Get(), first.Get());
                    const double square = static_cast<double>(difference.z) * difference.z
                        + static_cast<double>(difference.y) * difference.y
                        + static_cast<double>(difference.x) * difference.x;
                    const double correction = (1.0 - constraint.m_fDoubleSquare
                        / (square + constraint.m_fSquare)) * cloth.m_fElasticity;
                    const double firstWeight = correction * constraint.m_fWeightedInvMassSum;
                    first.x = static_cast<float>(firstWeight * difference.x + first.x);
                    first.y = static_cast<float>(firstWeight * difference.y + first.y);
                    first.z = static_cast<float>(difference.z * firstWeight + first.z);
                    const float secondWeight = static_cast<float>(firstWeight - correction);
                    second.x = secondWeight * difference.x + second.x;
                    second.y = secondWeight * difference.y + second.y;
                    second.z = secondWeight * difference.z + second.z;
                }
                cloth.HandleTensions(reinterpret_cast<float*>(positions));
                auto* rest = RestPositions(cloth);
                for (uint32_t i = 0; i < cloth.m_lNrParticles; ++i)
                {
                    const bool fixed = warmup ? cloth.m_pParticlesInvMass[i] == 0.0f
                        : FloatBits(cloth.m_pParticlesInvMass[i]) == 0;
                    if (fixed)
                        positions[i] = rest[i];
                }
            }
        }

        void ApplyCollisionPlanes(ZCloth& cloth)
        {
            // PC 0x57FFE0 and 0x57FEE0, including signed IEEE-bit comparisons.
            auto* planes = static_cast<ClothCollisionPlane*>(cloth.m_pCollisionPlanes2);
            uint32_t count = 0;
            for (; count < cloth.m_lNrCollisionPlanes; ++count)
            {
                auto& plane = planes[count];
                cloth.m_pCollisionPlanes[count]->GetRootTM(plane.Matrix, plane.Position);
                cloth.GetLocalMatPos(plane.Matrix, plane.Position);
                plane.Size = cloth.m_pCollisionPlanes[count]->m_vSize;
            }
            ZASSERT(count == cloth.m_lNrCollisionPlanesInAll);
            auto* positions = CurrentPositions(cloth);
            auto* previous = positions + cloth.m_lNrParticles;
            for (uint32_t i = 0; i < cloth.m_lNrParticles; ++i)
            {
                if (cloth.m_pParticlesInvMass[i] == 0.0f)
                    continue;
                int selected = -1;
                int32_t selectedDepth = FloatBits(-500.0f);
                for (uint32_t j = 0; j < cloth.m_lNrCollisionPlanesInAll; ++j)
                {
                    const auto& plane = planes[j];
                    ZVector3 relative;
                    vsub(relative.Get(), positions[i].Get(), plane.Position.Get());
                    ZASSERT(!(plane.Size.x < 0.0f));
                    const float xDistance = std::fabs(vdot(relative.Get(), plane.Matrix.XAxis().Get()));
                    if (FloatBits(xDistance) >= FloatBits(plane.Size.x))
                        continue;
                    ZASSERT(!(plane.Size.z < 0.0f));
                    const float zDistance = std::fabs(vdot(relative.Get(), plane.Matrix.ZAxis().Get()));
                    if (FloatBits(zDistance) >= FloatBits(plane.Size.z))
                        continue;
                    const auto depth = FloatBits(vdot(relative.Get(), plane.Matrix.YAxis().Get()));
                    if (depth < 0 && depth < selectedDepth)
                    {
                        selected = static_cast<int>(j);
                        selectedDepth = depth;
                    }
                }
                if (selected != -1)
                {
                    const auto& plane = planes[selected];
                    ZVector3 relative;
                    vsub(relative.Get(), positions[i].Get(), plane.Position.Get());
                    const float correction = -vdot(relative.Get(), plane.Matrix.YAxis().Get());
                    vaddscalar(positions[i].Get(), positions[i].Get(), plane.Matrix.YAxis().Get(), correction);
                    vsub(relative.Get(), previous[i].Get(), positions[i].Get());
                    vaddscalar(previous[i].Get(), positions[i].Get(), relative.Get(), 0.5f);
                }
            }
        }

        void CopyDuplicateVertices(ZCloth& cloth, ZVector3* positions)
        {
            for (uint32_t i = 0; i < cloth.m_lCopyListLen; i += 2)
                positions[cloth.m_pCopyList[i + 1]] = positions[cloth.m_pCopyList[i]];
        }
        void ResetPositions(ZCloth& cloth, ZVector3* positions)
        {
            const auto* rest = RestPositions(cloth);
            for (uint32_t i = 0; i < cloth.m_lNrParticles; ++i)
            {
                positions[i] = rest[i];
                positions[i + cloth.m_lNrParticles] = rest[i];
            }
        }
        void WarmUp(ZCloth& cloth, uint32_t index, const ZVector3& gravity)
        {
            // PC 0x580F70: exactly twenty 1/60-second steps, no actor collisions.
            auto* positions = reinterpret_cast<ZVector3*>(cloth.m_ppPositions[index].m_pPositions);
            ResetPositions(cloth, positions);
            for (unsigned step = 0; step < 20; ++step)
            {
                Integrate(cloth, positions, gravity, nullptr, 0.016666668f);
                ApplyWind(cloth, positions, 0.016666668f);
                RelaxConstraints(cloth, positions, true);
                ApplyCollisionPlanes(cloth);
                CopyDuplicateVertices(cloth, positions);
            }
        }

        bool AcquirePositions(ZCloth& cloth, const ZVector3& gravity)
        {
            if (cloth.m_pCurClothPositionPtr)
                return true;
            if (TimeTicks(*cloth.m_pGroupActiveTime) <= g_pSysInterface->PreFrameTime.secs)
            {
                for (uint32_t i = 0; i < cloth.m_iMaxNrVisible; ++i)
                {
                    auto& slot = cloth.m_ppPositions[i];
                    if (slot.m_pOwner && TimeTicks(slot.m_LastUsedTime) < g_pSysInterface->PreFrameTime.secs)
                    {
                        slot.m_pOwner->m_pCurClothPositionPtr = nullptr;
                        slot.m_pOwner = nullptr;
                    }
                }
                *cloth.m_pGroupActiveTime = FrameSeconds();
            }
            for (uint32_t i = 0; i < cloth.m_iMaxNrVisible; ++i)
            {
                auto& slot = cloth.m_ppPositions[i];
                if (!slot.m_pOwner)
                {
                    cloth.m_pCurClothPositionPtr = &slot;
                    slot.m_pOwner = &cloth;
                    slot.m_LastUsedTime = FrameSeconds();
                    WarmUp(cloth, i, gravity);
                    return true;
                }
            }
            return cloth.m_pCurClothPositionPtr != nullptr;
        }

        bool PointInCapsule(const ZVector3& point, const ZVector3& start, const ZVector3& end,
            float radius, float& distance, ZVector3& direction)
        {
            // PC 0x57F8D0; preserve the float-bit range tests and 0x581DB0 fallback.
            ZVector3 relative;
            ZVector3 segment;
            vsub(relative.Get(), point.Get(), start.Get());
            vsub(segment.Get(), end.Get(), start.Get());
            const float square = vlen2(segment.Get());
            const float projection = vdot(relative.Get(), segment.Get());
            if (projection >= 0.0f)
            {
                if (FloatBits(projection) <= FloatBits(square))
                {
                    ZVector3 closest;
                    vaddscalar(closest.Get(), start.Get(), segment.Get(), projection / square);
                    vsub(direction.Get(), point.Get(), closest.Get());
                }
                else
                    vsub(direction.Get(), point.Get(), end.Get());
            }
            else
                vsub(direction.Get(), point.Get(), start.Get());
            const double distanceSquare = static_cast<double>(direction.x) * direction.x
                + static_cast<double>(direction.y) * direction.y + static_cast<double>(direction.z) * direction.z;
            if (FloatBits(static_cast<float>(distanceSquare)) > FloatBits(radius * radius))
                return false;
            distance = static_cast<float>(std::sqrt(distanceSquare));
            if (FloatBits(distance) <= FloatBits(0.000001f))
                direction = RandomCapsuleDirection();
            else
                vscalar(direction.Get(), 1.0f / distance);
            return true;
        }

        void CollideActor(ZCloth& cloth, ZGEOM* actor, float radius)
        {
            // PC 0x580E30 / 0x57FA40: actor capsule, including fixed particles.
            if (!actor)
                return;
            ZMat3x3 actorMatrix;
            ZMat3x3 clothMatrix;
            ZVector3 actorPosition;
            ZVector3 clothPosition;
            actor->GetRootTM(actorMatrix, actorPosition);
            cloth.GetRootTM(clothMatrix, clothPosition);
            const float range = radius + cloth.BaseGeom()->m_fRadius;
            vsub(actorPosition.Get(), clothPosition.Get());
            const float horizontalSquare = actorPosition.z * actorPosition.z + actorPosition.x * actorPosition.x;
            if (FloatBits(horizontalSquare) > FloatBits(range * range))
                return;
            TransformLocalVector(actorPosition, clothMatrix);
            TransformLocalMatrix(actorMatrix, clothMatrix);
            ZVector3 start;
            ZVector3 end;
            vaddscalar(start.Get(), actorPosition.Get(), actorMatrix.YAxis().Get(), 190.0f);
            vaddscalar(start.Get(), start.Get(), actorMatrix.YAxis().Get(), -radius);
            vaddscalar(end.Get(), actorPosition.Get(), actorMatrix.YAxis().Get(), radius + 5.0f);
            auto* positions = CurrentPositions(cloth);
            for (uint32_t i = 0; i < cloth.m_lNrParticles; ++i)
            {
                float distance;
                ZVector3 direction;
                if (PointInCapsule(positions[i], start, end, radius, distance, direction))
                    vaddscalar(positions[i].Get(), positions[i].Get(), direction.Get(), radius - distance);
            }
        }
    }

    ZCloth::ZCloth(const char* psName, ZBaseGeom* pBaseGeom)
        : ZSTDOBJ(psName, pBaseGeom)
        , m_pBoxes(nullptr)
        , m_pCollisionPlanes(nullptr)
    {
    }

    ZCloth::~ZCloth()
    {
        ZUniMemory::Free(m_pBoxes);
        ZUniMemory::Free(m_pCollisionPlanes);
        ZUniMemory::Free(m_pCollisionPlanes2);
    }

    bool ZCloth::PostLoad(ISerializerStream&)
    {
        if (!m_iActorCollision)
            m_iActorCollision = HERO;
        if (!m_iMaxNrVisible)
            m_iMaxNrVisible = 1;
        return true;
    }

    const RTP::ZPropertyInfo& ZCloth::GetProperties() const { return Info; }
    uint32_t ZCloth::GetObjectId() const { return m_Id; }
    void ZCloth::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const { id = m_Id; mask = m_Mask; }
    ZGEOMCLASSINFO* ZCloth::GetOldClassInfo() const { return m_OldClassInfo; }

    void ZCloth::CalcCenSize()
    {
        m_baseGeom->CalcCenSize(1);
        const float maxSize = (std::max)({m_baseGeom->m_vSize.x, m_baseGeom->m_vSize.y, m_baseGeom->m_vSize.z});
        SetSize(ZVector3(maxSize));
        SetRadius(m_baseGeom->m_vSize.Length() + 1.0f);
    }

    void ZCloth::CorrectOwnerDrawMatrix(ZMat3x3&, ZVector3&, ZBaseGeom*, uint32_t) {}
    bool ZCloth::WantDrawBufferControl() const { return true; }
    void ZCloth::DrawUpdate() {}
    bool ZCloth::DrawBufferViewUpdate(ZDrawBuffer*, ZCameraSpace*) { return true; }
    bool ZCloth::DrawBufferViewUpdate(ZDrawBuffer*, ZBaseGeom*, uint32_t) { return true; }
    void ZCloth::HandleTensions(float*) {}
    void ZCloth::ClassInit() { Initialize(true); }

    void ZCloth::DrawIt(const ZMat3x3& objectToWorld, const ZVector3& position)
    {
        if (!m_lNrParticles || g_pSysInterface->DeltaFrameTime <= 0.0f)
            return;
        if (m_pCurClothPositionPtr)
        {
            const auto difference = static_cast<int32_t>(static_cast<uint32_t>(g_pSysInterface->FrameTime.secs)
                - static_cast<uint32_t>(TimeTicks(m_pCurClothPositionPtr->m_LastUsedTime)));
            if (std::fabs(static_cast<double>(difference) * 0.0009765625) < 0.000001)
                return;
        }
        m_fSyncTimeStep += g_pSysInterface->DeltaFrameTime;
        if (m_fSyncTimeStep > 0.099999994f)
            m_fSyncTimeStep = 0.099999994f;
        while (m_fSyncTimeStep >= 0.02f)
        {
            m_fSyncTimeStep -= 0.02f;
            ZVector3 gravity(0, -1, 0);
            TransformLocalVector(gravity, objectToWorld);
            if (g_pSysInterface->WindowFirst->m_lInCutSequence)
            {
                auto* hero = static_cast<ZPlayer*>(ZGEOM::RefToPtr(m_rHero));
                if (hero && (hero->m_CurrentStatus & 0x40000u))
                {
                    gravity = ZVector3(0, -1, 0);
                    BaseGeom()->GetLocalVect(gravity);
                }
            }
            if (!AcquirePositions(*this, gravity))
                return;
            m_pCurClothPositionPtr->m_LastUsedTime = FrameSeconds();
            ZVector3 worldCenter = BaseGeom()->m_vCen;
            TransformRootVector(worldCenter, objectToWorld);
            vadd(worldCenter.Get(), position.Get());
            ZMat3x3 identity;
            identity.Reset();
            const ZVector3 size(BaseGeom()->m_fRadius);
            if (m_OldPosition == ZVector3(0.0f))
                m_OldPosition = worldCenter;
            ZVector3 movement;
            vsub(movement.Get(), worldCenter.Get(), m_OldPosition.Get());
            m_OldPosition = worldCenter;
            TransformLocalVector(movement, objectToWorld);
            const float distanceSquare = vlen2(movement.Get());
            auto* positions = CurrentPositions(*this);
            if (distanceSquare > 10000.0f)
            {
                if (!IsDerivedFrom<Hitman::ZTie>())
                    ResetPositions(*this, positions);
                movement.Reset();
            }
            else if (distanceSquare > 225.0f)
                vscalar(movement.Get(), 1.0f / std::sqrt(distanceSquare));
            else
                vscalar(movement.Get(), 0.06666667f);
            if (m_iUseWind == MOVEMENTBASED)
                vscalar(m_WindSpeed.Get(), movement.Get(), 0.125f);
            Integrate(*this, positions, gravity, m_iUseWind == MOVEMENTBASED ? nullptr : &movement, 0.02f);
            ApplyWind(*this, positions, 0.02f);
            RelaxConstraints(*this, positions, false);
            if (m_iActorCollision == HERO)
                CollideActor(*this, m_pHero, 30.0f);
            else if (m_iActorCollision == ALL)
            {
                ZBaseGeom* geoms[4];
                const uint32_t count = ZCollisionBase::s_pCollisionBase->GetGeomsInBox(
                    geoms, geoms + 4, GT_StdObjs, identity.Get(), worldCenter.Get(), size.Get(), 2, false, true, true);
                for (uint32_t i = 0; i < count; ++i)
                {
                    if (geoms[i]->IsDerivedFrom<ZSTDOBJ>())
                        CollideActor(*this, geoms[i]->GetGeom(), 30.0f);
                }
            }
            ApplyCollisionPlanes(*this);
            CopyDuplicateVertices(*this, positions);
        }
    }

    int32_t ZCloth::ClassCommand(ZMSGID msg, void* pData)
    {
        if (m_msgChangeWindSpeed == msg)
            m_WindSpeed = static_cast<float*>(pData);
        else if (m_msgChangeElasticity == msg)
        {
            const float value = *static_cast<float*>(pData);
            m_fElasticity = value <= 1.0f && value < 0.0f ? 1.0f
                : value > 1.0f ? 0.0f : 1.0f - value;
        }
        return 0;
    }

    void ZCloth::Initialize(bool initializeProperties)
    {
        m_OldPosition.Reset();
        if (*m_pDataBlockPtr == 1)
        {
            for (uint32_t i = 0; i < m_lNrParticles; ++i)
            {
                m_pParticlesMass[i] = 1.0f;
                m_pParticlesInvMass[i] = 1.0f / m_pParticlesMass[i];
            }
            uint32_t anchors = 0;
            auto* rest = RestPositions(*this);
            for (uint32_t i = 0; i < m_lNrParticles; ++i)
            {
                ZVector3 worldPoint = rest[i];
                GetRootPoint(worldPoint);
                for (uint32_t j = 0; j < m_lnrBoxes; ++j)
                {
                    auto* box = m_pBoxes[j];
                    ZVector3 localPoint = worldPoint;
                    box->GetLocalPoint(localPoint);
                    vsub(localPoint.Get(), box->BaseGeom()->m_vCen.Get());
                    if (box->CheckPointInsideBound(localPoint))
                    {
                        m_pParticlesMass[i] = 1.0e31f;
                        m_pParticlesInvMass[i] = 0.0f;
                        ++anchors;
                    }
                }
            }
            for (uint32_t i = 0; i < m_lNrParticles; ++i)
            {
                auto offset = RandomClothDirection();
                vscalar(offset.Get(), 0.1f);
                vadd(rest[i].Get(), offset.Get());
            }
            for (uint32_t i = 0; i < m_lNrConstraints; ++i)
            {
                auto& constraint = m_pConstraints[i];
                constraint.m_fWeightedInvMassSum = m_pParticlesMass[constraint.ix2]
                    / (m_pParticlesMass[constraint.ix1] + m_pParticlesMass[constraint.ix2]);
            }
            if (anchors)
                *m_pDataBlockPtr = 2;
        }
        m_pCurClothPositionPtr = nullptr;
        m_iOrgPrim = Prim();
        if (initializeProperties)
        {
            const auto clamp = [](float value)
            {
                return value >= 0.0f ? (value <= 1.0f ? value : 1.0f) : 0.0f;
            };
            m_fElasticity = 1.0f - clamp(m_fElasticity);
            m_fDamping = clamp(m_fDamping);
            m_rHero = ZGeomBuffer::Instance().GeomPtrToRef(g_pGameData->m_apPlayerIndex[0]);
            if (m_rHero)
            {
                auto* hero = ZGEOM::RefToPtr(m_rHero);
                ZASSERT(hero->IsDerivedFrom<ZSTDOBJ>());
                m_pHero = hero->BaseGeom()->ParentGroup();
                ZASSERT(m_pHero->IsDerivedFrom<ZGROUP>());
            }
        }
        m_fSyncTimeStep = 0.0f;
        m_pCollisionPlanes2 = m_lNrCollisionPlanesInAll
            ? ZUniMemory::Allocate(static_cast<int>(sizeof(ClothCollisionPlane) * m_lNrCollisionPlanesInAll)) : nullptr;
    }

    void ZCloth::GetAnchorBoxes(REFTAB32&) { ZASSERT(false); }
    void ZCloth::GetCollisionPlanes(REFTAB32&) { ZASSERT(false); }
    void ZCloth::GetClothConstraints(uint32_t&) { ZASSERT(false); }

    void ZCloth::SetAnchorBoxes(const REFTAB32& boxes)
    {
        m_lnrBoxes = static_cast<uint32_t>(boxes.Count());
        m_pBoxes = static_cast<ZGEOM**>(ZUniMemory::Allocate(static_cast<int>(sizeof(ZGEOM*) * m_lnrBoxes)));
        for (uint32_t i = 0; i < m_lnrBoxes; ++i)
        {
            auto* box = ZGEOM::RefToPtr(boxes.GetRefNr(static_cast<int>(i)));
            m_pBoxes[i] = box && box->IsDerivedFrom<ZGEOM>() ? box : nullptr;
        }
    }

    void ZCloth::SetCollisionPlanes(const REFTAB32& planes)
    {
        REFTAB32 flattened;
        for (int i = 0; i < planes.Count(); ++i)
        {
            auto* base = ZGeomBuffer::Instance().GeomRefToBasePtr(planes.GetRefNr(i));
            if (base->IsDerivedFrom<ZGROUP>())
            {
                auto* group = static_cast<ZGROUP*>(base->GetGeom());
                for (auto* child = group->m_pGroupFirst; child; child = child->Next())
                {
                    auto* geom = child->GetGeom();
                    if (geom->IsDerivedFrom<ZSTDOBJ>())
                        flattened.Add(geom->GetRef());
                }
            }
            else if (base->IsDerivedFrom<ZSTDOBJ>())
                flattened.Add(base->GetGeom()->GetRef());
        }
        m_lNrCollisionPlanes = static_cast<uint32_t>(flattened.Count());
        m_lNrCollisionPlanesInAll = m_lNrCollisionPlanes;
        m_pCollisionPlanes = m_lNrCollisionPlanes
            ? static_cast<ZBaseGeom**>(ZUniMemory::Allocate(static_cast<int>(sizeof(ZBaseGeom*) * m_lNrCollisionPlanes)))
            : nullptr;
        for (uint32_t i = 0; i < m_lNrCollisionPlanes; ++i)
            m_pCollisionPlanes[i] = ZGeomBuffer::Instance().GeomRefToBasePtr(flattened.GetRefNr(static_cast<int>(i)));
    }

    void ZCloth::SetClothConstraints(const uint32_t& prim)
    {
        if (!prim)
            return;
        auto* header = ZPrimControlBase::GetPrimitive<ClothDataHeader>(prim);
        m_pDataBlockPtr = reinterpret_cast<uint8_t*>(header);
        const bool relocate = header->State == 0;
        if (relocate)
            header->State = 1;
        m_pGroupActiveTime = &header->GroupActiveTime;
        m_lNrClothPrims = header->PrimCount;
        m_lNrParticles = header->ParticleCount;
        m_lNrConstraints = header->ConstraintCount;
        m_lCopyListLen = header->CopyListLength;
        m_lNrTriangles = header->TriangleCount;
        m_pPrimIndex = reinterpret_cast<uint32_t*>(header + 1);
        m_pParticles = reinterpret_cast<float*>(m_pPrimIndex + 2 * m_lNrClothPrims);
        m_pParticlesMass = m_pParticles + 3 * m_lNrParticles;
        m_pParticlesInvMass = m_pParticlesMass + m_lNrParticles;
        m_pConstraints = reinterpret_cast<ClothConstraint*>(m_pParticlesInvMass + m_lNrParticles);
        m_pCopyList = reinterpret_cast<uint16_t*>(m_pConstraints + m_lNrConstraints);
        m_pTriangles = m_pCopyList + m_lCopyListLen;
        auto* end = m_pTriangles + 3 * m_lNrTriangles;
        auto* aligned = reinterpret_cast<uint8_t*>(end) + (reinterpret_cast<uintptr_t>(end) & 3u);
        m_ppPositions = reinterpret_cast<ClothPositionPtr*>(aligned);
        auto* positionData = reinterpret_cast<uint8_t*>(m_ppPositions + m_iMaxNrVisible);
        if (relocate)
        {
            for (uint32_t i = 0; i < m_iMaxNrVisible; ++i)
            {
                auto& slot = m_ppPositions[i];
                const auto offset = reinterpret_cast<uintptr_t>(slot.m_pPositions);
                slot.m_pPositions = reinterpret_cast<float*>(positionData + offset);
            }
        }
    }

    namespace ClothProperties
    {
        using namespace RTP;
        static ZDataProperty<float[3]> OldPosition{
            .m_Node = {.m_Next = nullptr, .m_Name = nullptr, .m_Filter = 2},
            .m_VirtualTable = &VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(ZCloth, m_OldPosition))};
        static ZVirtualProperty<uint32_t> Constraints{
            .m_Node = {.m_Next = OldPosition, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Virtual_uint,
            .m_Get = &ZCloth::GetClothConstraints, .m_Set = &ZCloth::SetClothConstraints};
        static ZVirtualProperty<REFTAB32> CollisionPlanes{
            .m_Node = {.m_Next = Constraints, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Virtual_REFTAB32,
            .m_Get = &ZCloth::GetCollisionPlanes, .m_Set = &ZCloth::SetCollisionPlanes};
        static ZVirtualProperty<REFTAB32> AnchorBoxes{
            .m_Node = {.m_Next = CollisionPlanes, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Virtual_REFTAB32,
            .m_Get = &ZCloth::GetAnchorBoxes, .m_Set = &ZCloth::SetAnchorBoxes};
#define CLOTH_FLOAT_PROPERTY(Name, Next, Member, Filter) \
        static ZDataProperty<float> Name{ \
            .m_Node = {.m_Next = Next, .m_Name = nullptr, .m_Filter = Filter}, \
            .m_VirtualTable = &VirtualTables::Data_float, .m_Offset = CLASS_PROPERTY(ZCloth, Member)}
        CLOTH_FLOAT_PROPERTY(Damping, AnchorBoxes, m_fDamping, 3);
        CLOTH_FLOAT_PROPERTY(Gravity, Damping, m_fGravity, 1);
        CLOTH_FLOAT_PROPERTY(Elasticity, Gravity, m_fElasticity, 3);
#undef CLOTH_FLOAT_PROPERTY
        static ZDataProperty<float[3]> WindSpeed{
            .m_Node = {.m_Next = Elasticity, .m_Name = nullptr, .m_Filter = 3},
            .m_VirtualTable = &VirtualTables::Data_float_3,
            .m_Offset = reinterpret_cast<float(*)[3]>(CLASS_PROPERTY(ZCloth, m_WindSpeed))};
        static ZEnumEntry WindEntries[]{
            {nullptr, ZCloth::NO, "NO"},
            {&WindEntries[0], ZCloth::STATIC, "STATIC"},
            {&WindEntries[1], ZCloth::PERLIN, "PERLIN"},
            {&WindEntries[2], ZCloth::MOVEMENTBASED, "MOVEMENTBASED"}};
        static ZEnumInfo WindInfo{&WindEntries[3], "WindType", 4};
        static ZEnumProperty Wind{
            .m_Node = {.m_Next = WindSpeed, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(ZCloth, m_iUseWind), .m_Info = &WindInfo};
        static ZEnumEntry CollisionEntries[]{
            {nullptr, ZCloth::NONE, "NONE"},
            {&CollisionEntries[0], ZCloth::HERO, "HERO"},
            {&CollisionEntries[1], ZCloth::ALL, "ALL"}};
        static ZEnumInfo CollisionInfo{&CollisionEntries[2], "ActorCollisionType", 4};
        static ZEnumProperty ActorCollision{
            .m_Node = {.m_Next = Wind, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Enum,
            .m_Offset = CLASS_PROPERTY(ZCloth, m_iActorCollision), .m_Info = &CollisionInfo};
        static ZDataProperty<uint32_t> MaxVisible{
            .m_Node = {.m_Next = ActorCollision, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_uint, .m_Offset = CLASS_PROPERTY(ZCloth, m_iMaxNrVisible)};
        static ZDataProperty<uint32_t> Iterations{
            .m_Node = {.m_Next = MaxVisible, .m_Name = nullptr, .m_Filter = 1},
            .m_VirtualTable = &VirtualTables::Data_uint, .m_Offset = CLASS_PROPERTY(ZCloth, m_iIterations)};
    }

    STATIC_CLASS_VAR_IMPL(ZCloth, ZMessageResolver, m_msgChangeWindSpeed, 0x009A3BB4, {"ChangeWindSpeed"});
    STATIC_CLASS_VAR_IMPL(ZCloth, ZMessageResolver, m_msgChangeElasticity, 0x009A3BC0, {"ChangeElasticity"});
    STATIC_CLASS_VAR_IMPL(ZCloth, const char*, FactoryName, 0x782AB4, "ZCloth");
    STATIC_CLASS_VAR_IMPL(ZCloth, RTP::ZPropertyInfo, Info, 0x809940,
        (RTP::ZPropertyInfo{ClothProperties::Iterations, &ZSTDOBJ::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZCloth, 0x9A3B54, 0x9A3B58);
    REGISTER_GLACIER_GEOM_CLASS(ZCloth, ZSTDOBJ, ZCloth::m_TypeId, 0x9A3BB0);
}
