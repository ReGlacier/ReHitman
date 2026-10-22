#pragma once

#include <Glacier/ZSTL/ZMath.h>

namespace Glacier
{
    class ZGEOM;
}

namespace Hitman
{
    class ZGUITool
    {
    public:
        // PC 0x673DB0. Size is a root-transformed half-extent vector, not a world AABB.
        // A missing primitive leaves both outputs unchanged.
        static void GetCenSize(Glacier::ZGEOM* pGeom, Glacier::ZVector3& vCenter, Glacier::ZVector3& vSize);
    };
}
