#pragma once

#include <Glacier/ReGlacier.h>
#include <Glacier/Render/Prim/SPrimObject.h>
#include <cstdint>


namespace Glacier
{
    struct SPrimObjectRigid : SPrimObject
    {
        RE_ADD_PADDING(0x14);
        uint32_t lBoneIndex;
    };
    RE_VERIFY_OFFSET(SPrimObjectRigid, lBoneIndex, 0x3C);
    RE_VERIFY_SIZE(SPrimObjectRigid, 0x40);
}
