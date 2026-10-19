#include <Glacier/Geom/ZBloodSpray.h>
#include <Glacier/Com/CCom.h>
#include <Glacier/Data/ZEngineDataBase.h>
#include <Glacier/System/ZSysInterface.h>
#include <cmath>

namespace Glacier
{
    // PC 0x4E34D0 inlines the base construction and clears only these group words.
    ZBloodSpray::ZBloodSpray(const char* name, ZBaseGeom* baseGeom)
        : ZBoneParticle(name, baseGeom)
    {
        m_tUpdateRemainder.secs = 0;
        for (auto& group : m_BoneParticleData)
        {
            group.m_tLastEmission.secs = 0;
            group.m_tEmissionElapsed.secs = 0;
        }
    }

    // PC deleting destructor 0x4E2E00 delegates to ZBoneParticle (0x4E29F0).
    ZBloodSpray::~ZBloodSpray() = default;
    const RTP::ZPropertyInfo& ZBloodSpray::GetProperties() const { return Info; }
    uint32_t ZBloodSpray::GetObjectId() const { return m_Id; }
    void ZBloodSpray::GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const
    {
        id = m_Id;
        mask = m_Mask;
    }
    ZGEOMCLASSINFO* ZBloodSpray::GetOldClassInfo() const { return m_OldClassInfo; }

    // PC 0x4E2B10 does not call ZSTDOBJ::ClassInit or initialize the emission inputs.
    void ZBloodSpray::ClassInit()
    {
        g_pSysInterface->m_pEngineData->GetSceneCom()->SetVal("rBloodSpray", GetRef(), CCOM_TYPE_GEOMREF);
        m_ppTracks = m_BoneParticlePointers;
        for (uint32_t index = 0; index < MAX_BONE_PARTICLES; ++index)
        {
            auto& group = m_BoneParticleData[index];
            m_BoneParticlePointers[index] = &group;
            group.m_pParticleData = m_Particles[index];
            group.m_Sprites.lNumSprites = 0;
            group.m_Sprites.pSprites = m_Sprites[index];
        }
        m_tUpdateRemainder.secs = 0;
    }

