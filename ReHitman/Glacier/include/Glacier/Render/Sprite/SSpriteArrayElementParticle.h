#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/ZSTL/ZMath.h>
#include <cstdint>


namespace Glacier
{
    struct SSpriteArrayElementParticle
    {
        ZVector3 vC1;             // 0x00
        ZVector3 vC2;             // 0x0C
        float fStartTime;         // 0x18
        float fEndTime;           // 0x1C
        float fStartAngle;        // 0x20
        float fStartScale;        // 0x24
        ZVector3 vEffectPosition; // 0x28
        uint8_t u8Flags;          // 0x34
        uint8_t u8Phase;          // 0x35
        uint8_t u8OverdrawCtrl;   // 0x36
        uint8_t u8RoomIdx;        // 0x37
    };
    RE_VERIFY_SIZE(SSpriteArrayElementParticle, 0x38);
}
