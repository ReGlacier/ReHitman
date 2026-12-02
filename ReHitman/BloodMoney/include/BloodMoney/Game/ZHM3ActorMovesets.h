#pragma once

#include <Glacier/ReGlacier.h>

namespace Glacier::Locomotion
{
    struct ZSet;
}

namespace Hitman
{
    class ZHM3ActorMovesets
    {
    public:
        ZHM3ActorMovesets(); // PC 0x647DA0
        void Initialize(); // PC 0x646060

        Glacier::Locomotion::ZSet* m_Sets[15];
    };

    RE_VERIFY_SIZE(ZHM3ActorMovesets, 0x3C);
    RE_VERIFY_OFFSET(ZHM3ActorMovesets, m_Sets, 0x00);
}
