#pragma once

#include <BloodMoney/Game/Doors/CDoorAnim.h>

namespace Hitman
{
    class CSwingDoorAnim final : public CDoorAnim
    {
    public:
        CSwingDoorAnim(
            Glacier::ZBaseGeom* collision,
            Glacier::ZBaseGeom* base,
            const Glacier::ZVector3& direction);

        float GetAnimationTime() const override;
        float CheckAnimate(float oldTime, float newTime) override;
        void Animate(float time) override;

    private:
        void GetMatForTime(Glacier::ZMat3x3& mat, float time) const;

        Glacier::ZMat3x3 m_mStart;
        bool m_bReverse;
        RE_ADD_PADDING(3);
    };

    RE_VERIFY_SIZE(CSwingDoorAnim, 0x34);
}
