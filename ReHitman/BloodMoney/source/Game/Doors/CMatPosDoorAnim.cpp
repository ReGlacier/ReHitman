#include <BloodMoney/Game/Doors/CMatPosDoorAnim.h>

#include <Glacier/Geom/ZBaseGeom.h>
#include <Glacier/Geom/ZGEOM.h>
#include <Glacier/ZSTL/CHUNKFILE.h>

#include <cmath>

namespace Hitman
{
    namespace
    {
        constexpr int MatPosChunk = 1262836051;
        constexpr float FramesPerSecondInv = 0.039999999f;
        constexpr float TimeEpsilon = 0.00012207031f;
    }

    CMatPosDoorAnim::CMatPosDoorAnim(Glacier::ZBaseGeom* collision, Glacier::ZBaseGeom* base)
        : CDoorAnim(collision, base)
        , m_mOffset()
        , m_vOffset()
        , m_Animation()
    {
        Glacier::CHUNKFILE* chunk = m_pBase->GetGeom()->GetChunkData(MatPosChunk);
        if (!chunk)
            return;

        m_Animation.Create(chunk, Glacier::TIMETYPE(0), false, 25.0f);

        Glacier::ZMat3x3 localMat;
        Glacier::ZVector3 localPos;
        m_pBase->GetRootTM(localMat, localPos);
        m_pBase->Parent()->GetLocalMatPos(localMat, localPos);

        GetMatPosForTime(m_mOffset, m_vOffset, 0.0f);
        m_vOffset -= localPos;

        Glacier::ZMat3x3 combined;
        Glacier::mmtmul(combined, m_mOffset, localMat);
        m_mOffset = combined;
        Glacier::vmtmul(m_vOffset, m_mOffset);
    }

    float CMatPosDoorAnim::GetAnimationTime() const
    {
        return m_Animation.GetAnimEndTime() * FramesPerSecondInv;
    }

    float CMatPosDoorAnim::CheckAnimate(float oldTime, float newTime)
    {
        Glacier::ZMat3x3 oldMat;
        Glacier::ZVector3 oldPos;
        GetMatPosForTime(oldMat, oldPos, oldTime);

        Glacier::ZMat3x3 newMat;
        Glacier::ZVector3 newPos;
        GetMatPosForTime(newMat, newPos, newTime);

        Glacier::ZMat3x3 transformed;
        Glacier::mmtmul(transformed, oldMat, m_mOffset);
        oldMat = transformed;
        Glacier::vmtmul(oldPos, m_mOffset);
        oldPos -= m_vOffset;

        Glacier::mmtmul(transformed, newMat, m_mOffset);
        newMat = transformed;
        Glacier::vmtmul(newPos, m_mOffset);
        newPos -= m_vOffset;

        const float movement = CheckMovement(oldMat, oldPos, newMat, newPos);
        return movement >= 1.0f ? newTime : oldTime + movement * (newTime - oldTime);
    }

    void CMatPosDoorAnim::Animate(float time)
    {
        Glacier::ZMat3x3 mat;
        Glacier::ZVector3 pos;
        GetMatPosForTime(mat, pos, time);

        Glacier::ZMat3x3 transformed;
        Glacier::mmtmul(transformed, mat, m_mOffset);
        mat = transformed;
        Glacier::vmtmul(pos, m_mOffset);
        pos -= m_vOffset;

        m_pBase->SetMatPos(mat, pos);
        m_pBase->SetControl(0x01000000, 0);
    }

    void CMatPosDoorAnim::GetMatPosForTime(
        Glacier::ZMat3x3& mat,
        Glacier::ZVector3& pos,
        float time)
    {
        const float frame = m_Animation.GetAnimEndTime() * std::fabs(time) * FramesPerSecondInv;
        m_Animation.Run(Glacier::TIMETYPE(frame - TimeEpsilon), mat, pos, -1.0f);
    }
}
