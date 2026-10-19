#pragma once

#include <Glacier/Geom/ZBoneParticle.h>
#include <Glacier/Render/Sprite/SSpriteArrayElement.h>

namespace Glacier
{
    class ZBloodSpray : public ZBoneParticle
    {
    public:
        DECLARE_GEOM_CLASS(ZBloodSpray, 0x2000EDu);
        static constexpr uint32_t MAX_BONE_PARTICLES = 4;
        static constexpr uint32_t MAX_EMISSIONS = 2;
        static constexpr uint32_t PARTICLES_PER_EMISSION = 6;
        static constexpr uint32_t MAX_PARTICLES = 12;

        struct SBloodParticle
        {
            // PC clears this word on emission; the spray updater does not read it.
            uint32_t m_lResetValue;
            float m_fLife;
            float m_fGrowth;
            ZVector3 m_vVelocity;
            ZVector3 m_vPosition;
            ZVector3 m_vInitialPosition;
        };

        ZBloodSpray(const char* name, ZBaseGeom* baseGeom);
        ~ZBloodSpray() override;
        const RTP::ZPropertyInfo& GetProperties() const override;
        uint32_t GetObjectId() const override;
        void GetObjectIdAndMask(uint32_t& id, uint32_t& mask) const override;
        ZGEOMCLASSINFO* GetOldClassInfo() const override;
        void ClassInit() override;
        void UpdateParticles(int32_t index, ZBaseGeom* owner, uint32_t reserved1,
            uint32_t reserved2, const ZMat3x3& matrix, const ZVector3& position) override;

        STrack* m_BoneParticlePointers[MAX_BONE_PARTICLES]; // 0x020
        STrack m_BoneParticleData[MAX_BONE_PARTICLES];     // 0x030
        ZVector3 m_EmissionDirections[MAX_BONE_PARTICLES][MAX_EMISSIONS]; // 0x0C0
        SSpriteArrayElement m_Sprites[MAX_BONE_PARTICLES][MAX_PARTICLES]; // 0x120
        SBloodParticle m_Particles[MAX_BONE_PARTICLES][MAX_PARTICLES]; // 0x5A0
        float m_fEmissionScale[MAX_BONE_PARTICLES];                   // 0xEA0
        bool m_bHalfLife[MAX_BONE_PARTICLES];                        // 0xEB0
    };

    RE_VERIFY_SIZE(ZBloodSpray::SBloodParticle, 0x30);
    RE_VERIFY_OFFSET(ZBloodSpray::SBloodParticle, m_lResetValue, 0x00);
    RE_VERIFY_OFFSET(ZBloodSpray::SBloodParticle, m_fLife, 0x04);
    RE_VERIFY_OFFSET(ZBloodSpray::SBloodParticle, m_fGrowth, 0x08);
    RE_VERIFY_OFFSET(ZBloodSpray::SBloodParticle, m_vVelocity, 0x0C);
    RE_VERIFY_OFFSET(ZBloodSpray::SBloodParticle, m_vPosition, 0x18);
    RE_VERIFY_OFFSET(ZBloodSpray::SBloodParticle, m_vInitialPosition, 0x24);
    RE_VERIFY_SIZE(ZBloodSpray, 0xEB4);
    RE_VERIFY_OFFSET(ZBloodSpray, m_BoneParticlePointers, 0x20);
    RE_VERIFY_OFFSET(ZBloodSpray, m_BoneParticleData, 0x30);
    RE_VERIFY_OFFSET(ZBloodSpray, m_EmissionDirections, 0xC0);
    RE_VERIFY_OFFSET(ZBloodSpray, m_Sprites, 0x120);
    RE_VERIFY_OFFSET(ZBloodSpray, m_Particles, 0x5A0);
    RE_VERIFY_OFFSET(ZBloodSpray, m_fEmissionScale, 0xEA0);
    RE_VERIFY_OFFSET(ZBloodSpray, m_bHalfLife, 0xEB0);
}
