#include <Glacier/Geom/ZBoneParticle.h>
#include <Glacier/Geom/ZGeomBuffer.h>
#include <Glacier/Render/Draw/ZDrawBuffer.h>

namespace Glacier
{
    ZBoneParticle::ZBoneParticle(const char* psName, ZBaseGeom* pBaseGeom)
        : ZSTDOBJ(psName, pBaseGeom)
    {
    }

    ZBoneParticle::~ZBoneParticle() = default;

    int32_t ZBoneParticle::FindTrack(ZBaseGeom* owner, uint32_t boneId) const
    {
        ZASSERT(ZGeomBuffer::m_Instance);
        const ZREF ownerRef = ZGeomBuffer::m_Instance->GeomPtrToRef(owner);
        for (uint32_t i = 0; i < m_lNumTracks; ++i)
        {
            const STrack& track = *m_ppTracks[i];
            if (track.m_rOwner == ownerRef && track.m_lBoneId == boneId)
                return static_cast<int32_t>(i);
        }
        return -1;
    }

    void ZBoneParticle::CorrectOwnerDrawMatrix(ZMat3x3& matrix, ZVector3& position,
        ZBaseGeom* owner, uint32_t boneId)
    {
        const int32_t track = FindTrack(owner, boneId);
        if (track != -1)
            UpdateParticles(track, owner, 0, 0, matrix, position);
    }

    bool ZBoneParticle::DrawBufferViewUpdate(ZDrawBuffer* drawBuffer, ZBaseGeom* owner, uint32_t boneId)
    {
        const int32_t track = FindTrack(owner, boneId);
        if (track != -1)
        {
            const SSpriteArray& sprites = m_ppTracks[track]->m_Sprites;
            if (sprites.lNumSprites)
            {
                ZMat3x3 matrix;
                matrix.Reset();
                const ZVector3 position(0.0f, 0.0f, 0.0f);
                drawBuffer->DrawSpriteArray(m_lPrim, &sprites, matrix, position, 8, false, 0);
            }
        }
        return false;
    }
}
