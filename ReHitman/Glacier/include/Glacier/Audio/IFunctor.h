#pragma once

#include <Glacier/ReGlacier.h>

namespace Glacier
{
    // PC 0x4FA310 calls the no-argument overload at vtable displacement 4.
    // Hooks have no virtual destructor: 0x4FA340 frees their storage directly.
    struct IFunctor
    {
        virtual void operator()(void* argument) = 0;
        virtual void operator()() = 0;
    };
    RE_VERIFY_SIZE(IFunctor, 0x4);
}
