#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Render/Prim/SPrimObject.h>
#include <cstdint>


namespace Glacier
{
    struct SPrimObjectWeighted : SPrimObject
    {
        RE_ADD_PADDING(0x10);
        uint32_t lNumCopyBones;
        uint32_t lCopyBones;
    };
    RE_VERIFY_OFFSET(SPrimObjectWeighted, lNumCopyBones, 0x38);
    RE_VERIFY_OFFSET(SPrimObjectWeighted, lCopyBones, 0x3C);
    RE_VERIFY_SIZE(SPrimObjectWeighted, 0x40);
}
