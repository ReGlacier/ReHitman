#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/ZREF.h>
#include <Glacier/ZSTL/ZMath.h>
#include <cstdint>

namespace Glacier
{
    class ZGEOM;
}

namespace Hitman
{
    struct SObjectVisiblePayload
    {
        Glacier::ZREF rObject;
        uint32_t lFlags;
        uint32_t lExtra;
    };
    RE_VERIFY_SIZE(SObjectVisiblePayload, 0xC);

    struct SHeldProjectileHitPayload
    {
        uint32_t lFlags;
        Glacier::ZREF rItem;
        const Glacier::ZVector3* pPosition;
        const Glacier::ZVector3* pDirection;
        float fHitFraction;
        uint32_t lExtra;
    };
    RE_VERIFY_SIZE(SHeldProjectileHitPayload, 0x18);

    struct SDoorPingPayload
    {
        Glacier::ZGEOM* pActor;
        uint32_t lActorFlags;
        uint32_t lRequestFlags;
    };
    RE_VERIFY_SIZE(SDoorPingPayload, 0xC);

    struct SElevatorBoundsPayload
    {
        Glacier::ZGEOM* pBounds;
        bool bExpandDepth;
        RE_ADD_PADDING(3);
    };
    RE_VERIFY_SIZE(SElevatorBoundsPayload, 0x8);
}
