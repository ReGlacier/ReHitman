#pragma once

#include <Glacier/GlacierFWD.h>
#include <Glacier/ZSTL/ZMath.h>
#include <Glacier/ZSTL/ZStackArray.h>

namespace Hitman
{
    // PC ctor 0x631BF0, allocation/type extent 0x144. No vptr.
    struct ZHitman3AutoAim
    {
        ZHitman3AutoAim();
        void Init();
        void Update();
        bool GetScreenCoord(Glacier::ZGEOM* target, Glacier::ZVector3& coordinate);
        bool IsCoordInBounds(const Glacier::ZVector3& coordinate) const;
        bool CheckLOS(Glacier::ZBaseGeom* target, const Glacier::ZVector3& coordinate);
        void CheckSetAsTarget(Glacier::ZBaseGeom* target, const Glacier::ZVector3& coordinate);
        Glacier::ZBaseGeom* GetTarget() const { return m_pTarget; } // PC shared getter 0x6FDD70

        Glacier::ZLIST* m_pTrackObjects;
        Glacier::ZCAMERA* m_pCamera;
        Glacier::ZBaseGeom* m_pTarget;
        float m_fTargetScreenDistance;
        Glacier::ZVector3 m_vTargetScreenPosition;
        Glacier::ZStackArray<8, Glacier::ZBaseGeom*> m_Excluded;
        Glacier::ZStackArray<64, Glacier::ZBaseGeom*> m_Candidates;
    };
    RE_VERIFY_SIZE(ZHitman3AutoAim, 0x144);
    RE_VERIFY_OFFSET(ZHitman3AutoAim, m_pTarget, 0x08);
    RE_VERIFY_OFFSET(ZHitman3AutoAim, m_Excluded, 0x1C);
    RE_VERIFY_OFFSET(ZHitman3AutoAim, m_Candidates, 0x40);
}
