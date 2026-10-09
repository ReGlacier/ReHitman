#pragma once

#include <BloodMoney/Game/Doors/CDoorAnim.h>

#include <Glacier/Animation/ZRunMatPosAnim.h>

namespace Hitman
{
    class CMatPosDoorAnim final : public CDoorAnim
    {
    public:
        CMatPosDoorAnim(Glacier::ZBaseGeom* collision, Glacier::ZBaseGeom* base);

        float GetAnimationTime() const override;
        float CheckAnimate(float oldTime, float newTime) override;
        void Animate(float time) override;

    private:
        void GetMatPosForTime(Glacier::ZMat3x3& mat, Glacier::ZVector3& pos, float time);

        Glacier::ZMat3x3 m_mOffset;
        Glacier::ZVector3 m_vOffset;
        Glacier::ZRunMatPosAnim m_Animation;
    };

    RE_VERIFY_SIZE(CMatPosDoorAnim, 0x58);
}