    // PC 0x4E2E20, native slot 118; owner and both reserved arguments are unused.
    void ZBloodSpray::UpdateParticles(int32_t index, ZBaseGeom*, uint32_t,
        uint32_t, const ZMat3x3& matrix, const ZVector3& position)
    {
        ZVector3 origin{15.0f, 0.0f, 4.0f};
        TransformRootVector(origin, matrix);
        origin += position;
        auto& group = *m_ppTracks[index];
        auto* particles = static_cast<SBloodParticle*>(group.m_pParticleData);
        auto& sprites = group.m_Sprites;

        // Drain even when full: the native emitter discards queued shots beyond capacity.
        while (group.m_lPendingEmissions)
        {
            --group.m_lPendingEmissions;
            if (sprites.lNumSprites > MAX_PARTICLES - PARTICLES_PER_EMISSION)
                continue;

            auto& direction = m_EmissionDirections[index][group.m_lPendingEmissions];
            const double length = std::sqrt(static_cast<double>(direction.x) * direction.x +
                static_cast<double>(direction.y) * direction.y +
                static_cast<double>(direction.z) * direction.z);
            ZASSERT(!(length > 2.0));
            vscalar(direction.Get(), 32.0f);
            const uint32_t first = sprites.lNumSprites;
            sprites.lNumSprites += PARTICLES_PER_EMISSION;
            group.m_tEmissionElapsed.secs = 0;
            group.m_tLastEmission = g_pSysInterface->FrameTime;
            for (uint32_t i = first; i < first + PARTICLES_PER_EMISSION; ++i)
            {
                auto& particle = particles[i];
                auto& sprite = sprites.pSprites[i];
                particle.m_vInitialPosition = origin;
                particle.m_lResetValue = 0;
                sprite.fAngle = 0.0f;
                sprite.fScale = static_cast<float>(
                    static_cast<double>(g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__)) * 4.0 + 12.0);
                sprite.p = ZVector3{0.0f, 0.0f, 0.0f};
                particle.m_fLife = m_fEmissionScale[index] * 15.0f;
                if (m_bHalfLife[index])
                    particle.m_fLife *= 0.5f;
                if (particle.m_fLife < 4.0f)
                    particle.m_fLife = 4.0f;
                particle.m_fGrowth = static_cast<float>(
                    static_cast<double>(g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__)) * 0.5 + 3.0);
                particle.m_fGrowth *= m_fEmissionScale[index];
                // PC consumes random values in Z, Y, X order.
                const float z = static_cast<float>(
                    static_cast<double>(g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__)) * 4.0 - 2.0);
                const float y = static_cast<float>(
                    static_cast<double>(g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__)) * 4.0 - 2.0);
                const float x = static_cast<float>(
                    static_cast<double>(g_pSysInterface->FRand(const_cast<char*>(__FILE__), __LINE__)) * 4.0 - 2.0);
                particle.m_vVelocity = ZVector3{x, y, z};
                particle.m_vVelocity += direction;
                if (i < first + 2)
                    vscalar(particle.m_vVelocity.Get(), -0.5f);
                particle.m_vPosition = origin;
            }
        }

        if (!sprites.lNumSprites)
            return;

        // Retain the PC's truncate-negative-delta-before-subtract fixed-point ordering.
        const auto deltaTicks = static_cast<int32_t>(static_cast<int64_t>(
            static_cast<double>(g_pSysInterface->DeltaFrameTime) * 30.0 * -1024.0));
        const auto accumulatedTicks = static_cast<int32_t>(
            static_cast<uint32_t>(m_tUpdateRemainder.secs) - static_cast<uint32_t>(deltaTicks));
        const float ticks = static_cast<float>(static_cast<double>(accumulatedTicks) / 1024.0);
        const auto wholeTicks = static_cast<int32_t>(static_cast<int64_t>(ticks));
        m_tUpdateRemainder.secs = static_cast<int32_t>(static_cast<int64_t>(
            (static_cast<double>(ticks) - wholeTicks) * 1024.0));

        uint32_t i = 0;
        while (i < sprites.lNumSprites)
        {
            auto& particle = particles[i];
            auto& sprite = sprites.pSprites[i];
            if (particle.m_fLife <= 0.0f)
            {
                --sprites.lNumSprites;
                sprite = sprites.pSprites[sprites.lNumSprites];
                particle = particles[sprites.lNumSprites];
                continue;
            }
            sprite.fScale = static_cast<float>(
                static_cast<double>(ticks) * particle.m_fGrowth + sprite.fScale);
            sprite.lColor = (static_cast<uint32_t>(static_cast<int64_t>(particle.m_fLife)) << 28) | 0x00FFFFFFu;
            for (int32_t step = 0; step < wholeTicks; ++step)
            {
                particle.m_vPosition.x += particle.m_vVelocity.x;
                particle.m_vVelocity.x *= 0.85f;
                particle.m_vPosition.y += particle.m_vVelocity.y;
                particle.m_vVelocity.y *= 0.85f;
                particle.m_vPosition.z += particle.m_vVelocity.z;
                particle.m_vVelocity.z *= 0.85f;
            }
            sprite.p = particle.m_vPosition;
            particle.m_fLife -= ticks;
            ++i;
        }
    }

    STATIC_CLASS_VAR_IMPL(ZBloodSpray, const char*, FactoryName, 0x76981C, "ZBloodSpray");
    STATIC_CLASS_VAR_IMPL(ZBloodSpray, RTP::ZPropertyInfo, Info, 0x812620,
        (RTP::ZPropertyInfo{nullptr, &ZSTDOBJ::Info, nullptr}));
    DECLARE_ID_AND_MASK_IMPL(ZBloodSpray, 0x9726B0, 0x9726B4);
    REGISTER_GLACIER_GEOM_CLASS(ZBloodSpray, ZSTDOBJ, 0x2000EDu, 0x972708);
}
