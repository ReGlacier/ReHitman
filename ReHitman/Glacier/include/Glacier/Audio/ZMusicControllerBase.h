#pragma once
#include <Glacier/GlacierFWD.h>
#include <Glacier/ReGlacier.h>

namespace Glacier
{
    class ZMusicControllerBase
    {
    public:
        ZMusicControllerBase();
        virtual void SetLocation(ZREF location, bool forced);
    };
    RE_VERIFY_SIZE(ZMusicControllerBase, 0x4);
}
