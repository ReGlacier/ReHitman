#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/ZSTL/ZMath.h>
#include <cstdint>


namespace Glacier
{
    struct SRagdollCollisionInfo
    {
        // PC 0x5708D0 initializes collision flags and refs even on reused storage.
        // types
        struct SPartColi
        {
            bool bCollision = false;
            bool bImpact = false;
            RE_ADD_PADDING(2);
            uint32_t rGeom = 0;
            ZVector3 vel;
        };
        RE_VERIFY_SIZE(SPartColi, 0x14);

        // members
        bool bCollision = false;
        bool bInWater = false;
        unsigned int rWaterBox = 0;
        bool bWaterImpact = false;
        unsigned __int16 nCollides = 0;
        SRagdollCollisionInfo::SPartColi sPartColi[6];
    };
    RE_VERIFY_SIZE(SRagdollCollisionInfo, 0x84);
}