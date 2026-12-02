#pragma once

#include <Glacier/Geom/ZSTDOBJ.h>
#include <Glacier/Render/Sprite/SSpriteArray.h>
#include <Glacier/ZSTL/TIMETYPE.h>

namespace Glacier
{
    class ZBoneParticle : public ZSTDOBJ
    {
    public:
        struct STrack
        {
            TIMETYPE m_tLastEmission;       // +0x00
            TIMETYPE m_tEmissionElapsed;    // +0x04
            uint32_t m_lPendingEmissions;   // +0x08
            uint32_t m_lBoneId;             // +0x0C
            ZREF m_rOwner;                  // +0x10
            void* m_pParticleData;          // +0x14; concrete emitter owns the simulation data
            SSpriteArray m_Sprites;         // +0x18
        };

        ZBoneParticle(const char* psName, ZBaseGeom* pBaseGeom);
        ~ZBoneParticle() override;

        void CorrectOwnerDrawMatrix(ZMat3x3& matrix, ZVector3& position,
            ZBaseGeom* owner, uint32_t boneId) override;
        bool DrawBufferViewUpdate(ZDrawBuffer* drawBuffer, ZBaseGeom* owner, uint32_t boneId) override;

        // Native PC slot 118. Both reserved arguments are zero in the base caller.
        virtual void UpdateParticles(int32_t track, ZBaseGeom* owner, uint32_t reserved1,
            uint32_t reserved2, const ZMat3x3& matrix, const ZVector3& position) = 0;

        int32_t FindTrack(ZBaseGeom* owner, uint32_t boneId) const;

        uint32_t m_lPrim;                   // +0x10
        uint32_t m_lNumTracks;              // +0x14
        STrack** m_ppTracks;                // +0x18; non-owning
        TIMETYPE m_tUpdateRemainder;         // +0x1C
    };

    RE_VERIFY_SIZE(ZBoneParticle, 0x20);
    RE_VERIFY_OFFSET(ZBoneParticle, m_lPrim, 0x10);
    RE_VERIFY_OFFSET(ZBoneParticle, m_lNumTracks, 0x14);
    RE_VERIFY_OFFSET(ZBoneParticle, m_ppTracks, 0x18);
    RE_VERIFY_OFFSET(ZBoneParticle, m_tUpdateRemainder, 0x1C);
    RE_VERIFY_SIZE(ZBoneParticle::STrack, 0x24);
    RE_VERIFY_OFFSET(ZBoneParticle::STrack, m_tLastEmission, 0x00);
    RE_VERIFY_OFFSET(ZBoneParticle::STrack, m_tEmissionElapsed, 0x04);
    RE_VERIFY_OFFSET(ZBoneParticle::STrack, m_lPendingEmissions, 0x08);
    RE_VERIFY_OFFSET(ZBoneParticle::STrack, m_lBoneId, 0x0C);
    RE_VERIFY_OFFSET(ZBoneParticle::STrack, m_rOwner, 0x10);
    RE_VERIFY_OFFSET(ZBoneParticle::STrack, m_pParticleData, 0x14);
    RE_VERIFY_OFFSET(ZBoneParticle::STrack, m_Sprites, 0x18);
}
