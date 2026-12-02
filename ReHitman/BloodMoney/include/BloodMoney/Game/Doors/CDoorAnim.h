#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/ZMessageResolver.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZUniMemory.h>

namespace Glacier
{
    class ZBaseGeom;
}

namespace Hitman
{
    class CDoorAnim
    {
    public:
        STATIC_CLASS_VAR(CDoorAnim, Glacier::ZMessageResolver, m_msgMoveModify);

        CDoorAnim(Glacier::ZBaseGeom* collision, Glacier::ZBaseGeom* base);

        virtual float CheckMovement(
            const Glacier::ZMat3x3& oldMat,
            const Glacier::ZVector3& oldPos,
            Glacier::ZMat3x3& newMat,
            Glacier::ZVector3& newPos);
        virtual float GetAnimationTime() const = 0;
        virtual float CheckAnimate(float oldTime, float newTime) = 0;
        virtual void Animate(float time) = 0;

    protected:
        Glacier::ZBaseGeom* m_pCollision;
        Glacier::ZBaseGeom* m_pBase;
    };

    RE_VERIFY_SIZE(CDoorAnim, 0xC);
}
