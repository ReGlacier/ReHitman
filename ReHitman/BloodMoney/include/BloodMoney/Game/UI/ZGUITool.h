#pragma once

#include <Glacier/ZSTL/ZMath.h>

namespace Glacier
{
    class ZGEOM;
    class ZCAMERA;
}

namespace Hitman
{
    class ZGUITool
    {
    public:
        // PC 0x673DB0. Size is a root-transformed half-extent vector, not a world AABB.
        // A missing primitive leaves both outputs unchanged.
        static void GetCenSize(Glacier::ZGEOM* pGeom, Glacier::ZVector3& vCenter, Glacier::ZVector3& vSize);
        static void CenterGeom(Glacier::ZGEOM* geom); // PC 0x673F00
        static void FitInFrustum(Glacier::ZVector3& position, const Glacier::ZVector3& halfSize,
            Glacier::ZCAMERA* camera, const Glacier::ZVector2& viewportSize, float scale, bool rotate);
    };
}
