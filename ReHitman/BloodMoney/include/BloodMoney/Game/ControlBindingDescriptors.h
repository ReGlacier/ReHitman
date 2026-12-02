#pragma once

#include <Glacier/ReGlacier.h>

namespace Hitman
{
    inline constexpr int NUM_OF_CONTROL_BINDINGS = 32;
    inline constexpr int NUM_OF_CONTROL_BINDING_ACTIONS = 5;

    struct SControlBindingDescriptor
    {
        const char* apszActions[NUM_OF_CONTROL_BINDING_ACTIONS];
        const char* pszConflictCategory;
    };

    RE_VERIFY_SIZE(SControlBindingDescriptor, 0x18);
    RE_VERIFY_OFFSET(SControlBindingDescriptor, apszActions, 0x00);
    RE_VERIFY_OFFSET(SControlBindingDescriptor, pszConflictCategory, 0x14);

    extern const SControlBindingDescriptor g_aControlBindingDescriptors[NUM_OF_CONTROL_BINDINGS];
}
